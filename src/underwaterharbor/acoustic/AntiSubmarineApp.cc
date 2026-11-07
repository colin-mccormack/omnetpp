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

/** A report that keeps its identity while it moves between acoustic nodes. */
class AntiSubmarineFrame : public inet::Packet
{
  public:
    std::string sourceId;
    std::string senderPath;
    std::string nextHopPath;
    int sequence = 0;
    int payloadBytes = 0;
    simtime_t createdAt;
    bool waitingForRoute = false;

    /** Creates an empty report packet. */
    explicit AntiSubmarineFrame(const char *name = nullptr) : inet::Packet(name) {}

    /** Copies the packet and its routing information. */
    AntiSubmarineFrame(const AntiSubmarineFrame& other) : inet::Packet(other),
        sourceId(other.sourceId), senderPath(other.senderPath), nextHopPath(other.nextHopPath),
        sequence(other.sequence), payloadBytes(other.payloadBytes), createdAt(other.createdAt),
        waitingForRoute(other.waitingForRoute) {}

    /** Returns a copy for OMNeT++ message duplication. */
    AntiSubmarineFrame *dup() const override { return new AntiSubmarineFrame(*this); }
};

/** Generates, routes, and counts the reports for one AntiSubmarine node. */
class AntiSubmarineApp : public cSimpleModule
{
  private:
    std::string role;
    std::string nodeId;
    double packetErrorRate = 0;
    int nextSequence = 0;
    bool transmitterBusy = false;
    bool routeRetryRequested = false;
    std::deque<AntiSubmarineFrame *> pendingReports;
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

    /** Returns the top-level AntiSubmarine network. */
    cModule *getNetwork() const
    {
        return getParentModule()->getParentModule();
    }

    /** Returns a node's current three-dimensional position. */
    inet::Coord positionOf(cModule *node) const
    {
        cModule *mobility = node == nullptr ? nullptr : node->getSubmodule("mobility");
        if (mobility == nullptr)
            throw cRuntimeError("AntiSubmarine node is missing its mobility module");
        return check_and_cast<inet::IMobility *>(mobility)->getCurrentPosition();
    }

    /** Returns the three-dimensional distance between two nodes, in metres. */
    double distanceBetween(cModule *first, cModule *second) const
    {
        return positionOf(first).distance(positionOf(second));
    }

    /** Reads and checks the packet-error probability configured on the medium. */
    double readPacketErrorRate() const
    {
        cModule *medium = getNetwork()->getSubmodule("radioMedium");
        if (medium == nullptr || !medium->hasPar("packetErrorRate"))
            throw cRuntimeError("UnderwaterRadioMedium must define packetErrorRate");

        double errorRate = medium->par("packetErrorRate").doubleValue();
        if (!std::isfinite(errorRate) || errorRate < 0 || errorRate > 1)
            throw cRuntimeError("packetErrorRate must be between 0 and 1");
        return errorRate;
    }

    /** Chooses the in-range mobile node that is nearest to the relay. */
    cModule *findMobileNextHop() const
    {
        cModule *network = getNetwork();
        cModule *self = getParentModule();
        cModule *relay = network->getSubmodule("relay");
        double selfToRelay = distanceBetween(self, relay);
        double linkRange = par("linkRange").doubleValue();

        // The relay is always the best-progress next hop when it is in range.
        if (selfToRelay <= linkRange)
            return relay;

        cModule *bestNode = nullptr;
        double bestDistanceToRelay = selfToRelay;
        int nodeCount = network->getSubmoduleVectorSize("mobile");
        for (int i = 0; i < nodeCount; ++i) {
            cModule *candidate = network->getSubmodule("mobile", i);
            if (candidate == self)
                continue;
            if (distanceBetween(self, candidate) > linkRange)
                continue;

            double candidateToRelay = distanceBetween(candidate, relay);
            if (candidateToRelay >= selfToRelay)
                continue;

            if (bestNode == nullptr || candidateToRelay < bestDistanceToRelay) {
                bestNode = candidate;
                bestDistanceToRelay = candidateToRelay;
            }
        }
        return bestNode;
    }

    /** Returns the next relay or collection-point hop, or nullptr if out of range. */
    cModule *findNextHop() const
    {
        if (role == "mobile")
            return findMobileNextHop();

        if (role == "relay") {
            cModule *collector = getNetwork()->getSubmodule("collectionPoint");
            if (distanceBetween(getParentModule(), collector) <= par("linkRange").doubleValue())
                return collector;
        }
        return nullptr;
    }

    /** Adds a report to the FIFO and attempts to send its head. */
    void queueReport(AntiSubmarineFrame *frame, bool newLocalReport = false)
    {
        pendingReports.push_back(frame);
        if (newLocalReport)
            routeRetryRequested = true;
        tryTransmit();
    }

    /** Sends the queue head when the radio and a route are available. */
    void tryTransmit()
    {
        if (transmitterBusy || pendingReports.empty() || role == "collector")
            return;

        AntiSubmarineFrame *frame = pendingReports.front();
        if (frame->waitingForRoute && !routeRetryRequested)
            return;
        routeRetryRequested = false;

        cModule *nextHop = findNextHop();
        if (nextHop == nullptr) {
            frame->waitingForRoute = true;
            return;
        }

        pendingReports.pop_front();
        frame->senderPath = getParentModule()->getFullPath();
        frame->nextHopPath = nextHop->getFullPath();
        frame->waitingForRoute = false;
        sendFrame(frame);
    }

    /** Names and sends one frame, then holds the local radio for its airtime. */
    void sendFrame(AntiSubmarineFrame *frame)
    {
        std::string reportType = frame->payloadBytes == 60 ? "Status60" : "Status180";
        std::string packetName = reportType + "-" + frame->sourceId + "#" +
                std::to_string(frame->sequence) + ": " + frame->senderPath + "->" + frame->nextHopPath;
        frame->setName(packetName.c_str());
        frame->addTagIfAbsent<inet::PacketProtocolTag>()->setProtocol(&inet::Protocol::unknown);

        constexpr double radioHeaderBits = 8;
        double bits = frame->payloadBytes * 8.0 + radioHeaderBits;
        double transmitSeconds = bits / par("bitrate").doubleValue();
        if (!std::isfinite(transmitSeconds) || transmitSeconds <= 0) {
            delete frame;
            throw cRuntimeError("report transmission duration must be positive");
        }

        transmitterBusy = true;
        send(frame, "out"); // Pure ALOHA: send immediately, without carrier sensing.
        if (role == "relay") {
            ++relayForwarded;
            emit(relayForwardedSignal, 1L);
        }
        scheduleAt(simTime() + transmitSeconds, transmitTimer);
    }

    /** Creates one status report and places it in the transmit queue. */
    void generateReport(int payloadBytes, simsignal_t generatedSignal)
    {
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
        queueReport(frame, true);
    }

    /** Returns false and deletes the frame when the receiver detects an error. */
    bool frameHasNoErrors(AntiSubmarineFrame *frame)
    {
        if (frame->hasBitError()) {
            emit(phyErrorDropSignal, 1L);
            delete frame;
            return false;
        }

        if (packetErrorRate >= 1 || (packetErrorRate > 0 && uniform(0, 1) < packetErrorRate)) {
            emit(receiverPerDropSignal, 1L);
            delete frame;
            return false;
        }
        return true;
    }

    /** Delivers a report, forwards it, or queues it for the next hop. */
    void handleReceivedFrame(AntiSubmarineFrame *frame)
    {
        if (!frameHasNoErrors(frame))
            return;

        if (frame->nextHopPath != getParentModule()->getFullPath()) {
            delete frame;
            return;
        }

        if (role == "collector") {
            ++collectorReceived;
            emit(collectorReceivedSignal, 1L);
            emit(endToEndDelaySignal, simTime() - frame->createdAt);
            delete frame;
        }
        else {
            if (role == "relay") {
                ++relayReceived;
                emit(relayReceivedSignal, 1L);
            }
            queueReport(frame);
        }
    }

    /** Registers report metrics and starts this mobile node's report timers. */
    void initialize() override
    {
        role = par("role").stdstringValue();
        nodeId = par("nodeId").stdstringValue();
        if (role != "mobile" && role != "relay" && role != "collector")
            throw cRuntimeError("role must be mobile, relay, or collector");
        if (role == "mobile" && nodeId.empty())
            throw cRuntimeError("mobile nodes require a nodeId");

        packetErrorRate = readPacketErrorRate();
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
        transmitTimer = new cMessage("transmitCompleteTimer");
        if (role != "mobile")
            return;

        double statusInterval = par("statusReportInterval").doubleValue();
        double fastInterval = par("fastReportInterval").doubleValue();
        if (statusInterval <= 0 || fastInterval < 0)
            throw cRuntimeError("report intervals must be positive (or zero to disable fast reports)");
        scheduleAt(simTime(), statusTimer);
        if (fastInterval > 0)
            scheduleAt(simTime(), fastTimer);
    }

    /** Handles report timers, radio completion, and received frames. */
    void handleMessage(cMessage *message) override
    {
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
            handleReceivedFrame(check_and_cast<AntiSubmarineFrame *>(message));
        }
    }

    /** Records final counters and deletes reports left in the queue. */
    void finish() override
    {
        cancelAndDelete(statusTimer);
        cancelAndDelete(fastTimer);
        cancelAndDelete(transmitTimer);
        if (role == "mobile" || role == "relay")
            recordScalar("reportsStillQueuedAtStop", static_cast<long>(pendingReports.size()));

        for (AntiSubmarineFrame *frame : pendingReports)
            delete frame;
        pendingReports.clear();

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
