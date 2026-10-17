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
#include "AcousticPassiveSensorApp.h"
#include "../../common/packets/AcousticNodeAlert_m.h"
#include "../../common/packets/AcousticNodeStatus_m.h"

using namespace omnetpp;

/**
 * Maps a static physical coordinate in metres to the Qtenv canvas.
 *
 * @param node The battery or router compound module to place; it retains the
 *     resulting display string.
 * @param xMetres East-west physical position in metres.
 * @param yMetres North-south physical position in metres.
 * @sideeffect Updates only Qtenv presentation. It does not modify the INET
 *     mobility position, radio range, routing, or event schedule.
 */
static void updateQtenvPosition(cModule *node, double xMetres, double yMetres) {
    constexpr double pixelsPerMetre = 0.1166666667;
    constexpr double originX = 400;
    constexpr double originY = 600;
    const std::string x = std::to_string(originX + xMetres * pixelsPerMetre);
    const std::string y = std::to_string(originY - yMetres * pixelsPerMetre);
    node->getDisplayString().setTagArg("p", 0, x.c_str());
    node->getDisplayString().setTagArg("p", 1, y.c_str());
}

/**
 * Returns and validates the shared underwater-medium packet error rate.
 *
 * Battery applications and router gateways are two levels below the network
 * module, where the shared UnderwaterRadioMedium is declared.
 */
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
    const auto payload = packet->peekData();
    if (inet::dynamicPtrCast<const AcousticNodeStatus>(payload) != nullptr)
        return AcousticMessageType::STATUS;
    if (inet::dynamicPtrCast<const AcousticNodeAlert>(payload) != nullptr)
        return AcousticMessageType::ALERT;
    throw cRuntimeError("packet %s does not contain an acoustic status or alert payload", packet->getName());
}

/**
 * A typed acoustic report carried by INET's shared radio medium.
 *
 * Each receiver owns an INET-created duplicate. The frame stores immutable
 * report identity and mutable current-hop metadata; it owns its packet chunks
 * and tags through inet::Packet.
 */
class AcousticFrame : public inet::Packet {
  public:
    std::string source, sender, nextHop;
    int sequence = 0;

    /** Creates an empty frame. The caller owns it until sending or deletion. */
    AcousticFrame(const char *name = nullptr) : inet::Packet(name) {}
    /** Copies packet contents, tags, and acoustic metadata into a receiver-owned frame. */
    AcousticFrame(const AcousticFrame& other) : inet::Packet(other), source(other.source), sender(other.sender),
        nextHop(other.nextHop), sequence(other.sequence) {}
    /** Returns an independently owned copy for OMNeT++ message duplication. */
    AcousticFrame *dup() const override { return new AcousticFrame(*this); }
};

/**
 * Parses the configured semicolon-separated next-hop map.
 *
 * @param text A map such as "a=r1;b=a".
 * @return A source-to-next-hop map owned by the caller.
 * @throws cRuntimeError when an entry is malformed or appears more than once.
 */
static std::map<std::string, std::string> parseRouteMap(const char *text) {
    std::map<std::string, std::string> routes;
    std::stringstream stream(text);
    std::string entry;
    while (std::getline(stream, entry, ';')) {
        const auto separator = entry.find('=');
        if (separator == std::string::npos || separator == 0 || separator == entry.size() - 1)
            throw cRuntimeError("malformed routeMap entry: %s", entry.c_str());
        if (!routes.emplace(entry.substr(0, separator), entry.substr(separator + 1)).second)
            throw cRuntimeError("routeMap contains duplicate source: %s", entry.substr(0, separator).c_str());
    }
    return routes;
}

/**
 * Sets the Qtenv animation name for the current acoustic hop.
 *
 * @param frame The owned frame whose name is updated in place.
 * @sideeffect Changes presentation metadata only.
 */
static void updateFrameName(AcousticFrame *frame) {
    const auto type = getAcousticMessageType(frame) == AcousticMessageType::STATUS ? "Status" : "Alert";
    const auto name = std::string(type) + " " + frame->source + "#" + std::to_string(frame->sequence) + ": " +
        frame->sender + "->" + frame->nextHop;
    frame->setName(name.c_str());
}

class BatteryAcousticApp : public cSimpleModule {
  private:
    std::string id, nextHop;
    int nextSequence = 0;
    bool alive = true;
    double packetErrorRate = 0;
    long generated = 0, forwarded = 0, queued = 0, transmitted = 0, receiverPerDropped = 0, ignored = 0;
    std::deque<AcousticFrame *> transmitQueue;
    cMessage *statusTimer = nullptr, *slotTimer = nullptr, *expiryTimer = nullptr;
    simsignal_t generatedSignal, forwardedSignal, statusGeneratedSignal, alertGeneratedSignal;
    simsignal_t statusForwardedSignal, alertForwardedSignal, queuedSignal, transmittedSignal;
    simsignal_t acousticDetectionsSignal;
    simsignal_t receiverPerDroppedSignal, phyErrorDroppedSignal, ignoredSignal, expiredSignal;

    AcousticFrame *createFrame() {
        auto *frame = new AcousticFrame;
        frame->source = id;
        frame->sender = id;
        frame->nextHop = nextHop;
        frame->sequence = nextSequence++;
        return frame;
    }

    /**
     * Takes ownership of a report until this node's next TDMA slot.
     *
     * @param frame The caller transfers ownership; this function neither sends
     *     nor duplicates it.
     * @sideeffect Adds one queue item and emits framesQueued.
     */
    void queueFrame(AcousticFrame *frame) {
        transmitQueue.push_back(frame);
        ++queued;
        emit(queuedSignal, 1L);
    }

    /** Creates and queues the periodic typed battery status report. */
    void generateStatusReport() {
        auto *frame = createFrame();
        auto payload = inet::makeShared<AcousticNodeStatus>();
        payload->setNodeId(id.c_str());
        payload->setSentAt(simTime());
        payload->setChunkLength(inet::b(20 * 8));
        payload->addTag<inet::CreationTimeTag>()->setCreationTime(simTime());
        frame->insertAtBack(payload);
        emit(statusGeneratedSignal, 1L);
        updateFrameName(frame);
        queueFrame(frame);
        ++generated;
        emit(generatedSignal, 1L);
    }

    /** Quantizes a positive listening-window result into one compact alert. */
    void generateDetectionAlert(const AcousticDetection *detection) {
        auto *frame = createFrame();

        const double nodeX = getParentModule()->par("x").doubleValue();
        const double nodeY = getParentModule()->par("y").doubleValue();
        auto *mobility = check_and_cast<inet::IMobility *>(getParentModule()->getSubmodule("mobility"));
        const double nodeZ = mobility->getCurrentPosition().z;
        const double bearingDegrees = std::fmod(detection->estimatedBearingDegrees + 360.0, 360.0);
        const double elevationRadians = detection->estimatedElevationDegrees * M_PI / 180.0;
        const double horizontalRange = detection->estimatedRangeMeters * std::cos(elevationRadians);
        const double estimatedX = nodeX + horizontalRange * std::cos(detection->estimatedBearingDegrees * M_PI / 180.0);
        const double estimatedY = nodeY + horizontalRange * std::sin(detection->estimatedBearingDegrees * M_PI / 180.0);
        const double estimatedZ = nodeZ + detection->estimatedRangeMeters * std::sin(elevationRadians);

        auto payload = inet::makeShared<AcousticNodeAlert>();
        payload->setNodeId(id[0]);
        payload->setSentAtMs((long)std::llround(simTime().dbl() * 1000));
        payload->setXMeters((int)std::lround(nodeX));
        payload->setYMeters((int)std::lround(nodeY));
        payload->setBatteryTtlSec((int)std::floor(std::max(0.0, (par("batteryLifetime") - simTime()).dbl())));
        payload->setDetectionCount(1);
        payload->setEstimatedRangeMeters((int)std::lround(detection->estimatedRangeMeters));
        payload->setObstructionXMeters((int)std::lround(estimatedX));
        payload->setObstructionYMeters((int)std::lround(estimatedY));
        payload->setObstructionZMeters((int)std::lround(estimatedZ));
        payload->setMeanDetectionTimeMs((long)std::llround(detection->detectionTime.dbl() * 1000));
        payload->setReceivedLevelDeciDb((int)std::lround(detection->receivedLevelDb * 10));
        payload->setEstimatedBearingCentiDeg((int)std::lround(bearingDegrees * 100) % 36000);
        payload->setEstimatedElevationCentiDeg((int)std::lround(detection->estimatedElevationDegrees * 100));
        // 56 existing bytes + 4-byte z + 2-byte elevation, plus 1-byte header = 63 B.
        payload->setChunkLength(inet::b(62 * 8));
        payload->addTag<inet::CreationTimeTag>()->setCreationTime(simTime());
        frame->insertAtBack(payload);

        emit(acousticDetectionsSignal, 1L);
        emit(alertGeneratedSignal, 1L);
        updateFrameName(frame);
        queueFrame(frame);
        ++generated;
        emit(generatedSignal, 1L);
    }

    /**
     * Transmits at most one queued report during this node's TDMA slot.
     *
     * INET broadcasts the frame to every radio in range. Each receiver applies
     * the shared underwater PER independently to its received copy.
     * @sideeffect Emits a transmission signal and removes one queue item.
     */
    void transmitSlot() {
        if (transmitQueue.empty())
            return;
        auto *frame = transmitQueue.front();
        transmitQueue.pop_front();
        const double transmissionDuration = frame->getDataLength().get() / par("bitrate").doubleValue();
        if (transmissionDuration > par("slotDuration").doubleValue())
            throw cRuntimeError("acoustic packet exceeds one TDMA slot at battery %s", id.c_str());
        // The scalar APSK radio preserves this packet protocol and adds its
        // configured 8-bit physical-layer header during transmission.
        frame->addTagIfAbsent<inet::PacketProtocolTag>()->setProtocol(&inet::Protocol::unknown);
        updateFrameName(frame);
        send(frame, "out");
        ++transmitted;
        emit(transmittedSignal, 1L);
    }

    /**
     * Processes one broadcast copy received from INET's radio medium.
     *
     * @param frame Ownership transfers from the radio. The shared underwater
     *     PER is applied before this battery checks whether it is the next hop.
     * @sideeffect Drops, deletes, ignores, or queues the received copy.
     */
    void receiveBroadcast(AcousticFrame *frame) {
        if (frame->hasBitError()) {
            emit(phyErrorDroppedSignal, 1L);
            delete frame;
            return;
        }
        if (packetErrorRate >= 1 || (packetErrorRate > 0 && uniform(0, 1) < packetErrorRate)) {
            ++receiverPerDropped;
            emit(receiverPerDroppedSignal, 1L);
            delete frame;
            return;
        }
        if (!alive || frame->nextHop != id) {
            ++ignored;
            emit(ignoredSignal, 1L);
            delete frame;
            return;
        }
        const auto type = getAcousticMessageType(frame);
        frame->sender = id;
        frame->nextHop = nextHop;
        updateFrameName(frame);
        queueFrame(frame);
        ++forwarded;
        emit(forwardedSignal, 1L);
        emit(type == AcousticMessageType::STATUS ? statusForwardedSignal : alertForwardedSignal, 1L);
    }

  protected:
    /**
     * Initializes local TDMA state, static routing, signals, and owned timers.
     *
     * @sideeffect Schedules generation, TDMA, and expiry events; also positions
     *     the compound battery from its physical x/y parameters for Qtenv.
     */
    void initialize() override {
        if (getParentModule()->getIndex() < 0 || getParentModule()->getIndex() >= 26)
            throw cRuntimeError("unsupported battery index: %d", getParentModule()->getIndex());
        id.assign(1, 'a' + getParentModule()->getIndex());
        updateQtenvPosition(getParentModule(), getParentModule()->par("x").doubleValue(), getParentModule()->par("y").doubleValue());
        const auto routes = parseRouteMap(par("routeMap"));
        const auto route = routes.find(id);
        if (route == routes.end())
            throw cRuntimeError("routeMap is missing battery %s", id.c_str());
        nextHop = route->second;
        packetErrorRate = getUnderwaterPacketErrorRate(this);
        if (par("bitrate").doubleValue() <= 0 || par("slotDuration").doubleValue() <= 0 || par("tdmaSlotCount").intValue() <= getParentModule()->getIndex())
            throw cRuntimeError("bitrate and slotDuration must be positive and tdmaSlotCount must cover every battery");

        generatedSignal = registerSignal("framesGenerated");
        forwardedSignal = registerSignal("framesForwarded");
        queuedSignal = registerSignal("framesQueued");
        transmittedSignal = registerSignal("framesTransmitted");
        receiverPerDroppedSignal = registerSignal("framesReceiverPerDropped");
        phyErrorDroppedSignal = registerSignal("framesPhyErrorDropped");
        ignoredSignal = registerSignal("framesIgnored");
        expiredSignal = registerSignal("batteryExpired");
        statusGeneratedSignal = registerSignal("statusPacketsGenerated");
        alertGeneratedSignal = registerSignal("alertPacketsGenerated");
        statusForwardedSignal = registerSignal("statusPacketsForwarded");
        alertForwardedSignal = registerSignal("alertPacketsForwarded");
        acousticDetectionsSignal = registerSignal("acousticDetections");
        statusTimer = new cMessage("statusPacketTimer");
        slotTimer = new cMessage("tdmaSlotTimer");
        expiryTimer = new cMessage("batteryExpiryTimer");
        scheduleAt(0, statusTimer);
        scheduleAt((getParentModule()->getIndex() + 1) * par("slotDuration").doubleValue(), slotTimer);
        scheduleAt(par("batteryLifetime"), expiryTimer);
    }

    /**
     * Dispatches owned timers and INET radio-medium delivery copies.
     *
     * @param message A self-message owned by this app or an AcousticFrame owned
     *     by the receiving radio path.
     * @sideeffect May schedule a future timer, transmit a frame, or delete/queue a copy.
     */
    void handleMessage(cMessage *message) override {
        if (message == expiryTimer) {
            alive = false;
            emit(expiredSignal, 1L);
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
            auto *detection = check_and_cast<AcousticDetection *>(message);
            if (alive)
                generateDetectionAlert(detection);
            delete detection;
        }
        else
            receiveBroadcast(check_and_cast<AcousticFrame *>(message));
    }

    /**
     * Releases all timers and frames still owned by this application.
     *
     * @sideeffect Cancels timers and deletes queued reports; no messages are sent.
     */
    void finish() override {
        cancelAndDelete(statusTimer);
        cancelAndDelete(slotTimer);
        cancelAndDelete(expiryTimer);
        while (!transmitQueue.empty()) {
            delete transmitQueue.front();
            transmitQueue.pop_front();
        }
    }

    /**
     * Refreshes the battery's Qtenv label.
     *
     * @sideeffect Updates presentation text only; simulation state is unchanged.
     */
    void refreshDisplay() const override {
        std::ostringstream text;
        text << "Battery " << id << "\n" << (alive ? "active" : "expired") << " -> " << nextHop
             << "\nqueue=" << transmitQueue.size() << " tx=" << transmitted
             << "\ngen=" << generated << " fwd=" << forwarded
             << "\nz=" << getParentModule()->par("z").doubleValue() << " m";
        getDisplayString().setTagArg("t", 0, text.str().c_str());
    }
};
Define_Module(BatteryAcousticApp);

class AcousticGatewayApp : public cSimpleModule {
  private:
    inet::UdpSocket socket;
    double packetErrorRate = 0;
    long received = 0, forwarded = 0, ignored = 0, receiverPerDropped = 0;
    simsignal_t receivedSignal, forwardedSignal, ignoredSignal, receiverPerDroppedSignal, phyErrorDroppedSignal;
    simsignal_t statusReceivedSignal, alertReceivedSignal, statusForwardedSignal, alertForwardedSignal;

  protected:
    /** Returns INET's staged-initialization count required by the UDP socket. */
    int numInitStages() const override { return inet::NUM_INIT_STAGES; }

    /**
     * Configures the UDP socket at INET's application initialization stage.
     *
     * @param stage The current INET initialization stage.
     * @sideeffect Positions the parent router during local initialization, then
     *     binds the socket and registers counters at the application stage.
     */
    void initialize(int stage) override {
        if (stage == inet::INITSTAGE_LOCAL) {
            updateQtenvPosition(getParentModule(), getParentModule()->par("acousticX").doubleValue(), getParentModule()->par("acousticY").doubleValue());
            packetErrorRate = getUnderwaterPacketErrorRate(this);
        }
        if (stage != inet::INITSTAGE_APPLICATION_LAYER)
            return;
        socket.setOutputGate(gate("socketOut"));
        socket.bind(-1);
        receivedSignal = registerSignal("framesReceived");
        forwardedSignal = registerSignal("framesForwarded");
        ignoredSignal = registerSignal("framesIgnored");
        receiverPerDroppedSignal = registerSignal("framesReceiverPerDropped");
        phyErrorDroppedSignal = registerSignal("framesPhyErrorDropped");
        statusReceivedSignal = registerSignal("statusPacketsReceived");
        alertReceivedSignal = registerSignal("alertPacketsReceived");
        statusForwardedSignal = registerSignal("statusPacketsForwarded");
        alertForwardedSignal = registerSignal("alertPacketsForwarded");
    }

    /**
     * Converts an addressed acoustic report into an INET UDP report.
     *
     * @param message An AcousticFrame from the local radio or a UDP socket message.
     * @sideeffect The gateway consumes incoming frames, may send one UDP packet,
     *     and records received, forwarded, or ignored counts.
     */
    void handleMessage(cMessage *message) override {
        if (!message->arrivedOn("acousticIn")) {
            socket.processMessage(message);
            return;
        }
        auto *frame = check_and_cast<AcousticFrame *>(message);
        if (frame->hasBitError()) {
            emit(phyErrorDroppedSignal, 1L);
            delete frame;
            return;
        }
        if (packetErrorRate >= 1 || (packetErrorRate > 0 && uniform(0, 1) < packetErrorRate)) {
            ++receiverPerDropped;
            emit(receiverPerDroppedSignal, 1L);
            delete frame;
            return;
        }
        if (frame->nextHop != getParentModule()->getName()) {
            ++ignored;
            emit(ignoredSignal, 1L);
            delete frame;
            return;
        }
        ++received;
        emit(receivedSignal, 1L);
        const auto type = getAcousticMessageType(frame);
        const auto isStatus = type == AcousticMessageType::STATUS;
        emit(isStatus ? statusReceivedSignal : alertReceivedSignal, 1L);
        const auto name = std::string(isStatus ? "Status-" : "Alert-") + frame->source + "#" + std::to_string(frame->sequence);
        auto *packet = new inet::Packet(name.c_str());
        packet->insertAtBack(frame->peekData());
        socket.sendTo(packet, inet::L3AddressResolver().resolve(par("destination")), par("destPort"));
        ++forwarded;
        emit(forwardedSignal, 1L);
        emit(isStatus ? statusForwardedSignal : alertForwardedSignal, 1L);
        delete frame;
    }

    /**
     * Refreshes the gateway's Qtenv label.
     *
     * @sideeffect Updates presentation text only; simulation state is unchanged.
     */
    void refreshDisplay() const override {
        std::ostringstream text;
        text << "Acoustic gateway\nrx=" << received << " udp=" << forwarded << "\nignored=" << ignored
             << "\nz=" << getParentModule()->par("acousticZ").doubleValue() << " m";
        getDisplayString().setTagArg("t", 0, text.str().c_str());
    }
};
Define_Module(AcousticGatewayApp);
