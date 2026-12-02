package common.acoustic;

import inet.physicallayer.wireless.common.backgroundnoise.IsotropicScalarBackgroundNoise;

module BandScaledScalarBackgroundNoise extends IsotropicScalarBackgroundNoise
{
    parameters:
        @class(acousticcommon::acoustic::BandScaledScalarBackgroundNoise);
}
