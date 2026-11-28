#ifndef SIMULATION_H
#define SIMULATION_H

#include "core/network.h"
#include "core/raftnode.h"
#include "persistence/nodestorage.h"

#include <QString>
#include <QStringList>

#include <vector>

struct SimulationConfig {
    int nodeCount = 5;
    RaftConfig raft;
    NetworkConfig network;
    int seed = 1;
};

QString roleName(Role role);

class Simulation
{
public:
    Simulation();

    void setStorageDirectory(const QString &directory);
    QString storageDirectory() const { return m_storage.directory(); }

    void reset(const SimulationConfig &config);
    void advance(int duration);

    void crashNode(int id);
    void restartNode(int id);
    void setNodeGroup(int id, int group);
    void healPartitions();

    int currentLeader() const;
    void submitCommand(const QString &command);

    int now() const { return m_now; }
    const SimulationConfig &config() const { return m_config; }
    int nodeCount() const { return static_cast<int>(m_nodes.size()); }
    const RaftNode &node(int id) const { return m_nodes[id]; }
    bool isUp(int id) const { return m_up[id]; }
    const Network &network() const { return m_network; }

    QStringList takeEvents();
    bool takeLogsChanged();

private:
    struct NodeSnapshot {
        Role role = Role::Follower;
        int term = 0;
        int logSize = 0;
        int commitIndex = 0;
    };

    RaftNode createNode(int id) const;
    void stepOnce();
    void afterActivity(int id);
    void persistIfDirty(int id);
    void detectChanges(int id);
    NodeSnapshot snapshotOf(int id) const;
    std::vector<int> peersOf(int id) const;
    void logEvent(const QString &text);

    SimulationConfig m_config;
    int m_now = 0;
    std::vector<RaftNode> m_nodes;
    std::vector<bool> m_up;
    std::vector<int> m_restarts;
    std::vector<NodeSnapshot> m_snapshots;
    Network m_network;
    NodeStorage m_storage;
    bool m_logsDirty = false;
    QStringList m_events;
};

#endif // SIMULATION_H
