#include <deque>
#include <map>
#include <sstream>
#include <string>

#include <omnetpp.h>
#include "inet/common/InitStages.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/TimeTag_m.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/ByteCountChunk.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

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
 * A 20-byte status report carried by INET's shared radio medium.
 *
 * Each receiver owns an INET-created duplicate. The frame stores immutable
 * report identity and mutable current-hop metadata; it owns its packet chunks
 * and tags through inet::Packet.
 */
class AcousticFrame : public inet::Packet {
  public:
    std::string source, sender, nextHop;
    int sequence = 0;
    simtime_t created;

    /** Creates an empty frame. The caller owns it until sending or deletion. */
    AcousticFrame(const char *name = nullptr) : inet::Packet(name) {}
    /** Copies packet contents, tags, and acoustic metadata into a receiver-owned frame. */
    AcousticFrame(const AcousticFrame& other) : inet::Packet(other), source(other.source), sender(other.sender),
        nextHop(other.nextHop), sequence(other.sequence), created(other.created) {}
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
    const auto name = "Report " + frame->source + "#" + std::to_string(frame->sequence) + ": " +
        frame->sender + "->" + frame->nextHop;
    frame->setName(name.c_str());
}

class BatteryAcousticApp : public cSimpleModule {
  private:
    std::string id, nextHop;
    int nextSequence = 0;
    bool alive = true;
    long generated = 0, forwarded = 0, queued = 0, transmitted = 0, perDropped = 0, ignored = 0;
    std::deque<AcousticFrame *> transmitQueue;
    cMessage *reportTimer = nullptr, *slotTimer = nullptr, *expiryTimer = nullptr;
    simsignal_t generatedSignal, forwardedSignal, queuedSignal, transmittedSignal, perDroppedSignal, ignoredSignal, expiredSignal;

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

    /**
     * Generates one local status report and queues it for local TDMA.
     *
     * @sideeffect Allocates and transfers a 20-byte AcousticFrame to the local
     *     queue, increments the sequence number, and emits framesGenerated.
     */
    void generateReport() {
        auto *frame = new AcousticFrame;
        frame->source = id;
        frame->sender = id;
        frame->nextHop = nextHop;
        frame->sequence = nextSequence++;
        frame->created = simTime();
        frame->insertAtBack(inet::makeShared<inet::ByteCountChunk>(inet::B(par("statusReportLength").intValue())));
        updateFrameName(frame);
        queueFrame(frame);
        ++generated;
        emit(generatedSignal, 1L);
    }

    /**
     * Transmits at most one queued report during this node's TDMA slot.
     *
     * The battery applies its configured sender PER before giving ownership to
     * GenericUnitDiskRadio. INET then broadcasts it to every radio in range.
     * @sideeffect Emits a PER-drop or transmission signal and removes one queue item.
     */
    void transmitSlot() {
        if (transmitQueue.empty())
            return;
        auto *frame = transmitQueue.front();
        transmitQueue.pop_front();
        if (uniform(0, 1) < par("senderPacketErrorRate").doubleValue()) {
            ++perDropped;
            emit(perDroppedSignal, 1L);
            delete frame;
            return;
        }
        const double transmissionDuration = par("statusReportLength").intValue() * 8 / par("bitrate").doubleValue();
        if (transmissionDuration > par("slotDuration").doubleValue())
            throw cRuntimeError("status report exceeds one TDMA slot at battery %s", id.c_str());
        // GenericUnitDiskRadio preserves this payload protocol while adding and
        // removing its generic physical-layer header.
        frame->addTagIfAbsent<inet::PacketProtocolTag>()->setProtocol(&inet::Protocol::unknown);
        updateFrameName(frame);
        send(frame, "out");
        ++transmitted;
        emit(transmittedSignal, 1L);
    }

    /**
     * Processes one broadcast copy received from INET's radio medium.
     *
     * @param frame Ownership transfers from the radio. Only a live battery
     *     named by nextHop queues it for forwarding in its own TDMA slot.
     * @sideeffect Deletes unaddressed copies or updates and queues a forwarding copy.
     */
    void receiveBroadcast(AcousticFrame *frame) {
        if (!alive || frame->nextHop != id) {
            ++ignored;
            emit(ignoredSignal, 1L);
            delete frame;
            return;
        }
        frame->sender = id;
        frame->nextHop = nextHop;
        updateFrameName(frame);
        queueFrame(frame);
        ++forwarded;
        emit(forwardedSignal, 1L);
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
        if (par("senderPacketErrorRate").doubleValue() < 0 || par("senderPacketErrorRate").doubleValue() > 1)
            throw cRuntimeError("senderPacketErrorRate must be in [0, 1]");
        if (par("bitrate").doubleValue() <= 0 || par("slotDuration").doubleValue() <= 0 || par("tdmaSlotCount").intValue() <= getParentModule()->getIndex())
            throw cRuntimeError("bitrate and slotDuration must be positive and tdmaSlotCount must cover every battery");

        generatedSignal = registerSignal("framesGenerated");
        forwardedSignal = registerSignal("framesForwarded");
        queuedSignal = registerSignal("framesQueued");
        transmittedSignal = registerSignal("framesTransmitted");
        perDroppedSignal = registerSignal("framesPerDropped");
        ignoredSignal = registerSignal("framesIgnored");
        expiredSignal = registerSignal("batteryExpired");
        reportTimer = new cMessage("statusReportTimer");
        slotTimer = new cMessage("tdmaSlotTimer");
        expiryTimer = new cMessage("batteryExpiryTimer");
        scheduleAt(0, reportTimer);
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
        else if (message == reportTimer) {
            if (alive) {
                generateReport();
                scheduleAt(simTime() + par("reportInterval"), reportTimer);
            }
        }
        else if (message == slotTimer) {
            if (alive)
                transmitSlot();
            scheduleAt(simTime() + par("tdmaSlotCount").intValue() * par("slotDuration").doubleValue(), slotTimer);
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
        cancelAndDelete(reportTimer);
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
             << "\ngen=" << generated << " fwd=" << forwarded;
        getDisplayString().setTagArg("t", 0, text.str().c_str());
    }
};
Define_Module(BatteryAcousticApp);

class AcousticGatewayApp : public cSimpleModule {
  private:
    inet::UdpSocket socket;
    long received = 0, forwarded = 0, ignored = 0;
    simsignal_t receivedSignal, forwardedSignal, ignoredSignal;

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
        if (stage == inet::INITSTAGE_LOCAL)
            updateQtenvPosition(getParentModule(), getParentModule()->par("acousticX").doubleValue(), getParentModule()->par("acousticY").doubleValue());
        if (stage != inet::INITSTAGE_APPLICATION_LAYER)
            return;
        socket.setOutputGate(gate("socketOut"));
        socket.bind(-1);
        receivedSignal = registerSignal("framesReceived");
        forwardedSignal = registerSignal("framesForwarded");
        ignoredSignal = registerSignal("framesIgnored");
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
        if (frame->nextHop != getParentModule()->getName()) {
            ++ignored;
            emit(ignoredSignal, 1L);
            delete frame;
            return;
        }
        ++received;
        emit(receivedSignal, 1L);
        const auto name = "StatusReport-" + frame->source + "#" + std::to_string(frame->sequence);
        auto *packet = new inet::Packet(name.c_str());
        auto payload = inet::makeShared<inet::ByteCountChunk>(frame->getTotalLength());
        payload->addTag<inet::CreationTimeTag>()->setCreationTime(frame->created);
        packet->insertAtBack(payload);
        socket.sendTo(packet, inet::L3AddressResolver().resolve(par("destination")), par("destPort"));
        ++forwarded;
        emit(forwardedSignal, 1L);
        delete frame;
    }

    /**
     * Refreshes the gateway's Qtenv label.
     *
     * @sideeffect Updates presentation text only; simulation state is unchanged.
     */
    void refreshDisplay() const override {
        std::ostringstream text;
        text << "Acoustic gateway\nrx=" << received << " udp=" << forwarded << "\nignored=" << ignored;
        getDisplayString().setTagArg("t", 0, text.str().c_str());
    }
};
Define_Module(AcousticGatewayApp);
