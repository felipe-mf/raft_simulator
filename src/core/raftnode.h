#ifndef RAFTNODE_H
#define RAFTNODE_H

#include "core/logentry.h"
#include "core/raftmessage.h"

#include <QRandomGenerator>

#include <vector>

enum class Role { Follower, Candidate, Leader };

struct RaftConfig {
    int electionTimeoutMin = 150;
    int electionTimeoutMax = 300;
    int heartbeatInterval = 50;
};

struct PersistentState {
    int currentTerm = 0;
    int votedFor = -1;
    std::vector<LogEntry> log;
};

class RaftNode
{
public:
    RaftNode(int id, const std::vector<int> &peers, RaftConfig config, int seed);

    void start(int now);
    void tick(int now);
    void receive(const RaftMessage &msg, int now);
    std::vector<RaftMessage> takeOutbox();
    bool clientRequest(const QString &command, int now);

    PersistentState persistentState() const;
    void restore(const PersistentState &state);
    bool takePersistentDirty();
    int takeDiscardedEntries();

    int id() const { return m_id; }
    Role role() const { return m_role; }
    int currentTerm() const { return m_currentTerm; }
    int votedFor() const { return m_votedFor; }
    int electionDeadline() const { return m_electionDeadline; }
    const std::vector<LogEntry> &log() const { return m_log; }
    int commitIndex() const { return m_commitIndex; }
    int clusterSize() const { return static_cast<int>(m_peers.size()) + 1; }

private:
    void becomeFollower(int term, int now);
    void becomeCandidate(int now);
    void becomeLeader(int now);

    void handleRequestVote(const RaftMessage &msg, int now);
    void handleRequestVoteReply(const RaftMessage &msg, int now);
    void handleAppendEntries(const RaftMessage &msg, int now);
    void handleAppendEntriesReply(const RaftMessage &msg);

    void broadcastAppendEntries(int now);
    void sendAppendEntries(int peer);
    void advanceCommitIndex();
    void resetElectionTimer(int now);
    void send(const RaftMessage &msg);

    bool hasMajority(int count) const;
    bool isLogUpToDate(int otherLastIndex, int otherLastTerm) const;
    int lastLogIndex() const;
    int lastLogTerm() const;
    int termAt(int index) const;

    int m_id;
    std::vector<int> m_peers;
    RaftConfig m_config;

    int m_currentTerm = 0;
    int m_votedFor = -1;
    std::vector<LogEntry> m_log;
    bool m_persistentDirty = false;

    int m_commitIndex = 0;
    int m_discardedEntries = 0;
    Role m_role = Role::Follower;
    int m_votes = 0;
    int m_electionDeadline = 0;
    int m_nextHeartbeat = 0;
    std::vector<int> m_nextIndex;
    std::vector<int> m_matchIndex;
    QRandomGenerator m_rng;
    std::vector<RaftMessage> m_outbox;
};

#endif // RAFTNODE_H
