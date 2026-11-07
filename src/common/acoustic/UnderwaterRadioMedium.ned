package common.acoustic;

import inet.physicallayer.wireless.common.medium.ScalarRadioMedium;

module UnderwaterRadioMedium extends ScalarRadioMedium
{
    parameters:
        double packetErrorRate = default(0.5);
        communicationCache.typename = "MapCommunicationCache";
        @display("i=block/tunnel;t=Underwater radio medium");
}
