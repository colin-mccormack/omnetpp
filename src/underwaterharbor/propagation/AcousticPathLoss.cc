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

/**
 * Reads and validates the path-loss parameters during local initialization.
 *
 * @param stage OMNeT++ initialization stage; settings are read at INITSTAGE_LOCAL.
 */
void AcousticPathLoss::initialize(int stage)
{
    inet::physicallayer::PathLossBase::initialize(stage);
    if (stage == inet::INITSTAGE_LOCAL) {
        // Read the INI/NED settings once, then reject values that cannot define a loss model.
        spreadingFactor = par("spreadingFactor").doubleValue();
        effectiveFrequencyHz = par("effectiveFrequency").doubleValue();
        fluctuationStdDevDb = par("fluctuationStdDev").doubleValue();
        fluctuationCorrelationTimeSec = par("fluctuationCorrelationTime").doubleValue();
        const bool spreadingFactorIsInvalid = !std::isfinite(spreadingFactor) || spreadingFactor <= 0;
        const bool frequencyIsInvalid = !std::isfinite(effectiveFrequencyHz) || effectiveFrequencyHz <= 0;
        const bool fluctuationSizeIsInvalid = !std::isfinite(fluctuationStdDevDb) || fluctuationStdDevDb < 0;
        const bool correlationTimeIsInvalid = !std::isfinite(fluctuationCorrelationTimeSec) || fluctuationCorrelationTimeSec <= 0;

        if (spreadingFactorIsInvalid || frequencyIsInvalid || fluctuationSizeIsInvalid || correlationTimeIsInvalid)
            throw omnetpp::cRuntimeError("AcousticPathLoss requires positive finite spreadingFactor, effectiveFrequency, and fluctuationCorrelationTime, and a nonnegative finite fluctuationStdDev");
    }
}

/**
 * Calculates deterministic transmission loss from distance and carrier frequency.
 *
 * Spreading loss and Thorp absorption are returned in decibels. Time-varying
 * channel fluctuation is added later, when INET provides a specific link arrival.
 */
double AcousticPathLoss::transmissionLossDb(double distanceMeters, double frequencyHz, double spreadingFactor)
{
    const bool distanceIsInvalid = !std::isfinite(distanceMeters) || distanceMeters < 0;
    const bool frequencyIsInvalid = !std::isfinite(frequencyHz) || frequencyHz <= 0;
    const bool spreadingFactorIsInvalid = !std::isfinite(spreadingFactor) || spreadingFactor <= 0;
    if (distanceIsInvalid || frequencyIsInvalid || spreadingFactorIsInvalid)
        throw omnetpp::cRuntimeError("underwater path loss requires a nonnegative distance and positive finite frequency/spreading factor (distance=%g m, frequency=%g Hz, spreadingFactor=%g)",
                distanceMeters, frequencyHz, spreadingFactor);

    // Thorp's empirical absorption approximation uses frequency in kHz.
    const double frequencyKHz = frequencyHz / 1000.0;
    const double frequencySquared = frequencyKHz * frequencyKHz;
    const double firstAbsorptionTerm = 0.11 * frequencySquared / (1 + frequencySquared);
    const double secondAbsorptionTerm = 44 * frequencySquared / (4100 + frequencySquared);
    const double thirdAbsorptionTerm = 2.75e-4 * frequencySquared;
    const double constantAbsorptionTerm = 0.003;
    const double absorptionDbPerKm = firstAbsorptionTerm + secondAbsorptionTerm
            + thirdAbsorptionTerm + constantAbsorptionTerm;
    const double referenceDistanceMeters = std::max(1.0, distanceMeters);
    const double spreadingLossDb = 10 * spreadingFactor * std::log10(referenceDistanceMeters);
    const double absorptionLossDb = absorptionDbPerKm * referenceDistanceMeters / 1000.0;
    return spreadingLossDb + absorptionLossDb;
}

/**
 * Finds the distance that produces the supplied deterministic dB loss.
 *
 * @param lossDb Target transmission loss in dB.
 * @param frequencyHz Carrier frequency in hertz.
 * @param spreadingFactor Spreading-loss exponent.
 * @return Estimated distance in metres, or NaN if the target is outside the search range.
 */
double AcousticPathLoss::rangeMeters(double lossDb, double frequencyHz, double spreadingFactor)
{
    const bool lossIsInvalid = !std::isfinite(lossDb) || lossDb < 0;
    if (lossIsInvalid)
        return std::numeric_limits<double>::quiet_NaN();
    if (lossDb == 0)
        return 1.0;

    // Find the distance whose deterministic loss matches the supplied loss.
    // The curve increases with distance, so binary search narrows the interval.
    double lowestPossibleDistance = 1.0;
    double highestPossibleDistance = 1e9;
    const double lossAtHighestDistance = transmissionLossDb(highestPossibleDistance, frequencyHz, spreadingFactor);
    if (lossAtHighestDistance < lossDb)
        return std::numeric_limits<double>::quiet_NaN();
    for (int i = 0; i < 80; ++i) {
        const double candidateDistance = (lowestPossibleDistance + highestPossibleDistance) / 2;
        const double candidateLossDb = transmissionLossDb(candidateDistance, frequencyHz, spreadingFactor);
        if (candidateLossDb < lossDb)
            lowestPossibleDistance = candidateDistance;
        else
            highestPossibleDistance = candidateDistance;
    }
    return (lowestPossibleDistance + highestPossibleDistance) / 2;
}

/**
 * Implements INET's parameter-only path-loss interface.
 * This form has no transmission time or endpoint identities, so it returns
 * deterministic spreading and absorption loss without channel fluctuation.
 *
 * @param propagationSpeed Unused; this model's loss equation has no speed term.
 * @param frequency Carrier frequency required for the range estimate.
 * @param distance Distance between radio endpoints.
 * @return Linear power ratio expected by INET.
 */
double AcousticPathLoss::computePathLoss(inet::mps, inet::Hz frequency, inet::m distance) const
{
    // INET may query path loss with a zero placeholder frequency during setup.
    double frequencyHz = frequency.get();
    if (frequencyHz <= 0)
        frequencyHz = effectiveFrequencyHz;

    const double distanceMeters = distance.get();
    const double lossDb = transmissionLossDb(distanceMeters, frequencyHz, spreadingFactor);
    const double powerRatio = std::pow(10.0, -lossDb / 10.0);
    return powerRatio;
}

/**
 * Maintains one exponentially correlated Gaussian loss sample per link.
 *
 * @param link Stable key made from the two endpoint positions and carrier frequency.
 * @param time Arrival start time used to advance the link's random process.
 * @return Current additional loss in dB; zero when variation is disabled.
 */
double AcousticPathLoss::getFluctuationDb(const LinkKey& link, omnetpp::simtime_t time) const
{
    if (fluctuationStdDevDb == 0)
        return 0;

    // Keep one evolving random value for each link, rather than drawing an
    // unrelated value for every packet on that link.
    auto savedState = linkFluctuations.find(link);
    if (savedState == linkFluctuations.end()) {
        // Start with a zero-mean Gaussian value whose standard deviation is
        // the configured fluctuationStdDev, in dB.
        const double initialFluctuationDb = normal(0, fluctuationStdDevDb, 1);
        FluctuationState initialState;
        initialState.time = time;
        initialState.valueDb = initialFluctuationDb;
        linkFluctuations.emplace(link, initialState);
        return initialFluctuationDb;
    }

    FluctuationState& state = savedState->second;
    if (time > state.time) {
        const double elapsedSeconds = (time - state.time).dbl();
        // Exponential correlation retains more of the old value when less
        // simulation time has passed. The configured time is the decay scale.
        const double retainedFraction = std::exp(-elapsedSeconds / fluctuationCorrelationTimeSec);
        const double remainingVarianceFraction = 1.0 - retainedFraction * retainedFraction;
        const double randomUpdateStdDevDb = fluctuationStdDevDb
                * std::sqrt(std::max(0.0, remainingVarianceFraction));
        // Add only enough Gaussian noise to keep the process at the configured
        // stationary standard deviation as the previous sample decays.
        const double randomUpdateDb = randomUpdateStdDevDb * normal(0, 1, 1);

        state.valueDb = retainedFraction * state.valueDb + randomUpdateDb;
        state.time = time;
    }
    // Repeated queries at the same simulation time reuse the same link sample.
    return state.valueDb;
}

/**
 * Implements INET's per-reception path-loss interface.
 *
 * @param transmission Signal transmission, used for sender position and carrier.
 * @param arrival This receiver's arrival, used for receiver position and time.
 * @return Linear power ratio after deterministic and time-varying loss.
 */
double AcousticPathLoss::computePathLoss(const inet::physicallayer::ITransmission *transmission,
        const inet::physicallayer::IArrival *arrival) const
{
    // INET passes the transmission and this receiver's arrival. The analog
    // model contains the carrier frequency used by the transmitted signal.
    const inet::physicallayer::ITransmissionAnalogModel *transmittedAnalogModel = transmission->getAnalogModel();
    // This path-loss model expects a narrowband signal so it can read one carrier frequency.
    const inet::physicallayer::INarrowbandSignalAnalogModel *narrowbandAnalogModel =
            omnetpp::check_and_cast<const inet::physicallayer::INarrowbandSignalAnalogModel *>(transmittedAnalogModel);

    const inet::Coord& transmitterPosition = transmission->getStartPosition();
    const inet::Coord& receiverPosition = arrival->getStartPosition();
    const inet::Hz transmittedCarrierFrequency = narrowbandAnalogModel->getCenterFrequency();

    std::array<double, 3> firstEndpoint = {
        transmitterPosition.x, transmitterPosition.y, transmitterPosition.z
    };
    std::array<double, 3> secondEndpoint = {
        receiverPosition.x, receiverPosition.y, receiverPosition.z
    };

    // Store the endpoints in coordinate order so both link directions share one fluctuation.
    if (secondEndpoint < firstEndpoint) {
        std::swap(firstEndpoint, secondEndpoint);
    }

    const LinkKey link = {
        firstEndpoint[0], firstEndpoint[1], firstEndpoint[2],
        secondEndpoint[0], secondEndpoint[1], secondEndpoint[2],
        transmittedCarrierFrequency.get()
    };

    double frequencyHz = transmittedCarrierFrequency.get();
    if (frequencyHz <= 0)
        frequencyHz = effectiveFrequencyHz;

    const double distanceMeters = transmitterPosition.distance(receiverPosition);
    // First calculate the distance/frequency loss, then add this link's
    // time-correlated variation in dB.
    const double deterministicLossDb = transmissionLossDb(distanceMeters, frequencyHz, spreadingFactor);
    const double fluctuationDb = getFluctuationDb(link, arrival->getStartTime());
    const double totalLossDb = deterministicLossDb + fluctuationDb;
    // INET expects a linear power ratio, so convert total loss from dB here.
    const double powerRatio = std::pow(10.0, -totalLossDb / 10.0);
    return powerRatio;
}

/**
 * Implements INET's inverse-loss query used for estimating communication range.
 * If INET has no carrier frequency configured, it returns NaN to indicate that
 * this model cannot supply a frequency-specific range estimate.
 *
 * @param propagationSpeed Unused; the loss equation has no speed term.
 * @param frequency Carrier frequency; a non-finite or nonpositive value is unspecified.
 * @param loss Linear power ratio to convert back to distance.
 * @return Estimated range in metres, or NaN when the ratio is invalid.
 */
inet::m AcousticPathLoss::computeRange(inet::mps, inet::Hz frequency, double loss) const
{
    const bool lossIsInvalid = !std::isfinite(loss) || loss <= 0;
    if (lossIsInvalid)
        return inet::m(std::numeric_limits<double>::quiet_NaN());

    // INET's MediumLimitCache uses NaN when no range-estimation frequency is
    // configured. Without a carrier frequency, this model cannot infer a range.
    const double frequencyHz = frequency.get();
    const bool frequencyIsUnspecified = !std::isfinite(frequencyHz) || frequencyHz <= 0;
    if (frequencyIsUnspecified)
        return inet::m(std::numeric_limits<double>::quiet_NaN());

    const double lossDb = -10 * std::log10(loss);
    return inet::m(rangeMeters(lossDb, frequencyHz, spreadingFactor));
}

} // namespace propagation
} // namespace underwaterharbor
