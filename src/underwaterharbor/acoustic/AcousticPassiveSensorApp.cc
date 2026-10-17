#include "AcousticPassiveSensorApp.h"

#include <algorithm>
#include <cmath>

#include "inet/mobility/contract/IMobility.h"
#include "../propagation/AcousticPathLoss.h"

using namespace omnetpp;

/** Checks the configured stationary source level after each passive listening window. */
class AcousticPassiveSensorApp : public cSimpleModule
{
  private:
    cMessage *listenTimer = nullptr;
    cModule *target = nullptr;
    double sourceLevelDb = 0;
    double sensingRadiusMeters = 0;
    double ambientNoiseDb = 0;
    double detectionMarginDb = 0;
    double minimumReceivedLevelDb = 0;
    double bearingErrorRadians = 0;
    double effectiveFrequencyHz = 0;
    double spreadingFactor = 2;
    simtime_t batteryLifetime;
    simsignal_t checksSignal;
    simsignal_t detectionsSignal;

  protected:
    void initialize() override
    {
        // The target and shared path-loss model supply the source and propagation settings.
        cModule *battery = getParentModule();
        cModule *network = battery->getParentModule();
        target = network->getSubmodule("obstruction");
        cModule *medium = network->getSubmodule("radioMedium");
        cModule *pathLoss = medium != nullptr ? medium->getSubmodule("pathLoss") : nullptr;
        if (target == nullptr || pathLoss == nullptr)
            throw cRuntimeError("passive sensor requires obstruction and radioMedium.pathLoss modules");

        sourceLevelDb = target->par("sourceLevelDb").doubleValue();
        sensingRadiusMeters = battery->par("sensingRadius").doubleValue();
        ambientNoiseDb = battery->par("ambientNoiseLevelDb").doubleValue();
        detectionMarginDb = battery->par("detectionMarginDb").doubleValue();
        minimumReceivedLevelDb = battery->par("minimumReceivedLevelDb").doubleValue();
        bearingErrorRadians = battery->par("passiveBearingError").doubleValue() * M_PI / 180.0;
        effectiveFrequencyHz = pathLoss->par("effectiveFrequency").doubleValue();
        spreadingFactor = pathLoss->par("spreadingFactor").doubleValue();
        batteryLifetime = battery->par("batteryLifetime");

        const double windowDuration = par("listeningWindow").doubleValue();
        const double checkInterval = par("checkInterval").doubleValue();
        if (!std::isfinite(sourceLevelDb) || !std::isfinite(sensingRadiusMeters) || sensingRadiusMeters <= 0 ||
                !std::isfinite(ambientNoiseDb) || !std::isfinite(detectionMarginDb) ||
                !std::isfinite(minimumReceivedLevelDb) || !std::isfinite(bearingErrorRadians) ||
                windowDuration <= 0 || checkInterval < windowDuration || batteryLifetime <= SIMTIME_ZERO)
            throw cRuntimeError("invalid passive acoustic sensor parameters");

        checksSignal = registerSignal("listeningChecks");
        detectionsSignal = registerSignal("acousticDetections");
        listenTimer = new cMessage("passiveListeningWindowComplete");
        // The first window begins at t=0 and the measurement is reported when
        // its configured one-second collection interval has completed.
        scheduleAt(simTime() + windowDuration, listenTimer);
    }

    void handleMessage(cMessage *message) override
    {
        if (message != listenTimer)
            throw cRuntimeError("passive sensor received an unexpected message");
        if (simTime() > batteryLifetime)
            return;

        emit(checksSignal, 1L);
        cModule *battery = getParentModule();
        auto *sourceMobility = check_and_cast<inet::IMobility *>(target->getSubmodule("mobility"));
        auto *batteryMobility = check_and_cast<inet::IMobility *>(battery->getSubmodule("mobility"));
        const auto& sourcePosition = sourceMobility->getCurrentPosition();
        const auto& batteryPosition = batteryMobility->getCurrentPosition();
        const double dx = sourcePosition.x - batteryPosition.x;
        const double dy = sourcePosition.y - batteryPosition.y;
        const double dz = sourcePosition.z - batteryPosition.z;
        const double horizontalDistance = std::hypot(dx, dy);
        // INET coordinates are 3D, so this includes vertical separation.
        const double distanceMeters = sourcePosition.distance(batteryPosition);
        // Convert source level to received level, then compare against the stronger threshold.
        const double transmissionLossDb = underwaterharbor::propagation::AcousticPathLoss::transmissionLossDb(
                distanceMeters, effectiveFrequencyHz, spreadingFactor);
        const double receivedLevelDb = sourceLevelDb - transmissionLossDb;
        const double thresholdDb = std::max(minimumReceivedLevelDb, ambientNoiseDb + detectionMarginDb);

        if (distanceMeters <= sensingRadiusMeters && receivedLevelDb >= thresholdDb) {
            auto *detection = new AcousticDetection("passiveAcousticDetection");
            const double lossRatioDb = sourceLevelDb - receivedLevelDb;
            detection->estimatedRangeMeters = underwaterharbor::propagation::AcousticPathLoss::rangeMeters(
                    lossRatioDb, effectiveFrequencyHz, spreadingFactor);
            detection->estimatedBearingDegrees = std::atan2(dy, dx) * 180.0 / M_PI
                    + uniform(-bearingErrorRadians, bearingErrorRadians) * 180.0 / M_PI;
            detection->estimatedElevationDegrees = std::atan2(dz, horizontalDistance) * 180.0 / M_PI
                    + uniform(-bearingErrorRadians, bearingErrorRadians) * 180.0 / M_PI;
            detection->estimatedElevationDegrees = std::max(-90.0,
                    std::min(90.0, detection->estimatedElevationDegrees));
            detection->receivedLevelDb = receivedLevelDb;
            detection->detectionTime = simTime();
            emit(detectionsSignal, 1L);
            send(detection, "detectionOut");
        }

        // Start the next window one check interval after this window completed.
        const simtime_t nextWindowEnd = simTime() + par("checkInterval");
        if (nextWindowEnd <= batteryLifetime)
            scheduleAt(nextWindowEnd, listenTimer);
    }

    void finish() override
    {
        cancelAndDelete(listenTimer);
    }
};

Define_Module(AcousticPassiveSensorApp);
