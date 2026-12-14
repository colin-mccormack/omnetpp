#include <cmath>
#include <fstream>
#include <iomanip>
#include <map>
#include <set>
#include <string>

#include <omnetpp.h>
#include "inet/applications/udpapp/UdpSink.h"
#include "inet/common/InitStages.h"
#include "inet/common/packet/Packet.h"
#include "../../common/packets/AcousticTransportJanus_m.h"
#include "../../common/packets/AcousticSensorPayload.h"
#include "../../common/packets/ReportIdentity.h"
#include "../../common/format/TextEncoding.h"

using namespace omnetpp;
using ::arcticsurveillance::packets::AcousticTransportJanus;

namespace arcticsurveillance::acoustic {

/** Counts unique JANUS reports collected by the Ethernet terminal. */
class ArcticSurveillanceTerminalSink : public inet::UdpSink
{
  private:
    long reportsReceived = 0;
    long detectionReportsReceived = 0;
    long positiveDetectionsReceived = 0;
    double detectionThresholdPower = 0;
    double minimumSignalPresentSeconds = 0;
    std::string packetLogFile;
    std::map<std::string, long> receivedBySource;
    std::set<std::string> receivedReportIds;
    simsignal_t reportsReceivedSignal;
    simsignal_t detectionReportsReceivedSignal;
    simsignal_t positiveDetectionsReceivedSignal;
    simsignal_t endToEndDelaySignal;

    /** Registers terminal metrics and initializes the per-source counters. */
    void initialize(int stage) override
    {
        inet::UdpSink::initialize(stage);
        if (stage == inet::INITSTAGE_LOCAL) {
            reportsReceivedSignal = registerSignal("reportsReceivedAtTerminal");
            detectionReportsReceivedSignal = registerSignal("detectionReportsReceivedAtTerminal");
            positiveDetectionsReceivedSignal = registerSignal("positiveDetectionsReceivedAtTerminal");
            endToEndDelaySignal = registerSignal("endToEndDelay");
            detectionThresholdPower = par("detectionThresholdPower").doubleValue();
            minimumSignalPresentSeconds = par("minimumSignalPresentTime").doubleValue();
            if (!std::isfinite(detectionThresholdPower) || detectionThresholdPower <= 0 ||
                    !std::isfinite(minimumSignalPresentSeconds) || minimumSignalPresentSeconds < 0)
                throw cRuntimeError("Arctic terminal detection thresholds must be finite and valid");
            packetLogFile = getEnvir()->getConfig()->substituteVariables(par("packetLogFile").stdstringValue().c_str());
            if (packetLogFile.empty())
                throw cRuntimeError("packetLogFile must be configured for ArcticSurveillance terminal logging");
            std::ofstream output(packetLogFile, std::ios::out | std::ios::trunc);
            if (!output)
                throw cRuntimeError("cannot create ArcticSurveillance terminal CSV '%s'", packetLogFile.c_str());
            output << "sim_time_s,terminal,source_node_id,sequence,payload_bytes,sent_at_s,"
                      "sensor_sample_available,received_power_dbm,signal_present_s,boat_detected,"
                      "sensor_data_hex,hop_history\n";
            receivedBySource["n0"] = 0;
            receivedBySource["n1"] = 0;
            receivedBySource["n2"] = 0;
        }
    }

    /** Rejects invalid or duplicate reports and records each unique delivery. */
    void processPacket(inet::Packet *packet) override
    {
        if (packet->hasBitError()) {
            delete packet;
            return;
        }
        const auto data = packet->peekData(inet::Chunk::PF_ALLOW_INCORRECT);
        const auto janus = inet::dynamicPtrCast<const AcousticTransportJanus>(data);
        if (janus == nullptr)
            throw cRuntimeError("ArcticSurveillance terminal received an unsupported report type");
        const std::string source = acousticcommon::packets::acousticNodeIdFromWire(janus->getNodeId());
        const int sequence = janus->getSequence();
        const simtime_t sentAt = janus->getSentAt();
        const std::string history = janus->getHopHistory();
        const acousticcommon::packets::AcousticSensorReading reading =
                acousticcommon::packets::decodeAcousticSensorReading(janus->getData());
        const bool detected = acousticcommon::packets::isAcousticDetection(reading,
                detectionThresholdPower, minimumSignalPresentSeconds);
        const std::string key = acousticcommon::packets::reportIdentity(source, sequence);
        if (!receivedReportIds.insert(key).second) {
            delete packet;
            return;
        }
        if (sentAt > simTime())
            throw cRuntimeError("ArcticSurveillance report timestamp is in the future");

        std::ofstream output(packetLogFile, std::ios::out | std::ios::app);
        if (!output)
            throw cRuntimeError("cannot append ArcticSurveillance terminal CSV '%s'", packetLogFile.c_str());
        output << std::setprecision(17) << simTime().dbl() << ",terminalHost," << source << ',' << sequence
               << ",8," << sentAt.dbl() << ',' << (reading.available ? "true" : "false") << ',';
        if (reading.available)
            output << reading.disturbancePowerDbm;
        output << ',';
        if (reading.available)
            output << reading.signalPresentSeconds;
        output << ',' << (reading.available ? (detected ? "YES" : "NO") : "UNKNOWN")
               << ",0x" << std::hex << janus->getData()
               << std::dec << ',' << acousticcommon::format::csvEscape(history) << '\n';
        output.flush();
        if (!output)
            throw cRuntimeError("failed while writing ArcticSurveillance terminal CSV '%s'", packetLogFile.c_str());

        ++reportsReceived;
        ++receivedBySource[source];
        emit(reportsReceivedSignal, 1L);
        if (reading.available) {
            ++detectionReportsReceived;
            emit(detectionReportsReceivedSignal, 1L);
            if (acousticcommon::packets::isAcousticDetection(reading, detectionThresholdPower,
                    minimumSignalPresentSeconds)) {
                ++positiveDetectionsReceived;
                emit(positiveDetectionsReceivedSignal, 1L);
            }
        }
        emit(endToEndDelaySignal, simTime() - sentAt);
        EV_INFO << "ARCTIC_TERMINAL_REPORT source=" << source
                << " sequence=" << sequence
                << " sensorSampleAvailable=" << reading.available
                << " boatDetected=" << detected
                << " receivedPowerDbm=" << (reading.available ? reading.disturbancePowerDbm : -200)
                << " signalPresentSeconds=" << (reading.available ? reading.signalPresentSeconds : 0)
                << " receiveTime_s=" << simTime().dbl()
                << " delay_s=" << (simTime() - sentAt).dbl()
                << " hopHistory={" << history << "}\n";
        inet::UdpSink::processPacket(packet);
    }

    /** Records total and per-source accepted report counts. */
    void finish() override
    {
        inet::UdpSink::finish();
        recordScalar("reportsReceivedAtTerminal", reportsReceived);
        recordScalar("detectionReportsReceivedAtTerminal", detectionReportsReceived);
        recordScalar("positiveDetectionsReceivedAtTerminal", positiveDetectionsReceived);
        for (const auto& entry : receivedBySource)
            recordScalar(("reportsReceived_" + entry.first).c_str(), entry.second);
    }
};

} // namespace arcticsurveillance::acoustic

Define_Module(arcticsurveillance::acoustic::ArcticSurveillanceTerminalSink);
