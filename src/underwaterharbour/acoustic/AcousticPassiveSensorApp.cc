#include "AcousticPassiveSensorApp.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "inet/physicallayer/wireless/common/backgroundnoise/IsotropicScalarBackgroundNoise.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IReception.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IScalarSignalAnalogModel.h"

using namespace omnetpp;

/** Records the local acoustic-channel power continuously without reading target state. */
class AcousticPassiveSensorApp : public cSimpleModule, public cListener
{
  private:
    cMessage *sampleTimer = nullptr;
    const inet::physicallayer::IRadio *radio = nullptr;
    struct ReceptionPower {
        double powerW;
        bool packetlessNoise;
    };
    std::map<int, ReceptionPower> activeReceptionPowers;
    double activePowerW = 0;
    double activeNoisePowerW = 0;
    double backgroundPowerW = 0;
    double sampleEnergyJ = 0;
    double sampleNoiseEnergyJ = 0;
    double signalPresentSeconds = 0;
    simtime_t sampleStart;
    simtime_t lastPowerUpdate;
    double sampleInterval = 0;
    double alertInterval = 0;
    double detectionThresholdW = 0;
    double minimumSignalPresentSeconds = 0;
    simtime_t nextAlertTime;
    simtime_t batteryLifetime;
    simsignal_t samplesSignal;
    simsignal_t detectionsSignal;
    simsignal_t noisePowerSignal;
    simsignal_t disturbancePowerSignal;
    simsignal_t signalPresentTimeSignal;
    simsignal_t boatDetectedSignal;
    bool previousDetected = false;

    /**
     * Integrates active and background power through a time boundary.
     * @param time End of the integration interval in simulation time.
     * Updates accumulated energy, signal duration, and last-update time.
     */
    void integrateTo(simtime_t time) {
        const simtime_t from = std::max(lastPowerUpdate, sampleStart);
        const simtime_t to = std::min(time, sampleStart + sampleInterval);
        if (to > from) {
            sampleEnergyJ += (backgroundPowerW + activePowerW) * (to - from).dbl();
            sampleNoiseEnergyJ += (backgroundPowerW + activeNoisePowerW) * (to - from).dbl();
            if (activeNoisePowerW > 0)
                signalPresentSeconds += (to - from).dbl();
        }
        lastPowerUpdate = time;
    }

    /**
     * Processes radio arrival start and end notifications.
     * @param signal Signal identifying whether reception started or ended.
     * @param object Reception object describing the arriving transmission.
     * Integrates power and updates the active-reception totals.
     */
    void receiveSignal(cComponent *, simsignal_t signal, cObject *object, cObject *) override {
        if (signal != inet::physicallayer::IRadioMedium::signalArrivalStartedSignal &&
                signal != inet::physicallayer::IRadioMedium::signalArrivalEndedSignal)
            return;
        const auto *reception = check_and_cast<const inet::physicallayer::IReception *>(object);
        if (reception->getReceiverRadio() != radio)
            return;
        const auto *analog = dynamic_cast<const inet::physicallayer::IScalarSignalAnalogModel *>(reception->getAnalogModel());
        if (analog == nullptr)
            return;

        integrateTo(simTime());
        const int transmissionId = reception->getTransmission()->getId();
        const bool packetlessNoise = reception->getTransmission()->getPacket() == nullptr;
        auto found = activeReceptionPowers.find(transmissionId);
        if (signal == inet::physicallayer::IRadioMedium::signalArrivalStartedSignal) {
            if (found == activeReceptionPowers.end()) {
                const double powerW = analog->getPower().get();
                activeReceptionPowers.emplace(transmissionId, ReceptionPower{powerW, packetlessNoise});
                activePowerW += powerW;
                if (packetlessNoise)
                    activeNoisePowerW += powerW;
            }
        }
        else if (found != activeReceptionPowers.end()) {
            activePowerW -= found->second.powerW;
            if (found->second.packetlessNoise)
                activeNoisePowerW -= found->second.powerW;
            activeReceptionPowers.erase(found);
        }
    }

  protected:
    using cListener::finish;

    /** Ignores boolean-valued signals; this listener uses reception objects. */
    void receiveSignal(cComponent *, simsignal_t, bool, cObject *) override {}
    /** Ignores integer-valued signals; this listener uses reception objects. */
    void receiveSignal(cComponent *, simsignal_t, intval_t, cObject *) override {}
    /** Ignores unsigned-valued signals; this listener uses reception objects. */
    void receiveSignal(cComponent *, simsignal_t, uintval_t, cObject *) override {}
    /** Ignores double-valued signals; this listener uses reception objects. */
    void receiveSignal(cComponent *, simsignal_t, double, cObject *) override {}
    /** Ignores time-valued signals; this listener uses reception objects. */
    void receiveSignal(cComponent *, simsignal_t, const SimTime&, cObject *) override {}
    /** Ignores string-valued signals; this listener uses reception objects. */
    void receiveSignal(cComponent *, simsignal_t, const char *, cObject *) override {}

    /**
     * Loads sensor settings, subscribes to radio arrivals, and starts sampling.
     * Registers result signals and schedules the first sample timer.
     * @throws cRuntimeError if sensor parameters or the radio medium are invalid.
     */
    void initialize() override {
        cModule *battery = getParentModule();
        radio = check_and_cast<const inet::physicallayer::IRadio *>(battery->getSubmodule("radio"));
        sampleInterval = par("sampleInterval").doubleValue();
        alertInterval = par("alertInterval").doubleValue();
        detectionThresholdW = battery->par("detectionThresholdPower").doubleValue();
        minimumSignalPresentSeconds = battery->par("minimumSignalPresentTime").doubleValue();
        batteryLifetime = battery->par("batteryLifetime");
        if (sampleInterval <= 0 || alertInterval < sampleInterval || detectionThresholdW <= 0 ||
                minimumSignalPresentSeconds <= 0 || minimumSignalPresentSeconds > sampleInterval || batteryLifetime <= SIMTIME_ZERO)
            throw cRuntimeError("invalid passive acoustic sensor parameters");

        cModule *network = battery->getParentModule();
        cModule *medium = network->getSubmodule("radioMedium");
        if (medium == nullptr)
            throw cRuntimeError("passive sensor requires radioMedium");
        auto *backgroundNoise = check_and_cast<inet::physicallayer::IsotropicScalarBackgroundNoise *>(
                medium->getSubmodule("backgroundNoise"));
        backgroundPowerW = backgroundNoise->getPower().get();
        medium->subscribe(inet::physicallayer::IRadioMedium::signalArrivalStartedSignal, this);
        medium->subscribe(inet::physicallayer::IRadioMedium::signalArrivalEndedSignal, this);

        samplesSignal = registerSignal("acousticNoiseSamples");
        detectionsSignal = registerSignal("acousticDetections");
        noisePowerSignal = registerSignal("acousticNoisePowerDbm");
        disturbancePowerSignal = registerSignal("acousticDisturbancePowerDbm");
        signalPresentTimeSignal = registerSignal("acousticSignalPresentSeconds");
        boatDetectedSignal = registerSignal("boatDetected");
        sampleTimer = new cMessage("acousticNoiseSampleTimer");
        sampleStart = SIMTIME_ZERO;
        lastPowerUpdate = SIMTIME_ZERO;
        nextAlertTime = sampleInterval;
        scheduleAt(sampleInterval, sampleTimer);
    }

    /**
     * Completes one listening window and schedules the next sample.
     * @param message The owned sample timer; any other message is rejected.
     * Emits power and detection metrics and sends periodic results to the battery app.
     */
    void handleMessage(cMessage *message) override {
        if (message != sampleTimer)
            throw cRuntimeError("passive sensor received an unexpected message");
        if (simTime() > batteryLifetime)
            return;

        integrateTo(simTime());
        const double meanPowerW = sampleEnergyJ / sampleInterval;
        const double meanPowerDbm = 10 * std::log10(meanPowerW / 0.001);
        const double meanDisturbancePowerW = sampleNoiseEnergyJ / sampleInterval;
        const double meanDisturbancePowerDbm = 10 * std::log10(meanDisturbancePowerW / 0.001);
        const bool detected = meanDisturbancePowerW >= detectionThresholdW && signalPresentSeconds >= minimumSignalPresentSeconds;
        emit(samplesSignal, 1L);
        emit(noisePowerSignal, meanPowerDbm);
        emit(disturbancePowerSignal, meanDisturbancePowerDbm);
        emit(signalPresentTimeSignal, signalPresentSeconds);
        emit(boatDetectedSignal, detected ? 1L : 0L);
        if (detected)
            emit(detectionsSignal, 1L);
        if (detected != previousDetected) {
            EV_INFO << "LOCAL_DISTURBANCE " << (detected ? "START" : "CLEAR")
                    << " node=" << char('a' + getParentModule()->getIndex())
                    << " time=" << simTime()
                    << " disturbancePowerDbm=" << meanDisturbancePowerDbm
                    << " totalPowerDbm=" << meanPowerDbm
                    << " signalPresentSeconds=" << signalPresentSeconds << "\n";
            previousDetected = detected;
        }

        // Keep the first alert after the initial one-second sample, then send every 30 seconds.
        if (simTime() >= nextAlertTime) {
            auto *detection = new AcousticDetection(detected ? "passiveAcousticDetection" : "passiveAcousticCheck");
            detection->detected = detected;
            detection->receivedPowerDbm = meanPowerDbm;
            detection->signalPresentSeconds = signalPresentSeconds;
            detection->detectionTime = simTime();
            send(detection, "detectionOut");
            nextAlertTime += alertInterval;
        }

        sampleStart = simTime();
        lastPowerUpdate = simTime();
        sampleEnergyJ = 0;
        sampleNoiseEnergyJ = 0;
        signalPresentSeconds = 0;
        const simtime_t nextSample = simTime() + sampleInterval;
        if (nextSample <= batteryLifetime)
            scheduleAt(nextSample, sampleTimer);
    }

    /**
     * Removes radio subscriptions and releases the sample timer.
     * Cancels and deletes the owned timer.
     */
    void finish() override {
        auto *medium = getParentModule()->getParentModule()->getSubmodule("radioMedium");
        if (medium != nullptr) {
            medium->unsubscribe(inet::physicallayer::IRadioMedium::signalArrivalStartedSignal, this);
            medium->unsubscribe(inet::physicallayer::IRadioMedium::signalArrivalEndedSignal, this);
        }
        cancelAndDelete(sampleTimer);
    }
};

Define_Module(AcousticPassiveSensorApp);
