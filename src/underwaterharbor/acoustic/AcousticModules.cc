#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <omnetpp.h>
#include "inet/common/InitStages.h"
#include "inet/common/TimeTag_m.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/ByteCountChunk.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

using namespace omnetpp;

/** A status report broadcast through the water medium. Receivers own duplicated copies. */
class AcousticFrame : public cPacket {
  public:
    std::string source, sender, nextHop;
    int sequence = 0;
    simtime_t created, transmissionDuration;

    /** Creates an empty report frame. */
    AcousticFrame(const char *name = nullptr) : cPacket(name) {}
    /** Copies report metadata for medium broadcast delivery. */
    AcousticFrame(const AcousticFrame& other) : cPacket(other), source(other.source), sender(other.sender),
        nextHop(other.nextHop), sequence(other.sequence), created(other.created),
        transmissionDuration(other.transmissionDuration) {}
    /** Returns an independently owned receiver copy. */
    AcousticFrame *dup() const override { return new AcousticFrame(*this); }
};

/** Parses a complete semicolon-separated map such as "a=r1;b=a". */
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

/** Sets the Qtenv-visible active hop on a report frame. */
static void updateFrameName(AcousticFrame *frame) {
    const auto name = "Report " + frame->source + "#" + std::to_string(frame->sequence) + ": " +
        frame->sender + "->" + frame->nextHop;
    frame->setName(name.c_str());
}

class BatteryAcousticNode : public cSimpleModule {
  private:
    std::string id, nextHop;
    int nextSequence = 0;
    bool alive = true;
    long generated = 0, forwarded = 0, queued = 0, transmitted = 0, perDropped = 0, ignored = 0;
    std::deque<AcousticFrame *> transmitQueue;
    cMessage *reportTimer = nullptr, *slotTimer = nullptr, *expiryTimer = nullptr;
    simsignal_t generatedSignal, forwardedSignal, queuedSignal, transmittedSignal, perDroppedSignal, ignoredSignal, expiredSignal;

    /** Takes ownership of a report until this battery's next TDMA slot. */
    void queueFrame(AcousticFrame *frame) {
        transmitQueue.push_back(frame);
        ++queued;
        emit(queuedSignal, 1L);
    }

    /** Generates one local report and places it in the local TDMA queue. */
    void generateReport() {
        auto *frame = new AcousticFrame;
        frame->source = id;
        frame->sender = id;
        frame->nextHop = nextHop;
        frame->sequence = nextSequence++;
        frame->created = simTime();
        frame->setByteLength(par("statusReportLength"));
        updateFrameName(frame);
        queueFrame(frame);
        ++generated;
        emit(generatedSignal, 1L);
    }

    /** Transmits no more than one local queued report during this battery's slot. */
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
        frame->transmissionDuration = frame->getByteLength() * 8 / par("bitrate").doubleValue();
        if (frame->transmissionDuration > par("slotDuration"))
            throw cRuntimeError("status report exceeds one TDMA slot at battery %s", id.c_str());
        updateFrameName(frame);
        send(frame, "out");
        ++transmitted;
        emit(transmittedSignal, 1L);
    }

    /** Forwards only a live battery's intended broadcast copy; deletes all others. */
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
    /** Initializes local scheduling, routing, timer ownership, and input validation. */
    void initialize() override {
        if (getIndex() < 0 || getIndex() >= 26)
            throw cRuntimeError("unsupported battery index: %d", getIndex());
        id.assign(1, 'a' + getIndex());
        const auto routes = parseRouteMap(par("routeMap"));
        const auto route = routes.find(id);
        if (route == routes.end())
            throw cRuntimeError("routeMap is missing battery %s", id.c_str());
        nextHop = route->second;
        if (par("senderPacketErrorRate").doubleValue() < 0 || par("senderPacketErrorRate").doubleValue() > 1)
            throw cRuntimeError("senderPacketErrorRate must be in [0, 1]");
        if (par("bitrate").doubleValue() <= 0 || par("slotDuration").doubleValue() <= 0 || par("tdmaSlotCount").intValue() <= getIndex())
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
        scheduleAt((getIndex() + 1) * par("slotDuration").doubleValue(), slotTimer);
        scheduleAt(par("batteryLifetime"), expiryTimer);
    }

    /** Handles local report generation, local TDMA, expiry, and medium copies. */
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

    /** Releases timers and locally queued reports still owned by this battery. */
    void finish() override {
        cancelAndDelete(reportTimer);
        cancelAndDelete(slotTimer);
        cancelAndDelete(expiryTimer);
        while (!transmitQueue.empty()) {
            delete transmitQueue.front();
            transmitQueue.pop_front();
        }
    }

    /** Updates the Qtenv label without modifying simulation state. */
    void refreshDisplay() const override {
        std::ostringstream text;
        text << "Battery " << id << "\n" << (alive ? "active" : "expired") << " -> " << nextHop
             << "\nqueue=" << transmitQueue.size() << " tx=" << transmitted
             << "\ngen=" << generated << " fwd=" << forwarded;
        getDisplayString().setTagArg("t", 0, text.str().c_str());
    }
};
Define_Module(BatteryAcousticNode);

class AcousticMedium : public cSimpleModule {
  private:
    long broadcasts = 0, copies = 0, ignoredCopies = 0;
    simsignal_t broadcastsSignal, copiesSignal, ignoredCopiesSignal;

    /** Returns the gateway names in toGateway gate order. */
    static const std::vector<std::string>& gateways() {
        static const std::vector<std::string> names = {"r1", "r2", "r3"};
        return names;
    }

    /** Converts a battery gate index to its static route-map identifier. */
    std::string batteryId(int index) const {
        if (index < 0 || index >= gateSize("fromBattery") || index >= 26)
            throw cRuntimeError("unsupported battery index: %d", index);
        return std::string(1, static_cast<char>('a' + index));
    }

    /** Returns a connected battery module and rejects an incomplete topology. */
    cModule *battery(int index) const {
        auto *previous = gate("fromBattery", index)->getPreviousGate();
        if (previous == nullptr)
            throw cRuntimeError("fromBattery[%d] is unconnected", index);
        return previous->getOwnerModule();
    }

    /** Returns a configured backbone gateway module. */
    cModule *gateway(const std::string& name) const {
        if (std::find(gateways().begin(), gateways().end(), name) == gateways().end())
            throw cRuntimeError("unknown acoustic gateway in routeMap: %s", name.c_str());
        auto *module = getParentModule()->getSubmodule(name.c_str());
        if (module == nullptr)
            throw cRuntimeError("acoustic gateway module is missing: %s", name.c_str());
        return module;
    }

    /** Returns the toGateway index corresponding to a configured gateway. */
    int gatewayIndex(const std::string& name) const {
        const auto iterator = std::find(gateways().begin(), gateways().end(), name);
        if (iterator == gateways().end())
            throw cRuntimeError("unknown acoustic gateway in routeMap: %s", name.c_str());
        return iterator - gateways().begin();
    }

    /** Computes the Euclidean water-path distance from a source battery to a named receiver. */
    double distance(int source, const std::string& targetName) const {
        auto *sourceModule = battery(source);
        const double x = sourceModule->par("x").doubleValue();
        const double y = sourceModule->par("y").doubleValue();
        cModule *target = targetName.size() == 1 && targetName[0] >= 'a' && targetName[0] < 'a' + gateSize("toBattery")
            ? battery(targetName[0] - 'a') : gateway(targetName);
        const char *xParameter = target->hasPar("x") ? "x" : "acousticX";
        const char *yParameter = target->hasPar("y") ? "y" : "acousticY";
        return std::hypot(x - target->par(xParameter).doubleValue(), y - target->par(yParameter).doubleValue());
    }

    /** Uses Dijkstra's algorithm to find the minimum range-valid route distance to a gateway. */
    double shortestGatewayDistance(int source) const {
        const int batteries = gateSize("fromBattery");
        const int nodes = batteries + gateways().size();
        std::vector<double> costs(nodes, std::numeric_limits<double>::infinity());
        std::vector<bool> visited(nodes, false);
        costs[source] = 0;
        for (int step = 0; step < nodes; ++step) {
            int current = -1;
            for (int candidate = 0; candidate < nodes; ++candidate)
                if (!visited[candidate] && (current == -1 || costs[candidate] < costs[current]))
                    current = candidate;
            if (current == -1 || !std::isfinite(costs[current]))
                break;
            if (current >= batteries)
                return costs[current];
            visited[current] = true;
            for (int target = 0; target < nodes; ++target) {
                if (target == current || visited[target])
                    continue;
                const std::string name = target < batteries ? batteryId(target) : gateways()[target - batteries];
                const double hop = distance(current, name);
                if (hop <= par("range").doubleValue() && costs[current] + hop < costs[target])
                    costs[target] = costs[current] + hop;
            }
        }
        return std::numeric_limits<double>::infinity();
    }

    /** Validates that all static routes are shared, complete, valid, loop-free, and shortest. */
    void validateRoutes() const {
        const int batteryCount = gateSize("fromBattery");
        const auto routes = parseRouteMap(battery(0)->par("routeMap").stringValue());
        if (routes.size() != static_cast<size_t>(batteryCount))
            throw cRuntimeError("routeMap must contain exactly one route for each battery");
        for (int index = 0; index < batteryCount; ++index)
            if (parseRouteMap(battery(index)->par("routeMap").stringValue()) != routes)
                throw cRuntimeError("all batteries must use the same routeMap");

        for (int source = 0; source < batteryCount; ++source) {
            const auto sourceName = batteryId(source);
            std::string current = sourceName;
            std::vector<bool> visited(batteryCount, false);
            double configured = 0;
            while (true) {
                if (current.size() != 1 || current[0] < 'a' || current[0] >= 'a' + batteryCount)
                    throw cRuntimeError("routeMap has an unknown battery source: %s", current.c_str());
                const int index = current[0] - 'a';
                if (visited[index])
                    throw cRuntimeError("routeMap contains a loop for battery %s", sourceName.c_str());
                visited[index] = true;
                const auto route = routes.find(current);
                if (route == routes.end())
                    throw cRuntimeError("routeMap is missing relay route for battery %s", current.c_str());
                const auto& next = route->second;
                const bool batteryDestination = next.size() == 1 && next[0] >= 'a' && next[0] < 'a' + batteryCount;
                const bool gatewayDestination = std::find(gateways().begin(), gateways().end(), next) != gateways().end();
                if (!batteryDestination && !gatewayDestination)
                    throw cRuntimeError("routeMap has an unknown destination %s for battery %s", next.c_str(), current.c_str());
                const double hop = distance(index, next);
                if (hop > par("range").doubleValue())
                    throw cRuntimeError("routeMap hop %s->%s is %.9g m, exceeding the %.9g m range", current.c_str(), next.c_str(), hop, par("range").doubleValue());
                configured += hop;
                if (gatewayDestination)
                    break;
                current = next;
            }
            const double shortest = shortestGatewayDistance(source);
            if (!std::isfinite(shortest))
                throw cRuntimeError("battery %s has no range-valid route to an acoustic gateway", sourceName.c_str());
            if (configured > shortest + 1e-9)
                throw cRuntimeError("routeMap path for battery %s is %.9g m; shortest gateway path is %.9g m", sourceName.c_str(), configured, shortest);
        }
    }

    /** Broadcasts delayed report copies to every in-range battery and gateway, then deletes the source frame. */
    void broadcast(int source, AcousticFrame *frame) {
        const double range = par("range").doubleValue();
        const double speed = par("propagationSpeed").doubleValue();
        ++broadcasts;
        emit(broadcastsSignal, 1L);
        for (int receiver = 0; receiver < gateSize("toBattery"); ++receiver) {
            if (receiver == source || distance(source, batteryId(receiver)) > range)
                continue;
            const bool ignored = frame->nextHop != batteryId(receiver);
            sendDelayed(frame->dup(), frame->transmissionDuration + distance(source, batteryId(receiver)) / speed, "toBattery", receiver);
            ++copies;
            emit(copiesSignal, 1L);
            if (ignored) {
                ++ignoredCopies;
                emit(ignoredCopiesSignal, 1L);
            }
        }
        for (const auto& name : gateways()) {
            if (distance(source, name) > range)
                continue;
            const bool ignored = frame->nextHop != name;
            sendDelayed(frame->dup(), frame->transmissionDuration + distance(source, name) / speed, "toGateway", gatewayIndex(name));
            ++copies;
            emit(copiesSignal, 1L);
            if (ignored) {
                ++ignoredCopies;
                emit(ignoredCopiesSignal, 1L);
            }
        }
        delete frame;
    }

  protected:
    /** Validates water parameters and the static routing graph before the first event. */
    void initialize() override {
        if (par("range").doubleValue() <= 0 || par("propagationSpeed").doubleValue() <= 0)
            throw cRuntimeError("range and propagationSpeed must be positive");
        if (gateSize("fromBattery") == 0)
            throw cRuntimeError("AcousticMedium requires at least one battery");
        validateRoutes();
        broadcastsSignal = registerSignal("framesBroadcast");
        copiesSignal = registerSignal("receiverCopies");
        ignoredCopiesSignal = registerSignal("receiverCopiesIgnored");
    }

    /** Turns one battery transmission into in-range water-medium broadcast copies. */
    void handleMessage(cMessage *message) override {
        broadcast(message->getArrivalGate()->getIndex(), check_and_cast<AcousticFrame *>(message));
    }

    /** Displays water-medium broadcast activity in Qtenv. */
    void refreshDisplay() const override {
        std::ostringstream text;
        text << "Water acoustic medium\nbroadcast=" << broadcasts << " copies=" << copies
             << "\nignored copies=" << ignoredCopies;
        getDisplayString().setTagArg("t", 0, text.str().c_str());
    }
};
Define_Module(AcousticMedium);

class AcousticGatewayApp : public cSimpleModule {
  private:
    inet::UdpSocket socket;
    long received = 0, forwarded = 0, ignored = 0;
    simsignal_t receivedSignal, forwardedSignal, ignoredSignal;

  protected:
    /** Returns INET's staged-initialization count required by the UDP socket. */
    int numInitStages() const override { return inet::NUM_INIT_STAGES; }

    /** Configures the UDP socket after INET's application layer becomes available. */
    void initialize(int stage) override {
        if (stage != inet::INITSTAGE_APPLICATION_LAYER)
            return;
        socket.setOutputGate(gate("socketOut"));
        socket.bind(-1);
        receivedSignal = registerSignal("framesReceived");
        forwardedSignal = registerSignal("framesForwarded");
        ignoredSignal = registerSignal("framesIgnored");
    }

    /** Accepts only copies addressed to its router and converts them to UDP reports. */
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
        auto payload = inet::makeShared<inet::ByteCountChunk>(inet::B(frame->getByteLength()));
        payload->addTag<inet::CreationTimeTag>()->setCreationTime(frame->created);
        packet->insertAtBack(payload);
        socket.sendTo(packet, inet::L3AddressResolver().resolve(par("destination")), par("destPort"));
        ++forwarded;
        emit(forwardedSignal, 1L);
        delete frame;
    }

    /** Displays accepted, forwarded, and ignored water-medium copies in Qtenv. */
    void refreshDisplay() const override {
        std::ostringstream text;
        text << "Acoustic gateway\nrx=" << received << " udp=" << forwarded << "\nignored=" << ignored;
        getDisplayString().setTagArg("t", 0, text.str().c_str());
    }
};
Define_Module(AcousticGatewayApp);
