#include <omnetpp.h>
#include <string>

#include "inet/common/InitStages.h"
#include "inet/common/ModuleRefByPar.h"
#include "inet/common/SimpleModule.h"
#include "inet/networklayer/contract/INetfilter.h"
#include "../packets/AcousticHopHistory.h"
#include "../packets/AcousticNodeStatus_m.h"
#include "../../underwaterharbour/packets/AcousticNodeAlert_m.h"

using namespace omnetpp;

class PacketHopHistoryHook : public inet::SimpleModule, public inet::NetfilterBase::HookBase
{
  private:
    // INET IPv4 module that calls this hook as packets enter and leave routing.
    inet::ModuleRefByPar<inet::INetfilter> networkProtocol;

    // Name the two events so receive and send timestamp handling stays explicit.
    enum class HopEvent { RECEIVED, SENT };

    // Append this router's receive time before IPv4 decides what to do with a report.
    inet::INetfilter::IHook::Result recordReceive(inet::Packet *packet)
    {
        updatePacketHistory(packet, HopEvent::RECEIVED);
        return inet::INetfilter::IHook::ACCEPT;
    }

    // Close this router's open hop when IPv4 hands the report to its outgoing interface.
    inet::INetfilter::IHook::Result recordSend(inet::Packet *packet)
    {
        updatePacketHistory(packet, HopEvent::SENT);
        return inet::INetfilter::IHook::ACCEPT;
    }

    // Update a typed report chunk without changing its modeled data length.
    template <typename Payload>
    void updatePayloadHistory(inet::Packet *packet, HopEvent event, inet::b payloadLength)
    {
        if (payloadLength > packet->getDataLength() || !packet->hasAtBack<Payload>(payloadLength))
            return; // This packet is not in the expected report format.

        // hopHistory is FieldsChunk metadata; removing/reinserting preserves chunk length.
        auto payload = packet->removeAtBack<Payload>(payloadLength);
        std::string history = payload->getHopHistory();
        if (event == HopEvent::RECEIVED)
            acoustichops::appendOpenHop(history, getParentModule()->getName(), simTime());
        else if (!history.empty())
            acoustichops::closeOpenHop(history, simTime());
        payload->setHopHistory(history.c_str());
        packet->insertAtBack(payload);
    }

    // Choose the shared status or alert chunk based on its established packet name.
    void updatePacketHistory(inet::Packet *packet, HopEvent event)
    {
        const std::string packetName = packet->getName();
        if (packetName.rfind("Status-", 0) == 0)
            updatePayloadHistory<AcousticNodeStatus>(packet, event, inet::B(20));
        else if (packetName.rfind("Status60-", 0) == 0)
            updatePayloadHistory<AcousticNodeStatus>(packet, event, inet::B(60));
        else if (packetName.rfind("Status180-", 0) == 0)
            updatePayloadHistory<AcousticNodeStatus>(packet, event, inet::B(180));
        else if (packetName.rfind("Alert-", 0) == 0)
            updatePayloadHistory<AcousticNodeAlert>(packet, event, inet::B(64));
    }

  protected:
    // INET initializes hook modules at the same stages as the network stack.
    int numInitStages() const override { return inet::NUM_INIT_STAGES; }

    // Register with IPv4 once its network-layer stage is being initialized.
    void initialize(int stage) override
    {
        inet::SimpleModule::initialize(stage);
        if (stage == inet::INITSTAGE_NETWORK_LAYER) {
            networkProtocol.reference(this, "networkProtocolModule", true);
            networkProtocol->registerHook(0, this);
        }
    }

    // This module observes IPv4 hooks and does not process scheduled messages.
    void handleMessage(cMessage *) override
    {
        throw cRuntimeError("PacketHopHistoryHook does not receive messages");
    }

  public:
    // Record the time this router receives a forwarded report.
    Result datagramPreRoutingHook(inet::Packet *packet) override { return recordReceive(packet); }

    // Leave INET's forwarding decision unchanged.
    Result datagramForwardHook(inet::Packet *) override { return inet::INetfilter::IHook::ACCEPT; }

    // Record the time this router hands a report to its outgoing interface.
    Result datagramPostRoutingHook(inet::Packet *packet) override { return recordSend(packet); }

    // Local application delivery is not an intermediate forwarding hop.
    Result datagramLocalInHook(inet::Packet *) override { return inet::INetfilter::IHook::ACCEPT; }

    // Local application traffic starts its path in the application, not this hook.
    Result datagramLocalOutHook(inet::Packet *) override { return inet::INetfilter::IHook::ACCEPT; }
};

Define_Module(PacketHopHistoryHook);
