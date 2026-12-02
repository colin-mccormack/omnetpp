#include <cmath>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <omnetpp.h>
#include "inet/common/ProtocolTag_m.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"
#include "../../common/packets/AcousticTransportJanus_m.h"
#include "../../common/packets/AcousticSensorPayload.h"
#include "../../common/packets/ReportIdentity.h"
#include "../../common/acoustic/AcousticDetection.h"
#include "../../common/acoustic/ReceiverPerRamp.h"

using namespace omnetpp;
using ::arcticsurveillance::packets::AcousticTransportJanus;
using acousticcommon::packets::AcousticSensorReading;

namespace arcticsurveillance::acoustic {

/** Periodically sends one typed JANUS report, or receives it at the receiver. */
class ArcticSurveillanceApp : public cSimpleModule, public inet::UdpSocket::ICallback
{
  private:
    std::string role;
    std::string nodeId;
    std::string terminalDestination;
    int terminalPort = -1;
    double bitrate = 0;
    double reportInterval = 0;
    double detectionThresholdPower = 0;
    double minimumSignalPresentSeconds = 0;
    double latestDisturbancePowerDbm = 0;
    double latestSignalPresentSeconds = 0;
    bool sensorSampleAvailable = false;
    simtime_t stopTime;
    double sharedPacketErrorRate = 0;
    acousticcommon::acoustic::ReceiverPerRamp receiverPerRamp;
    std::map<std::string, acousticcommon::acoustic::ReceiverPerRamp> sourcePerRamps;
    simtime_t sourcePerRampEndTime;
    int nextSequence = 0;
    long reportsGenerated = 0;
    long reportsReceivedAtGateway = 0;
    long detectionReportsReceivedAtGateway = 0;
    long positiveDetectionsReceivedAtGateway = 0;
    long receiverPerDrops = 0;
    long phyErrorDrops = 0;
    std::map<std::string, long> receivedBySource;
    std::set<std::string> acceptedReportIds;
    std::vector<double> n1PerRampSamples;
    std::deque<inet::Packet *> pendingReports;
    bool sourceTransmitting = false;
    inet::UdpSocket socket;
    cMessage *reportTimer = nullptr;
    cMessage *perRampTimer = nullptr;
    cMessage *transmissionTimer = nullptr;
    simsignal_t reportsGeneratedSignal;
    simsignal_t reportsReceivedAtGatewaySignal;
    simsignal_t detectionReportsReceivedAtGatewaySignal;
    simsignal_t positiveDetectionsReceivedAtGatewaySignal;
    simsignal_t receiverPerDropsSignal;
    simsignal_t phyErrorDropsSignal;

    /** Returns the active receiver-side packet error rate for a source. */
    double receiverPer(const std::string& source) const
    {
        const double sharedPer = receiverPerRamp.isEnabled() ? receiverPerRamp.at(simTime()) : sharedPacketErrorRate;
        const auto sourceRamp = sourcePerRamps.find(source);
        return sourceRamp == sourcePerRamps.end() ? sharedPer : sourceRamp->second.at(simTime());
    }

    /** Counts and queues a report before starting FIFO transmission. */
    void queueReport(inet::Packet *packet)
    {
        ++reportsGenerated;
        emit(reportsGeneratedSignal, 1L);
        pendingReports.push_back(packet);
        transmitNextReport();
    }

    /** Creates and queues a typed JANUS report with the latest sensor reading. */
    void generateReport(const char *reportPrefix = "ArcticReport")
    {
        auto *packet = new inet::Packet((std::string(reportPrefix) + "-" + nodeId + "#" +
                std::to_string(nextSequence)).c_str());
        auto payload = inet::makeShared<AcousticTransportJanus>();
        payload->setNodeId(acousticcommon::packets::acousticNodeIdToWire(nodeId));
        payload->setData(acousticcommon::packets::encodeAcousticSensorReading(
                latestDisturbancePowerDbm, latestSignalPresentSeconds, sensorSampleAvailable));
        payload->setSequence(nextSequence++);
        payload->setSentAt(simTime());
        payload->setHopHistory(nodeId.c_str());
        packet->insertAtBack(payload);
        packet->addTagIfAbsent<inet::PacketProtocolTag>()->setProtocol(&inet::Protocol::unknown);
        queueReport(packet);
    }

    /** Sends the FIFO head and waits through its modeled airtime before sending another. */
    void transmitNextReport()
    {
        if (sourceTransmitting || pendingReports.empty())
            return;
        inet::Packet *packet = pendingReports.front();
        pendingReports.pop_front();
        packet->addTagIfAbsent<inet::PacketProtocolTag>()->setProtocol(&inet::Protocol::unknown);
        const double bits = packet->getDataLength().get() + 8; // Radio header is 8 bits.
        const double duration = bits / bitrate;
        if (!std::isfinite(duration) || duration <= 0)
            throw cRuntimeError("ArcticSurveillance report airtime must be positive");
        sourceTransmitting = true;
        send(packet, "out");
        scheduleAt(simTime() + duration + SimTime(1, SIMTIME_MS), transmissionTimer);
    }

    /** Processes a received report and forwards each unique valid report by UDP. */
    void handleGatewayPacket(inet::Packet *packet)
    {
        if (packet->hasBitError()) {
            ++phyErrorDrops;
            emit(phyErrorDropsSignal, 1L);
            delete packet;
            return;
        }

        const auto data = packet->peekData(inet::Chunk::PF_ALLOW_INCORRECT);
        const auto janus = inet::dynamicPtrCast<const AcousticTransportJanus>(data);
        if (janus == nullptr)
            throw cRuntimeError("ArcticSurveillance receiver received an unsupported report type");
        if (data->getChunkLength() != inet::b(64))
            throw cRuntimeError("ArcticSurveillance report must be exactly 64 bits");

        const std::string source = acousticcommon::packets::acousticNodeIdFromWire(janus->getNodeId());
        const int sequence = janus->getSequence();
        const double errorProbability = receiverPer(source);
        if (errorProbability >= 1 || (errorProbability > 0 && uniform(0, 1, 0) < errorProbability)) {
            ++receiverPerDrops;
            emit(receiverPerDropsSignal, 1L);
            delete packet;
            return;
        }

        const std::string key = acousticcommon::packets::reportIdentity(source, sequence);
        if (!acceptedReportIds.insert(key).second) {
            delete packet;
            return;
        }

        ++reportsReceivedAtGateway;
        ++receivedBySource[source];
        emit(reportsReceivedAtGatewaySignal, 1L);
        const AcousticSensorReading reading = acousticcommon::packets::decodeAcousticSensorReading(janus->getData());
        if (reading.available) {
            ++detectionReportsReceivedAtGateway;
            emit(detectionReportsReceivedAtGatewaySignal, 1L);
            if (acousticcommon::packets::isAcousticDetection(reading, detectionThresholdPower,
                    minimumSignalPresentSeconds)) {
                ++positiveDetectionsReceivedAtGateway;
                emit(positiveDetectionsReceivedAtGatewaySignal, 1L);
            }
        }

        auto *udpPacket = new inet::Packet(packet->getName());
        auto forwardedPayload = inet::makeShared<AcousticTransportJanus>(*janus);
        const std::string history = std::string(janus->getHopHistory()) + ";receiver";
        forwardedPayload->setHopHistory(history.c_str());
        udpPacket->insertAtBack(forwardedPayload);
        udpPacket->addTagIfAbsent<inet::PacketProtocolTag>()->setProtocol(&inet::Protocol::unknown);
        socket.sendTo(udpPacket, inet::L3AddressResolver().resolve(terminalDestination.c_str()), terminalPort);
        delete packet;
    }

    /** Reads role parameters and initializes source or receiver behavior. */
    void initialize(int stage) override
    {
        if (stage == inet::INITSTAGE_LOCAL) {
            role = par("role").stdstringValue();
            nodeId = par("nodeId").stdstringValue();
            bitrate = par("bitrate").doubleValue();
            reportInterval = par("reportInterval").doubleValue();
            stopTime = par("stopTime").doubleValue();
            detectionThresholdPower = par("detectionThresholdPower").doubleValue();
            minimumSignalPresentSeconds = par("minimumSignalPresentTime").doubleValue();
            if (role != "source" && role != "receiver")
                throw cRuntimeError("ArcticSurveillance role must be source or receiver");
            if (nodeId.empty())
                throw cRuntimeError("ArcticSurveillance nodeId must not be empty");
            if (role == "source")
                acousticcommon::packets::acousticNodeIdToWire(nodeId);
            if (!std::isfinite(detectionThresholdPower) || detectionThresholdPower <= 0 ||
                    !std::isfinite(minimumSignalPresentSeconds) || minimumSignalPresentSeconds < 0)
                throw cRuntimeError("ArcticSurveillance detection thresholds must be finite and valid");
            cModule *network = getParentModule()->getParentModule();
            cModule *medium = network->getSubmodule("radioMedium");
            if (medium == nullptr || !medium->hasPar("packetErrorRate"))
                throw cRuntimeError("ArcticSurveillance requires radioMedium.packetErrorRate");
            sharedPacketErrorRate = medium->par("packetErrorRate").doubleValue();
            if (role == "receiver") {
                receiverPerRamp.configure(this, sharedPacketErrorRate);
                if (receiverPerRamp.isEnabled()) EV_INFO << receiverPerRamp.sampleSummary(this) << '\n';
            }

            reportsGeneratedSignal = registerSignal("reportsGenerated");
            reportsReceivedAtGatewaySignal = registerSignal("reportsReceivedAtReceiver");
            detectionReportsReceivedAtGatewaySignal = registerSignal("detectionReportsReceivedAtReceiver");
            positiveDetectionsReceivedAtGatewaySignal = registerSignal("positiveDetectionsReceivedAtReceiver");
            receiverPerDropsSignal = registerSignal("receiverPerDrops");
            phyErrorDropsSignal = registerSignal("phyErrorDrops");

            if (role == "source") {
                if (!std::isfinite(bitrate) || bitrate <= 0 ||
                        !std::isfinite(reportInterval) || reportInterval <= 0 ||
                        !std::isfinite(stopTime.dbl()) || stopTime <= SIMTIME_ZERO)
                    throw cRuntimeError("source bitrate, reportInterval, and stopTime must be positive and finite");
                reportTimer = new cMessage("reportTimer");
                transmissionTimer = new cMessage("sourceTransmissionTimer");
                scheduleAt(simTime(), reportTimer);
            }
            else {
                receivedBySource["n0"] = 0;
                receivedBySource["n1"] = 0;
                receivedBySource["n2"] = 0;
                cModule *network = getParentModule()->getParentModule();
                cModule *sources = network->getSubmodule("battery");
                if (sources != nullptr) {
                    const int sourceCount = network->par("fixedNodeCount").intValue();
                    for (int i = 0; i < sourceCount; ++i) {
                        cModule *sourceModule = network->getSubmodule("battery", i);
                        cModule *sourceApp = sourceModule == nullptr ? nullptr : sourceModule->getSubmodule("app");
                        if (sourceApp == nullptr)
                            throw cRuntimeError("ArcticSurveillance source is missing its app module");
                        const std::string sourceId = sourceModule->par("nodeId").stdstringValue();
                        acousticcommon::acoustic::ReceiverPerRamp sourceRamp;
                        sourceRamp.configure(sourceApp, sharedPacketErrorRate);
                        if (sourceRamp.isEnabled()) {
                            sourcePerRamps.emplace(sourceId, sourceRamp);
                            EV_INFO << sourceRamp.sampleSummary(sourceApp) << '\n';
                            sourcePerRampEndTime = std::max(sourcePerRampEndTime,
                                    simtime_t(sourceApp->par("receiverPerEndTime").doubleValue()));
                        }
                    }
                }
                terminalDestination = par("terminalDestination").stdstringValue();
                terminalPort = par("terminalPort").intValue();
                if (!std::isfinite(sharedPacketErrorRate) || sharedPacketErrorRate < 0 || sharedPacketErrorRate > 1)
                    throw cRuntimeError("ArcticSurveillance shared packetErrorRate is invalid");
                if (terminalDestination.empty() || terminalPort <= 0)
                    throw cRuntimeError("receiver requires a terminal destination and positive port");
                if (!sourcePerRamps.empty()) {
                    perRampTimer = new cMessage("sourcePerRampTimer");
                    scheduleAt(simTime(), perRampTimer);
                }
            }
        }
        else if (stage == inet::INITSTAGE_APPLICATION_LAYER && role == "receiver") {
            socket.setOutputGate(gate("socketOut"));
            socket.setCallback(this);
            socket.bind(-1);
        }
    }

    /** Returns the initialization stage count required by INET sockets. */
    int numInitStages() const override { return inet::NUM_INIT_STAGES; }

    /** Handles report timers, detector messages, packets, and socket input. */
    void handleMessage(cMessage *message) override
    {
        if (message == reportTimer) {
            if (simTime() >= stopTime)
                return;
            generateReport();
            simtime_t nextReportTime = simTime() + reportInterval;
            if (nextReportTime < stopTime)
                scheduleAt(nextReportTime, reportTimer);
        }
        else if (message == transmissionTimer) {
            sourceTransmitting = false;
            transmitNextReport();
        }
        else if (message->arrivedOn("detectionIn")) {
            auto *detection = check_and_cast<acousticcommon::acoustic::AcousticDetection *>(message);
            latestDisturbancePowerDbm = detection->receivedPowerDbm;
            latestSignalPresentSeconds = detection->signalPresentSeconds;
            sensorSampleAvailable = true;
            if (simTime() < stopTime)
                generateReport("ArcticSensor");
            EV_INFO << "ARCTIC_SENSOR_REPORT node=" << nodeId
                << " disturbancePowerDbm=" << latestDisturbancePowerDbm
                << " signalPresentSeconds=" << latestSignalPresentSeconds
                << " time=" << detection->detectionTime << "\n";
            delete detection;
        }
        else if (message == perRampTimer) {
            n1PerRampSamples.push_back(receiverPer("n1"));
            if (simTime() < sourcePerRampEndTime) {
                simtime_t nextSampleTime = simTime() + 86400;
                if (nextSampleTime > sourcePerRampEndTime)
                    nextSampleTime = sourcePerRampEndTime;
                scheduleAt(nextSampleTime, perRampTimer);
            }
        }
        else if (message->arrivedOn("socketIn"))
            socket.processMessage(message);
        else if (message->isPacket()) {
            auto *packet = check_and_cast<inet::Packet *>(message);
            if (role == "receiver")
                handleGatewayPacket(packet);
            else if (packet->hasBitError() || (sharedPacketErrorRate >= 1 ||
                    (sharedPacketErrorRate > 0 && uniform(0, 1, 0) < sharedPacketErrorRate))) {
                ++receiverPerDrops;
                emit(receiverPerDropsSignal, 1L);
                delete packet;
            }
            else
                delete packet;
        }
        else
            throw cRuntimeError("ArcticSurveillance received an unexpected non-packet message");
    }

    /** Discards UDP responses returned to the receiver's send-only socket. */
    void socketDataArrived(inet::UdpSocket *, inet::Packet *packet) override
    {
        delete packet;
    }

    /** Logs and discards UDP error indications from the terminal socket. */
    void socketErrorArrived(inet::UdpSocket *, inet::Indication *indication) override
    {
        EV_WARN << "ArcticSurveillance receiver UDP error: " << indication->getName() << '\n';
        delete indication;
    }

    /** Handles closure of the receiver's UDP socket. */
    void socketClosed(inet::UdpSocket *) override {}

    /** Cancels timers, releases queued reports, and records final counters. */
    void finish() override
    {
        cancelAndDelete(reportTimer);
        cancelAndDelete(perRampTimer);
        cancelAndDelete(transmissionTimer);
        for (inet::Packet *packet : pendingReports)
            delete packet;
        pendingReports.clear();
        recordScalar("reportsGenerated", reportsGenerated);
        recordScalar("reportsReceivedAtGateway", reportsReceivedAtGateway);
        recordScalar("detectionReportsReceivedAtGateway", detectionReportsReceivedAtGateway);
        recordScalar("positiveDetectionsReceivedAtGateway", positiveDetectionsReceivedAtGateway);
        recordScalar("receiverPerDrops", receiverPerDrops);
        recordScalar("phyErrorDrops", phyErrorDrops);
        for (size_t day = 0; role == "receiver" && day < n1PerRampSamples.size(); ++day) {
            const std::string scalarName = "n1ReceiverPer_day" + std::to_string(day);
            recordScalar(scalarName.c_str(), n1PerRampSamples[day], "1");
        }
        for (const auto& entry : receivedBySource)
            recordScalar(("reportsReceived_" + entry.first).c_str(), entry.second);
        if (role == "receiver" && socket.getState() != inet::UdpSocket::CLOSED)
            socket.close();
    }
};

} // namespace arcticsurveillance::acoustic

Define_Module(arcticsurveillance::acoustic::ArcticSurveillanceApp);
