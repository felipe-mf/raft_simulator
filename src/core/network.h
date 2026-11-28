#ifndef NETWORK_H
#define NETWORK_H

#include "core/raftmessage.h"

#include <QRandomGenerator>

#include <vector>

struct NetworkConfig {
    int latency = 25;
    double dropRate = 0.0;
};

struct InFlightMessage {
    RaftMessage message;
    int sentAt = 0;
    int deliverAt = 0;
    bool lost = false;
};

class Network
{
public:
    void reset(int nodeCount, NetworkConfig config, int seed);

    void send(const RaftMessage &message, int now);
    std::vector<InFlightMessage> takeDue(int now);
    const std::vector<InFlightMessage> &inFlight() const { return m_inFlight; }

    void setGroup(int node, int group);
    int group(int node) const { return m_groups[node]; }
    void healAll();
    bool canCommunicate(int a, int b) const;

private:
    NetworkConfig m_config;
    std::vector<int> m_groups;
    std::vector<InFlightMessage> m_inFlight;
    QRandomGenerator m_rng;
};

#endif // NETWORK_H
