#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

#include <omnetpp.h>
#include "inet/common/InitStages.h"
#include "inet/applications/udpapp/UdpSink.h"
#include "../../common/packets/AcousticNodeAlert_m.h"
#include "../../common/packets/AcousticNodeStatus_m.h"
#include "../../common/packets/AcousticNodeAlertEncoding.h"
#include "../../common/format/NodeLabels.h"
#include "../../common/format/TextEncoding.h"

using namespace omnetpp;

using acousticcommon::format::bytesToHex;
using acousticcommon::format::csvEscape;
using acousticcommon::format::displayNodeLabel;

namespace {

/** Decoded payload fields shared by CSV and simulation-log output. */
struct LoggedPayload {
    std::string type;
    std::string nodeId;
    std::string sentAtNs;
    std::string sentAtSeconds;
    std::string sentAtMs;
    std::string xMeters;
    std::string yMeters;
    std::string batteryTtlSeconds;
    std::string boatDetected;
    std::string meanDetectionTimeMs;
    std::string receivedPowerDbm;
    std::string content;
    std::vector<uint8_t> bytes;
};

/** Formats a measurement with 17 significant digits. */
std::string formatDouble(double value)
{
    std::ostringstream result;
    result << std::setprecision(17) << value;
    return result.str();
}

/** Appends an integer's bytes in big-endian order. */
template <typename Integer>
void appendBigEndian(std::vector<uint8_t>& bytes, Integer value)
{
    using Unsigned = typename std::make_unsigned<Integer>::type;
    const Unsigned bits = static_cast<Unsigned>(value);
    for (int shift = (sizeof(Integer) - 1) * 8; shift >= 0; shift -= 8)
        bytes.push_back(static_cast<uint8_t>((bits >> shift) & 0xff));
}

/** Extracts the suffix following the packet name's final '#'. */
std::string packetSequence(const std::string& packetName)
{
    const std::string::size_type marker = packetName.rfind('#');
    return marker == std::string::npos ? "" : packetName.substr(marker + 1);
}

/** Decodes a status chunk and builds its 20-byte wire representation. */
LoggedPayload makeStatusPayload(const AcousticNodeStatus& status)
{
    LoggedPayload payload;
    payload.type = "Status";
    payload.nodeId = status.getNodeId();
    if (payload.nodeId.size() != 1)
        throw cRuntimeError("status nodeId must be exactly one ASCII byte");

    const int64_t sentAtNs = static_cast<int64_t>(std::llround(status.getSentAt().dbl() * 1e9));
    payload.sentAtNs = std::to_string(sentAtNs);
    std::ostringstream seconds;
    seconds << std::setprecision(17) << status.getSentAt().dbl();
    payload.sentAtSeconds = seconds.str();
    payload.content = "nodeId=" + payload.nodeId + " sentAtNs=" + payload.sentAtNs;

    payload.bytes.push_back(static_cast<uint8_t>(payload.nodeId[0]));
    appendBigEndian(payload.bytes, sentAtNs);
    payload.bytes.resize(20, 0);
    return payload;
}

/** Decodes an alert chunk and builds its 64-byte wire representation. */
LoggedPayload makeAlertPayload(const AcousticNodeAlert& alert)
{
    LoggedPayload payload;
    payload.type = "Alert";
    payload.nodeId = std::string(1, alert.getNodeId());
    payload.sentAtMs = std::to_string(alert.getSentAtMs());
    payload.sentAtSeconds = formatDouble(alert.getSentAtMs() / 1000.0);
    payload.xMeters = std::to_string(alert.getXMeters());
    payload.yMeters = std::to_string(alert.getYMeters());
    payload.batteryTtlSeconds = std::to_string(alert.getBatteryTtlSec());
    payload.boatDetected = alert.getDetectionCount() > 0 ? "YES" : "NO";
    payload.meanDetectionTimeMs = std::to_string(alert.getMeanDetectionTimeMs());
    payload.receivedPowerDbm = std::to_string(alert.getReceivedPowerDeciDbm() / 10.0);
    payload.content = "nodeId=" + payload.nodeId + " sentAtMs=" + payload.sentAtMs
            + " xMeters=" + payload.xMeters + " yMeters=" + payload.yMeters
            + " batteryTtlSec=" + payload.batteryTtlSeconds
            + " boatDetected=" + payload.boatDetected
            + " meanDetectionTimeMs=" + payload.meanDetectionTimeMs
            + " acousticNoisePowerDeciDbm=" + std::to_string(alert.getReceivedPowerDeciDbm());

    payload.bytes = acousticcommon::packets::encodeAcousticNodeAlert(alert);
    return payload;
}

} // namespace

/** Receives acoustic reports, records terminal metrics, and logs payload content. */
class AcousticTerminalSink : public inet::UdpSink
{
  private:
    std::set<std::string> receivedAlerts;
    std::string packetLogFile;
    simsignal_t statusReceivedSignal, alertReceivedSignal, phyErrorDroppedSignal;
    simsignal_t reportReceivedPowerSignal;

    /** Writes one decoded payload and its full byte representation. */
    void logAcceptedPacket(const inet::Packet *packet, const LoggedPayload& payload)
    {
        const std::string hex = bytesToHex(payload.bytes);
        const std::string packetName = packet->getName();
        const std::string displayId = displayNodeLabel(payload.nodeId);
        const double receiveTime = simTime().dbl();
        const auto data = packet->peekData();
        std::string hopHistory;
        if (auto status = inet::dynamicPtrCast<const AcousticNodeStatus>(data))
            hopHistory = status->getHopHistory();
        else if (auto alert = inet::dynamicPtrCast<const AcousticNodeAlert>(data))
            hopHistory = alert->getHopHistory();

        std::ofstream output(packetLogFile, std::ios::app);
        if (!output)
            throw cRuntimeError("cannot append terminal message CSV '%s'", packetLogFile.c_str());
        output << std::setprecision(17) << receiveTime << ','
               << csvEscape("terminalHost") << ',' << csvEscape(payload.type) << ','
               << csvEscape(packetName) << ',' << csvEscape(displayId) << ','
               << csvEscape(displayId) << ',' << csvEscape(packetSequence(packetName)) << ','
               << payload.bytes.size() << ',' << csvEscape(displayId) << ','
               << payload.sentAtNs << ',' << payload.sentAtSeconds << ',' << payload.sentAtMs << ','
               << payload.xMeters << ',' << payload.yMeters << ',' << payload.batteryTtlSeconds << ','
               << payload.boatDetected << ',' << payload.meanDetectionTimeMs << ','
               << payload.receivedPowerDbm << ',' << csvEscape(payload.content) << ',' << hex << ','
               << csvEscape(hopHistory) << '\n';

        EV_INFO << "TERMINAL_MESSAGE time=" << receiveTime << " type=" << payload.type
                << " sender=" << displayId << " packet=" << packetName
                << " payloadBytes=" << payload.bytes.size() << " content={" << payload.content
                << "} payloadHex=" << hex << " hops={" << hopHistory << "}\n";
    }

  protected:
    /** Registers terminal counters and initializes the message CSV. */
    void initialize(int stage) override
    {
        inet::UdpSink::initialize(stage);
        if (stage != inet::INITSTAGE_LOCAL)
            return;

        statusReceivedSignal = registerSignal("statusPacketsReceived");
        alertReceivedSignal = registerSignal("alertPacketsReceived");
        phyErrorDroppedSignal = registerSignal("packetsPhyErrorDropped");
        reportReceivedPowerSignal = registerSignal("reportReceivedPowerDbm");

        const std::string configuredPath = par("packetLogFile").stdstringValue();
        packetLogFile = getEnvir()->getConfig()->substituteVariables(configuredPath.c_str());
        if (packetLogFile.empty())
            throw cRuntimeError("packetLogFile must be configured for terminal message logging");

        std::ofstream output(packetLogFile);
        if (!output)
            throw cRuntimeError("cannot create terminal message CSV '%s'", packetLogFile.c_str());
        output << "sim_time_s,terminal,message_type,packet_name,sender,source_node_id,sequence,payload_bytes,"
                  "payload_node_id,sent_at_ns,sent_at_s,sent_at_ms,x_m,y_m,battery_ttl_s,boat_detected,"
                  "mean_detection_time_ms,received_power_dbm,payload_content,payload_hex,hop_history\n";
    }

    /** Drops corrupted packets or logs a typed payload before UDP accounting. */
    void processPacket(inet::Packet *packet) override
    {
        if (packet->hasBitError()) {
            emit(phyErrorDroppedSignal, 1L);
            delete packet;
            return;
        }

        const auto data = packet->peekData();
        if (auto status = inet::dynamicPtrCast<const AcousticNodeStatus>(data)) {
            emit(statusReceivedSignal, 1L);
            logAcceptedPacket(packet, makeStatusPayload(*status));
        }
        else if (auto alert = inet::dynamicPtrCast<const AcousticNodeAlert>(data)) {
            emit(alertReceivedSignal, 1L);
            logAcceptedPacket(packet, makeAlertPayload(*alert));

            const std::string alertId = std::string(1, alert->getNodeId()) + "-"
                    + std::to_string(alert->getSentAtMs());
            if (receivedAlerts.insert(alertId).second)
                emit(reportReceivedPowerSignal, alert->getReceivedPowerDeciDbm() / 10.0);
        }
        else
            throw cRuntimeError("terminal received an unsupported acoustic payload");

        inet::UdpSink::processPacket(packet);
    }
};

Define_Module(AcousticTerminalSink);
