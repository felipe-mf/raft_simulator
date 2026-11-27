#ifndef SIMULATION_H
#define SIMULATION_H

#include "core/network.h"
#include "core/raftnode.h"
#include "core/simtime.h"
#include "persistence/nodestorage.h"

#include <QObject>
#include <QString>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

struct SimulationConfig {
    int nodeCount = 5;
    RaftConfig raft;
    NetworkConfig network;
    std::uint32_t seed = 1;
};

QString roleName(Role role);

class Simulation : public QObject
{
    Q_OBJECT

public:
    explicit Simulation(QObject *parent = nullptr);

    void setStorageDirectory(const QString &directory);
    QString storageDirectory() const { return m_storage.directory(); }

    void reset(const SimulationConfig &config);
    void advance(SimTime duration);

    void crashNode(int id);
    void restartNode(int id);
    void setNodeGroup(int id, int group);
    void healPartitions();

    int currentLeader() const;
    bool submitCommand(const QString &command);
    bool submitCommandTo(int id, const QString &command);

    SimTime now() const { return m_now; }
    const SimulationConfig &config() const { return m_config; }
    int nodeCount() const { return static_cast<int>(m_nodes.size()); }
    const RaftNode &node(int id) const { return *m_nodes[id]; }
    bool isUp(int id) const { return m_up[id]; }
    const Network &network() const { return *m_network; }

signals:
    void stateChanged();
    void logsChanged();
    void eventLogged(qint64 time, const QString &text);

private:
    struct NodeSnapshot {
        Role role = Role::Follower;
        int term = 0;
        std::size_t logSize = 0;
        int commitIndex = 0;
    };

    std::unique_ptr<RaftNode> createNode(int id) const;
    void stepOnce();
    void afterActivity(int id);
    void persistIfDirty(int id);
    void detectChanges(int id);
    NodeSnapshot snapshotOf(int id) const;
    std::vector<int> peersOf(int id) const;
    void logEvent(const QString &text);
    void publishChanges();

    SimulationConfig m_config;
    SimTime m_now = 0;
    std::vector<std::unique_ptr<RaftNode>> m_nodes;
    std::vector<bool> m_up;
    std::vector<int> m_restarts;
    std::vector<NodeSnapshot> m_snapshots;
    std::unique_ptr<Network> m_network;
    NodeStorage m_storage;
    bool m_logsDirty = false;
};

#endif // SIMULATION_H
