#include <cmath>
#include <cstdint>
#include <algorithm>
#include <deque>
#include <map>
#include <set>
#include <string>

#include <omnetpp.h>
#include "inet/applications/udpapp/UdpSink.h"
#include "inet/common/InitStages.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/TimeTag_m.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/Units.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"
#include "../../common/format/NodeLabels.h"
#include "../../common/packets/AcousticHopHistory.h"
#include "../../common/packets/AcousticNodeStatusDetection_m.h"
#include "../../common/acoustic/AcousticDetection.h"
#include "../../common/acoustic/ReceiverPerRamp.h"
#include "../../common/packets/ReportIdentity.h"
#include "../packets/StatusPayloadEncoding.h"

using namespace omnetpp;

namespace antisubmarine::acoustic {

using acousticcommon::format::displayNodeLabel;
using acousticcommon::format::displayNodePath;
using antisubmarine::acoustic::payload::toSentAtNanoseconds;
using antisubmarine::acoustic::payload::validateStatusPayload;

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
    std::string hopHistory;
    bool originatedHere = false;

    /** Creates an empty report packet. */
    explicit AntiSubmarineFrame(const char *name = nullptr) : inet::Packet(name) {}

    /** Copies packet contents and AntiSubmarine routing metadata. */
    AntiSubmarineFrame(const AntiSubmarineFrame& other) : inet::Packet(other),
        sourceId(other.sourceId), senderPath(other.senderPath), nextHopPath(other.nextHopPath),
        sequence(other.sequence), payloadBytes(other.payloadBytes),
        createdAt(other.createdAt), hopHistory(other.hopHistory),
        originatedHere(other.originatedHere) {}

    /** Creates an independent frame duplicate. */
    AntiSubmarineFrame *dup() const override { return new AntiSubmarineFrame(*this); }
};

/** Generates, routes, and counts the reports for one AntiSubmarine node. */
class AntiSubmarineApp : public cSimpleModule, public inet::UdpSocket::ICallback
{
  private:
    std::string role;
    std::string nodeId;
    double packetErrorRate = 0;
    acousticcommon::acoustic::ReceiverPerRamp receiverPerRamp;
    int nextSequence = 0;
    bool transmitterBusy = false;
    std::deque<AntiSubmarineFrame *> pendingReports;
    std::map<std::string, AntiSubmarineFrame *> pendingOriginReports;
    std::map<std::string, AntiSubmarineFrame *> pendingForwardReports;
    std::set<std::string> completedReports;
    std::set<std::string> receiverReceivedReports;
    inet::UdpSocket socket;
    std::string terminalDestination;
    int terminalPort = -1;
    double alohaMaxBackoff = 5;
    bool packetTrace = false;
    simtime_t detectorAlertInterval = SIMTIME_ZERO;
    simtime_t detectorSampleInterval = SIMTIME_ZERO;
    simtime_t nextDetectorAlertDeadline = SIMTIME_ZERO;
    simtime_t nextDetectorAlertTime = SIMTIME_ZERO;
    simtime_t latestDetectorSampleTime = SIMTIME_ZERO;
    int latestMeanDisturbancePowerDeciDbm = 0;
    int latestSignalPresentMilliseconds = 0;
    bool detectorSampleAvailable = false;
    bool statusReportPending = false;
    bool fastReportPending = false;
    cMessage *statusTimer = nullptr;
    cMessage *fastTimer = nullptr;
    cMessage *transmitTimer = nullptr;
    simsignal_t status60GeneratedSignal;
    simsignal_t status180GeneratedSignal;
    simsignal_t receiverReceivedSignal;
    simsignal_t receiverForwardedSignal;
    simsignal_t receiverPerDropSignal;
    simsignal_t phyErrorDropSignal;
    long receiverReceived = 0;
    long receiverForwarded = 0;

    /** Writes one opt-in report event with its current acoustic route history. */
    void tracePacket(const AntiSubmarineFrame *frame, const char *event, const char *reason = "") const
    {
        if (!packetTrace)
            return;
        EV_INFO << "PACKET_TRACE scenario=AntiSubmarine time=" << simTime()
                << " event=" << event << " reason=" << reason
                << " source=" << displayNodeLabel(frame->sourceId)
                << " sequence=" << frame->sequence
                << " node=" << (role == "receiver" ? "receiver" : displayNodeLabel(nodeId))
                << " previous=" << displayNodePath(frame->senderPath)
                << " hops={" << frame->hopHistory << "}\n";
    }

    /** Returns the top-level AntiSubmarine network module. */
    cModule *getNetwork() const
    {
        return getParentModule()->getParentModule();
    }

    /** Reads and validates the packet-error probability configured on the medium. */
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

    /** Adds a report to the FIFO and attempts transmission. */
    void queueReport(AntiSubmarineFrame *frame)
    {
        pendingReports.push_back(frame);
        tryTransmit();
    }

    /** Sends the queue head when the radio is available. */
    void tryTransmit()
    {
        if (transmitterBusy || pendingReports.empty() || role != "mobile")
            return;

        AntiSubmarineFrame *frame = pendingReports.front();
        pendingReports.pop_front();
        sendFrame(frame);
    }

    /** Names and sends a frame, then holds the local radio for its airtime. */
    void sendFrame(AntiSubmarineFrame *frame)
    {
        const std::string key = acousticcommon::packets::reportIdentity(frame->sourceId, frame->sequence);
        frame->senderPath = getParentModule()->getFullPath();
        frame->nextHopPath = "broadcast";
        acoustichops::closeOpenHop(frame->hopHistory, simTime());
        completedReports.insert(key);
        pendingOriginReports.erase(key);
        pendingForwardReports.erase(key);

        std::string reportType = frame->payloadBytes == 60 ? "Status60" : "Status180";
        std::string packetName = reportType + "-" + displayNodeLabel(frame->sourceId) + "#" +
                std::to_string(frame->sequence) + ": " + displayNodePath(frame->senderPath) + "->" + frame->nextHopPath;
        frame->setName(packetName.c_str());
        frame->addTagIfAbsent<inet::PacketProtocolTag>()->setProtocol(&inet::Protocol::unknown);
        tracePacket(frame, "TX");

        cModule *radio = getParentModule()->getSubmodule("radio");
        cModule *transmitter = radio == nullptr ? nullptr : radio->getSubmodule("transmitter");
        if (transmitter == nullptr || !transmitter->hasPar("bitrate") ||
                !transmitter->hasPar("headerLength") || !transmitter->hasPar("preambleDuration")) {
            delete frame;
            throw cRuntimeError("AntiSubmarine radio transmitter must define bitrate, headerLength, and preambleDuration");
        }
        const double bitrate = transmitter->par("bitrate").doubleValue();
        const double headerBits = transmitter->par("headerLength").intValue();
        const double preambleSeconds = transmitter->par("preambleDuration").doubleValue();
        if (!std::isfinite(bitrate) || bitrate <= 0 || !std::isfinite(headerBits) || headerBits < 0 ||
                !std::isfinite(preambleSeconds) || preambleSeconds < 0) {
            delete frame;
            throw cRuntimeError("radio bitrate, header length, and preamble duration must be valid");
        }
        const double transmitSeconds = preambleSeconds + (frame->payloadBytes * 8.0 + headerBits) / bitrate;
        if (!std::isfinite(transmitSeconds) || transmitSeconds <= 0) {
            delete frame;
            throw cRuntimeError("report transmission duration must be positive");
        }

        transmitterBusy = true;
        send(frame, "out"); // Unslotted ALOHA sends without carrier sensing.
        scheduleAt(simTime() + transmitSeconds, transmitTimer);
    }

    /** Schedules one forwarding copy after an unslotted ALOHA backoff. */
    void scheduleForward(AntiSubmarineFrame *frame)
    {
        const std::string key = acousticcommon::packets::reportIdentity(frame->sourceId, frame->sequence);
        pendingForwardReports[key] = frame;
        // Randomized delay reduces repeated local broadcasts without carrier sensing.
        scheduleAt(simTime() + uniform(0, alohaMaxBackoff), frame);
    }

    /** Hands an accepted acoustic report to the UDP-connected Ethernet terminal. */
    void forwardToTerminal(AntiSubmarineFrame *frame)
    {
        inet::Packet *packet = new inet::Packet(frame->getName());
        const auto status = inet::dynamicPtrCast<const AcousticNodeStatusDetection>(frame->peekData());
        if (status != nullptr) {
            auto payload = inet::makeShared<AcousticNodeStatusDetection>(*status);
            payload->setHopHistory(frame->hopHistory.c_str());
            packet->insertAtBack(payload);
        }
        else
            throw cRuntimeError("AntiSubmarine receiver cannot forward an unsupported payload");
        packet->addTagIfAbsent<inet::CreationTimeTag>()->setCreationTime(frame->createdAt);
        socket.sendTo(packet, inet::L3AddressResolver().resolve(terminalDestination.c_str()), terminalPort);
        ++receiverForwarded;
        emit(receiverForwardedSignal, 1L);
    }

    /** Discards unused UDP responses and errors from the receiver's send-only socket. */
    void socketDataArrived(inet::UdpSocket *, inet::Packet *packet) override
    {
        delete packet;
    }

    /** Discards UDP error indications after reporting them in the simulation log. */
    void socketErrorArrived(inet::UdpSocket *, inet::Indication *indication) override
    {
        EV_WARN << "AntiSubmarine receiver UDP error: " << indication->getName() << '\n';
        delete indication;
    }

    /** Handles closure of the receiver's UDP socket. */
    void socketClosed(inet::UdpSocket *) override {}

    /** Creates one status report and places it in the transmit queue. */
    void generateReport(int payloadBytes, simsignal_t generatedSignal)
    {
        auto *frame = new AntiSubmarineFrame;
        frame->sourceId = nodeId;
        frame->sequence = nextSequence++;
        frame->payloadBytes = payloadBytes;
        frame->createdAt = simTime();
        frame->originatedHere = true;

        validateStatusPayload(nodeId, payloadBytes);
        toSentAtNanoseconds(simTime());
        auto payload = inet::makeShared<AcousticNodeStatusDetection>();
        payload->setNodeId(nodeId.c_str());
        payload->setSentAt(simTime());
        payload->setMeanDisturbancePowerDeciDbm(latestMeanDisturbancePowerDeciDbm);
        payload->setSignalPresentMilliseconds(latestSignalPresentMilliseconds);
        payload->setDetectorSampleAvailable(detectorSampleAvailable);
        acoustichops::appendOpenHop(frame->hopHistory, displayNodeLabel(nodeId), simTime());
        payload->setChunkLength(inet::b(payloadBytes * 8));
        frame->insertAtBack(payload);
        frame->addTagIfAbsent<inet::CreationTimeTag>()->setCreationTime(simTime());

        const std::string key = acousticcommon::packets::reportIdentity(frame->sourceId, frame->sequence);
        completedReports.insert(key);
        pendingOriginReports[key] = frame;
        emit(generatedSignal, 1L);
        tracePacket(frame, "GENERATED");
        // Periodic origins also contend without carrier sensing, as in unslotted ALOHA.
        scheduleAt(simTime() + uniform(0, alohaMaxBackoff), frame);
    }

    /** Returns the detector sample boundary at or after an alert deadline. */
    simtime_t sampleBoundaryAtOrAfter(simtime_t deadline) const
    {
        const int64_t intervalTicks = detectorSampleInterval.raw();
        const int64_t deadlineTicks = deadline.raw();
        const int64_t sampleCount = deadlineTicks / intervalTicks + (deadlineTicks % intervalTicks != 0);
        return SimTime::fromRaw(sampleCount * intervalTicks);
    }

    /** Selects the packet counter that matches the report's modeled payload. */
    simsignal_t generatedSignalForPayload(int payloadBytes) const
    {
        if (payloadBytes == 60)
            return status60GeneratedSignal;
        if (payloadBytes == 180)
            return status180GeneratedSignal;
        throw cRuntimeError("fastPayloadBytes must select a supported AntiSubmarine report format");
    }

    /** Holds a coincident report timer until the same-time detector reading arrives. */
    bool shouldWaitForDetectorSample() const
    {
        return simTime() >= nextDetectorAlertDeadline && latestDetectorSampleTime < nextDetectorAlertTime;
    }

    /** Keeps periodic report deadlines on their original cadence after a sample wait. */
    void scheduleNextReport(cMessage *timer, simtime_t interval)
    {
        const simtime_t nextTime = timer->getArrivalTime() + interval;
        scheduleAt(std::max(nextTime, simTime()), timer);
    }

    /** Generates and reschedules report timers held for the detector at this time. */
    void releasePendingReports()
    {
        if (statusReportPending) {
            statusReportPending = false;
            generateReport(60, status60GeneratedSignal);
            scheduleNextReport(statusTimer, par("statusReportInterval"));
        }
        if (fastReportPending) {
            fastReportPending = false;
            const int payloadBytes = par("fastPayloadBytes").intValue();
            generateReport(payloadBytes, generatedSignalForPayload(payloadBytes));
            scheduleNextReport(fastTimer, par("fastReportInterval"));
        }
    }

    /** Applies physical and receiver packet-error checks to a frame. */
    bool frameHasNoErrors(AntiSubmarineFrame *frame)
    {
        if (frame->hasBitError()) {
            tracePacket(frame, "DROP", "PHY_ERROR");
            emit(phyErrorDropSignal, 1L);
            delete frame;
            return false;
        }

        const double receiverPer = receiverPerRamp.at(simTime());
        if (receiverPer >= 1 || (receiverPer > 0 && uniform(0, 1) < receiverPer)) {
            tracePacket(frame, "DROP", "CONFIGURED_PER");
            emit(receiverPerDropSignal, 1L);
            delete frame;
            return false;
        }
        return true;
    }

    /** Accepts decoded unique reports and schedules one location-free flood copy. */
    void handleReceivedFrame(AntiSubmarineFrame *frame)
    {
        if (!frameHasNoErrors(frame))
            return;

        const std::string key = acousticcommon::packets::reportIdentity(frame->sourceId, frame->sequence);
        if (role == "receiver") {
            if (!receiverReceivedReports.insert(key).second) {
                tracePacket(frame, "DROP", "DUPLICATE_AT_RECEIVER");
                delete frame;
                return;
            }

            ++receiverReceived;
            emit(receiverReceivedSignal, 1L);
            tracePacket(frame, "ACCEPT_AT_RECEIVER");
            acoustichops::appendOpenHop(frame->hopHistory, getParentModule()->getName(), simTime());
            forwardToTerminal(frame);
            delete frame;
            return;
        }

        if (completedReports.count(key)) {
            tracePacket(frame, "DROP", "ALREADY_SENT_ORIGINATED_REPORT");
            delete frame;
            return;
        }

        const auto pending = pendingForwardReports.find(key);
        if (pending != pendingForwardReports.end()) {
            tracePacket(frame, "DROP", "DUPLICATE_PENDING_FORWARD");
            delete frame;
            return;
        }

        // Each node forwards a report at most once and does not inspect other nodes' positions.
        acoustichops::appendOpenHop(frame->hopHistory, displayNodeLabel(nodeId), simTime());
        tracePacket(frame, "ACCEPT_FOR_RELAY");
        scheduleForward(frame);
    }

    /** Returns the staged initialization count used by the receiver's UDP socket. */
    int numInitStages() const override { return inet::NUM_INIT_STAGES; }

    /** Reads node configuration and initializes the acoustic or Ethernet role. */
    void initialize(int stage) override
    {
        if (stage == inet::INITSTAGE_APPLICATION_LAYER && role == "receiver") {
            terminalDestination = par("terminalDestination").stdstringValue();
            terminalPort = par("terminalPort").intValue();
            if (terminalDestination.empty() || terminalPort <= 0)
                throw cRuntimeError("receiver requires terminalDestination and a positive terminalPort");
            socket.setOutputGate(gate("socketOut"));
            socket.setCallback(this);
            socket.bind(-1);
            return;
        }
        if (stage != inet::INITSTAGE_LOCAL)
            return;

        role = par("role").stdstringValue();
        nodeId = par("nodeId").stdstringValue();
        if (role != "mobile" && role != "receiver")
            throw cRuntimeError("role must be mobile or receiver");
        if (role == "mobile" && nodeId.empty())
            throw cRuntimeError("mobile nodes require a nodeId");
        if (role == "mobile") {
            cModule *detector = getParentModule()->getSubmodule("detector");
            if (detector == nullptr || !detector->hasPar("alertInterval"))
                throw cRuntimeError("mobile AntiSubmarine node requires a detector with alertInterval");
            const double alertIntervalSeconds = detector->par("alertInterval").doubleValue();
            if (!detector->hasPar("sampleInterval"))
                throw cRuntimeError("mobile AntiSubmarine node requires a detector with sampleInterval");
            const double sampleIntervalSeconds = detector->par("sampleInterval").doubleValue();
            if (!std::isfinite(alertIntervalSeconds) || alertIntervalSeconds <= 0 ||
                    !std::isfinite(sampleIntervalSeconds) || sampleIntervalSeconds <= 0 ||
                    alertIntervalSeconds < sampleIntervalSeconds)
                throw cRuntimeError("detector alertInterval and sampleInterval must be finite, positive, and ordered");
            detectorAlertInterval = SimTime(alertIntervalSeconds);
            detectorSampleInterval = SimTime(sampleIntervalSeconds);
            nextDetectorAlertDeadline = detectorAlertInterval;
            nextDetectorAlertTime = sampleBoundaryAtOrAfter(nextDetectorAlertDeadline);
        }

        packetErrorRate = readPacketErrorRate();
        receiverPerRamp.configure(this, packetErrorRate);
        if (receiverPerRamp.isEnabled()) EV_INFO << receiverPerRamp.sampleSummary(this) << '\n';
        alohaMaxBackoff = par("alohaMaxBackoff").doubleValue();
        packetTrace = par("packetTrace").boolValue();
        if (alohaMaxBackoff <= 0 || !std::isfinite(alohaMaxBackoff))
            throw cRuntimeError("alohaMaxBackoff must be finite and positive");

        status60GeneratedSignal = registerSignal("status60PacketsGenerated");
        status180GeneratedSignal = registerSignal("status180PacketsGenerated");
        receiverReceivedSignal = registerSignal("reportsReceivedAtReceiver");
        receiverForwardedSignal = registerSignal("reportsForwardedByReceiver");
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
        if (fastInterval > 0)
            generatedSignalForPayload(par("fastPayloadBytes").intValue());
        scheduleAt(simTime(), statusTimer);
        if (fastInterval > 0)
            scheduleAt(simTime(), fastTimer);
    }

    /** Handles report timers, ALOHA backoff expiry, socket replies, and radio frames. */
    void handleMessage(cMessage *message) override
    {
        if (message == statusTimer) {
            if (shouldWaitForDetectorSample())
                statusReportPending = true;
            else {
                generateReport(60, status60GeneratedSignal);
                scheduleNextReport(statusTimer, par("statusReportInterval"));
            }
        }
        else if (message == fastTimer) {
            if (shouldWaitForDetectorSample())
                fastReportPending = true;
            else {
                const int payloadBytes = par("fastPayloadBytes").intValue();
                generateReport(payloadBytes, generatedSignalForPayload(payloadBytes));
                scheduleNextReport(fastTimer, par("fastReportInterval"));
            }
        }
        else if (message == transmitTimer) {
            transmitterBusy = false;
            tryTransmit();
        }
        else if (message->arrivedOn("detectionIn")) {
            auto *detection = check_and_cast<acousticcommon::acoustic::AcousticDetection *>(message);
            if (role == "mobile") {
                latestMeanDisturbancePowerDeciDbm = static_cast<int>(std::lround(detection->receivedPowerDbm * 10));
                latestSignalPresentMilliseconds = static_cast<int>(std::lround(detection->signalPresentSeconds * 1000));
                detectorSampleAvailable = true;
                latestDetectorSampleTime = detection->detectionTime;
                nextDetectorAlertDeadline += detectorAlertInterval;
                nextDetectorAlertTime = sampleBoundaryAtOrAfter(nextDetectorAlertDeadline);
                releasePendingReports();
            }
            delete detection;
        }
        else if (message->isSelfMessage()) {
            AntiSubmarineFrame *frame = check_and_cast<AntiSubmarineFrame *>(message);
            if (frame->originatedHere)
                pendingOriginReports.erase(acousticcommon::packets::reportIdentity(frame->sourceId, frame->sequence));
            queueReport(frame);
        }
        else if (message->arrivedOn("socketIn"))
            socket.processMessage(message);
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
        long pendingCount = pendingReports.size();
        for (const auto& pending : pendingOriginReports) {
            if (pending.second->isScheduled())
                ++pendingCount;
            cancelEvent(pending.second);
            delete pending.second;
        }
        pendingOriginReports.clear();
        for (const auto& pending : pendingForwardReports) {
            if (pending.second->isScheduled())
                ++pendingCount;
            cancelEvent(pending.second);
            pendingReports.erase(std::remove(pendingReports.begin(), pendingReports.end(), pending.second),
                    pendingReports.end());
            delete pending.second;
        }
        pendingForwardReports.clear();
        if (role == "mobile" || role == "receiver")
            recordScalar("reportsStillQueuedAtStop", pendingCount);

        for (AntiSubmarineFrame *frame : pendingReports)
            delete frame;
        pendingReports.clear();

        if (role == "receiver") {
            recordScalar("receiverReportsReceived", receiverReceived);
            recordScalar("receiverReportsForwarded", receiverForwarded);
            if (socket.getState() != inet::UdpSocket::CLOSED)
                socket.close();
        }
    }
};


} // namespace antisubmarine::acoustic

Define_Module(antisubmarine::acoustic::AntiSubmarineApp);
