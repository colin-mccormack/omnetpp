#ifndef __UNDERWATERHARBOR_NODES_CABLENODE_H
#define __UNDERWATERHARBOR_NODES_CABLENODE_H

#include <omnetpp.h>
#include "../common/CablePacket_m.h"

namespace underwaterharbor::nodes {

class CableNode : public omnetpp::cSimpleModule
{
  private:
    int nodeId = -1;
    int destinationId = -1;
    int packetBytes = 0;
    int packetCount = 0;
    int sentCount = 0;
    int relayedCount = 0;
    int receivedCount = 0;
    int droppedCount = 0;

    bool sendEnabled = false;
    omnetpp::simtime_t startTime;
    omnetpp::simtime_t sendInterval;
    omnetpp::cMessage *sendTimer = nullptr;

    omnetpp::simsignal_t packetSentSignal;
    omnetpp::simsignal_t packetRelayedSignal;
    omnetpp::simsignal_t packetReceivedSignal;
    omnetpp::simsignal_t packetDroppedSignal;
    omnetpp::simsignal_t endToEndDelaySignal;

  protected:
    virtual void initialize() override;
    virtual void handleMessage(omnetpp::cMessage *message) override;
    virtual void finish() override;

    void sendNextPacket();
    void handleCablePacket(CablePacket *packet);

  public:
    virtual ~CableNode() override;
};

} // namespace underwaterharbor::nodes

#endif