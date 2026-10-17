#include "AcousticPathLoss.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include "inet/common/InitStages.h"

namespace underwaterharbor {
namespace propagation {

Define_Module(AcousticPathLoss);

void AcousticPathLoss::initialize(int stage)
{
    inet::physicallayer::PathLossBase::initialize(stage);
    if (stage == inet::INITSTAGE_LOCAL) {
        spreadingFactor = par("spreadingFactor").doubleValue();
        effectiveFrequencyHz = par("effectiveFrequency").doubleValue();
        if (!std::isfinite(spreadingFactor) || spreadingFactor <= 0 ||
                !std::isfinite(effectiveFrequencyHz) || effectiveFrequencyHz <= 0)
            throw omnetpp::cRuntimeError("AcousticPathLoss requires positive finite spreadingFactor and effectiveFrequency");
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
