#include <algorithm>
#include <cmath>
#include <deque>
#include <string>

#include <omnetpp.h>
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/TimeTag_m.h"
#include "inet/common/packet/Packet.h"
#include "inet/mobility/contract/IMobility.h"
#include "../../common/packets/AcousticNodeStatus_m.h"

using namespace omnetpp;

namespace underwaterharbor::acoustic {

class AntiSubmarineFrame : public inet::Packet {
  public:
    std::string sourceId;
    std::string senderPath;
    std::string nextHopPath;
    int sequence = 0;
    int payloadBytes = 0;
    simtime_t createdAt;
    bool routeAttempted = false;

    explicit AntiSubmarineFrame(const char *name = nullptr) : inet::Packet(name) {}
    AntiSubmarineFrame(const AntiSubmarineFrame& other) : inet::Packet(other),
        sourceId(other.sourceId), senderPath(other.senderPath), nextHopPath(other.nextHopPath),
        sequence(other.sequence), payloadBytes(other.payloadBytes), createdAt(other.createdAt),
        routeAttempted(other.routeAttempted) {}
    AntiSubmarineFrame *dup() const override { return new AntiSubmarineFrame(*this); }
};

class AntiSubmarineApp : public cSimpleModule {
  private:
    std::string role;
    std::string nodeId;
    double packetErrorRate = 0;
    int nextSequence = 0;
    bool transmitterBusy = false;
    std::deque<AntiSubmarineFrame *> transmitQueue;
    cMessage *statusTimer = nullptr;
    cMessage *fastTimer = nullptr;
    cMessage *transmitTimer = nullptr;
    simsignal_t status60GeneratedSignal;
    simsignal_t status180GeneratedSignal;
    simsignal_t relayReceivedSignal;
    simsignal_t relayForwardedSignal;
    simsignal_t collectorReceivedSignal;
    simsignal_t endToEndDelaySignal;
    simsignal_t receiverPerDropSignal;
    simsignal_t phyErrorDropSignal;
    long relayReceived = 0;
    long relayForwarded = 0;
    long collectorReceived = 0;

    cModule *network() const { return getParentModule()->getParentModule(); }

    inet::IMobility *mobilityOf(cModule *node) const {
        cModule *mobilityModule = node == nullptr ? nullptr : node->getSubmodule("mobility");
        if (mobilityModule == nullptr)
            throw cRuntimeError("AntiSubmarine node is missing mobility: %s", node == nullptr ? "<null>" : node->getFullPath().c_str());
        return check_and_cast<inet::IMobility *>(mobilityModule);
    }

    double distance(cModule *first, cModule *second) const {
        return mobilityOf(first)->getCurrentPosition().distance(mobilityOf(second)->getCurrentPosition());
    }

    double mediumPacketErrorRate() const {
        cModule *medium = network()->getSubmodule("radioMedium");
        if (medium == nullptr || !medium->hasPar("packetErrorRate"))
            throw cRuntimeError("AntiSubmarine shared radio medium has no packetErrorRate parameter");
        const double value = medium->par("packetErrorRate").doubleValue();
        if (!std::isfinite(value) || value < 0 || value > 1)
            throw cRuntimeError("UnderwaterRadioMedium.packetErrorRate must be in [0, 1]");
        return value;
    }

    std::string chooseMobileNextHop() const {
        cModule *root = network();
        cModule *relay = root->getSubmodule("relay");
        cModule *self = getParentModule();
        const double currentRelayDistance = distance(self, relay);
        const double range = par("linkRange").doubleValue();
        cModule *best = nullptr;
        double bestRelayDistance = currentRelayDistance;

        const int nodeCount = root->getSubmoduleVectorSize("mobile");
        for (int i = 0; i < nodeCount; ++i) {
            cModule *candidate = root->getSubmodule("mobile", i);
            if (candidate == self)
                continue;
            const double hopDistance = distance(self, candidate);
            if (hopDistance > range)
                continue;
            const double candidateRelayDistance = distance(candidate, relay);
            if (candidateRelayDistance >= currentRelayDistance - 1e-6)
                continue;
            if (best == nullptr || candidateRelayDistance < bestRelayDistance - 1e-6 ||
                    (std::abs(candidateRelayDistance - bestRelayDistance) <= 1e-6 &&
                    std::string(candidate->getFullPath()) < std::string(best->getFullPath()))) {
                best = candidate;
                bestRelayDistance = candidateRelayDistance;
            }
        }

        const double relayHopDistance = distance(self, relay);
        if (relayHopDistance <= range && (best == nullptr || bestRelayDistance > 0))
            best = relay;
        return best == nullptr ? std::string() : best->getFullPath();
    }

    std::string nextHop() const {
        if (role == "mobile")
            return chooseMobileNextHop();
        if (role == "relay") {
            cModule *collector = network()->getSubmodule("collectionPoint");
            if (distance(getParentModule(), collector) <= par("linkRange").doubleValue())
                return collector->getFullPath();
        }
        return std::string();
    }

    void queue(AntiSubmarineFrame *frame, bool retryPreviouslyUnroutable = false) {
        transmitQueue.push_back(frame);
        tryTransmit(retryPreviouslyUnroutable);
    }

    void tryTransmit(bool retryPreviouslyUnroutable = false) {
        if (transmitterBusy || transmitQueue.empty() || role == "collector")
            return;
        if (transmitQueue.front()->routeAttempted && !retryPreviouslyUnroutable)
            return;
        const std::string destination = nextHop();
        if (destination.empty()) {
            transmitQueue.front()->routeAttempted = true;
            return; // Retain this FIFO queue until a new report triggers another attempt.
        }

        AntiSubmarineFrame *frame = transmitQueue.front();
        transmitQueue.pop_front();
        frame->senderPath = getParentModule()->getFullPath();
        frame->nextHopPath = destination;
        frame->routeAttempted = false; // Retry state belongs to one hop, not to the report end to end.
        const std::string kind = frame->payloadBytes == 60 ? "Status60" : "Status180";
        const std::string packetName = kind + "-" + frame->sourceId + "#" + std::to_string(frame->sequence) +
                ": " + frame->senderPath + "->" + frame->nextHopPath;
        frame->setName(packetName.c_str());

        constexpr double radioHeaderBits = 8;
        const double txDuration = (frame->payloadBytes * 8.0 + radioHeaderBits) /
                par("bitrate").doubleValue();
        if (!std::isfinite(txDuration) || txDuration <= 0) {
            delete frame;
            throw cRuntimeError("AntiSubmarine report transmission duration is invalid");
        }
        transmitterBusy = true;
        frame->addTagIfAbsent<inet::PacketProtocolTag>()->setProtocol(&inet::Protocol::unknown);
        send(frame, "out"); // Pure ALOHA: no carrier sensing or reservation.
        if (role == "relay") {
            ++relayForwarded;
            emit(relayForwardedSignal, 1L);
        }
        scheduleAt(simTime() + txDuration, transmitTimer);
    }

    void generateReport(int payloadBytes, simsignal_t generatedSignal) {
        auto *frame = new AntiSubmarineFrame;
        frame->sourceId = nodeId;
        frame->sequence = nextSequence++;
        frame->payloadBytes = payloadBytes;
        frame->createdAt = simTime();

        auto payload = inet::makeShared<AcousticNodeStatus>();
        payload->setNodeId(nodeId.c_str());
        payload->setSentAt(simTime());
        payload->setChunkLength(inet::b(payloadBytes * 8));
        payload->addTag<inet::CreationTimeTag>()->setCreationTime(simTime());
        frame->insertAtBack(payload);
        emit(generatedSignal, 1L);
        queue(frame, true); // A newly generated report is the queue's retry trigger.
    }

    void handleReceived(AntiSubmarineFrame *frame) {
        if (frame->hasBitError()) {
            emit(phyErrorDropSignal, 1L);
            delete frame;
            return;
        }
        if (packetErrorRate >= 1 || (packetErrorRate > 0 && uniform(0, 1) < packetErrorRate)) {
            emit(receiverPerDropSignal, 1L);
            delete frame;
            return;
        }
        if (frame->nextHopPath != getParentModule()->getFullPath()) {
            delete frame; // Every in-range receiver copy gets its own PER decision.
            return;
        }

        if (role == "collector") {
            ++collectorReceived;
            emit(collectorReceivedSignal, 1L);
            emit(endToEndDelaySignal, simTime() - frame->createdAt);
            delete frame;
        }
        else if (role == "relay") {
            ++relayReceived;
            emit(relayReceivedSignal, 1L);
            frame->senderPath = getParentModule()->getFullPath();
            queue(frame);
        }
        else {
            queue(frame);
        }
    }

  protected:
    void initialize() override {
        role = par("role").stdstringValue();
        nodeId = par("nodeId").stdstringValue();
        if (role != "mobile" && role != "relay" && role != "collector")
            throw cRuntimeError("invalid AntiSubmarine app role '%s'", role.c_str());
        if (role == "mobile" && nodeId.empty())
            throw cRuntimeError("mobile AntiSubmarine nodes require a nodeId");

        packetErrorRate = mediumPacketErrorRate();
        status60GeneratedSignal = registerSignal("status60PacketsGenerated");
        status180GeneratedSignal = registerSignal("status180PacketsGenerated");
        relayReceivedSignal = registerSignal("reportsReceivedAtRelay");
        relayForwardedSignal = registerSignal("reportsForwardedByRelay");
        collectorReceivedSignal = registerSignal("reportsReceivedAtCollector");
        endToEndDelaySignal = registerSignal("endToEndDelay");
        receiverPerDropSignal = registerSignal("receiverPerDrops");
        phyErrorDropSignal = registerSignal("phyErrorDrops");
        statusTimer = new cMessage("statusReportTimer");
        fastTimer = new cMessage("fastReportTimer");
        transmitTimer = new cMessage("alohaTransmitCompleteTimer");

        if (role == "mobile") {
            const double statusInterval = par("statusReportInterval").doubleValue();
            const double fastInterval = par("fastReportInterval").doubleValue();
            if (statusInterval <= 0 || (fastInterval < 0) || (fastInterval > 0 && par("fastPayloadBytes").intValue() <= 0))
                throw cRuntimeError("mobile report intervals and payload sizes must be positive");
            scheduleAt(simTime(), statusTimer);
            if (fastInterval > 0)
                scheduleAt(simTime(), fastTimer);
        }
    }

    void handleMessage(cMessage *message) override {
        if (message == statusTimer) {
            generateReport(60, status60GeneratedSignal);
            scheduleAt(simTime() + par("statusReportInterval"), statusTimer);
        }
        else if (message == fastTimer) {
            generateReport(par("fastPayloadBytes").intValue(), status180GeneratedSignal);
            scheduleAt(simTime() + par("fastReportInterval"), fastTimer);
        }
        else if (message == transmitTimer) {
            transmitterBusy = false;
            tryTransmit();
        }
        else {
            handleReceived(check_and_cast<AntiSubmarineFrame *>(message));
        }
    }

    void finish() override {
        cancelAndDelete(statusTimer);
        cancelAndDelete(fastTimer);
        cancelAndDelete(transmitTimer);
        if (role == "mobile" || role == "relay")
            recordScalar("reportsStillQueuedAtStop", static_cast<long>(transmitQueue.size()));
        while (!transmitQueue.empty()) {
            delete transmitQueue.front();
            transmitQueue.pop_front();
        }
        if (role == "relay") {
            recordScalar("relayReportsReceived", relayReceived);
            recordScalar("relayReportsForwarded", relayForwarded);
        }
        if (role == "collector")
            recordScalar("collectorReportsReceived", collectorReceived);
    }
};

} // namespace underwaterharbor::acoustic

Define_Module(underwaterharbor::acoustic::AntiSubmarineApp);
