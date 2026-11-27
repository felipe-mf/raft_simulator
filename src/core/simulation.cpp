#include "core/simulation.h"

#include <QFileInfo>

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

void Simulation::setStorageDirectory(const QString &directory)
{
    m_storage.setDirectory(directory);
}

void Simulation::reset(const SimulationConfig &config)
{
    m_config = config;
    m_now = 0;
    m_nodes.clear();
    m_up.assign(config.nodeCount, true);
    m_restarts.assign(config.nodeCount, 0);
    m_snapshots.assign(config.nodeCount, NodeSnapshot{});
    m_network = std::make_unique<Network>(config.nodeCount, config.network, config.seed);
    m_storage.clear();

    for (int id = 0; id < config.nodeCount; ++id) {
        m_nodes.push_back(createNode(id));
        m_nodes[id]->start(m_now);
        m_storage.save(id, m_nodes[id]->persistentState());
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

void Simulation::crashNode(int id)
{
    if (!m_up[id])
        return;

    m_up[id] = false;
    logEvent(QStringLiteral("N%1 caiu: estado volátil perdido (papel, votos recebidos, timers)").arg(id));
    emit stateChanged();
}

void Simulation::restartNode(int id)
{
    if (m_up[id])
        return;

    ++m_restarts[id];
    m_nodes[id] = createNode(id);

    const std::optional<PersistentState> saved = m_storage.load(id);
    if (saved) {
        m_nodes[id]->restore(*saved);
        const QString vote = saved->votedFor ? QStringLiteral("N%1").arg(*saved->votedFor)
                                             : QStringLiteral("ninguém");
        logEvent(QStringLiteral("N%1 reiniciou e leu %2: termo %3, voto em %4, %5 entradas no log")
                     .arg(id)
                     .arg(QFileInfo(m_storage.filePath(id)).fileName())
                     .arg(saved->currentTerm)
                     .arg(vote)
                     .arg(saved->log.size()));
    } else {
        logEvent(QStringLiteral("N%1 reiniciou sem estado salvo").arg(id));
    }

    m_nodes[id]->start(m_now);
    m_up[id] = true;
    m_snapshots[id] = snapshotOf(id);
    emit logsChanged();
    emit stateChanged();
}

void Simulation::setNodeGroup(int id, int group)
{
    if (m_network->group(id) == group)
        return;

    m_network->setGroup(id, group);
    if (group == 0)
        logEvent(QStringLiteral("N%1 voltou para a rede principal").arg(id));
    else
        logEvent(QStringLiteral("N%1 movido para a partição %2").arg(id).arg(QChar('A' + group - 1)));
    emit stateChanged();
}

void Simulation::healPartitions()
{
    m_network->healAll();
    logEvent(QStringLiteral("Partições removidas: todos os nós se comunicam"));
    emit stateChanged();
}

std::unique_ptr<RaftNode> Simulation::createNode(int id) const
{
    const auto seed = m_config.seed + 1 + static_cast<std::uint32_t>(id)
                      + 7919u * static_cast<std::uint32_t>(m_restarts[id]);
    return std::make_unique<RaftNode>(id, peersOf(id), m_config.raft, seed);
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
    persistIfDirty(id);
    for (const RaftMessage &message : m_nodes[id]->takeOutbox())
        m_network->send(message, m_now);
    detectChanges(id);
}

void Simulation::persistIfDirty(int id)
{
    if (m_nodes[id]->takePersistentDirty())
        m_storage.save(id, m_nodes[id]->persistentState());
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
    } else if (after.term != before.term && after.role == Role::Candidate) {
        logEvent(QStringLiteral("N%1 não obteve maioria e iniciou nova eleição (termo %2)")
                     .arg(id)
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
