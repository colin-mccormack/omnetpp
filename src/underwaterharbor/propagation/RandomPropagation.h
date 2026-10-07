#ifndef __UNDERWATERHARBOR_RANDOMPROPAGATION_H
#define __UNDERWATERHARBOR_RANDOMPROPAGATION_H

#include "inet/physicallayer/wireless/common/propagation/ConstantSpeedPropagation.h"

#include <unordered_map>

namespace inet {
namespace physicallayer {

class RandomPropagation : public ConstantSpeedPropagation
{
  protected:
    simtime_t meanExtraDelay = SIMTIME_ZERO;
    mutable simtime_t transmissionCacheTime = SIMTIME_ZERO;
    mutable std::unordered_map<int, simtime_t> extraDelayByTransmissionId;

  protected:
    virtual void initialize(int stage) override;

  public:
    virtual const IArrival *computeArrival(const ITransmission *transmission, IMobility *mobility) const override;
};

} // namespace physicallayer
} // namespace inet

#endif
