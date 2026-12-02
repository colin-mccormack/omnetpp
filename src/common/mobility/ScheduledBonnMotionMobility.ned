package common.mobility;

import inet.mobility.single.BonnMotionMobility;

simple ScheduledBonnMotionMobility extends BonnMotionMobility
{
    parameters:
        @class(common::mobility::ScheduledBonnMotionMobility);
        traceFile @mutable;
}
