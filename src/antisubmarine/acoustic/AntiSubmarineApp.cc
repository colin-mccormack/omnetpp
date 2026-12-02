#include <cmath>
#include <cstdint>
#include <algorithm>
#include <deque>
#include <fstream>
#include <iomanip>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <omnetpp.h>
#include "inet/applications/udpapp/UdpSink.h"
#include "inet/common/InitStages.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/TimeTag_m.h"
#include "inet/common/packet/Packet.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/common/Units.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"
#include "../../common/format/NodeLabels.h"
#include "../../common/format/TextEncoding.h"
#include "../../common/packets/AcousticHopHistory.h"
#include "../../common/packets/AcousticNodeStatusDetection_m.h"
#include "../../common/acoustic/AcousticDetection.h"
#include "../../common/acoustic/ReceiverPerRamp.h"
#include "../../common/packets/ReportIdentity.h"
#include "../packets/StatusPayloadEncoding.h"

using namespace omnetpp;

namespace antisubmarine::acoustic {

using acousticcommon::format::bytesToHex;
using acousticcommon::format::csvEscape;
using acousticcommon::format::displayNodeLabel;
using acousticcommon::format::displayNodePath;
using antisubmarine::acoustic::payload::decodeSentAtNanoseconds;
using antisubmarine::acoustic::payload::encodeStatusPayload;
using antisubmarine::acoustic::payload::toSentAtNanoseconds;
using antisubmarine::acoustic::payload::validateStatusPayload;

namespace {

std::map<std::string, bool> initializedPacketLogFiles;

} // namespace

/** A report that keeps its identity while it moves between acoustic nodes. */
class AntiSubmarineFrame : public inet::Packet
{
  public:
    std::string sourceId;
    std::string senderPath;
    std::string nextHopPath;
    inet::Coord senderPosition;
    int sequence = 0;
    int payloadBytes = 0;
    int hopCount = 0;
    simtime_t createdAt;
    std::string hopHistory;
    bool pendingForward = false;
    bool originatedHere = false;

    /** Creates an empty report packet. */
    explicit AntiSubmarineFrame(const char *name = nullptr) : inet::Packet(name) {}

    /** Copies packet contents and AntiSubmarine routing metadata. */
    AntiSubmarineFrame(const AntiSubmarineFrame& other) : inet::Packet(other),
        sourceId(other.sourceId), senderPath(other.senderPath), nextHopPath(other.nextHopPath),
        senderPosition(other.senderPosition), sequence(other.sequence), payloadBytes(other.payloadBytes),
        hopCount(other.hopCount), createdAt(other.createdAt), hopHistory(other.hopHistory), pendingForward(other.pendingForward),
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
    int latestMeanDisturbancePowerDeciDbm = 0;
    int latestSignalPresentMilliseconds = 0;
    bool detectorSampleAvailable = false;
    cMessage *statusTimer = nullptr;
    cMessage *fastTimer = nullptr;
    cMessage *transmitTimer = nullptr;
    simsignal_t status60GeneratedSignal;
    simsignal_t status180GeneratedSignal;
    simsignal_t receiverReceivedSignal;
    simsignal_t receiverForwardedSignal;
    simsignal_t receiverPerDropSignal;
    simsignal_t phyErrorDropSignal;
    std::string packetLogFile;
    long receiverReceived = 0;
    long receiverForwarded = 0;

    /** Returns the top-level AntiSubmarine network module. */
    cModule *getNetwork() const
    {
        return getParentModule()->getParentModule();
    }

    /** Reads a node's current three-dimensional position. */
    inet::Coord positionOf(cModule *node) const
    {
        cModule *mobility = node == nullptr ? nullptr : node->getSubmodule("mobility");
        if (mobility == nullptr)
            throw cRuntimeError("AntiSubmarine node is missing its mobility module");
        return check_and_cast<inet::IMobility *>(mobility)->getCurrentPosition();
    }

    /** Computes the three-dimensional distance between two nodes. */
    double distanceBetween(cModule *first, cModule *second) const
    {
        return positionOf(first).distance(positionOf(second));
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

    /** Builds the existing CSV byte representation from the typed packet payload. */
    std::vector<uint8_t> getPayloadBytesForLog(const AntiSubmarineFrame *frame) const
    {
        const auto status = inet::dynamicPtrCast<const AcousticNodeStatusDetection>(
                frame->peekData(inet::Chunk::PF_ALLOW_INCORRECT));
        if (status != nullptr)
            return encodeStatusPayload(*status, frame->payloadBytes);
        throw cRuntimeError("AntiSubmarine frame has an unsupported payload");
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
        if (!frame->originatedHere &&
                positionOf(getParentModule()).distance(positionOf(getNetwork()->getSubmodule("receiver"))) >=
                frame->senderPosition.distance(positionOf(getNetwork()->getSubmodule("receiver")))) {
            pendingForwardReports.erase(key);
            completedReports.insert(key);
            delete frame;
            tryTransmit();
            return;
        }
        frame->senderPath = getParentModule()->getFullPath();
        frame->senderPosition = positionOf(getParentModule());
        frame->nextHopPath = "broadcast";
        ++frame->hopCount;
        frame->pendingForward = false;
        acoustichops::closeOpenHop(frame->hopHistory, simTime());
        completedReports.insert(key);
        pendingOriginReports.erase(key);
        pendingForwardReports.erase(key);

        std::string reportType = frame->payloadBytes == 60 ? "Status60" : "Status180";
        std::string packetName = reportType + "-" + displayNodeLabel(frame->sourceId) + "#" +
                std::to_string(frame->sequence) + ": " + displayNodePath(frame->senderPath) + "->" + frame->nextHopPath;
        frame->setName(packetName.c_str());
        frame->addTagIfAbsent<inet::PacketProtocolTag>()->setProtocol(&inet::Protocol::unknown);

        recordPacketHop("SEND", frame, getParentModule()->getFullPath(), frame->nextHopPath,
                getPayloadBytesForLog(frame));

        constexpr double radioHeaderBits = 8;
        double bits = frame->payloadBytes * 8.0 + radioHeaderBits;
        double transmitSeconds = bits / par("bitrate").doubleValue();
        if (!std::isfinite(transmitSeconds) || transmitSeconds <= 0) {
            delete frame;
            throw cRuntimeError("report transmission duration must be positive");
        }

        transmitterBusy = true;
        send(frame, "out"); // Unslotted ALOHA sends without carrier sensing.
        scheduleAt(simTime() + transmitSeconds, transmitTimer);
    }

    /** Returns this mobile's current distance to the fixed receiver. */
    double distanceToReceiver() const
    {
        const inet::Coord receiverPosition = positionOf(getNetwork()->getSubmodule("receiver"));
        return positionOf(getParentModule()).distance(receiverPosition);
    }

    /** Cancels a queued or scheduled copy after a useful duplicate is overheard. */
    void cancelPendingForward(const std::string& key)
    {
        const auto pending = pendingForwardReports.find(key);
        if (pending == pendingForwardReports.end())
            return;

        AntiSubmarineFrame *frame = pending->second;
        cancelEvent(frame);
        pendingReports.erase(std::remove(pendingReports.begin(), pendingReports.end(), frame), pendingReports.end());
        pendingForwardReports.erase(pending);
        delete frame;
        completedReports.insert(key);
    }

    /** Schedules an eligible forwarding copy after an unslotted ALOHA backoff. */
    void scheduleForward(AntiSubmarineFrame *frame)
    {
        const std::string key = acousticcommon::packets::reportIdentity(frame->sourceId, frame->sequence);
        frame->pendingForward = true;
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
        // Periodic origins also contend without carrier sensing, as in unslotted ALOHA.
        scheduleAt(simTime() + uniform(0, alohaMaxBackoff), frame);
    }

    /** Applies physical and receiver packet-error checks to a frame. */
    bool frameHasNoErrors(AntiSubmarineFrame *frame)
    {
        if (frame->hasBitError()) {
            emit(phyErrorDropSignal, 1L);
            delete frame;
            return false;
        }

        const double receiverPer = receiverPerRamp.at(simTime());
        if (receiverPer >= 1 || (receiverPer > 0 && uniform(0, 1) < receiverPer)) {
            emit(receiverPerDropSignal, 1L);
            delete frame;
            return false;
        }
        return true;
    }

    /** Accepts decoded unique reports and schedules only receiver-progressing copies. */
    void handleReceivedFrame(AntiSubmarineFrame *frame)
    {
        recordPacketHop("RECEIVE", frame, frame->senderPath,
                getParentModule()->getFullPath(), getPayloadBytesForLog(frame));

        if (!frameHasNoErrors(frame))
            return;

        const std::string key = acousticcommon::packets::reportIdentity(frame->sourceId, frame->sequence);
        if (role == "receiver") {
            if (!receiverReceivedReports.insert(key).second) {
                delete frame;
                return;
            }

            ++receiverReceived;
            emit(receiverReceivedSignal, 1L);
            acoustichops::appendOpenHop(frame->hopHistory, getParentModule()->getName(), simTime());
            forwardToTerminal(frame);
            delete frame;
            return;
        }

        if (completedReports.count(key)) {
            delete frame;
            return;
        }

        const double senderDistance = frame->senderPosition.distance(
                positionOf(getNetwork()->getSubmodule("receiver")));
        const double selfDistance = distanceToReceiver();
        const auto pending = pendingForwardReports.find(key);
        if (pending != pendingForwardReports.end()) {
            // Suppress only after hearing this report from an equally or more advanced forwarder.
            if (senderDistance <= selfDistance)
                cancelPendingForward(key);
            delete frame;
            return;
        }

        // Each node uses only its own and the receiver's position plus the sender position carried in the packet.
        if (selfDistance < senderDistance) {
            acoustichops::appendOpenHop(frame->hopHistory, displayNodeLabel(nodeId), simTime());
            scheduleForward(frame);
        } else {
            delete frame;
        }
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

        packetErrorRate = readPacketErrorRate();
        receiverPerRamp.configure(this, packetErrorRate);
        if (receiverPerRamp.isEnabled()) EV_INFO << receiverPerRamp.sampleSummary(this) << '\n';
        const std::string configuredPacketLogFile = par("packetLogFile").stdstringValue();
        packetLogFile = getEnvir()->getConfig()->substituteVariables(configuredPacketLogFile.c_str());
        if (packetLogFile.empty())
            throw cRuntimeError("packetLogFile must be configured for AntiSubmarine payload logging");
        initializePacketLogFile();
        alohaMaxBackoff = par("alohaMaxBackoff").doubleValue();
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
        scheduleAt(simTime(), statusTimer);
        if (fastInterval > 0)
            scheduleAt(simTime(), fastTimer);
    }

    /** Initializes the per-run packet-hop CSV once per configured path. */
    void initializePacketLogFile()
    {
        if (initializedPacketLogFiles.count(packetLogFile))
            return;

        std::ofstream output(packetLogFile, std::ios::out | std::ios::trunc);
        if (!output)
            throw cRuntimeError("cannot create AntiSubmarine packet log CSV '%s'", packetLogFile.c_str());
        output << "sim_time_s,event,at_node,from_node,to_node,source_node_id,sequence,payload_bytes,"
                  "payload_node_id,payload_sent_at_ns,payload_hex\n";
        output.flush();
        initializedPacketLogFiles[packetLogFile] = true;
    }

    /** Records one application-level send or receive copy to CSV and the OMNeT++ log. */
    void recordPacketHop(const char *event, const AntiSubmarineFrame *frame,
            const std::string& fromNode, const std::string& toNode,
            const std::vector<uint8_t>& bytes)
    {
        if (bytes.size() != static_cast<size_t>(frame->payloadBytes))
            throw cRuntimeError("packet %s has %zu payload bytes; expected %d", frame->getName(),
                    bytes.size(), frame->payloadBytes);

        const std::string atNode = std::string(event) == "SEND" ? fromNode : toNode;
        const std::string payloadNodeId(bytes.begin(), bytes.begin() + 2);
        const std::string displayAtNode = displayNodePath(atNode);
        const std::string displayFromNode = displayNodePath(fromNode);
        const std::string displayToNode = displayNodePath(toNode);
        const std::string displaySourceId = displayNodeLabel(frame->sourceId);
        const std::string displayPayloadNodeId = displayNodeLabel(payloadNodeId);
        const int64_t sentAtNanoseconds = decodeSentAtNanoseconds(bytes);
        const std::string payloadHex = bytesToHex(bytes);
        const double eventTime = simTime().dbl();

        std::ofstream output(packetLogFile, std::ios::out | std::ios::app);
        if (!output)
            throw cRuntimeError("cannot append AntiSubmarine packet log CSV '%s'", packetLogFile.c_str());
        output << std::setprecision(17) << eventTime << ',' << event << ','
               << csvEscape(displayAtNode) << ',' << csvEscape(displayFromNode) << ',' << csvEscape(displayToNode) << ','
               << csvEscape(displaySourceId) << ',' << frame->sequence << ',' << bytes.size() << ','
               << csvEscape(displayPayloadNodeId) << ',' << sentAtNanoseconds << ',' << payloadHex << '\n';
        output.flush();

        EV_INFO << "PACKET_HOP event=" << event << " at=" << displayAtNode
                << " from=" << displayFromNode << " to=" << displayToNode
                << " source=" << displaySourceId << " sequence=" << frame->sequence
                << " payloadBytes=" << bytes.size() << " payloadNodeId=" << displayPayloadNodeId
                << " payloadSentAtNs=" << sentAtNanoseconds << " payloadHex=" << payloadHex << '\n';
    }

    /** Handles report timers, ALOHA backoff expiry, socket replies, and radio frames. */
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
        else if (message->arrivedOn("detectionIn")) {
            auto *detection = check_and_cast<acousticcommon::acoustic::AcousticDetection *>(message);
            if (role == "mobile") {
                latestMeanDisturbancePowerDeciDbm = static_cast<int>(std::lround(detection->receivedPowerDbm * 10));
                latestSignalPresentMilliseconds = static_cast<int>(std::lround(detection->signalPresentSeconds * 1000));
                detectorSampleAvailable = true;
            }
            delete detection;
        }
        else if (message->isSelfMessage()) {
            AntiSubmarineFrame *frame = check_and_cast<AntiSubmarineFrame *>(message);
            if (frame->originatedHere)
                pendingOriginReports.erase(acousticcommon::packets::reportIdentity(frame->sourceId, frame->sequence));
            frame->pendingForward = false;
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
