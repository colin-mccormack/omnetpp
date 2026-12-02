#include <omnetpp.h>
#include <string>

#include "inet/common/InitStages.h"
#include "inet/common/ModuleRefByPar.h"
#include "inet/common/SimpleModule.h"
#include "inet/networklayer/contract/INetfilter.h"
#include "../packets/AcousticHopHistory.h"
#include "../packets/AcousticNodeStatus_m.h"
#include "../packets/AcousticNodeStatusDetection_m.h"
#include "../packets/AcousticNodeAlert_m.h"

using namespace omnetpp;

class PacketHopHistoryHook : public inet::SimpleModule, public inet::NetfilterBase::HookBase
{
  private:
    // INET IPv4 module that calls this hook as packets enter and leave routing.
    inet::ModuleRefByPar<inet::INetfilter> networkProtocol;

    // Name the two events so receive and send timestamp handling stays explicit.
    enum class HopEvent { RECEIVED, SENT };

    /** Appends this router's receive time before IPv4 processes a report. */
    inet::INetfilter::IHook::Result recordReceive(inet::Packet *packet)
    {
        updatePacketHistory(packet, HopEvent::RECEIVED);
        return inet::INetfilter::IHook::ACCEPT;
    }

    /** Closes this router's hop when IPv4 hands the report to its outgoing interface. */
    inet::INetfilter::IHook::Result recordSend(inet::Packet *packet)
    {
        updatePacketHistory(packet, HopEvent::SENT);
        return inet::INetfilter::IHook::ACCEPT;
    }

    /** Updates a typed report chunk without changing its modeled data length. */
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

    /** Selects the status or alert chunk from the packet name. */
    void updatePacketHistory(inet::Packet *packet, HopEvent event)
    {
        const std::string packetName = packet->getName();
        if (packetName.rfind("Status60-", 0) == 0)
            updatePayloadHistory<AcousticNodeStatusDetection>(packet, event, inet::B(60));
        else if (packetName.rfind("Status180-", 0) == 0)
            updatePayloadHistory<AcousticNodeStatusDetection>(packet, event, inet::B(180));
        else if (packetName.rfind("Status-", 0) == 0)
            updatePayloadHistory<AcousticNodeStatus>(packet, event, inet::B(20));
        else if (packetName.rfind("Alert-", 0) == 0)
            updatePayloadHistory<AcousticNodeAlert>(packet, event, inet::B(64));
    }

  protected:
    /** Returns the initialization stage count required by the INET network stack. */
    int numInitStages() const override { return inet::NUM_INIT_STAGES; }

    /** Registers this hook with IPv4 at the network-layer initialization stage. */
    void initialize(int stage) override
    {
        inet::SimpleModule::initialize(stage);
        if (stage == inet::INITSTAGE_NETWORK_LAYER) {
            networkProtocol.reference(this, "networkProtocolModule", true);
            networkProtocol->registerHook(0, this);
        }
    }

    /** Rejects messages because this module only observes IPv4 hooks. */
    void handleMessage(cMessage *) override
    {
        throw cRuntimeError("PacketHopHistoryHook does not receive messages");
    }

  public:
    /** Records when this router receives a forwarded report. */
    Result datagramPreRoutingHook(inet::Packet *packet) override { return recordReceive(packet); }

    /** Accepts forwarded datagrams without changing INET's decision. */
    Result datagramForwardHook(inet::Packet *) override { return inet::INetfilter::IHook::ACCEPT; }

    /** Records when this router hands a report to its outgoing interface. */
    Result datagramPostRoutingHook(inet::Packet *packet) override { return recordSend(packet); }

    /** Accepts locally received datagrams without recording a forwarding hop. */
    Result datagramLocalInHook(inet::Packet *) override { return inet::INetfilter::IHook::ACCEPT; }

    /** Accepts locally originated datagrams without recording an intermediate hop. */
    Result datagramLocalOutHook(inet::Packet *) override { return inet::INetfilter::IHook::ACCEPT; }
};

Define_Module(PacketHopHistoryHook);
