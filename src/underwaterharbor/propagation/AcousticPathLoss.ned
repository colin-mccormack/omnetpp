package underwaterharbor.propagation;

import inet.common.Module;
import inet.physicallayer.wireless.common.contract.packetlevel.IPathLoss;

module AcousticPathLoss extends Module like IPathLoss
{
    parameters:
        double spreadingFactor = default(2);
        // Passive source-level estimate frequency; INET radio loss uses the actual radio carrier.
        double effectiveFrequency @unit(Hz) = default(500Hz);
        // Stationary standard deviation and exponential correlation time of transmission-loss variation.
        double fluctuationStdDev @unit(dB) = default(0dB);
        double fluctuationCorrelationTime @unit(s) = default(1s);
        @class(underwaterharbor::propagation::AcousticPathLoss);
        @display("i=block/control;t=Underwater spreading and absorption");
}
