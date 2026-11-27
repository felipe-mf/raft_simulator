#include "core/network.h"

#include <algorithm>
#include <iterator>
#include <utility>

Network::Network(int nodeCount, NetworkConfig config, std::uint32_t seed)
    : m_config(config)
    , m_groups(nodeCount, 0)
    , m_rng(seed)
{}

void Network::send(const RaftMessage &message, SimTime now)
{
    std::uniform_int_distribution<int> latency(m_config.latencyMin, m_config.latencyMax);
    std::bernoulli_distribution drop(m_config.dropRate);

    InFlightMessage item;
    item.message = message;
    item.sentAt = now;
    item.deliverAt = now + latency(m_rng);
    item.lost = drop(m_rng) || !canCommunicate(message.from, message.to);
    m_inFlight.push_back(std::move(item));
}

std::vector<InFlightMessage> Network::takeDue(SimTime now)
{
    auto firstPending = std::stable_partition(m_inFlight.begin(), m_inFlight.end(),
                                              [now](const InFlightMessage &item) {
                                                  return item.deliverAt <= now;
                                              });

    std::vector<InFlightMessage> due(std::make_move_iterator(m_inFlight.begin()),
                                     std::make_move_iterator(firstPending));
    m_inFlight.erase(m_inFlight.begin(), firstPending);
    return due;
}

void Network::setGroup(int node, int group)
{
    m_groups[node] = group;
}

void Network::healAll()
{
    std::fill(m_groups.begin(), m_groups.end(), 0);
}

bool Network::canCommunicate(int a, int b) const
{
    return m_groups[a] == m_groups[b];
}
