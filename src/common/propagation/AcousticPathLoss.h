#ifndef __COMMON_PROPAGATION_ACOUSTICPATHLOSS_H
#define __COMMON_PROPAGATION_ACOUSTICPATHLOSS_H

#include <array>
#include <map>

#include "inet/physicallayer/wireless/common/base/packetlevel/PathLossBase.h"

namespace acousticcommon {
namespace propagation {

/**
 * Models spherical spreading, Thorp absorption, and optional correlated
 * transmission-loss variation for underwater acoustic links.
 */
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

    /**
     * Gets or advances the saved Gaussian loss variation for one link.
     * @param link The endpoint pair and carrier frequency identifying the link.
     * @param time The simulation time at which the link is observed.
     * @return The link's current loss variation in dB.
     */
    double getFluctuationDb(const LinkKey& link, omnetpp::simtime_t time) const;

  protected:
    void initialize(int stage) override;

  public:
    /**
     * Calculates deterministic spreading plus Thorp loss.
     * @param distanceMeters Transmitter-to-receiver distance, in metres.
     * @param frequencyHz Carrier frequency, in hertz.
     * @param spreadingFactor Exponent used by the spreading-loss equation.
     * @return Transmission loss, in dB, before random channel variation.
     */
    static double transmissionLossDb(double distanceMeters, double frequencyHz, double spreadingFactor);
    /**
     * Estimates distance by inverting the deterministic loss equation.
     * @param transmissionLossDb Loss factor expressed as a dB loss value.
     * @param frequencyHz Carrier frequency, in hertz.
     * @param spreadingFactor Exponent used by the spreading-loss equation.
     * @return Estimated distance, in metres, or NaN when no estimate is available.
     */
    static double rangeMeters(double transmissionLossDb, double frequencyHz, double spreadingFactor);

    /**
     * Computes loss from only propagation speed, frequency, and distance.
     * INET uses this form for calculations that do not have a specific packet
     * transmission/arrival. It applies deterministic loss only.
     * @param propagationSpeed Propagation speed supplied by INET; unused by this model.
     * @param frequency Carrier frequency, or zero when INET requests the configured fallback.
     * @param distance Transmitter-to-receiver distance.
     * @return Linear power ratio: 1 means no loss; values nearer zero mean more loss.
     */
    double computePathLoss(inet::mps propagationSpeed, inet::Hz frequency, inet::m distance) const override;
    /**
     * Computes loss for a specific transmission and receiver arrival.
     * This is the normal radio-reception path. It identifies the link and
     * arrival time, then applies deterministic and correlated random loss.
     * @param transmission The outgoing radio transmission, including its carrier and position.
     * @param arrival This receiver's arrival of that transmission, including position and time.
     * @return Linear power ratio: 1 means no loss; values nearer zero mean more loss.
     */
    double computePathLoss(const inet::physicallayer::ITransmission *transmission,
            const inet::physicallayer::IArrival *arrival) const override;
    /**
     * Converts a linear loss factor into an estimated range.
     * The inverse uses deterministic loss; it does not invert a random sample.
     * Returns NaN when INET has not supplied a carrier frequency, because a
     * range estimate cannot be selected for an unspecified frequency.
     * @param propagationSpeed Propagation speed supplied by INET; unused by this model.
     * @param frequency Carrier frequency required for a range estimate.
     * @param loss Linear power ratio returned by a path-loss calculation.
     * @return Estimated range in metres, or NaN for an invalid/unavailable estimate.
     */
    inet::m computeRange(inet::mps propagationSpeed, inet::Hz frequency, double loss) const override;
};

} // namespace propagation
} // namespace underwaterharbor

#endif
