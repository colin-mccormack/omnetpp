#include "AcousticPathLoss.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include "inet/common/InitStages.h"
#include <omnetpp/checkandcast.h>
#include "inet/physicallayer/wireless/common/contract/packetlevel/IArrival.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/INarrowbandSignalAnalogModel.h"

namespace underwaterharbor {
namespace propagation {

Define_Module(AcousticPathLoss);

void AcousticPathLoss::initialize(int stage)
{
    inet::physicallayer::PathLossBase::initialize(stage);
    if (stage == inet::INITSTAGE_LOCAL) {
        spreadingFactor = par("spreadingFactor").doubleValue();
        effectiveFrequencyHz = par("effectiveFrequency").doubleValue();
        fluctuationStdDevDb = par("fluctuationStdDev").doubleValue();
        fluctuationCorrelationTimeSec = par("fluctuationCorrelationTime").doubleValue();
        if (!std::isfinite(spreadingFactor) || spreadingFactor <= 0 ||
                !std::isfinite(effectiveFrequencyHz) || effectiveFrequencyHz <= 0 ||
                !std::isfinite(fluctuationStdDevDb) || fluctuationStdDevDb < 0 ||
                !std::isfinite(fluctuationCorrelationTimeSec) || fluctuationCorrelationTimeSec <= 0)
            throw omnetpp::cRuntimeError("AcousticPathLoss requires positive finite spreadingFactor, effectiveFrequency, and fluctuationCorrelationTime, and a nonnegative finite fluctuationStdDev");
    }
}

/** Applies spherical spreading plus Thorp absorption to a source level. */
double AcousticPathLoss::transmissionLossDb(double distanceMeters, double frequencyHz, double spreadingFactor)
{
    if (!std::isfinite(distanceMeters) || distanceMeters < 0 || !std::isfinite(frequencyHz) || frequencyHz <= 0 ||
            !std::isfinite(spreadingFactor) || spreadingFactor <= 0)
        throw omnetpp::cRuntimeError("underwater path loss requires a nonnegative distance and positive finite frequency/spreading factor");

    // Thorp's empirical absorption approximation uses frequency in kHz.
    const double frequencyKHz = frequencyHz / 1000.0;
    const double f2 = frequencyKHz * frequencyKHz;
    const double absorptionDbPerKm = 0.11 * f2 / (1 + f2)
            + 44 * f2 / (4100 + f2)
            + 2.75e-4 * f2 + 0.003;
    const double referenceDistanceMeters = std::max(1.0, distanceMeters);
    return 10 * spreadingFactor * std::log10(referenceDistanceMeters)
            + absorptionDbPerKm * referenceDistanceMeters / 1000.0;
}

double AcousticPathLoss::rangeMeters(double lossDb, double frequencyHz, double spreadingFactor)
{
    if (!std::isfinite(lossDb) || lossDb < 0)
        return std::numeric_limits<double>::quiet_NaN();
    if (lossDb == 0)
        return 1.0;

    // Binary search the monotonic loss curve to recover distance from level loss.
    double low = 1.0;
    double high = 1e9;
    if (transmissionLossDb(high, frequencyHz, spreadingFactor) < lossDb)
        return std::numeric_limits<double>::quiet_NaN();
    for (int i = 0; i < 80; ++i) {
        const double middle = (low + high) / 2;
        if (transmissionLossDb(middle, frequencyHz, spreadingFactor) < lossDb)
            low = middle;
        else
            high = middle;
    }
    return (low + high) / 2;
}

double AcousticPathLoss::computePathLoss(inet::mps, inet::Hz frequency, inet::m distance) const
{
    // INET may query path loss with a zero placeholder frequency during setup.
    const double frequencyHz = frequency.get() > 0 ? frequency.get() : effectiveFrequencyHz;
    const double lossDb = transmissionLossDb(distance.get(), frequencyHz, spreadingFactor);
    return std::pow(10.0, -lossDb / 10.0);
}

double AcousticPathLoss::getFluctuationDb(const LinkKey& link, omnetpp::simtime_t time) const
{
    if (fluctuationStdDevDb == 0)
        return 0;

    auto it = linkFluctuations.find(link);
    if (it == linkFluctuations.end()) {
        // Start each link in the stationary distribution of the OU process.
        return linkFluctuations.emplace(link, FluctuationState{time, normal(0, fluctuationStdDevDb, 1)}).first->second.valueDb;
    }

    auto& state = it->second;
    if (time > state.time) {
        const double elapsed = (time - state.time).dbl();
        const double decay = std::exp(-elapsed / fluctuationCorrelationTimeSec);
        const double innovationStdDev = fluctuationStdDevDb * std::sqrt(std::max(0.0, 1.0 - decay * decay));
        state.valueDb = decay * state.valueDb + innovationStdDev * normal(0, 1, 1);
        state.time = time;
    }
    // Repeated queries at the same simulation time reuse the same link sample.
    return state.valueDb;
}

double AcousticPathLoss::computePathLoss(const inet::physicallayer::ITransmission *transmission,
        const inet::physicallayer::IArrival *arrival) const
{
    const auto *analogModel = omnetpp::check_and_cast<const inet::physicallayer::INarrowbandSignalAnalogModel *>(transmission->getAnalogModel());
    const auto& tx = transmission->getStartPosition();
    const auto& rx = arrival->getStartPosition();
    std::array<double, 3> first = {tx.x, tx.y, tx.z};
    std::array<double, 3> second = {rx.x, rx.y, rx.z};
    if (second < first)
        std::swap(first, second);
    const LinkKey link = {first[0], first[1], first[2], second[0], second[1], second[2], analogModel->getCenterFrequency().get()};

    const double frequencyHz = analogModel->getCenterFrequency().get() > 0 ? analogModel->getCenterFrequency().get() : effectiveFrequencyHz;
    const double distanceMeters = tx.distance(rx);
    const double deterministicLossDb = transmissionLossDb(distanceMeters, frequencyHz, spreadingFactor);
    const double fluctuationDb = getFluctuationDb(link, arrival->getStartTime());
    const double fluctuatingLossDb = deterministicLossDb + fluctuationDb;
    return std::pow(10.0, -fluctuatingLossDb / 10.0);
}

inet::m AcousticPathLoss::computeRange(inet::mps, inet::Hz frequency, double loss) const
{
    if (!std::isfinite(loss) || loss <= 0)
        return inet::m(std::numeric_limits<double>::quiet_NaN());
    const double lossDb = -10 * std::log10(loss);
    const double frequencyHz = frequency.get() > 0 ? frequency.get() : effectiveFrequencyHz;
    return inet::m(rangeMeters(lossDb, frequencyHz, spreadingFactor));
}

} // namespace propagation
} // namespace underwaterharbor
