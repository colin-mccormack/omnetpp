#include <cmath>
#include <deque>
#include <map>
#include <sstream>
#include <vector>

#include <omnetpp.h>
#include "inet/common/TimeTag_m.h"
#include "inet/common/InitStages.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/ByteCountChunk.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

using namespace omnetpp;

// A status report while it travels over the custom acoustic network. The
// gateway converts it into an INET packet before it enters Ethernet.
class AcousticFrame : public cPacket
{
  public:
    std::string source;
    std::string sender;
    std::string nextHop;
    int sequence = 0;
    simtime_t created;
    double senderPacketErrorRate = 0;

    AcousticFrame(const char *name = nullptr) : cPacket(name) {}
    AcousticFrame(const AcousticFrame& other) : cPacket(other), source(other.source), sender(other.sender),
        nextHop(other.nextHop), sequence(other.sequence), created(other.created),
        senderPacketErrorRate(other.senderPacketErrorRate) {}
    AcousticFrame *dup() const override { return new AcousticFrame(*this); }
};

static std::map<std::string, std::string> parseRouteMap(const char *text)
{
    std::map<std::string, std::string> routeMap;
    std::stringstream entries(text);
    std::string entry;
    while (std::getline(entries, entry, ';')) {
        auto separator = entry.find('=');
        if (separator != std::string::npos)
            routeMap[entry.substr(0, separator)] = entry.substr(separator + 1);
    }
    return routeMap;
}

class BatteryAcousticNode : public cSimpleModule
{
  private:
    std::string id;
    std::string nextHop;
    int nextSequence = 0;
    bool alive = true;
    cMessage *reportTimer = nullptr;
    cMessage *expiryTimer = nullptr;
    simsignal_t framesGeneratedSignal;
    simsignal_t framesForwardedSignal;
    simsignal_t batteryExpiredSignal;

    void sendStatusReport()
    {
        auto *frame = new AcousticFrame("StatusReport");
        frame->source = id;
        frame->sender = id;
        frame->nextHop = nextHop;
        frame->sequence = nextSequence++;
        frame->created = simTime();
        frame->senderPacketErrorRate = par("senderPacketErrorRate");
        frame->setByteLength(par("statusReportLength"));
        send(frame, "out");
        emit(framesGeneratedSignal, 1L);
    }

  protected:
    void initialize() override
    {
        id.assign(1, 'a' + getIndex());
        auto routeMap = parseRouteMap(par("routeMap"));
        if (!routeMap.count(id))
            throw cRuntimeError("routeMap is missing battery %s", id.c_str());
        nextHop = routeMap.at(id);

        double packetErrorRate = par("senderPacketErrorRate");
        if (packetErrorRate < 0 || packetErrorRate > 1)
            throw cRuntimeError("senderPacketErrorRate must be in [0, 1]");

        framesGeneratedSignal = registerSignal("framesGenerated");
        framesForwardedSignal = registerSignal("framesForwarded");
        batteryExpiredSignal = registerSignal("batteryExpired");
        reportTimer = new cMessage("statusReportTimer");
        expiryTimer = new cMessage("batteryExpiryTimer");
        scheduleAt(0, reportTimer);
        scheduleAt(par("batteryLifetime"), expiryTimer);
    }

    void handleMessage(cMessage *message) override
    {
        if (message == expiryTimer) {
            alive = false;
            emit(batteryExpiredSignal, 1L);
        }
        else if (message == reportTimer) {
            if (alive) {
                sendStatusReport();
                scheduleAt(simTime() + par("reportInterval"), reportTimer);
            }
        }
        else {
            auto *frame = check_and_cast<AcousticFrame *>(message);
            if (!alive) {
                delete frame;
                return;
            }
            frame->sender = id;
            frame->nextHop = nextHop;
            frame->senderPacketErrorRate = par("senderPacketErrorRate");
            send(frame, "out");
            emit(framesForwardedSignal, 1L);
        }
    }

    void finish() override
    {
        cancelAndDelete(reportTimer);
        cancelAndDelete(expiryTimer);
    }
};
Define_Module(BatteryAcousticNode);

class AcousticChannel : public cSimpleModule
{
  private:
    cMessage *slotTimer = nullptr;
    int currentSender = 0;
    std::vector<std::deque<AcousticFrame *>> queues;
    simsignal_t framesQueuedSignal;
    simsignal_t framesTransmittedSignal;
    simsignal_t framesPerDroppedSignal;

    int gatewayIndex(const std::string& routerName) const
    {
        if (routerName == "r1") return 0;
        if (routerName == "r2") return 1;
        if (routerName == "r3") return 2;
        throw cRuntimeError("unknown router in route map: %s", routerName.c_str());
    }

    double hopDistance(int sourceIndex, const std::string& destination) const
    {
        auto *source = gate("fromBattery", sourceIndex)->getPreviousGate()->getOwnerModule();
        double sourceX = source->par("x").doubleValue();
        double sourceY = source->par("y").doubleValue();

        if (destination.size() == 1) {
            int destinationIndex = destination[0] - 'a';
            auto *target = gate("toBattery", destinationIndex)->getNextGate()->getOwnerModule();
            return std::hypot(sourceX - target->par("x").doubleValue(), sourceY - target->par("y").doubleValue());
        }

        auto *target = getParentModule()->getSubmodule(destination.c_str());
        return std::hypot(sourceX - target->par("acousticX").doubleValue(), sourceY - target->par("acousticY").doubleValue());
    }

    void transmitOneFrame()
    {
        if (queues[currentSender].empty())
            return;

        auto *frame = queues[currentSender].front();
        queues[currentSender].pop_front();
        if (uniform(0, 1) < frame->senderPacketErrorRate) {
            emit(framesPerDroppedSignal, 1L);
            delete frame;
            return;
        }

        double transmissionTime = frame->getByteLength() * 8 / par("bitrate").doubleValue();
        if (transmissionTime > par("slotDuration").doubleValue())
            throw cRuntimeError("status report exceeds one TDMA slot");

        double distance = hopDistance(currentSender, frame->nextHop);
        if (distance > par("range").doubleValue())
            throw cRuntimeError("configured acoustic hop exceeds range");

        double deliveryDelay = transmissionTime + distance / par("propagationSpeed").doubleValue();
        if (frame->nextHop.size() == 1)
            sendDelayed(frame, deliveryDelay, "toBattery", frame->nextHop[0] - 'a');
        else
            sendDelayed(frame, deliveryDelay, "toGateway", gatewayIndex(frame->nextHop));
        emit(framesTransmittedSignal, 1L);
    }

  protected:
    void initialize() override
    {
        if (par("bitrate").doubleValue() <= 0 || par("slotDuration").doubleValue() <= 0 || par("propagationSpeed").doubleValue() <= 0)
            throw cRuntimeError("bitrate, slotDuration, and propagationSpeed must be positive");

        queues.resize(gateSize("fromBattery"));
        framesQueuedSignal = registerSignal("framesQueued");
        framesTransmittedSignal = registerSignal("framesTransmitted");
        framesPerDroppedSignal = registerSignal("framesPerDropped");
        slotTimer = new cMessage("tdmaSlotTimer");
        scheduleAt(par("slotDuration"), slotTimer);
    }

    void handleMessage(cMessage *message) override
    {
        if (message == slotTimer) {
            transmitOneFrame();
            currentSender = (currentSender + 1) % queues.size();
            scheduleAt(simTime() + par("slotDuration"), slotTimer);
            return;
        }

        int sourceIndex = message->getArrivalGate()->getIndex();
        queues[sourceIndex].push_back(check_and_cast<AcousticFrame *>(message));
        emit(framesQueuedSignal, 1L);
    }

    void finish() override
    {
        cancelAndDelete(slotTimer);
        for (auto& queue : queues)
            while (!queue.empty()) {
                delete queue.front();
                queue.pop_front();
            }
    }
};
Define_Module(AcousticChannel);

class AcousticGatewayApp : public cSimpleModule
{
  private:
    inet::UdpSocket socket;
    simsignal_t framesReceivedSignal;
    simsignal_t framesForwardedSignal;

  protected:
    int numInitStages() const override { return inet::NUM_INIT_STAGES; }

    void initialize(int stage) override
    {
        if (stage != inet::INITSTAGE_APPLICATION_LAYER)
            return;
        socket.setOutputGate(gate("socketOut"));
        socket.bind(-1);
        framesReceivedSignal = registerSignal("framesReceived");
        framesForwardedSignal = registerSignal("framesForwarded");
    }

    void handleMessage(cMessage *message) override
    {
        if (!message->arrivedOn("acousticIn")) {
            socket.processMessage(message);
            return;
        }

        auto *frame = check_and_cast<AcousticFrame *>(message);
        emit(framesReceivedSignal, 1L);
        auto *packet = new inet::Packet((std::string("StatusReport-") + frame->source).c_str());
        auto payload = inet::makeShared<inet::ByteCountChunk>(inet::B(frame->getByteLength()));
        payload->addTag<inet::CreationTimeTag>()->setCreationTime(frame->created);
        packet->insertAtBack(payload);
        socket.sendTo(packet, inet::L3AddressResolver().resolve(par("destination")), par("destPort"));
        emit(framesForwardedSignal, 1L);
        delete frame;
    }
};
Define_Module(AcousticGatewayApp);
