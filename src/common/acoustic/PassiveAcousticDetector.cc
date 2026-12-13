#include <algorithm>
#include <cmath>
#include <map>
#include <string>

#include <omnetpp.h>

#include "AcousticDetection.h"
#include "inet/physicallayer/wireless/common/backgroundnoise/IsotropicScalarBackgroundNoise.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IReception.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/INarrowbandSignalAnalogModel.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IScalarSignalAnalogModel.h"

using namespace omnetpp;

namespace acousticcommon::acoustic {

/** Measures packetless channel noise without reading boat or route state. */
class PassiveAcousticDetector : public cSimpleModule, public cListener
{
  private:
    struct ActiveReception {
        double powerW;
        bool packetless;
    };

    cMessage *sampleTimer = nullptr;
    const inet::physicallayer::IRadio *radio = nullptr;
    std::map<int, ActiveReception> activeReceptions;
    double activePowerW = 0;
    double activeNoiseW = 0;
    double backgroundPowerW = 0;
    double sampleEnergyJ = 0;
    double disturbanceEnergyJ = 0;
    double signalPresentSeconds = 0;
    double sampleInterval = 0;
    double alertInterval = 0;
    double detectionThresholdW = 0;
    double minimumSignalPresentSeconds = 0;
    bool aggregatePositiveSamples = false;
    bool matchPacketlessSignalsToRadioBand = false;
    double receiverCenterFrequencyHz = 0;
    double receiverBandwidthHz = 0;
    int positiveSamplesInWindow = 0;
    double positiveSampleTimeSum = 0;
    simtime_t sampleStart;
    simtime_t lastPowerUpdate;
    simtime_t nextAlertTime;
    cModule *medium = nullptr;
    std::string nodeId;
    bool previousDetected = false;
    simsignal_t samplesSignal;
    simsignal_t detectionsSignal;
    simsignal_t totalPowerSignal;
    simsignal_t disturbancePowerSignal;
    simsignal_t signalPresentSignal;
    simsignal_t detectedSignal;

    /** Integrates active signal power and packetless noise up to the given time. */
    void integrateTo(simtime_t time)
    {
        const simtime_t from = std::max(lastPowerUpdate, sampleStart);
        const simtime_t to = std::min(time, sampleStart + SimTime(sampleInterval));
        if (to > from) {
            const double elapsed = (to - from).dbl();
            sampleEnergyJ += (backgroundPowerW + activePowerW) * elapsed;
            disturbanceEnergyJ += (backgroundPowerW + activeNoiseW) * elapsed;
            if (activeNoiseW > 0)
                signalPresentSeconds += elapsed;
        }
        lastPowerUpdate = time;
    }

    /** Tracks radio reception start and end events for this node's receiver. */
    void receiveSignal(cComponent *, simsignal_t signal, cObject *object, cObject *) override
    {
        if (signal != inet::physicallayer::IRadioMedium::signalArrivalStartedSignal &&
                signal != inet::physicallayer::IRadioMedium::signalArrivalEndedSignal)
            return;
        const auto *reception = check_and_cast<const inet::physicallayer::IReception *>(object);
        if (reception->getReceiverRadio() != radio)
            return;
        const auto *analog = dynamic_cast<const inet::physicallayer::IScalarSignalAnalogModel *>(
                reception->getAnalogModel());
        if (analog == nullptr)
            return;

        const double powerW = analog->getPower().get();
        double measuredPowerW = powerW;
        if (matchPacketlessSignalsToRadioBand) {
            const auto *narrowband = dynamic_cast<const inet::physicallayer::INarrowbandSignalAnalogModel *>(
                    reception->getAnalogModel());
            measuredPowerW = 0;
            if (narrowband != nullptr) {
                const double signalCenterFrequencyHz = narrowband->getCenterFrequency().get();
                const double signalBandwidthHz = narrowband->getBandwidth().get();
                if (!std::isfinite(signalCenterFrequencyHz) || !std::isfinite(signalBandwidthHz) || signalBandwidthHz <= 0)
                    throw cRuntimeError("passive detector received an invalid narrowband signal at %s", nodeId.c_str());
                const double overlapHz = std::max(0.0,
                        std::min(receiverCenterFrequencyHz + receiverBandwidthHz / 2,
                                signalCenterFrequencyHz + signalBandwidthHz / 2) -
                        std::max(receiverCenterFrequencyHz - receiverBandwidthHz / 2,
                                signalCenterFrequencyHz - signalBandwidthHz / 2));
                // The model uses flat power spectral density across each signal band.
                measuredPowerW = powerW * overlapHz / signalBandwidthHz;
            }
        }

        integrateTo(simTime());
        const int id = reception->getTransmission()->getId();
        const bool packetless = reception->getTransmission()->getPacket() == nullptr;
        auto found = activeReceptions.find(id);
        if (signal == inet::physicallayer::IRadioMedium::signalArrivalStartedSignal) {
            if (found == activeReceptions.end()) {
                activeReceptions.emplace(id, ActiveReception{measuredPowerW, packetless});
                activePowerW += measuredPowerW;
                if (packetless)
                    activeNoiseW += measuredPowerW;
            }
        }
        else if (found != activeReceptions.end()) {
            activePowerW -= found->second.powerW;
            if (found->second.packetless)
                activeNoiseW -= found->second.powerW;
            activeReceptions.erase(found);
        }
    }

  protected:
    using cListener::finish;

    /** Ignores boolean signals unrelated to radio reception events. */
    void receiveSignal(cComponent *, simsignal_t, bool, cObject *) override {}
    /** Ignores integer signals unrelated to radio reception events. */
    void receiveSignal(cComponent *, simsignal_t, intval_t, cObject *) override {}
    /** Ignores unsigned signals unrelated to radio reception events. */
    void receiveSignal(cComponent *, simsignal_t, uintval_t, cObject *) override {}
    /** Ignores real-valued signals unrelated to radio reception events. */
    void receiveSignal(cComponent *, simsignal_t, double, cObject *) override {}
    /** Ignores time-valued signals unrelated to radio reception events. */
    void receiveSignal(cComponent *, simsignal_t, const SimTime&, cObject *) override {}
    /** Ignores string-valued signals unrelated to radio reception events. */
    void receiveSignal(cComponent *, simsignal_t, const char *, cObject *) override {}

    /** Reads detector settings and subscribes to radio-medium reception events. */
    void initialize() override
    {
        cModule *node = getParentModule();
        radio = check_and_cast<const inet::physicallayer::IRadio *>(node->getSubmodule("radio"));
        medium = node->getParentModule()->getSubmodule("radioMedium");
        if (medium == nullptr)
            throw cRuntimeError("passive detector requires radioMedium");
        nodeId = par("nodeId").stdstringValue();
        if (nodeId.empty())
            nodeId = node->getFullName();
        sampleInterval = par("sampleInterval").doubleValue();
        alertInterval = par("alertInterval").doubleValue();
        aggregatePositiveSamples = par("aggregatePositiveSamples").boolValue();
        matchPacketlessSignalsToRadioBand = par("matchPacketlessSignalsToRadioBand").boolValue();
        detectionThresholdW = par("detectionThresholdPower").doubleValue();
        minimumSignalPresentSeconds = par("minimumSignalPresentTime").doubleValue();
        if (!std::isfinite(sampleInterval) || sampleInterval <= 0 ||
                !std::isfinite(alertInterval) || alertInterval < sampleInterval ||
                !std::isfinite(detectionThresholdW) || detectionThresholdW <= 0 ||
                !std::isfinite(minimumSignalPresentSeconds) || minimumSignalPresentSeconds <= 0 ||
                minimumSignalPresentSeconds > sampleInterval)
            throw cRuntimeError("invalid passive detector parameters at %s", nodeId.c_str());

        auto *noise = check_and_cast<inet::physicallayer::IsotropicScalarBackgroundNoise *>(
                medium->getSubmodule("backgroundNoise"));
        cModule *radioModule = node->getSubmodule("radio");
        if (matchPacketlessSignalsToRadioBand) {
            receiverCenterFrequencyHz = radioModule->par("centerFrequency").doubleValue();
            receiverBandwidthHz = radioModule->par("bandwidth").doubleValue();
            if (!std::isfinite(receiverCenterFrequencyHz) || receiverCenterFrequencyHz <= 0 ||
                    !std::isfinite(receiverBandwidthHz) || receiverBandwidthHz <= 0)
                throw cRuntimeError("passive detector requires positive finite radio center frequency and bandwidth at %s",
                        nodeId.c_str());
        }
        const double listeningBandwidthHz = radioModule->par("bandwidth").doubleValue();
        const double referenceBandwidthHz = noise->par("bandwidth").doubleValue();
        if (!std::isfinite(listeningBandwidthHz) || listeningBandwidthHz <= 0 ||
                !std::isfinite(referenceBandwidthHz) || referenceBandwidthHz <= 0)
            throw cRuntimeError("passive detector requires positive finite listening and background reference bandwidths at %s",
                    nodeId.c_str());
        // Match BandScaledScalarBackgroundNoise::computeNoise(): background
        // power is a flat spectral-density reference integrated over this radio's band.
        backgroundPowerW = noise->getPower().get() * listeningBandwidthHz / referenceBandwidthHz;
        if (matchPacketlessSignalsToRadioBand)
            EV_INFO << "PASSIVE_DETECTOR_BAND_MATCH node=" << nodeId
                    << " centerFrequencyHz=" << receiverCenterFrequencyHz
                    << " bandwidthHz=" << receiverBandwidthHz << '\n';
        medium->subscribe(inet::physicallayer::IRadioMedium::signalArrivalStartedSignal, this);
        medium->subscribe(inet::physicallayer::IRadioMedium::signalArrivalEndedSignal, this);

        samplesSignal = registerSignal("acousticNoiseSamples");
        detectionsSignal = registerSignal("acousticDetections");
        totalPowerSignal = registerSignal("acousticNoisePowerDbm");
        disturbancePowerSignal = registerSignal("acousticDisturbancePowerDbm");
        signalPresentSignal = registerSignal("acousticSignalPresentSeconds");
        detectedSignal = registerSignal("boatDetected");
        sampleTimer = new cMessage("passiveAcousticSampleTimer");
        sampleStart = SIMTIME_ZERO;
        lastPowerUpdate = SIMTIME_ZERO;
        nextAlertTime = alertInterval;
        scheduleAt(sampleInterval, sampleTimer);
    }

    /** Samples the current noise window and schedules the next detector check. */
    void handleMessage(cMessage *message) override
    {
        if (message != sampleTimer)
            throw cRuntimeError("passive detector received unexpected message %s", message->getName());

        integrateTo(simTime());
        const double totalPowerW = sampleEnergyJ / sampleInterval;
        const double disturbancePowerW = disturbanceEnergyJ / sampleInterval;
        const double totalDbm = 10 * std::log10(totalPowerW / 0.001);
        const double disturbanceDbm = 10 * std::log10(disturbancePowerW / 0.001);
        const bool detected = disturbancePowerW >= detectionThresholdW &&
                signalPresentSeconds >= minimumSignalPresentSeconds;
        emit(samplesSignal, 1L);
        emit(totalPowerSignal, totalDbm);
        emit(disturbancePowerSignal, disturbanceDbm);
        emit(signalPresentSignal, signalPresentSeconds);
        emit(detectedSignal, detected ? 1L : 0L);
        if (detected)
            emit(detectionsSignal, 1L);
        if (aggregatePositiveSamples && detected) {
            ++positiveSamplesInWindow;
            positiveSampleTimeSum += simTime().dbl();
        }
        if (detected != previousDetected) {
            EV_INFO << "LOCAL_BOAT_DETECTION state=" << (detected ? "START" : "CLEAR")
                    << " node=" << nodeId << " time=" << simTime()
                    << " disturbancePowerDbm=" << disturbanceDbm
                    << " signalPresentSeconds=" << signalPresentSeconds << '\n';
            previousDetected = detected;
        }
        if (simTime() >= nextAlertTime) {
            const bool alertDetected = aggregatePositiveSamples ? positiveSamplesInWindow > 0 : detected;
            auto *result = new AcousticDetection(alertDetected ? "passiveBoatDetection" : "passiveBoatCheck");
            result->detected = alertDetected;
            result->receivedPowerDbm = disturbanceDbm;
            result->signalPresentSeconds = signalPresentSeconds;
            result->detectionTime = aggregatePositiveSamples && positiveSamplesInWindow > 0
                    ? SimTime(positiveSampleTimeSum / positiveSamplesInWindow) : simTime();
            send(result, "detectionOut");
            positiveSamplesInWindow = 0;
            positiveSampleTimeSum = 0;
            nextAlertTime += alertInterval;
        }

        sampleStart = simTime();
        lastPowerUpdate = simTime();
        sampleEnergyJ = 0;
        disturbanceEnergyJ = 0;
        signalPresentSeconds = 0;
        scheduleAt(simTime() + sampleInterval, sampleTimer);
    }

    /** Unsubscribes from reception signals and deletes the sampling timer. */
    void finish() override
    {
        if (medium != nullptr) {
            medium->unsubscribe(inet::physicallayer::IRadioMedium::signalArrivalStartedSignal, this);
            medium->unsubscribe(inet::physicallayer::IRadioMedium::signalArrivalEndedSignal, this);
        }
        cancelAndDelete(sampleTimer);
    }
};

} // namespace acousticcommon::acoustic

Define_Module(acousticcommon::acoustic::PassiveAcousticDetector);
