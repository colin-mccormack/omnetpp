#include <algorithm>
#include <cmath>
#include <deque>
#include <map>
#include <sstream>
#include <string>

#include <omnetpp.h>
#include "inet/common/InitStages.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/TimeTag_m.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/common/packet/Packet.h"
#include "inet/applications/udpapp/UdpSink.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "../../common/acoustic/AcousticDetection.h"
#include "../../common/acoustic/ReceiverPerRamp.h"
#include "../../common/packets/AcousticNodeAlert_m.h"
#include "../../common/packets/AcousticNodeStatus_m.h"
#include "../../common/packets/AcousticHopHistory.h"
#include "../../common/format/NodeLabels.h"

using namespace omnetpp;
using acousticcommon::acoustic::AcousticDetection;

/** Maps a static physical coordinate in metres to the Qtenv canvas. */
static void updateQtenvPosition(cModule *node, double xMetres, double yMetres) {
    const double pixelsPerMetre = 0.1166666667;
    const double originX = 400;
    const double originY = 600;
    const std::string canvasX = std::to_string(originX + xMetres * pixelsPerMetre);
    const std::string canvasY = std::to_string(originY - yMetres * pixelsPerMetre);
    node->getDisplayString().setTagArg("p", 0, canvasX.c_str());
    node->getDisplayString().setTagArg("p", 1, canvasY.c_str());
}

/** Returns and validates the shared underwater-medium packet error rate. */
static double getUnderwaterPacketErrorRate(cModule *receiver) {
    cModule *medium = receiver->findModuleByPath("^.^.radioMedium");
    if (medium == nullptr || !medium->hasPar("packetErrorRate"))
        throw cRuntimeError("cannot find UnderwaterRadioMedium.packetErrorRate from %s", receiver->getFullPath().c_str());
    const double rate = medium->par("packetErrorRate").doubleValue();
    if (!std::isfinite(rate) || rate < 0 || rate > 1)
        throw cRuntimeError("UnderwaterRadioMedium.packetErrorRate must be in [0, 1]");
    return rate;
}

enum class AcousticMessageType { STATUS, ALERT };

/** Identifies the typed payload in an acoustic or terminal INET packet. */
static AcousticMessageType getAcousticMessageType(const inet::Packet *packet) {
    const inet::Ptr<const inet::Chunk> payload = packet->peekData();
    if (inet::dynamicPtrCast<const AcousticNodeStatus>(payload) != nullptr)
        return AcousticMessageType::STATUS;
    if (inet::dynamicPtrCast<const AcousticNodeAlert>(payload) != nullptr)
        return AcousticMessageType::ALERT;
    throw cRuntimeError("packet %s does not contain an acoustic status or alert payload", packet->getName());
}

/** A typed acoustic report carried by INET's shared radio medium. */
class AcousticFrame : public inet::Packet
{
  public:
    std::string source, sender, nextHop;
    std::string hopHistory;
    int sequence = 0;

    /** Creates an empty acoustic frame. */
    AcousticFrame(const char *name = nullptr) : inet::Packet(name) {}
    /** Copies packet contents, tags, and acoustic hop metadata. */
    AcousticFrame(const AcousticFrame& other) : inet::Packet(other), source(other.source), sender(other.sender),
        nextHop(other.nextHop), hopHistory(other.hopHistory), sequence(other.sequence) {}
    /** Creates an independent frame duplicate. */
    AcousticFrame *dup() const override { return new AcousticFrame(*this); }
};

/** Records radio quality values attached to a packet that reached its app. */
static void recordReceptionQuality(cComponent *module, const inet::Packet *packet,
        simsignal_t receivedPowerSignal, simsignal_t minimumSnirSignal)
{
    if (!packet->hasTag<inet::SignalPowerInd>() || !packet->hasTag<inet::SnirInd>())
        throw cRuntimeError("received acoustic packet is missing INET signal-power or SNIR indications");

    const inet::Ptr<const inet::SignalPowerInd> signalPower = packet->getTag<inet::SignalPowerInd>();
    const inet::Ptr<const inet::SnirInd> snir = packet->getTag<inet::SnirInd>();
    const double receivedPowerDbm = 10 * std::log10(signalPower->getPower().get() / 0.001);
    const double minimumSnirDb = 10 * std::log10(snir->getMinimumSnir());

    module->emit(receivedPowerSignal, receivedPowerDbm);
    module->emit(minimumSnirSignal, minimumSnirDb);
}

/** Parses the configured semicolon-separated next-hop map. */
static std::map<std::string, std::string> parseRouteMap(const char *text) {
    std::map<std::string, std::string> routes;
    std::stringstream stream(text);
    std::string entry;
    while (std::getline(stream, entry, ';')) {
        const std::string::size_type separator = entry.find('=');
        if (separator == std::string::npos || separator == 0 || separator == entry.size() - 1)
            throw cRuntimeError("malformed routeMap entry: %s", entry.c_str());
        if (!routes.emplace(entry.substr(0, separator), entry.substr(separator + 1)).second)
            throw cRuntimeError("routeMap contains duplicate source: %s", entry.substr(0, separator).c_str());
    }
    return routes;
}

/** Sets the Qtenv animation name for the current acoustic hop. */
static void updateFrameName(AcousticFrame *frame) {
    // The payload type determines the first word in the animation label.
    const AcousticMessageType messageType = getAcousticMessageType(frame);
    std::string messageTypeName;
    if (messageType == AcousticMessageType::STATUS)
        messageTypeName = "Status";
    else
        messageTypeName = "Alert";

    // Add the report identity and the current sender-to-next-hop step.
    std::string frameName = messageTypeName;
    frameName += " ";
    frameName += acousticcommon::format::displayNodeLabel(frame->source);
    frameName += "#";
    frameName += std::to_string(frame->sequence);
    frameName += ": ";
    frameName += acousticcommon::format::displayNodeLabel(frame->sender);
    frameName += "->";
    frameName += acousticcommon::format::displayNodeLabel(frame->nextHop);

    // OMNeT++ copies this name into the message for Qtenv animation.
    frame->setName(frameName.c_str());
}

class BatteryAcousticApp : public cSimpleModule
{
  private:
    std::string id, nextHop;
    int nextSequence = 0;
    bool alive = true;
    double packetErrorRate = 0;
    acousticcommon::acoustic::ReceiverPerRamp receiverPerRamp;
    long generated = 0, forwarded = 0, transmitted = 0;
    bool packetTrace = false;
    std::deque<AcousticFrame *> transmitQueue;
    cMessage *statusTimer = nullptr, *slotTimer = nullptr, *expiryTimer = nullptr;
    simsignal_t statusGeneratedSignal, alertGeneratedSignal;
    simsignal_t statusForwardedSignal, alertForwardedSignal, transmittedSignal;
    simsignal_t receiverPerDroppedSignal, phyErrorDroppedSignal, interferenceDetectedSignal;
    simsignal_t receivedPowerSignal, minimumSnirSignal;

    /** Writes one opt-in report event with its current acoustic route history. */
    void tracePacket(const AcousticFrame *frame, const char *event, const char *reason = "") const {
        if (!packetTrace)
            return;
        EV_INFO << "PACKET_TRACE scenario=HarbourProtection time=" << simTime()
                << " event=" << event << " reason=" << reason
                << " source=" << frame->source << " sequence=" << frame->sequence
                << " node=" << id << " previous=" << frame->sender
                << " next=" << frame->nextHop << " hops={" << frame->hopHistory << "}\n";
    }

    /** Creates a frame with this battery's current route identity. */
    AcousticFrame *createFrame() {
        auto *frame = new AcousticFrame;
        frame->source = id;
        frame->sender = id;
        frame->nextHop = nextHop;
        frame->sequence = nextSequence++;
        acoustichops::appendOpenHop(frame->hopHistory, id, simTime());
        return frame;
    }

    /** Queues a report for this battery's next TDMA slot. */
    void queueFrame(AcousticFrame *frame) {
        transmitQueue.push_back(frame);
    }

    /** Creates and queues the periodic battery status report. */
    void generateStatusReport() {
        auto *frame = createFrame();
        auto payload = inet::makeShared<AcousticNodeStatus>();
        payload->setNodeId(id.c_str());
        payload->setSentAt(simTime());
        payload->setChunkLength(inet::b(20 * 8));
        payload->addTag<inet::CreationTimeTag>()->setCreationTime(simTime());
        frame->insertAtBack(payload);
        emit(statusGeneratedSignal, 1L);
        tracePacket(frame, "GENERATED", "STATUS");
        updateFrameName(frame);
        queueFrame(frame);
        ++generated;
    }

    /** Encodes a listening-window result as a queued alert. */
    void generateDetectionAlert(const AcousticDetection *detection) {
        auto *frame = createFrame();

        const double nodeXMetres = getParentModule()->par("x").doubleValue();
        const double nodeYMetres = getParentModule()->par("y").doubleValue();

        auto payload = inet::makeShared<AcousticNodeAlert>();
        payload->setNodeId(id[0]);
        payload->setSentAtMs((long)std::llround(simTime().dbl() * 1000));
        payload->setXMeters(static_cast<int>(std::lround(nodeXMetres)));
        payload->setYMeters(static_cast<int>(std::lround(nodeYMetres)));
        payload->setBatteryTtlSec((int)std::floor(std::max(0.0, (par("batteryLifetime") - simTime()).dbl())));
        payload->setDetectionCount(detection->detected ? 1 : 0);
        payload->setMeanDetectionTimeMs(detection->detected
                ? (long)std::llround(detection->detectionTime.dbl() * 1000) : 0);
        payload->setReceivedPowerDeciDbm((int)std::lround(detection->receivedPowerDbm * 10));
        // Keep the existing typed alert fields while modeling a 64 B payload.
        payload->setChunkLength(inet::b(64 * 8));
        payload->addTag<inet::CreationTimeTag>()->setCreationTime(simTime());
        frame->insertAtBack(payload);

        emit(alertGeneratedSignal, 1L);
        tracePacket(frame, "GENERATED", "ALERT");
        updateFrameName(frame);
        queueFrame(frame);
        ++generated;
    }

    /** Transmits at most one queued report during this node's TDMA slot. */
    void transmitSlot() {
        if (transmitQueue.empty())
            return;
        auto *frame = transmitQueue.front();
        transmitQueue.pop_front();
        const double frameLengthBits = frame->getDataLength().get();
        const double transmissionBitrate = par("bitrate").doubleValue();
        const double transmissionDuration = frameLengthBits / transmissionBitrate;
        if (transmissionDuration > par("slotDuration").doubleValue())
            throw cRuntimeError("acoustic packet exceeds one TDMA slot at battery %s", id.c_str());
        // The scalar APSK radio preserves this packet protocol and adds its
        // configured 8-bit physical-layer header during transmission.
        frame->addTagIfAbsent<inet::PacketProtocolTag>()->setProtocol(&inet::Protocol::unknown);
        acoustichops::closeOpenHop(frame->hopHistory, simTime());
        updateFrameName(frame);
        tracePacket(frame, "TX");
        send(frame, "out");
        ++transmitted;
        emit(transmittedSignal, 1L);
    }

    /** Processes one broadcast copy received from INET's radio medium. */
    void receiveBroadcast(AcousticFrame *frame) {
        recordReceptionQuality(this, frame, receivedPowerSignal, minimumSnirSignal);
        if (frame->hasBitError()) {
            tracePacket(frame, "DROP", "PHY_ERROR");
            emit(phyErrorDroppedSignal, 1L);
            emit(interferenceDetectedSignal, 1L);
            delete frame;
            return;
        }
        const double currentPacketErrorRate = receiverPerRamp.at(simTime());
        if (currentPacketErrorRate >= 1 || (currentPacketErrorRate > 0 && uniform(0, 1) < currentPacketErrorRate)) {
            tracePacket(frame, "DROP", "CONFIGURED_PER");
            emit(receiverPerDroppedSignal, 1L);
            delete frame;
            return;
        }
        if (!alive || frame->nextHop != id) {
            tracePacket(frame, "DROP", !alive ? "NODE_INACTIVE" : "NOT_ADDRESSED_TO_THIS_NODE");
            delete frame;
            return;
        }
        const AcousticMessageType type = getAcousticMessageType(frame);
        acoustichops::appendOpenHop(frame->hopHistory, id, simTime());
        tracePacket(frame, "ACCEPT_FOR_RELAY");
        frame->sender = id;
        frame->nextHop = nextHop;
        updateFrameName(frame);
        queueFrame(frame);
        ++forwarded;
        emit(type == AcousticMessageType::STATUS ? statusForwardedSignal : alertForwardedSignal, 1L);
    }

  protected:
    /** Initializes local TDMA state, static routing, signals, and owned timers. */
    void initialize() override {
        if (getParentModule()->getIndex() < 0 || getParentModule()->getIndex() >= 26)
            throw cRuntimeError("unsupported battery index: %d", getParentModule()->getIndex());
        id.assign(1, 'a' + getParentModule()->getIndex());
        updateQtenvPosition(getParentModule(), getParentModule()->par("x").doubleValue(), getParentModule()->par("y").doubleValue());
        const std::map<std::string, std::string> routes = parseRouteMap(par("routeMap"));
        const std::map<std::string, std::string>::const_iterator route = routes.find(id);
        if (route == routes.end())
            throw cRuntimeError("routeMap is missing battery %s", id.c_str());
        nextHop = route->second;
        packetErrorRate = getUnderwaterPacketErrorRate(this);
        receiverPerRamp.configure(this, packetErrorRate);
        if (receiverPerRamp.isEnabled()) EV_INFO << receiverPerRamp.sampleSummary(this) << '\n';
        packetTrace = par("packetTrace").boolValue();
        const bool bitrateIsInvalid = par("bitrate").doubleValue() <= 0;
        const bool slotDurationIsInvalid = par("slotDuration").doubleValue() <= 0;
        const bool slotCountIsTooSmall = par("tdmaSlotCount").intValue() <= getParentModule()->getIndex();
        if (bitrateIsInvalid || slotDurationIsInvalid || slotCountIsTooSmall)
            throw cRuntimeError("bitrate and slotDuration must be positive and tdmaSlotCount must cover every battery");

        transmittedSignal = registerSignal("framesTransmitted");
        receiverPerDroppedSignal = registerSignal("framesReceiverPerDropped");
        phyErrorDroppedSignal = registerSignal("framesPhyErrorDropped");
        interferenceDetectedSignal = registerSignal("interferenceDetected");
        receivedPowerSignal = registerSignal("receivedSignalPowerDbm");
        minimumSnirSignal = registerSignal("minimumSnirDb");
        statusGeneratedSignal = registerSignal("statusPacketsGenerated");
        alertGeneratedSignal = registerSignal("alertPacketsGenerated");
        statusForwardedSignal = registerSignal("statusPacketsForwarded");
        alertForwardedSignal = registerSignal("alertPacketsForwarded");
        statusTimer = new cMessage("statusPacketTimer");
        slotTimer = new cMessage("tdmaSlotTimer");
        expiryTimer = new cMessage("batteryExpiryTimer");
        scheduleAt(0, statusTimer);
        scheduleAt((getParentModule()->getIndex() + 1) * par("slotDuration").doubleValue(), slotTimer);
        scheduleAt(par("batteryLifetime"), expiryTimer);
    }

    /** Dispatches owned timers and INET radio-medium delivery copies. */
    void handleMessage(cMessage *message) override {
        if (message == expiryTimer) {
            alive = false;
        }
        else if (message == statusTimer) {
            if (alive) {
                generateStatusReport();
                scheduleAt(simTime() + par("statusReportInterval"), statusTimer);
            }
        }
        else if (message == slotTimer) {
            if (alive)
                transmitSlot();
            scheduleAt(simTime() + par("tdmaSlotCount").intValue() * par("slotDuration").doubleValue(), slotTimer);
        }
        else if (message->arrivedOn("detectionIn")) {
            AcousticDetection *detection = check_and_cast<AcousticDetection *>(message);
            if (alive)
                generateDetectionAlert(detection);
            delete detection;
        }
        else {
            AcousticFrame *frame = check_and_cast<AcousticFrame *>(message);
            receiveBroadcast(frame);
        }
    }

    /** Releases all timers and frames still owned by this application. */
    void finish() override {
        cancelAndDelete(statusTimer);
        cancelAndDelete(slotTimer);
        cancelAndDelete(expiryTimer);
        while (!transmitQueue.empty()) {
            delete transmitQueue.front();
            transmitQueue.pop_front();
        }
    }

    /** Refreshes the battery's Qtenv label. */
    void refreshDisplay() const override {
        // Build the label in display order so each value's purpose is visible.
        std::string displayText = "Battery ";
        displayText += id;
        displayText += "\n";

        if (alive)
            displayText += "active";
        else
            displayText += "expired";

        displayText += " -> "; // The node's configured next hop follows its state.
        displayText += nextHop;
        displayText += "\nqueue="; // Pending frames and total transmissions.
        displayText += std::to_string(transmitQueue.size());
        displayText += " tx=";
        displayText += std::to_string(transmitted);
        displayText += "\ngen="; // Reports created and forwarded by this battery.
        displayText += std::to_string(generated);
        displayText += " fwd=";
        displayText += std::to_string(forwarded);
        displayText += "\nz="; // Physical depth, in metres.
        displayText += std::to_string(getParentModule()->par("z").doubleValue());
        displayText += " m";

        getDisplayString().setTagArg("t", 0, displayText.c_str());
    }
};
Define_Module(BatteryAcousticApp);

class AcousticGatewayApp : public cSimpleModule
{
  private:
    inet::UdpSocket socket;
    double packetErrorRate = 0;
    acousticcommon::acoustic::ReceiverPerRamp receiverPerRamp;
    long received = 0, forwarded = 0;
    simsignal_t receiverPerDroppedSignal, phyErrorDroppedSignal, interferenceDetectedSignal;
    simsignal_t statusReceivedSignal, alertReceivedSignal, statusForwardedSignal, alertForwardedSignal;
    simsignal_t receivedPowerSignal, minimumSnirSignal;
    bool packetTrace = false;

    /** Writes one opt-in report event with its current acoustic route history. */
    void tracePacket(const AcousticFrame *frame, const char *event, const char *reason = "") const {
        if (!packetTrace)
            return;
        EV_INFO << "PACKET_TRACE scenario=HarbourProtection time=" << simTime()
                << " event=" << event << " reason=" << reason
                << " source=" << frame->source << " sequence=" << frame->sequence
                << " node=" << getParentModule()->getName() << " previous=" << frame->sender
                << " next=" << frame->nextHop << " hops={" << frame->hopHistory << "}\n";
    }

  protected:
    /** Returns INET's staged-initialization count required by the UDP socket. */
    int numInitStages() const override { return inet::NUM_INIT_STAGES; }

    /** Configures the UDP socket at INET's application initialization stage. */
    void initialize(int stage) override {
        if (stage == inet::INITSTAGE_LOCAL) {
            updateQtenvPosition(getParentModule(), getParentModule()->par("acousticX").doubleValue(), getParentModule()->par("acousticY").doubleValue());
            packetErrorRate = getUnderwaterPacketErrorRate(this);
            receiverPerRamp.configure(this, packetErrorRate);
            if (receiverPerRamp.isEnabled()) EV_INFO << receiverPerRamp.sampleSummary(this) << '\n';
            packetTrace = par("packetTrace").boolValue();
        }
        if (stage != inet::INITSTAGE_APPLICATION_LAYER)
            return;
        socket.setOutputGate(gate("socketOut"));
        socket.bind(-1);
        receiverPerDroppedSignal = registerSignal("framesReceiverPerDropped");
        phyErrorDroppedSignal = registerSignal("framesPhyErrorDropped");
        interferenceDetectedSignal = registerSignal("interferenceDetected");
        receivedPowerSignal = registerSignal("receivedSignalPowerDbm");
        minimumSnirSignal = registerSignal("minimumSnirDb");
        statusReceivedSignal = registerSignal("statusPacketsReceived");
        alertReceivedSignal = registerSignal("alertPacketsReceived");
        statusForwardedSignal = registerSignal("statusPacketsForwarded");
        alertForwardedSignal = registerSignal("alertPacketsForwarded");
    }

    /** Converts an addressed acoustic report into an INET UDP report. */
    void handleMessage(cMessage *message) override {
        if (!message->arrivedOn("acousticIn")) {
            socket.processMessage(message);
            return;
        }
        AcousticFrame *frame = check_and_cast<AcousticFrame *>(message);
        recordReceptionQuality(this, frame, receivedPowerSignal, minimumSnirSignal);
        if (frame->hasBitError()) {
            tracePacket(frame, "DROP", "PHY_ERROR");
            emit(phyErrorDroppedSignal, 1L);
            emit(interferenceDetectedSignal, 1L);
            delete frame;
            return;
        }
        const double currentPacketErrorRate = receiverPerRamp.at(simTime());
        if (currentPacketErrorRate >= 1 || (currentPacketErrorRate > 0 && uniform(0, 1) < currentPacketErrorRate)) {
            tracePacket(frame, "DROP", "CONFIGURED_PER");
            emit(receiverPerDroppedSignal, 1L);
            delete frame;
            return;
        }
        if (frame->nextHop != getParentModule()->getName()) {
            tracePacket(frame, "DROP", "NOT_ADDRESSED_TO_THIS_GATEWAY");
            delete frame;
            return;
        }
        ++received;
        const AcousticMessageType type = getAcousticMessageType(frame);
        const bool isStatus = type == AcousticMessageType::STATUS;
        emit(isStatus ? statusReceivedSignal : alertReceivedSignal, 1L);
        const std::string udpPacketName = std::string(isStatus ? "Status-" : "Alert-")
                + frame->source + "#" + std::to_string(frame->sequence);
        inet::Packet *packet = new inet::Packet(udpPacketName.c_str());
        const auto data = frame->peekData();
        if (auto status = inet::dynamicPtrCast<const AcousticNodeStatus>(data)) {
            auto payload = inet::makeShared<AcousticNodeStatus>(*status);
            std::string history = frame->hopHistory;
            acoustichops::appendOpenHop(history, getParentModule()->getName(), simTime());
            payload->setHopHistory(history.c_str());
            packet->insertAtBack(payload);
        }
        else if (auto alert = inet::dynamicPtrCast<const AcousticNodeAlert>(data)) {
            auto payload = inet::makeShared<AcousticNodeAlert>(*alert);
            std::string history = frame->hopHistory;
            acoustichops::appendOpenHop(history, getParentModule()->getName(), simTime());
            payload->setHopHistory(history.c_str());
            packet->insertAtBack(payload);
        }
        else
            throw cRuntimeError("gateway received an unsupported acoustic payload");
        socket.sendTo(packet, inet::L3AddressResolver().resolve(par("destination")), par("destPort"));
        ++forwarded;
        tracePacket(frame, "ACCEPT_AND_FORWARD_TO_UDP");
        emit(isStatus ? statusForwardedSignal : alertForwardedSignal, 1L);
        delete frame;
    }

    /** Refreshes the gateway's Qtenv label. */
    void refreshDisplay() const override {
        // These values describe gateway activity; they do not affect packet handling.
        std::string displayText = "Acoustic gateway\nrx=";
        displayText += std::to_string(received);
        displayText += " udp=";
        displayText += std::to_string(forwarded);
        displayText += "\nz=";
        displayText += std::to_string(getParentModule()->par("acousticZ").doubleValue());
        displayText += " m";

        getDisplayString().setTagArg("t", 0, displayText.c_str());
    }
};
Define_Module(AcousticGatewayApp);
