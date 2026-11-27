#ifndef RAFTNODE_H
#define RAFTNODE_H

#include "core/logentry.h"
#include "core/raftmessage.h"
#include "core/simtime.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <vector>

enum class Role { Follower, Candidate, Leader };

struct RaftConfig {
    int electionTimeoutMin = 150;
    int electionTimeoutMax = 300;
    int heartbeatInterval = 50;
};

struct PersistentState {
    int currentTerm = 0;
    std::optional<int> votedFor;
    std::vector<LogEntry> log;
};

class RaftNode
{
public:
    RaftNode(int id, std::vector<int> peers, RaftConfig config, std::uint32_t seed);

    void start(SimTime now);
    void tick(SimTime now);
    void receive(const RaftMessage &msg, SimTime now);
    std::vector<RaftMessage> takeOutbox();
    bool clientRequest(const QString &command, SimTime now);

    PersistentState persistentState() const;
    void restore(const PersistentState &state);
    bool takePersistentDirty();
    int takeDiscardedEntries();

    int id() const { return m_id; }
    Role role() const { return m_role; }
    int currentTerm() const { return m_currentTerm; }
    std::optional<int> votedFor() const { return m_votedFor; }
    std::optional<int> leaderId() const { return m_leaderId; }
    SimTime electionDeadline() const { return m_electionDeadline; }
    const std::vector<LogEntry> &log() const { return m_log; }
    int commitIndex() const { return m_commitIndex; }
    int clusterSize() const { return static_cast<int>(m_peers.size()) + 1; }

private:
    void becomeFollower(int term, SimTime now);
    void becomeCandidate(SimTime now);
    void becomeLeader(SimTime now);

    void handleRequestVote(const RaftMessage &msg, SimTime now);
    void handleRequestVoteReply(const RaftMessage &msg, SimTime now);
    void handleAppendEntries(const RaftMessage &msg, SimTime now);
    void handleAppendEntriesReply(const RaftMessage &msg, SimTime now);

    void broadcastAppendEntries(SimTime now);
    void sendAppendEntries(int peer);
    void advanceCommitIndex();
    void resetElectionTimer(SimTime now);
    void send(RaftMessage msg);

    bool hasMajority(std::size_t count) const;
    bool isLogUpToDate(int otherLastIndex, int otherLastTerm) const;
    int lastLogIndex() const;
    int lastLogTerm() const;
    int termAt(int index) const;

    int m_id;
    std::vector<int> m_peers;
    RaftConfig m_config;

    int m_currentTerm = 0;
    std::optional<int> m_votedFor;
    std::vector<LogEntry> m_log;
    bool m_persistentDirty = false;

    int m_commitIndex = 0;
    int m_discardedEntries = 0;
    Role m_role = Role::Follower;
    std::optional<int> m_leaderId;
    std::set<int> m_votesReceived;
    SimTime m_electionDeadline = 0;
    SimTime m_nextHeartbeat = 0;
    std::map<int, int> m_nextIndex;
    std::map<int, int> m_matchIndex;
    std::mt19937 m_rng;
    std::vector<RaftMessage> m_outbox;
};

#endif // RAFTNODE_H
