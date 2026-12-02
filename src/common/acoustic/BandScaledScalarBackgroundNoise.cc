#include "inet/physicallayer/wireless/common/backgroundnoise/IsotropicScalarBackgroundNoise.h"

#include <cmath>
#include "inet/common/math/Functions.h"
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarNoise.h"
#include "inet/physicallayer/wireless/common/radio/packetlevel/BandListening.h"

namespace acousticcommon {
namespace acoustic {

class BandScaledScalarBackgroundNoise : public inet::physicallayer::IsotropicScalarBackgroundNoise
{
  public:
    /** Computes background noise power scaled to the listening bandwidth. */
    virtual const inet::physicallayer::INoise *computeNoise(const inet::physicallayer::IListening *listening) const override
    {
        using namespace inet;
        using namespace inet::physicallayer;

        const auto *bandListening = check_and_cast<const BandListening *>(listening);
        const double listeningBandwidthHz = bandListening->getBandwidth().get();
        const double referenceBandwidthHz = bandwidth.get();
        if (!std::isfinite(listeningBandwidthHz) || listeningBandwidthHz <= 0 ||
                !std::isfinite(referenceBandwidthHz) || referenceBandwidthHz <= 0)
            throw cRuntimeError("band-scaled background noise requires positive finite listening and reference bandwidths");

        const W scaledPower(power.get() * listeningBandwidthHz / referenceBandwidthHz);
        const auto& powerFunction = makeShared<math::Boxcar1DFunction<W, simtime_t>>(
                listening->getStartTime(), listening->getEndTime(), scaledPower);
        return new ScalarNoise(listening->getStartTime(), listening->getEndTime(),
                bandListening->getCenterFrequency(), bandListening->getBandwidth(), powerFunction);
    }
};

} // namespace acoustic
} // namespace acousticcommon

Define_Module(acousticcommon::acoustic::BandScaledScalarBackgroundNoise);
