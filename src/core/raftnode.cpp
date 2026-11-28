#include "core/raftnode.h"

#include <algorithm>

RaftNode::RaftNode(int id, const std::vector<int> &peers, RaftConfig config, int seed)
    : m_id(id)
    , m_peers(peers)
    , m_config(config)
    , m_rng(seed)
{}

void RaftNode::start(int now)
{
    m_role = Role::Follower;
    m_votes = 0;
    m_outbox.clear();
    resetElectionTimer(now);
}

void RaftNode::tick(int now)
{
    if (m_role == Role::Leader) {
        if (now >= m_nextHeartbeat)
            broadcastAppendEntries(now);
        return;
    }
    if (now >= m_electionDeadline)
        becomeCandidate(now);
}

void RaftNode::receive(const RaftMessage &msg, int now)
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
        handleAppendEntriesReply(msg);
        break;
    }
}

std::vector<RaftMessage> RaftNode::takeOutbox()
{
    const std::vector<RaftMessage> outbox = m_outbox;
    m_outbox.clear();
    return outbox;
}

bool RaftNode::clientRequest(const QString &command, int now)
{
    if (m_role != Role::Leader)
        return false;

    m_log.push_back(LogEntry{m_currentTerm, command});
    m_persistentDirty = true;
    advanceCommitIndex();
    broadcastAppendEntries(now);
    return true;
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
    const bool dirty = m_persistentDirty;
    m_persistentDirty = false;
    return dirty;
}

int RaftNode::takeDiscardedEntries()
{
    const int discarded = m_discardedEntries;
    m_discardedEntries = 0;
    return discarded;
}

void RaftNode::becomeFollower(int term, int now)
{
    if (term > m_currentTerm) {
        m_currentTerm = term;
        m_votedFor = -1;
        m_persistentDirty = true;
    }
    if (m_role == Role::Leader)
        resetElectionTimer(now);
    m_role = Role::Follower;
    m_votes = 0;
}

void RaftNode::becomeCandidate(int now)
{
    m_role = Role::Candidate;
    ++m_currentTerm;
    m_votedFor = m_id;
    m_persistentDirty = true;
    m_votes = 1;
    resetElectionTimer(now);

    for (int peer : m_peers) {
        send(RaftMessage{.type = RaftMessage::Type::RequestVote,
                         .from = m_id,
                         .to = peer,
                         .term = m_currentTerm,
                         .lastLogIndex = lastLogIndex(),
                         .lastLogTerm = lastLogTerm()});
    }

    if (hasMajority(m_votes))
        becomeLeader(now);
}

void RaftNode::becomeLeader(int now)
{
    m_role = Role::Leader;
    m_votes = 0;
    m_nextIndex.assign(clusterSize(), lastLogIndex() + 1);
    m_matchIndex.assign(clusterSize(), 0);
    m_log.push_back(LogEntry{m_currentTerm, QStringLiteral("no-op")});
    m_persistentDirty = true;
    advanceCommitIndex();
    broadcastAppendEntries(now);
}

void RaftNode::handleRequestVote(const RaftMessage &msg, int now)
{
    bool granted = false;
    if (msg.term == m_currentTerm && (m_votedFor == -1 || m_votedFor == msg.from)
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

void RaftNode::handleRequestVoteReply(const RaftMessage &msg, int now)
{
    if (m_role != Role::Candidate || msg.term != m_currentTerm)
        return;

    if (msg.voteGranted)
        ++m_votes;

    if (hasMajority(m_votes))
        becomeLeader(now);
}

void RaftNode::handleAppendEntries(const RaftMessage &msg, int now)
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
    resetElectionTimer(now);

    if (msg.prevLogIndex > lastLogIndex() || termAt(msg.prevLogIndex) != msg.prevLogTerm) {
        send(RaftMessage{.type = RaftMessage::Type::AppendEntriesReply,
                         .from = m_id,
                         .to = msg.from,
                         .term = m_currentTerm,
                         .success = false,
                         .matchIndex = std::min(lastLogIndex(), msg.prevLogIndex - 1)});
        return;
    }

    int index = msg.prevLogIndex;
    for (const LogEntry &entry : msg.entries) {
        ++index;
        if (index <= lastLogIndex()) {
            if (termAt(index) == entry.term)
                continue;
            m_discardedEntries += lastLogIndex() - index + 1;
            m_log.resize(index - 1);
        }
        m_log.push_back(entry);
        m_persistentDirty = true;
    }

    const int lastNewIndex = msg.prevLogIndex + static_cast<int>(msg.entries.size());
    if (msg.leaderCommit > m_commitIndex)
        m_commitIndex = std::max(m_commitIndex, std::min(msg.leaderCommit, lastNewIndex));

    send(RaftMessage{.type = RaftMessage::Type::AppendEntriesReply,
                     .from = m_id,
                     .to = msg.from,
                     .term = m_currentTerm,
                     .success = true,
                     .matchIndex = lastNewIndex});
}

void RaftNode::handleAppendEntriesReply(const RaftMessage &msg)
{
    if (m_role != Role::Leader || msg.term != m_currentTerm)
        return;

    if (msg.success) {
        m_matchIndex[msg.from] = std::max(m_matchIndex[msg.from], msg.matchIndex);
        m_nextIndex[msg.from] = m_matchIndex[msg.from] + 1;
        advanceCommitIndex();
        return;
    }

    m_nextIndex[msg.from] = std::max(1, std::min(m_nextIndex[msg.from] - 1, msg.matchIndex + 1));
    sendAppendEntries(msg.from);
}

void RaftNode::broadcastAppendEntries(int now)
{
    for (int peer : m_peers)
        sendAppendEntries(peer);
    m_nextHeartbeat = now + m_config.heartbeatInterval;
}

void RaftNode::sendAppendEntries(int peer)
{
    const int prevIndex = m_nextIndex[peer] - 1;
    send(RaftMessage{.type = RaftMessage::Type::AppendEntries,
                     .from = m_id,
                     .to = peer,
                     .term = m_currentTerm,
                     .prevLogIndex = prevIndex,
                     .prevLogTerm = termAt(prevIndex),
                     .entries = std::vector<LogEntry>(m_log.begin() + prevIndex, m_log.end()),
                     .leaderCommit = m_commitIndex});
}

void RaftNode::advanceCommitIndex()
{
    for (int index = lastLogIndex(); index > m_commitIndex; --index) {
        if (termAt(index) != m_currentTerm)
            break;

        int replicas = 1;
        for (int peer : m_peers) {
            if (m_matchIndex[peer] >= index)
                ++replicas;
        }
        if (hasMajority(replicas)) {
            m_commitIndex = index;
            break;
        }
    }
}

void RaftNode::resetElectionTimer(int now)
{
    m_electionDeadline = now + m_rng.bounded(m_config.electionTimeoutMin, m_config.electionTimeoutMax + 1);
}

void RaftNode::send(const RaftMessage &msg)
{
    m_outbox.push_back(msg);
}

bool RaftNode::hasMajority(int count) const
{
    return count * 2 > clusterSize();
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
