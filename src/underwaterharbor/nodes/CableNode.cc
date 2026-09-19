#include "CableNode.h"

using namespace omnetpp;

namespace underwaterharbor::nodes {

Define_Module(CableNode);

CableNode::~CableNode()
{
    cancelAndDelete(sendTimer);
}

void CableNode::initialize()
{
    nodeId = par("nodeId").intValue();
    destinationId = par("destinationId").intValue();
    packetBytes = par("packetBytes").intValue();
    packetCount = par("packetCount").intValue();
    sendEnabled = par("sendEnabled").boolValue();
    startTime = par("startTime");
    sendInterval = par("sendInterval");

    packetSentSignal = registerSignal("packetSent");
    packetRelayedSignal = registerSignal("packetRelayed");
    packetReceivedSignal = registerSignal("packetReceived");
    packetDroppedSignal = registerSignal("packetDropped");
    endToEndDelaySignal = registerSignal("endToEndDelay");

    if (packetBytes <= 0)
        throw cRuntimeError(this, "packetBytes must be greater than zero.");

    if (packetCount < 0)
        throw cRuntimeError(this, "packetCount must not be negative.");

    if (sendEnabled && gateSize("port") != 1)
        throw cRuntimeError(this, "A traffic-generating endpoint must have one port.");

    if (!sendEnabled && gateSize("port") != 2)
        throw cRuntimeError(this, "A relay node must have exactly two ports.");

    if (sendEnabled && destinationId < 0)
        throw cRuntimeError(this, "A traffic-generating endpoint requires a destinationId.");

    if (sendEnabled && packetCount > 0) {
        sendTimer = new cMessage("sendTimer");
        scheduleAt(startTime, sendTimer);
    }
}

void CableNode::handleMessage(cMessage *message)
{
    if (message == sendTimer) {
        sendNextPacket();
        return;
    }

    auto *packet = check_and_cast<CablePacket *>(message);
    handleCablePacket(packet);
}

void CableNode::sendNextPacket()
{
    auto *packet = new CablePacket("cablePacket");

    packet->setSourceId(nodeId);
    packet->setDestinationId(destinationId);
    packet->setSequenceNumber(sentCount);
    packet->setCreatedAt(simTime());
    packet->setByteLength(packetBytes);

    sentCount++;
    emit(packetSentSignal, 1L);

    send(packet, "port$o", 0);

    if (sentCount < packetCount)
        scheduleAt(simTime() + sendInterval, sendTimer);
}

void CableNode::handleCablePacket(CablePacket *packet)
{
    if (packet->getDestinationId() == nodeId) {
        receivedCount++;
        emit(packetReceivedSignal, 1L);
        emit(endToEndDelaySignal, simTime() - packet->getCreatedAt());
        delete packet;
        return;
    }

    if (gateSize("port") == 2) {
        const int incomingPort = packet->getArrivalGate()->getIndex();
        const int outgoingPort = 1 - incomingPort;

        relayedCount++;
        emit(packetRelayedSignal, 1L);

        send(packet, "port$o", outgoingPort);
        return;
    }

    droppedCount++;
    emit(packetDroppedSignal, 1L);
    delete packet;
}

void CableNode::finish()
{
    recordScalar("packetsSent", sentCount);
    recordScalar("packetsRelayed", relayedCount);
    recordScalar("packetsReceived", receivedCount);
    recordScalar("packetsDropped", droppedCount);
}

} // namespace underwaterharbor::nodes