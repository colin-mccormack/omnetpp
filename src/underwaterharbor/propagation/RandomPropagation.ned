package underwaterharbor.propagation;

import inet.physicallayer.wireless.common.propagation.ConstantSpeedPropagation;

module RandomPropagation extends ConstantSpeedPropagation
{
    parameters:
        @class(inet::physicallayer::RandomPropagation);
        double meanExtraDelay @unit(s) = default(0s); // Mean of the exponential extra propagation delay
}
