#include "RandomPropagation.h"

#include "inet/physicallayer/wireless/common/signal/Arrival.h"

namespace inet {
namespace physicallayer {

Define_Module(RandomPropagation);

void RandomPropagation::initialize(int stage)
{
    ConstantSpeedPropagation::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        meanExtraDelay = par("meanExtraDelay");
        if (meanExtraDelay < SIMTIME_ZERO)
            throw cRuntimeError("meanExtraDelay must be nonnegative, got %s", meanExtraDelay.str().c_str());
        transmissionCacheTime = simTime();
        extraDelayByTransmissionId.clear();
    }
}

const IArrival *RandomPropagation::computeArrival(const ITransmission *transmission, IMobility *mobility) const
{
    // RadioMedium computes arrival synchronously for all receivers at a
    // transmission's start. Keep the sample for every receiver at this time,
    // then discard the cache when simulation time advances.
    const simtime_t now = simTime();
    if (transmissionCacheTime != now) {
        extraDelayByTransmissionId.clear();
        transmissionCacheTime = now;
    }

    auto it = extraDelayByTransmissionId.find(transmission->getId());
    if (it == extraDelayByTransmissionId.end()) {
        const simtime_t extraDelay = meanExtraDelay == SIMTIME_ZERO ? SIMTIME_ZERO : exponential(meanExtraDelay);
        it = extraDelayByTransmissionId.emplace(transmission->getId(), extraDelay).first;
    }

    const simtime_t extraDelay = it->second;
    const IArrival *baseArrival = ConstantSpeedPropagation::computeArrival(transmission, mobility);
    const simtime_t baseStartPropagationTime = baseArrival->getStartPropagationTime();
    const simtime_t baseEndPropagationTime = baseArrival->getEndPropagationTime();
    const simtime_t totalStartPropagationTime = baseStartPropagationTime + extraDelay;
    const simtime_t totalEndPropagationTime = baseEndPropagationTime + extraDelay;

    EV_INFO << "Acoustic propagation tx=" << transmission->getId()
            << ": distance-based start/end="
            << baseStartPropagationTime.dbl() * 1e3 << "/" << baseEndPropagationTime.dbl() * 1e3 << " ms"
            << ", added exponential delay=" << extraDelay.dbl() * 1e3 << " ms"
            << ", total start/end="
            << totalStartPropagationTime.dbl() * 1e3 << "/" << totalEndPropagationTime.dbl() * 1e3 << " ms"
            << ", final arrival interval=" << baseArrival->getStartTime() + extraDelay
            << ".." << baseArrival->getEndTime() + extraDelay << endl;

    const IArrival *arrival = new Arrival(
        totalStartPropagationTime,
        totalEndPropagationTime,
        baseArrival->getStartTime() + extraDelay,
        baseArrival->getEndTime() + extraDelay,
        transmission->getPreambleDuration(),
        transmission->getHeaderDuration(),
        transmission->getDataDuration(),
        baseArrival->getStartPosition(),
        baseArrival->getEndPosition(),
        baseArrival->getStartOrientation(),
        baseArrival->getEndOrientation());
    delete baseArrival;
    return arrival;
}

} // namespace physicallayer
} // namespace inet
