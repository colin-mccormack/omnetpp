#ifndef __UNDERWATERHARBOR_ACOUSTICPATHLOSS_H
#define __UNDERWATERHARBOR_ACOUSTICPATHLOSS_H

#include <array>
#include <map>

#include "inet/physicallayer/wireless/common/base/packetlevel/PathLossBase.h"

namespace underwaterharbor {
namespace propagation {

/** Models spherical spreading and Thorp absorption for underwater acoustic links. */
class AcousticPathLoss : public inet::physicallayer::PathLossBase
{
  private:
    double spreadingFactor = 2;
    double effectiveFrequencyHz = 500;
    double fluctuationStdDevDb = 0;
    double fluctuationCorrelationTimeSec = 1;

    using LinkKey = std::array<double, 7>;
    struct FluctuationState {
        omnetpp::simtime_t time;
        double valueDb;
    };
    mutable std::map<LinkKey, FluctuationState> linkFluctuations;

    double getFluctuationDb(const LinkKey& link, omnetpp::simtime_t time) const;

  protected:
    void initialize(int stage) override;

  public:
    /** Returns transmission loss in dB for a distance in metres and frequency in Hz. */
    static double transmissionLossDb(double distanceMeters, double frequencyHz, double spreadingFactor);
    /** Estimates range in metres by inverting transmission loss in dB. */
    static double rangeMeters(double transmissionLossDb, double frequencyHz, double spreadingFactor);

    /** Returns the linear power ratio used by INET's radio medium. */
    double computePathLoss(inet::mps propagationSpeed, inet::Hz frequency, inet::m distance) const override;
    /** Applies one temporally correlated loss sample to this transmitter-receiver link. */
    double computePathLoss(const inet::physicallayer::ITransmission *transmission,
            const inet::physicallayer::IArrival *arrival) const override;
    /** Returns the distance in metres corresponding to a linear power ratio. */
    inet::m computeRange(inet::mps propagationSpeed, inet::Hz frequency, double loss) const override;
};

} // namespace propagation
} // namespace underwaterharbor

#endif
