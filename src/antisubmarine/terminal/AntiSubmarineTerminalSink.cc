#include <cmath>
#include <fstream>
#include <iomanip>
#include <set>
#include <string>
#include <vector>

#include <omnetpp.h>
#include "inet/applications/udpapp/UdpSink.h"
#include "inet/common/InitStages.h"
#include "inet/common/Units.h"
#include "inet/common/packet/Packet.h"
#include "../../common/format/NodeLabels.h"
#include "../../common/format/TextEncoding.h"
#include "../../common/packets/AcousticNodeStatusDetection_m.h"
#include "../../common/packets/ReportIdentity.h"
#include "../packets/StatusPayloadEncoding.h"

using namespace omnetpp;

namespace antisubmarine::acoustic {

using acousticcommon::format::bytesToHex;
using acousticcommon::format::csvEscape;
using acousticcommon::format::displayNodeLabel;
using acousticcommon::format::displayNodePath;
using antisubmarine::acoustic::payload::encodeStatusPayload;
using antisubmarine::acoustic::payload::toSentAtNanoseconds;

/** Receives receiver handoffs over UDP and writes the existing AntiSubmarine CSV. */
class AntiSubmarineTerminalSink : public inet::UdpSink
{
  private:
    std::string terminalLogFile;
    std::set<std::string> receivedReports;
    double detectionThresholdDbm = 0;
    double minimumSignalPresentMilliseconds = 0;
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
        const double detectionThresholdPower = par("detectionThresholdPower").doubleValue();
        minimumSignalPresentMilliseconds = par("minimumSignalPresentTime").doubleValue() * 1000;
        if (!std::isfinite(detectionThresholdPower) || detectionThresholdPower <= 0 ||
                !std::isfinite(minimumSignalPresentMilliseconds) || minimumSignalPresentMilliseconds <= 0)
            throw cRuntimeError("invalid terminal detection threshold or minimum signal-present time");
        detectionThresholdDbm = 10 * std::log10(detectionThresholdPower / 0.001);
        const std::string configuredPath = par("packetLogFile").stdstringValue();
        terminalLogFile = getEnvir()->getConfig()->substituteVariables(configuredPath.c_str());
        if (terminalLogFile.empty())
            throw cRuntimeError("packetLogFile must be configured for AntiSubmarine terminal logging");

        std::ofstream output(terminalLogFile, std::ios::out | std::ios::trunc);
        if (!output)
            throw cRuntimeError("cannot create terminal message CSV '%s'", terminalLogFile.c_str());
        output << "sim_time_s,terminal,message_type,packet_name,sender,source_node_id,sequence,payload_bytes,"
                  "payload_node_id,sent_at_ns,sent_at_s,sent_at_ms,x_m,y_m,battery_ttl_s,boat_detected,"
                  "mean_detection_time_ms,received_power_dbm,payload_hex,hop_history,signal_present_ms,detector_sample_available\n";
    }

    /** Logs one valid receiver handoff and records its collection delay. */
    void processPacket(inet::Packet *packet) override
    {
        if (packet->hasBitError()) {
            delete packet;
            return;
        }

        const auto data = packet->peekData(inet::Chunk::PF_ALLOW_INCORRECT);
        const auto status = inet::dynamicPtrCast<const AcousticNodeStatusDetection>(data);
        if (status == nullptr)
            throw cRuntimeError("AntiSubmarine terminal received an unsupported UDP payload");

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
        if (!receivedReports.insert(acousticcommon::packets::reportIdentity(sourceId, sequence)).second) {
            delete packet;
            return;
        }

        const int payloadBytes = static_cast<int>(inet::B(data->getChunkLength()).get());
        if (payloadBytes != 60 && payloadBytes != 180)
            throw cRuntimeError("AntiSubmarine terminal received unexpected payload length %d B", payloadBytes);
        const std::vector<uint8_t> bytes = encodeStatusPayload(*status, payloadBytes);
        const simtime_t sentAt = status->getSentAt();
        const int64_t sentAtNanoseconds = toSentAtNanoseconds(sentAt);
        const double sentAtSeconds = static_cast<double>(sentAtNanoseconds) / 1e9;
        const double receiveTime = simTime().dbl();
        const std::string messageType = payloadBytes == 60 ? "Status60" : "Status180";
        const int signalPresentMilliseconds = status->getSignalPresentMilliseconds();
        const double receivedPowerDbm = status->getMeanDisturbancePowerDeciDbm() / 10.0;
        const bool detectorSampleAvailable = status->getDetectorSampleAvailable();
        if (signalPresentMilliseconds < 0 || signalPresentMilliseconds > 1000)
            throw cRuntimeError("AntiSubmarine status has invalid signal-present duration %d ms", signalPresentMilliseconds);
        const bool detected = detectorSampleAvailable && receivedPowerDbm >= detectionThresholdDbm &&
                signalPresentMilliseconds >= minimumSignalPresentMilliseconds;

        std::ofstream output(terminalLogFile, std::ios::out | std::ios::app);
        if (!output)
            throw cRuntimeError("cannot append terminal message CSV '%s'", terminalLogFile.c_str());
        output << std::setprecision(17) << receiveTime << ',' << csvEscape("collectionPoint") << ','
               << csvEscape(messageType) << ',' << csvEscape(packetName) << ','
               << csvEscape(displaySender) << ',' << csvEscape(displaySourceId) << ','
               << sequence << ',' << payloadBytes << ',' << csvEscape(displaySourceId) << ','
               << sentAtNanoseconds << ',' << sentAtSeconds << ',' << sentAt.dbl() * 1000 << ",,,,"
               << (detectorSampleAvailable ? (detected ? "YES" : "NO") : "UNKNOWN") << ",,";
        if (detectorSampleAvailable)
            output << receivedPowerDbm;
        output << ',' << bytesToHex(bytes) << ',' << csvEscape(status->getHopHistory()) << ',';
        if (detectorSampleAvailable)
            output << signalPresentMilliseconds;
        output << ',' << (detectorSampleAvailable ? "true" : "false") << '\n';
        output.flush();

        ++collectorReceived;
        emit(collectorReceivedSignal, 1L);
        emit(endToEndDelaySignal, simTime() - sentAt);
        EV_INFO << "TERMINAL_MESSAGE time=" << receiveTime << " type=" << messageType
                << " sender=" << displaySender << " source=" << displaySourceId
                << " sequence=" << sequence << " payloadBytes=" << payloadBytes
                << " payloadSentAtNs=" << sentAtNanoseconds << " payloadHex=" << bytesToHex(bytes)
                << " disturbancePower_dBm=" << (detectorSampleAvailable ? receivedPowerDbm : -200)
                << " signalPresent_ms=" << (detectorSampleAvailable ? signalPresentMilliseconds : -1)
                << " detected=" << (detectorSampleAvailable ? detected : false)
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

Define_Module(antisubmarine::acoustic::AntiSubmarineTerminalSink);
