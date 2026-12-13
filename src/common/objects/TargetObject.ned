package common.objects;

import inet.mobility.contract.IMobility;
import inet.physicallayer.wireless.noise.NoiseSource;
import inet.physicallayer.wireless.noise.NoiseTransmitter;

module ScheduledFerryNoiseSource extends NoiseSource
{
    parameters:
        @class(common::objects::ScheduledFerryNoiseSource);
        double movementUpdateInterval @unit(s) = default(1s);
        double x @unit(m) = default(0m);
        double y @unit(m) = default(0m);
        double z @unit(m) = default(0m);
        mobility.initFromDisplayString = false;
        mobility.updateFromDisplayString = false;
        mobility.updateDisplayString = false;
        mobility.initialX = x;
        mobility.initialY = y;
        mobility.initialZ = z;
}

module ScheduledFerryNoiseTransmitter extends NoiseTransmitter
{
    parameters:
        @class(common::objects::ScheduledFerryNoiseTransmitter);
        double startX @unit(m) @mutable = default(0m);
        double startY @unit(m) @mutable = default(0m);
        double startZ @unit(m) @mutable = default(0m);
        double endX @unit(m) @mutable = default(0m);
        double endY @unit(m) @mutable = default(0m);
        double endZ @unit(m) @mutable = default(0m);
        bool useRoutePositions @mutable = default(false);
        double routeDuration @unit(s) @mutable = default(0s);
}

module TargetObject {
    parameters:
        double x @unit(m) = default(6200m);
        double y @unit(m) = default(0m);
        double z @unit(m) = default(-5m);
        double movementUpdateInterval @unit(s) = default(1s);
        double noise500HzCenterFrequency @unit(Hz) = default(500Hz);
        double noise500HzBandwidth @unit(Hz) = default(100Hz);
        double noise500HzPower @unit(W) = default(0W);
        double noise3kHzCenterFrequency @unit(Hz) = default(3kHz);
        double noise3kHzBandwidth @unit(Hz) = default(500Hz);
        double noise3kHzPower @unit(W) = default(0W);
        double noise10kHzCenterFrequency @unit(Hz) = default(10kHz);
        double noise10kHzBandwidth @unit(Hz) = default(10kHz);
        double noise10kHzPower @unit(W) = default(0W);
        double noise25kHzCenterFrequency @unit(Hz) = default(25kHz);
        double noise25kHzBandwidth @unit(Hz) = default(3kHz);
        double noise25kHzPower @unit(W) = default(0W);
        string mobilityType = default("common.mobility.ScheduledBonnMotionMobility");
        // Qtenv uses pixels: place physical origin (0,0) at (400,600), then
        // scale metres. Subtract y because canvas y grows downward. This only
        // moves the icon; INET mobility owns the physical position in metres.
        double canvasScale = default(0.1166666667);
        double canvasOriginX = default(400);
        double canvasOriginY = default(600);
        double canvasX = default(canvasOriginX + x / 1m * canvasScale);
        double canvasY = default(canvasOriginY - y / 1m * canvasScale);
        @display("p=$canvasX,$canvasY;i=misc/containership;t=Source z=$z m, 100x20x10 m illustrative");
    submodules:
        mobility: <default(mobilityType)> like IMobility {
            parameters:
                @display("p=100,100");
        }
        noiseSource500Hz: ScheduledFerryNoiseSource {
            parameters:
                x = parent.x;
                y = parent.y;
                z = parent.z;
                movementUpdateInterval = parent.movementUpdateInterval;
                radioMediumModule = "^.^.radioMedium";
                antenna.mobilityModule = "^.^.mobility";
                sleepInterval = 0s;
                transmitter.duration = 31d;
                transmitter.centerFrequency = parent.noise500HzCenterFrequency;
                transmitter.bandwidth = parent.noise500HzBandwidth;
                transmitter.power = parent.noise500HzPower;
                transmitter.typename = "common.objects.ScheduledFerryNoiseTransmitter";
        }
        noiseSource3kHz: ScheduledFerryNoiseSource {
            parameters:
                x = parent.x;
                y = parent.y;
                z = parent.z;
                movementUpdateInterval = parent.movementUpdateInterval;
                radioMediumModule = "^.^.radioMedium";
                antenna.mobilityModule = "^.^.mobility";
                sleepInterval = 0s;
                transmitter.duration = 31d;
                transmitter.centerFrequency = parent.noise3kHzCenterFrequency;
                transmitter.bandwidth = parent.noise3kHzBandwidth;
                transmitter.power = parent.noise3kHzPower;
                transmitter.typename = "common.objects.ScheduledFerryNoiseTransmitter";
        }
        noiseSource10kHz: ScheduledFerryNoiseSource {
            parameters:
                x = parent.x;
                y = parent.y;
                z = parent.z;
                movementUpdateInterval = parent.movementUpdateInterval;
                radioMediumModule = "^.^.radioMedium";
                antenna.mobilityModule = "^.^.mobility";
                sleepInterval = 0s;
                transmitter.duration = 31d;
                transmitter.centerFrequency = parent.noise10kHzCenterFrequency;
                transmitter.bandwidth = parent.noise10kHzBandwidth;
                transmitter.power = parent.noise10kHzPower;
                transmitter.typename = "common.objects.ScheduledFerryNoiseTransmitter";
        }
        noiseSource25kHz: ScheduledFerryNoiseSource {
            parameters:
                x = parent.x;
                y = parent.y;
                z = parent.z;
                movementUpdateInterval = parent.movementUpdateInterval;
                radioMediumModule = "^.^.radioMedium";
                antenna.mobilityModule = "^.^.mobility";
                sleepInterval = 0s;
                transmitter.duration = 31d;
                transmitter.centerFrequency = parent.noise25kHzCenterFrequency;
                transmitter.bandwidth = parent.noise25kHzBandwidth;
                transmitter.power = parent.noise25kHzPower;
                transmitter.typename = "common.objects.ScheduledFerryNoiseTransmitter";
        }
}
