#ifndef NETWORK_H
#define NETWORK_H

#include "core/raftmessage.h"
#include "core/simtime.h"

#include <cstdint>
#include <random>
#include <vector>

struct NetworkConfig {
    int latencyMin = 15;
    int latencyMax = 40;
    double dropRate = 0.0;
};

struct InFlightMessage {
    RaftMessage message;
    SimTime sentAt = 0;
    SimTime deliverAt = 0;
    bool lost = false;
};

class Network
{
public:
    Network(int nodeCount, NetworkConfig config, std::uint32_t seed);

    void send(const RaftMessage &message, SimTime now);
    std::vector<InFlightMessage> takeDue(SimTime now);
    const std::vector<InFlightMessage> &inFlight() const { return m_inFlight; }

    void setGroup(int node, int group);
    int group(int node) const { return m_groups[node]; }
    void healAll();
    bool canCommunicate(int a, int b) const;

    const NetworkConfig &config() const { return m_config; }

private:
    NetworkConfig m_config;
    std::vector<int> m_groups;
    std::vector<InFlightMessage> m_inFlight;
    std::mt19937 m_rng;
};

#endif // NETWORK_H
