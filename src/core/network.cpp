#include "core/network.h"

void Network::reset(int nodeCount, NetworkConfig config, int seed)
{
    m_config = config;
    m_groups.assign(nodeCount, 0);
    m_inFlight.clear();
    m_rng.seed(seed);
}

void Network::send(const RaftMessage &message, int now)
{
    InFlightMessage item;
    item.message = message;
    item.sentAt = now;
    item.deliverAt = now + m_config.latency;
    item.lost = m_rng.generateDouble() < m_config.dropRate || !canCommunicate(message.from, message.to);
    m_inFlight.push_back(item);
}

std::vector<InFlightMessage> Network::takeDue(int now)
{
    std::vector<InFlightMessage> due;
    std::vector<InFlightMessage> pending;
    for (const InFlightMessage &item : m_inFlight) {
        if (item.deliverAt <= now)
            due.push_back(item);
        else
            pending.push_back(item);
    }
    m_inFlight = pending;
    return due;
}

void Network::setGroup(int node, int group)
{
    m_groups[node] = group;
}

void Network::healAll()
{
    m_groups.assign(m_groups.size(), 0);
}

bool Network::canCommunicate(int a, int b) const
{
    return m_groups[a] == m_groups[b];
}
