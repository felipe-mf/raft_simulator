#include "core/raftnode.h"

#include <utility>

RaftNode::RaftNode(int id, std::vector<int> peers, RaftConfig config, std::uint32_t seed)
    : m_id(id)
    , m_peers(std::move(peers))
    , m_config(config)
    , m_rng(seed)
{}

void RaftNode::start(SimTime now)
{
    m_role = Role::Follower;
    m_leaderId.reset();
    m_votesReceived.clear();
    m_outbox.clear();
    resetElectionTimer(now);
}

void RaftNode::tick(SimTime now)
{
    if (m_role == Role::Leader) {
        if (now >= m_nextHeartbeat)
            sendHeartbeats(now);
        return;
    }
    if (now >= m_electionDeadline)
        becomeCandidate(now);
}

void RaftNode::receive(const RaftMessage &msg, SimTime now)
{
    if (msg.term > m_currentTerm)
        becomeFollower(msg.term, now);

    switch (msg.type) {
    case RaftMessage::Type::RequestVote:
        handleRequestVote(msg, now);
        break;
    case RaftMessage::Type::RequestVoteReply:
        handleRequestVoteReply(msg, now);
        break;
    case RaftMessage::Type::AppendEntries:
        handleAppendEntries(msg, now);
        break;
    case RaftMessage::Type::AppendEntriesReply:
        handleAppendEntriesReply(msg, now);
        break;
    }
}

std::vector<RaftMessage> RaftNode::takeOutbox()
{
    return std::exchange(m_outbox, {});
}

PersistentState RaftNode::persistentState() const
{
    return PersistentState{m_currentTerm, m_votedFor, m_log};
}

void RaftNode::restore(const PersistentState &state)
{
    m_currentTerm = state.currentTerm;
    m_votedFor = state.votedFor;
    m_log = state.log;
    m_persistentDirty = false;
}

bool RaftNode::takePersistentDirty()
{
    return std::exchange(m_persistentDirty, false);
}

void RaftNode::becomeFollower(int term, SimTime now)
{
    if (term > m_currentTerm) {
        m_currentTerm = term;
        m_votedFor.reset();
        m_leaderId.reset();
        m_persistentDirty = true;
    }
    if (m_role == Role::Leader)
        resetElectionTimer(now);
    m_role = Role::Follower;
    m_votesReceived.clear();
}

void RaftNode::becomeCandidate(SimTime now)
{
    m_role = Role::Candidate;
    ++m_currentTerm;
    m_votedFor = m_id;
    m_persistentDirty = true;
    m_leaderId.reset();
    m_votesReceived = {m_id};
    resetElectionTimer(now);

    for (int peer : m_peers) {
        send(RaftMessage{.type = RaftMessage::Type::RequestVote,
                         .from = m_id,
                         .to = peer,
                         .term = m_currentTerm,
                         .lastLogIndex = lastLogIndex(),
                         .lastLogTerm = lastLogTerm()});
    }

    if (hasMajority(m_votesReceived.size()))
        becomeLeader(now);
}

void RaftNode::becomeLeader(SimTime now)
{
    m_role = Role::Leader;
    m_leaderId = m_id;
    m_votesReceived.clear();
    sendHeartbeats(now);
}

void RaftNode::handleRequestVote(const RaftMessage &msg, SimTime now)
{
    bool granted = false;
    if (msg.term == m_currentTerm && (!m_votedFor || *m_votedFor == msg.from)
        && isLogUpToDate(msg.lastLogIndex, msg.lastLogTerm)) {
        m_votedFor = msg.from;
        m_persistentDirty = true;
        granted = true;
        resetElectionTimer(now);
    }

    send(RaftMessage{.type = RaftMessage::Type::RequestVoteReply,
                     .from = m_id,
                     .to = msg.from,
                     .term = m_currentTerm,
                     .voteGranted = granted});
}

void RaftNode::handleRequestVoteReply(const RaftMessage &msg, SimTime now)
{
    if (m_role != Role::Candidate || msg.term != m_currentTerm)
        return;

    if (msg.voteGranted)
        m_votesReceived.insert(msg.from);

    if (hasMajority(m_votesReceived.size()))
        becomeLeader(now);
}

void RaftNode::handleAppendEntries(const RaftMessage &msg, SimTime now)
{
    if (msg.term < m_currentTerm) {
        send(RaftMessage{.type = RaftMessage::Type::AppendEntriesReply,
                         .from = m_id,
                         .to = msg.from,
                         .term = m_currentTerm,
                         .success = false});
        return;
    }

    if (m_role != Role::Follower)
        becomeFollower(msg.term, now);
    m_leaderId = msg.from;
    resetElectionTimer(now);

    send(RaftMessage{.type = RaftMessage::Type::AppendEntriesReply,
                     .from = m_id,
                     .to = msg.from,
                     .term = m_currentTerm,
                     .success = true,
                     .matchIndex = msg.prevLogIndex});
}

void RaftNode::handleAppendEntriesReply(const RaftMessage &, SimTime) {}

void RaftNode::sendHeartbeats(SimTime now)
{
    for (int peer : m_peers) {
        send(RaftMessage{.type = RaftMessage::Type::AppendEntries,
                         .from = m_id,
                         .to = peer,
                         .term = m_currentTerm,
                         .prevLogIndex = lastLogIndex(),
                         .prevLogTerm = lastLogTerm()});
    }
    m_nextHeartbeat = now + m_config.heartbeatInterval;
}

void RaftNode::resetElectionTimer(SimTime now)
{
    std::uniform_int_distribution<int> timeout(m_config.electionTimeoutMin,
                                               m_config.electionTimeoutMax);
    m_electionDeadline = now + timeout(m_rng);
}

void RaftNode::send(RaftMessage msg)
{
    m_outbox.push_back(std::move(msg));
}

bool RaftNode::hasMajority(std::size_t count) const
{
    return static_cast<int>(count) * 2 > clusterSize();
}

bool RaftNode::isLogUpToDate(int otherLastIndex, int otherLastTerm) const
{
    if (otherLastTerm != lastLogTerm())
        return otherLastTerm > lastLogTerm();
    return otherLastIndex >= lastLogIndex();
}

int RaftNode::lastLogIndex() const
{
    return static_cast<int>(m_log.size());
}

int RaftNode::lastLogTerm() const
{
    return termAt(lastLogIndex());
}

int RaftNode::termAt(int index) const
{
    if (index == 0)
        return 0;
    return m_log[index - 1].term;
}
