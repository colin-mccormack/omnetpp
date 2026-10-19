#include <set>
#include <string>

#include <omnetpp.h>
#include "inet/common/InitStages.h"
#include "inet/applications/udpapp/UdpSink.h"
#include "../../common/packets/AcousticNodeAlert_m.h"
#include "../../common/packets/AcousticNodeStatus_m.h"

using namespace omnetpp;

class AcousticTerminalSink : public inet::UdpSink {
  private:
    std::set<std::string> receivedAlerts;
    simsignal_t statusReceivedSignal, alertReceivedSignal, phyErrorDroppedSignal;
    simsignal_t reportReceivedLevelSignal;

  protected:
    /** Registers terminal packet and received-level metrics. */
    void initialize(int stage) override {
        inet::UdpSink::initialize(stage);
        if (stage != inet::INITSTAGE_LOCAL)
            return;

        statusReceivedSignal = registerSignal("statusPacketsReceived");
        alertReceivedSignal = registerSignal("alertPacketsReceived");
        phyErrorDroppedSignal = registerSignal("packetsPhyErrorDropped");
        reportReceivedLevelSignal = registerSignal("reportReceivedLevelDb");
    }

    /** Decodes status/alert payloads, records received level, and keeps UDP accounting. */
    void processPacket(inet::Packet *packet) override {
        if (packet->hasBitError()) {
            emit(phyErrorDroppedSignal, 1L);
            delete packet;
            return;
        }

        const auto payload = packet->peekData();
        if (inet::dynamicPtrCast<const AcousticNodeStatus>(payload) != nullptr) {
            emit(statusReceivedSignal, 1L);
        }
        else if (auto alert = inet::dynamicPtrCast<const AcousticNodeAlert>(payload)) {
            emit(alertReceivedSignal, 1L);
            // Ignore duplicate delivery of the same battery alert.
            const std::string alertId = std::string(1, alert->getNodeId()) + "-"
                    + std::to_string(alert->getSentAtMs());
            if (receivedAlerts.insert(alertId).second)
                emit(reportReceivedLevelSignal, alert->getReceivedLevelDeciDb() / 10.0);
        }
        else {
            throw cRuntimeError("terminal received an unsupported acoustic payload");
        }

        inet::UdpSink::processPacket(packet);
    }
};

Define_Module(AcousticTerminalSink);
