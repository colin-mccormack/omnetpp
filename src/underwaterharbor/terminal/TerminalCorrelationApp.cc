#include "TerminalCorrelationApp.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <set>
#include <utility>

#include <omnetpp.h>
#include "inet/common/InitStages.h"
#include "inet/applications/udpapp/UdpSink.h"
#include "../../common/packets/AcousticNodeAlert_m.h"
#include "../../common/packets/AcousticNodeStatus_m.h"

using namespace omnetpp;

/** Combines battery coordinate estimates with detection counts as weights. */
AcousticEstimate calculateAcousticEstimate(const std::vector<AcousticObservation>& observations)
{
    if (observations.empty())
        throw cRuntimeError("cannot estimate an obstruction without acoustic reports");

    double totalWeight = 0;
    double meanRange = 0;
    AcousticEstimate estimate;

    for (const auto& observation : observations) {
        if (observation.detectionCount <= 0)
            throw cRuntimeError("acoustic report must contain at least one detection");
        const double weight = observation.detectionCount;
        estimate.x += weight * observation.estimatedX;
        estimate.y += weight * observation.estimatedY;
        estimate.z += weight * observation.estimatedZ;
        meanRange += weight * observation.estimatedRange;
        totalWeight += weight;
    }

    estimate.x /= totalWeight;
    estimate.y /= totalWeight;
    estimate.z /= totalWeight;
    estimate.meanRange = meanRange / totalWeight;

    double squaredError = 0;
    for (const auto& observation : observations) {
        const double weight = observation.detectionCount;
        const double dx = observation.estimatedX - estimate.x;
        const double dy = observation.estimatedY - estimate.y;
        const double dz = observation.estimatedZ - estimate.z;
        squaredError += weight * (dx * dx + dy * dy + dz * dz);
    }
    estimate.residual = std::sqrt(squaredError / totalWeight);
    return estimate;
}

class AcousticTerminalSink : public inet::UdpSink {
  private:
    struct Event {
        simtime_t alertTime;
        std::vector<AcousticObservation> reports;
        cMessage *timer = nullptr;
    };

    std::vector<Event> events;
    std::set<std::string> receivedAlerts;
    simsignal_t statusReceivedSignal, alertReceivedSignal, phyErrorDroppedSignal;
    simsignal_t estimateXSignal, estimateYSignal, estimateZSignal, reportCountSignal;
    simsignal_t contributorCountSignal, fitResidualSignal;
    simsignal_t reportReceivedLevelSignal, reportBearingSignal, reportElevationSignal;
    double correlationWindow = 1;

    /** Adds a report to a nearby detection event, or starts a new event group. */
    void addReport(const AcousticObservation& report, simtime_t alertTime) {
        // Group sensor reports whose quantized detection times are within the
        // configured correlation window.
        auto event = std::find_if(events.begin(), events.end(), [&](const Event& item) {
            return std::abs((alertTime - item.alertTime).dbl()) <= correlationWindow;
        });
        if (event == events.end()) {
            Event newEvent;
            newEvent.alertTime = alertTime;
            newEvent.timer = new cMessage("obstructionEstimateTimer");
            events.push_back(std::move(newEvent));
            event = std::prev(events.end());
        }

        event->reports.push_back(report);
        if (event->timer->isScheduled())
            cancelEvent(event->timer);
        scheduleAt(simTime() + correlationWindow, event->timer);
    }

    /** Records one event estimate and releases its timer. */
    void finishEvent(cMessage *timer) {
        auto event = std::find_if(events.begin(), events.end(),
                [&](const Event& item) { return item.timer == timer; });
        if (event == events.end())
            throw cRuntimeError("obstruction estimate timer has no report group");

        const AcousticEstimate estimate = calculateAcousticEstimate(event->reports);
        std::set<std::string> contributors;
        for (const auto& report : event->reports)
            contributors.insert(report.nodeId);

        emit(estimateXSignal, estimate.x);
        emit(estimateYSignal, estimate.y);
        emit(estimateZSignal, estimate.z);
        emit(reportCountSignal, (long)event->reports.size());
        emit(contributorCountSignal, (long)contributors.size());
        emit(fitResidualSignal, estimate.residual);
        double meanReceivedLevelDb = 0;
        double meanBearingDeg = 0;
        double meanElevationDeg = 0;
        for (const auto& report : event->reports) {
            meanReceivedLevelDb += report.receivedLevelDb;
            meanBearingDeg += report.estimatedBearingDeg;
            meanElevationDeg += report.estimatedElevationDeg;
        }
        meanReceivedLevelDb /= event->reports.size();
        meanBearingDeg /= event->reports.size();
        meanElevationDeg /= event->reports.size();
        EV_INFO << "Acoustic obstruction estimate: x=" << estimate.x << " m, y=" << estimate.y
                << " m, z=" << estimate.z
                << " m, reports=" << event->reports.size()
                << ", contributing batteries=";
        bool firstContributor = true;
        for (const auto& contributor : contributors) {
            EV_INFO << (firstContributor ? "" : ",") << contributor;
            firstContributor = false;
        }
        EV_INFO << ", mean range=" << estimate.meanRange << " m"
                << ", mean received level=" << meanReceivedLevelDb << " dB"
                << ", mean bearing=" << meanBearingDeg << " deg"
                << ", mean elevation=" << meanElevationDeg << " deg"
                << ", residual=" << estimate.residual << " m" << endl;

        delete event->timer;
        events.erase(event);
    }

  protected:
    /** Registers terminal metrics and validates the report grouping window. */
    void initialize(int stage) override {
        inet::UdpSink::initialize(stage);
        if (stage != inet::INITSTAGE_LOCAL)
            return;

        statusReceivedSignal = registerSignal("statusPacketsReceived");
        alertReceivedSignal = registerSignal("alertPacketsReceived");
        phyErrorDroppedSignal = registerSignal("packetsPhyErrorDropped");
        estimateXSignal = registerSignal("obstructionEstimateX");
        estimateYSignal = registerSignal("obstructionEstimateY");
        estimateZSignal = registerSignal("obstructionEstimateZ");
        reportCountSignal = registerSignal("obstructionReportCount");
        contributorCountSignal = registerSignal("obstructionContributorCount");
        fitResidualSignal = registerSignal("obstructionFitResidual");
        reportReceivedLevelSignal = registerSignal("reportReceivedLevelDb");
        reportBearingSignal = registerSignal("reportEstimatedBearingDeg");
        reportElevationSignal = registerSignal("reportEstimatedElevationDeg");
        correlationWindow = par("correlationWindow").doubleValue();
        if (correlationWindow <= 0)
            throw cRuntimeError("correlationWindow must be positive");
    }

    /** Handles estimate timers locally and passes UDP messages to INET. */
    void handleMessage(cMessage *message) override {
        const bool isEstimateTimer = std::any_of(events.begin(), events.end(), [&](const Event& event) {
            return event.timer == message;
        });
        if (isEstimateTimer)
            return finishEvent(message);
        inet::UdpSink::handleMessage(message);
    }

    /** Decodes status/alert payloads, records measurements, and keeps UDP sink accounting. */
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
            if (alert->getDetectionCount() > 0) {
                // Ignore duplicate delivery of the same battery alert.
                const std::string alertId = std::string(1, alert->getNodeId()) + "-" + std::to_string(alert->getSentAtMs());
                if (receivedAlerts.insert(alertId).second) {
                    AcousticObservation report;
                    report.nodeId.assign(1, alert->getNodeId());
                    report.detectionCount = alert->getDetectionCount();
                    report.estimatedRange = alert->getEstimatedRangeMeters();
                    report.estimatedX = alert->getObstructionXMeters();
                    report.estimatedY = alert->getObstructionYMeters();
                    report.estimatedZ = alert->getObstructionZMeters();
                    report.receivedLevelDb = alert->getReceivedLevelDeciDb() / 10.0;
                    report.estimatedBearingDeg = alert->getEstimatedBearingCentiDeg() / 100.0;
                    report.estimatedElevationDeg = alert->getEstimatedElevationCentiDeg() / 100.0;
                    emit(reportReceivedLevelSignal, report.receivedLevelDb);
                    emit(reportBearingSignal, report.estimatedBearingDeg);
                    emit(reportElevationSignal, report.estimatedElevationDeg);
                    const simtime_t detectionTime(alert->getMeanDetectionTimeMs() / 1000.0);
                    addReport(report, detectionTime);
                }
            }
        }
        else {
            throw cRuntimeError("terminal received an unsupported acoustic payload");
        }

        inet::UdpSink::processPacket(packet);
    }

    void finish() override {
        // Pending estimate groups own their timers until they finish or the run ends.
        for (auto& event : events)
            cancelAndDelete(event.timer);
        events.clear();
        inet::UdpSink::finish();
    }
};

Define_Module(AcousticTerminalSink);
