#include "core/simulation.h"

QString roleName(Role role)
{
    switch (role) {
    case Role::Follower:
        return QStringLiteral("Follower");
    case Role::Candidate:
        return QStringLiteral("Candidato");
    case Role::Leader:
        return QStringLiteral("Líder");
    }
    return {};
}

Simulation::Simulation(QObject *parent)
    : QObject(parent)
{
    reset(SimulationConfig{});
}

void Simulation::reset(const SimulationConfig &config)
{
    m_config = config;
    m_now = 0;
    m_nodes.clear();
    m_up.assign(config.nodeCount, true);
    m_snapshots.assign(config.nodeCount, NodeSnapshot{});
    m_network = std::make_unique<Network>(config.nodeCount, config.network, config.seed);

    for (int id = 0; id < config.nodeCount; ++id) {
        auto node = std::make_unique<RaftNode>(id, peersOf(id), config.raft,
                                               config.seed + 1 + static_cast<std::uint32_t>(id));
        node->start(m_now);
        m_nodes.push_back(std::move(node));
        m_snapshots[id] = snapshotOf(id);
    }

    logEvent(QStringLiteral("Simulação iniciada com %1 nós (semente %2)")
                 .arg(config.nodeCount)
                 .arg(config.seed));
    emit logsChanged();
    emit stateChanged();
}

void Simulation::advance(SimTime duration)
{
    for (SimTime i = 0; i < duration; ++i)
        stepOnce();

    if (m_logsDirty) {
        m_logsDirty = false;
        emit logsChanged();
    }
    emit stateChanged();
}

void Simulation::stepOnce()
{
    ++m_now;

    for (const InFlightMessage &item : m_network->takeDue(m_now)) {
        const int from = item.message.from;
        const int to = item.message.to;
        if (item.lost || !m_up[to] || !m_network->canCommunicate(from, to))
            continue;
        m_nodes[to]->receive(item.message, m_now);
        afterActivity(to);
    }

    for (int id = 0; id < nodeCount(); ++id) {
        if (!m_up[id])
            continue;
        m_nodes[id]->tick(m_now);
        afterActivity(id);
    }
}

void Simulation::afterActivity(int id)
{
    for (const RaftMessage &message : m_nodes[id]->takeOutbox())
        m_network->send(message, m_now);
    detectChanges(id);
}

void Simulation::detectChanges(int id)
{
    const NodeSnapshot before = m_snapshots[id];
    const NodeSnapshot after = snapshotOf(id);
    m_snapshots[id] = after;

    if (after.role != before.role) {
        if (after.role == Role::Leader)
            logEvent(QStringLiteral("N%1 foi eleito Líder no termo %2").arg(id).arg(after.term));
        else
            logEvent(QStringLiteral("N%1 virou %2 (termo %3)")
                         .arg(id)
                         .arg(roleName(after.role))
                         .arg(after.term));
    } else if (after.term != before.term) {
        logEvent(QStringLiteral("N%1 adotou o termo %2").arg(id).arg(after.term));
    }

    if (after.logSize != before.logSize)
        m_logsDirty = true;
}

Simulation::NodeSnapshot Simulation::snapshotOf(int id) const
{
    const RaftNode &n = *m_nodes[id];
    return NodeSnapshot{n.role(), n.currentTerm(), n.log().size()};
}

std::vector<int> Simulation::peersOf(int id) const
{
    std::vector<int> peers;
    for (int other = 0; other < m_config.nodeCount; ++other) {
        if (other != id)
            peers.push_back(other);
    }
    return peers;
}

void Simulation::logEvent(const QString &text)
{
    emit eventLogged(m_now, text);
}
