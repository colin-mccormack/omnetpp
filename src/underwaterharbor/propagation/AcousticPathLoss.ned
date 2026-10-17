package underwaterharbor.propagation;

import inet.common.Module;
import inet.physicallayer.wireless.common.contract.packetlevel.IPathLoss;

module AcousticPathLoss extends Module like IPathLoss
{
    parameters:
        double spreadingFactor = default(2);
        // Passive source-level estimate frequency; INET radio loss uses the actual radio carrier.
        double effectiveFrequency @unit(Hz) = default(500Hz);
        @class(underwaterharbor::propagation::AcousticPathLoss);
        @display("i=block/control;t=Underwater spreading and absorption");
}
