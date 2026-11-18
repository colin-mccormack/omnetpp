#include <cmath>
#include <cstdint>
#include <algorithm>
#include <deque>
#include <fstream>
#include <iomanip>
#include <limits>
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
#include "../../common/packets/AcousticNodeStatus_m.h"

using namespace omnetpp;

namespace antisubmarine::acoustic {

using acousticcommon::format::bytesToHex;
using acousticcommon::format::csvEscape;
using acousticcommon::format::displayNodeLabel;
using acousticcommon::format::displayNodePath;

namespace {

std::map<std::string, bool> initializedPacketLogFiles;

/** Returns the per-run identity shared by all copies of one report. */
std::string reportKey(const std::string& sourceId, int sequence)
{
    return sourceId + "#" + std::to_string(sequence);
}

/**
 * Decodes the nanosecond timestamp in a status payload.
 * @param bytes Payload containing the two-byte ID and eight-byte timestamp.
 * @return Decoded timestamp in nanoseconds.
 * @throws cRuntimeError if the payload is shorter than its header.
 */
int64_t decodeSentAtNanoseconds(const std::vector<uint8_t>& bytes)
{
    if (bytes.size() < 10)
        throw cRuntimeError("AntiSubmarine status payload is shorter than its 10-byte header");

    uint64_t value = 0;
    for (size_t i = 2; i < 10; ++i)
        value = (value << 8) | bytes[i];
    return static_cast<int64_t>(value);
}

/** Validates the node ID and modeled payload length used by status reports. */
void validateStatusPayload(const std::string& nodeId, int payloadBytes)
{
    if (nodeId.size() != 2 || static_cast<unsigned char>(nodeId[0]) > 0x7f ||
            static_cast<unsigned char>(nodeId[1]) > 0x7f)
        throw cRuntimeError("AntiSubmarine status requires a two-byte ASCII nodeId");
    if (payloadBytes < 10)
        throw cRuntimeError("AntiSubmarine status payload must be at least 10 bytes");
}

/**
 * Converts a simulation timestamp to the existing CSV nanosecond encoding.
 * @param time Simulation timestamp stored in the typed status chunk.
 * @return Rounded timestamp in nanoseconds.
 * @throws cRuntimeError if the timestamp cannot fit in a signed 64-bit value.
 */
int64_t toSentAtNanoseconds(simtime_t time)
{
    const double value = time.dbl() * 1e9;
    if (!std::isfinite(value) || value < 0 ||
            value > static_cast<double>(std::numeric_limits<int64_t>::max()))
        throw cRuntimeError("status generation time cannot be represented as signed nanoseconds");
    return static_cast<int64_t>(std::llround(value));
}

/**
 * Encodes the node ID and timestamp into a fixed-length status payload.
 * @param nodeId Two-byte ASCII node identifier.
 * @param sentAtNanoseconds Report creation time in nanoseconds.
 * @param payloadBytes Required payload length in bytes.
 * @return Zero-padded wire payload.
 * @throws cRuntimeError if the identifier or payload length is invalid.
 */
std::vector<uint8_t> encodeStatusPayload(const std::string& nodeId, int64_t sentAtNanoseconds, int payloadBytes)
{
    validateStatusPayload(nodeId, payloadBytes);

    std::vector<uint8_t> bytes(payloadBytes, 0);
    bytes[0] = static_cast<uint8_t>(nodeId[0]);
    bytes[1] = static_cast<uint8_t>(nodeId[1]);
    const uint64_t encodedTime = static_cast<uint64_t>(sentAtNanoseconds);
    for (int i = 0; i < 8; ++i)
        bytes[2 + i] = static_cast<uint8_t>(encodedTime >> (56 - 8 * i));
    return bytes;
}

/** Recreates the established CSV payload representation from a typed status. */
std::vector<uint8_t> encodeStatusPayload(const AcousticNodeStatus& status, int payloadBytes)
{
    return encodeStatusPayload(status.getNodeId(), toSentAtNanoseconds(status.getSentAt()), payloadBytes);
}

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

    /**
     * Creates an empty report packet.
     * @param name Optional packet name; nullptr uses the INET default.
     */
    explicit AntiSubmarineFrame(const char *name = nullptr) : inet::Packet(name) {}

    /**
     * Copies packet contents and AntiSubmarine routing metadata.
     * @param other Frame to copy.
     */
    AntiSubmarineFrame(const AntiSubmarineFrame& other) : inet::Packet(other),
        sourceId(other.sourceId), senderPath(other.senderPath), nextHopPath(other.nextHopPath),
        senderPosition(other.senderPosition), sequence(other.sequence), payloadBytes(other.payloadBytes),
        hopCount(other.hopCount), createdAt(other.createdAt), hopHistory(other.hopHistory), pendingForward(other.pendingForward),
        originatedHere(other.originatedHere) {}

    /**
     * Creates an independent frame duplicate.
     * @return Heap-allocated copy for OMNeT++ message duplication.
     */
    AntiSubmarineFrame *dup() const override { return new AntiSubmarineFrame(*this); }
};

/** Generates, routes, and counts the reports for one AntiSubmarine node. */
class AntiSubmarineApp : public cSimpleModule, public inet::UdpSocket::ICallback
{
  private:
    std::string role;
    std::string nodeId;
    double packetErrorRate = 0;
    int nextSequence = 0;
    bool transmitterBusy = false;
    std::deque<AntiSubmarineFrame *> pendingReports;
    std::map<std::string, AntiSubmarineFrame *> pendingOriginReports;
    std::map<std::string, AntiSubmarineFrame *> pendingForwardReports;
    std::set<std::string> completedReports;
    std::set<std::string> relayReceivedReports;
    inet::UdpSocket socket;
    std::string terminalDestination;
    int terminalPort = -1;
    double alohaMaxBackoff = 5;
    cMessage *statusTimer = nullptr;
    cMessage *fastTimer = nullptr;
    cMessage *transmitTimer = nullptr;
    simsignal_t status60GeneratedSignal;
    simsignal_t status180GeneratedSignal;
    simsignal_t relayReceivedSignal;
    simsignal_t relayForwardedSignal;
    simsignal_t receiverPerDropSignal;
    simsignal_t phyErrorDropSignal;
    std::string packetLogFile;
    long relayReceived = 0;
    long relayForwarded = 0;

    /**
     * Returns the top-level AntiSubmarine network module.
     * @return Network containing this node, the relay, and terminal host.
     */
    cModule *getNetwork() const
    {
        return getParentModule()->getParentModule();
    }

    /**
     * Reads a node's current three-dimensional position.
     * @param node Node whose mobility submodule is queried.
     * @return Current position in metres.
     * @throws cRuntimeError if the node has no mobility submodule.
     */
    inet::Coord positionOf(cModule *node) const
    {
        cModule *mobility = node == nullptr ? nullptr : node->getSubmodule("mobility");
        if (mobility == nullptr)
            throw cRuntimeError("AntiSubmarine node is missing its mobility module");
        return check_and_cast<inet::IMobility *>(mobility)->getCurrentPosition();
    }

    /**
     * Computes the three-dimensional distance between two nodes.
     * @param first First node.
     * @param second Second node.
     * @return Euclidean distance in metres.
     */
    double distanceBetween(cModule *first, cModule *second) const
    {
        return positionOf(first).distance(positionOf(second));
    }

    /**
     * Reads and validates the packet-error probability configured on the medium.
     * @return Packet-error probability in [0, 1].
     * @throws cRuntimeError if the medium or parameter is missing or invalid.
     */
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

    /**
     * Builds the existing CSV byte representation from the typed packet payload.
     * @param frame Report containing one AcousticNodeStatus chunk.
     * @return Fixed-length payload bytes used by the existing CSV columns.
     * @throws cRuntimeError if the frame payload has another type.
     */
    std::vector<uint8_t> getPayloadBytesForLog(const AntiSubmarineFrame *frame) const
    {
        const auto status = inet::dynamicPtrCast<const AcousticNodeStatus>(
                frame->peekData(inet::Chunk::PF_ALLOW_INCORRECT));
        if (status == nullptr)
            throw cRuntimeError("AntiSubmarine frame does not contain an AcousticNodeStatus payload");
        return encodeStatusPayload(*status, frame->payloadBytes);
    }

    /**
     * Adds a report to the FIFO and attempts transmission.
     * @param frame Frame transferred to the pending-report queue.
     * May start transmission when the radio is available.
     */
    void queueReport(AntiSubmarineFrame *frame)
    {
        pendingReports.push_back(frame);
        tryTransmit();
    }

    /**
     * Sends the queue head when the radio is available.
     * Mobile reports are broadcast to every acoustic receiver in range.
     */
    void tryTransmit()
    {
        if (transmitterBusy || pendingReports.empty() || role != "mobile")
            return;

        AntiSubmarineFrame *frame = pendingReports.front();
        pendingReports.pop_front();
        sendFrame(frame);
    }

    /**
     * Names and sends a frame, then holds the local radio for its airtime.
     * @param frame Frame whose ownership transfers to the output gate.
     * Logs the hop, sends the frame, and schedules radio completion.
     * @throws cRuntimeError if computed transmission duration is invalid.
     */
    void sendFrame(AntiSubmarineFrame *frame)
    {
        const std::string key = reportKey(frame->sourceId, frame->sequence);
        if (!frame->originatedHere &&
                positionOf(getParentModule()).distance(positionOf(getNetwork()->getSubmodule("relay"))) >=
                frame->senderPosition.distance(positionOf(getNetwork()->getSubmodule("relay")))) {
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

    /** Returns this mobile's current distance to the fixed relay. */
    double distanceToRelay() const
    {
        const inet::Coord relayPosition = positionOf(getNetwork()->getSubmodule("relay"));
        return positionOf(getParentModule()).distance(relayPosition);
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
        const std::string key = reportKey(frame->sourceId, frame->sequence);
        frame->pendingForward = true;
        pendingForwardReports[key] = frame;
        // Randomized delay reduces repeated local broadcasts without carrier sensing.
        scheduleAt(simTime() + uniform(0, alohaMaxBackoff), frame);
    }

    /** Hands an accepted acoustic report to the UDP-connected Ethernet terminal. */
    void forwardToTerminal(AntiSubmarineFrame *frame)
    {
        inet::Packet *packet = new inet::Packet(frame->getName());
        const auto status = inet::dynamicPtrCast<const AcousticNodeStatus>(frame->peekData());
        if (status == nullptr)
            throw cRuntimeError("AntiSubmarine relay cannot forward a non-status payload");
        auto payload = inet::makeShared<AcousticNodeStatus>(*status);
        payload->setHopHistory(frame->hopHistory.c_str());
        packet->insertAtBack(payload);
        packet->addTagIfAbsent<inet::CreationTimeTag>()->setCreationTime(frame->createdAt);
        socket.sendTo(packet, inet::L3AddressResolver().resolve(terminalDestination.c_str()), terminalPort);
        ++relayForwarded;
        emit(relayForwardedSignal, 1L);
    }

    /** Discards unused UDP responses and errors from the relay's send-only socket. */
    void socketDataArrived(inet::UdpSocket *, inet::Packet *packet) override
    {
        delete packet;
    }

    /** Discards UDP error indications after reporting them in the simulation log. */
    void socketErrorArrived(inet::UdpSocket *, inet::Indication *indication) override
    {
        EV_WARN << "AntiSubmarine relay UDP error: " << indication->getName() << '\n';
        delete indication;
    }

    /** Handles closure of the relay's UDP socket. */
    void socketClosed(inet::UdpSocket *) override {}

    /**
     * Creates one status report and places it in the transmit queue.
     * @param payloadBytes Encoded payload size in bytes.
     * @param generatedSignal Signal emitted for this report type.
     * Increments sequence state, emits the signal, and may transmit.
     * @throws cRuntimeError if simulation time cannot be encoded as nanoseconds.
     */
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
        auto payload = inet::makeShared<AcousticNodeStatus>();
        payload->setNodeId(nodeId.c_str());
        payload->setSentAt(simTime());
        acoustichops::appendOpenHop(frame->hopHistory, displayNodeLabel(nodeId), simTime());
        payload->setChunkLength(inet::b(payloadBytes * 8));
        frame->insertAtBack(payload);
        frame->addTagIfAbsent<inet::CreationTimeTag>()->setCreationTime(simTime());

        completedReports.insert(reportKey(frame->sourceId, frame->sequence));
        pendingOriginReports[reportKey(frame->sourceId, frame->sequence)] = frame;
        emit(generatedSignal, 1L);
        // Periodic origins also contend without carrier sensing, as in unslotted ALOHA.
        scheduleAt(simTime() + uniform(0, alohaMaxBackoff), frame);
    }

    /**
     * Applies physical and receiver packet-error checks to a frame.
     * @param frame Received frame; deleted when an error is detected.
     * @return True when the frame passes both error checks.
     */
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

    /**
     * Accepts decoded unique reports and schedules only relay-progressing copies.
     * Each report carries its sender position; nodes compare it only with their
     * own and the relay's positions. A closer overheard copy cancels a pending
     * forward, and per-node report history prevents repeat forwarding.
     */
    void handleReceivedFrame(AntiSubmarineFrame *frame)
    {
        recordPacketHop("RECEIVE", frame, frame->senderPath,
                getParentModule()->getFullPath(), getPayloadBytesForLog(frame));

        if (!frameHasNoErrors(frame))
            return;

        const std::string key = reportKey(frame->sourceId, frame->sequence);
        if (role == "relay") {
            if (!relayReceivedReports.insert(key).second) {
                delete frame;
                return;
            }

            ++relayReceived;
            emit(relayReceivedSignal, 1L);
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
                positionOf(getNetwork()->getSubmodule("relay")));
        const double selfDistance = distanceToRelay();
        const auto pending = pendingForwardReports.find(key);
        if (pending != pendingForwardReports.end()) {
            // Suppress only after hearing this report from an equally or more advanced forwarder.
            if (senderDistance <= selfDistance)
                cancelPendingForward(key);
            delete frame;
            return;
        }

        // Each node uses only its own and the relay's position plus the sender position carried in the packet.
        if (selfDistance < senderDistance) {
            acoustichops::appendOpenHop(frame->hopHistory, displayNodeLabel(nodeId), simTime());
            scheduleForward(frame);
        }
        else
            delete frame;
    }

    /** Returns the staged initialization count used by the relay's UDP socket. */
    int numInitStages() const override { return inet::NUM_INIT_STAGES; }

    /** Reads node configuration and initializes the acoustic or Ethernet role. */
    void initialize(int stage) override
    {
        if (stage == inet::INITSTAGE_APPLICATION_LAYER && role == "relay") {
            terminalDestination = par("terminalDestination").stdstringValue();
            terminalPort = par("terminalPort").intValue();
            if (terminalDestination.empty() || terminalPort <= 0)
                throw cRuntimeError("relay requires terminalDestination and a positive terminalPort");
            socket.setOutputGate(gate("socketOut"));
            socket.setCallback(this);
            socket.bind(-1);
            return;
        }
        if (stage != inet::INITSTAGE_LOCAL)
            return;

        role = par("role").stdstringValue();
        nodeId = par("nodeId").stdstringValue();
        if (role != "mobile" && role != "relay")
            throw cRuntimeError("role must be mobile or relay");
        if (role == "mobile" && nodeId.empty())
            throw cRuntimeError("mobile nodes require a nodeId");

        packetErrorRate = readPacketErrorRate();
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
        relayReceivedSignal = registerSignal("reportsReceivedAtRelay");
        relayForwardedSignal = registerSignal("reportsForwardedByRelay");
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

    /**
     * Initializes the per-run packet-hop CSV once per configured path.
     * Truncates the file, writes its header, and records initialization.
     * @throws cRuntimeError if the file cannot be created.
     */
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
        else if (message->isSelfMessage()) {
            AntiSubmarineFrame *frame = check_and_cast<AntiSubmarineFrame *>(message);
            if (frame->originatedHere)
                pendingOriginReports.erase(reportKey(frame->sourceId, frame->sequence));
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
        if (role == "mobile" || role == "relay")
            recordScalar("reportsStillQueuedAtStop", pendingCount);

        for (AntiSubmarineFrame *frame : pendingReports)
            delete frame;
        pendingReports.clear();

        if (role == "relay") {
            recordScalar("relayReportsReceived", relayReceived);
            recordScalar("relayReportsForwarded", relayForwarded);
            if (socket.getState() != inet::UdpSocket::CLOSED)
                socket.close();
        }
    }
};

/** Receives relay handoffs over UDP and writes the existing AntiSubmarine CSV. */
class AntiSubmarineTerminalSink : public inet::UdpSink
{
  private:
    std::string terminalLogFile;
    std::set<std::string> receivedReports;
    long collectorReceived = 0;
    simsignal_t collectorReceivedSignal;
    simsignal_t endToEndDelaySignal;

    /** Initializes terminal metrics and the per-run accepted-report CSV. */
    void initialize(int stage) override
    {
        inet::UdpSink::initialize(stage);
        if (stage != inet::INITSTAGE_LOCAL)
            return;

        collectorReceivedSignal = registerSignal("reportsReceivedAtCollector");
        endToEndDelaySignal = registerSignal("endToEndDelay");
        const std::string configuredPath = par("packetLogFile").stdstringValue();
        terminalLogFile = getEnvir()->getConfig()->substituteVariables(configuredPath.c_str());
        if (terminalLogFile.empty())
            throw cRuntimeError("packetLogFile must be configured for AntiSubmarine terminal logging");

        std::ofstream output(terminalLogFile, std::ios::out | std::ios::trunc);
        if (!output)
            throw cRuntimeError("cannot create terminal message CSV '%s'", terminalLogFile.c_str());
        output << "sim_time_s,terminal,message_type,packet_name,sender,source_node_id,sequence,payload_bytes,"
                  "payload_node_id,sent_at_ns,sent_at_s,sent_at_ms,x_m,y_m,battery_ttl_s,detection_count,"
                  "mean_detection_time_ms,received_level_db,payload_hex,hop_history\n";
    }

    /** Logs one valid relay handoff and records its collection delay. */
    void processPacket(inet::Packet *packet) override
    {
        if (packet->hasBitError()) {
            delete packet;
            return;
        }

        const auto status = inet::dynamicPtrCast<const AcousticNodeStatus>(
                packet->peekData(inet::Chunk::PF_ALLOW_INCORRECT));
        if (status == nullptr)
            throw cRuntimeError("AntiSubmarine terminal received a non-status UDP payload");

        const std::string packetName = packet->getName();
        const size_t hash = packetName.find('#');
        const size_t separator = packetName.find(": ", hash);
        const size_t arrow = packetName.find("->", separator);
        if (hash == std::string::npos || separator == std::string::npos || arrow == std::string::npos)
            throw cRuntimeError("malformed AntiSubmarine report name at terminal: %s", packetName.c_str());

        const std::string sourceId = status->getNodeId();
        const int sequence = std::stoi(packetName.substr(hash + 1, separator - hash - 1));
        const std::string senderPath = packetName.substr(separator + 2, arrow - separator - 2);
        const std::string displaySender = displayNodePath(senderPath);
        const std::string displaySourceId = displayNodeLabel(sourceId);
        if (!receivedReports.insert(reportKey(sourceId, sequence)).second) {
            delete packet;
            return;
        }

        const int payloadBytes = static_cast<int>(inet::B(status->getChunkLength()).get());
        if (payloadBytes != 60 && payloadBytes != 180)
            throw cRuntimeError("AntiSubmarine terminal received unexpected payload length %d B", payloadBytes);
        const std::vector<uint8_t> bytes = encodeStatusPayload(*status, payloadBytes);
        const int64_t sentAtNanoseconds = toSentAtNanoseconds(status->getSentAt());
        const double sentAtSeconds = static_cast<double>(sentAtNanoseconds) / 1e9;
        const double receiveTime = simTime().dbl();
        const std::string messageType = payloadBytes == 60 ? "Status60" : "Status180";

        std::ofstream output(terminalLogFile, std::ios::out | std::ios::app);
        if (!output)
            throw cRuntimeError("cannot append terminal message CSV '%s'", terminalLogFile.c_str());
        output << std::setprecision(17) << receiveTime << ',' << csvEscape("collectionPoint") << ','
               << csvEscape(messageType) << ',' << csvEscape(packetName) << ','
               << csvEscape(displaySender) << ',' << csvEscape(displaySourceId) << ','
               << sequence << ',' << payloadBytes << ',' << csvEscape(displaySourceId) << ','
               << sentAtNanoseconds << ',' << sentAtSeconds << ",,,,,,,," << bytesToHex(bytes) << ','
               << csvEscape(status->getHopHistory()) << '\n';
        output.flush();

        ++collectorReceived;
        emit(collectorReceivedSignal, 1L);
        emit(endToEndDelaySignal, simTime() - status->getSentAt());
        EV_INFO << "TERMINAL_MESSAGE time=" << receiveTime << " type=" << messageType
                << " sender=" << displaySender << " source=" << displaySourceId
                << " sequence=" << sequence << " payloadBytes=" << payloadBytes
                << " payloadSentAtNs=" << sentAtNanoseconds << " payloadHex=" << bytesToHex(bytes)
                << " hops={" << status->getHopHistory() << "}\n";
        inet::UdpSink::processPacket(packet);
    }

    /** Records the number of unique reports delivered to the terminal. */
    void finish() override
    {
        inet::UdpSink::finish();
        recordScalar("collectorReportsReceived", collectorReceived);
    }
};

} // namespace antisubmarine::acoustic

Define_Module(antisubmarine::acoustic::AntiSubmarineApp);
Define_Module(antisubmarine::acoustic::AntiSubmarineTerminalSink);
