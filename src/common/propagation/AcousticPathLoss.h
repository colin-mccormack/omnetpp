#ifndef __COMMON_PROPAGATION_ACOUSTICPATHLOSS_H
#define __COMMON_PROPAGATION_ACOUSTICPATHLOSS_H

#include <array>
#include <map>

#include "inet/physicallayer/wireless/common/base/packetlevel/PathLossBase.h"

namespace acousticcommon {
namespace propagation {

/** Models spherical spreading, Thorp absorption, and optional correlated transmission-loss variation for underwater acoustic links. */
class AcousticPathLoss : public inet::physicallayer::PathLossBase
{
  private:
    double spreadingFactor = 2;
    double effectiveFrequencyHz = 500;
    double fluctuationStdDevDb = 0;
    double fluctuationCorrelationTimeSec = 1;
    double fluctuationPositionResolutionMeters = 0;
    double lowFrequencyFluctuationFrequencyHz = 0;
    double lowFrequencyFluctuationStdDevDb = 0;
    double lowFrequencyFluctuationCorrelationTimeSec = 0;

    using LinkKey = std::array<double, 7>;
    struct FluctuationState {
        omnetpp::simtime_t time;
        double valueDb;
    };
    mutable std::map<LinkKey, FluctuationState> linkFluctuations;

    /** Gets or advances the saved Gaussian loss variation for one link. */
    double getFluctuationDb(const LinkKey& link, omnetpp::simtime_t time, double standardDeviationDb, double correlationTimeSec) const;

  protected:
    void initialize(int stage) override;

  public:
    /** Calculates deterministic spreading plus Thorp loss. */
    static double transmissionLossDb(double distanceMeters, double frequencyHz, double spreadingFactor);
    /** Estimates distance by inverting the deterministic loss equation. */
    static double rangeMeters(double transmissionLossDb, double frequencyHz, double spreadingFactor);

    /** Computes loss from only propagation speed, frequency, and distance. */
    double computePathLoss(inet::mps propagationSpeed, inet::Hz frequency, inet::m distance) const override;
    /** Computes loss for a specific transmission and receiver arrival. */
    double computePathLoss(const inet::physicallayer::ITransmission *transmission,
            const inet::physicallayer::IArrival *arrival) const override;
    /** Converts a linear loss factor into an estimated range. */
    inet::m computeRange(inet::mps propagationSpeed, inet::Hz frequency, double loss) const override;
};

} // namespace propagation
} // namespace acousticcommon

#endif
