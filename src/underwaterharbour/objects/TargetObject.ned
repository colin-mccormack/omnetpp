package underwaterharbour.objects;

import inet.mobility.contract.IMobility;
import inet.mobility.single.BonnMotionMobility;
import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.noise.NoiseSource;
import inet.physicallayer.wireless.noise.NoiseTransmitter;

module ScheduledFerryNoiseSource extends NoiseSource
{
    parameters:
        @class(underwaterharbour::objects::ScheduledFerryNoiseSource);
        double movementUpdateInterval @unit(s) = default(1s);
        double x @unit(m) = default(0m);
        double y @unit(m) = default(0m);
        double z @unit(m) = default(0m);
        mobility.initFromDisplayString = false;
        mobility.updateDisplayString = false;
        mobility.initialX = x;
        mobility.initialY = y;
        mobility.initialZ = z;
}

module ScheduledFerryNoiseTransmitter extends NoiseTransmitter
{
    parameters:
        @class(underwaterharbour::objects::ScheduledFerryNoiseTransmitter);
        double startX @unit(m) @mutable = default(0m);
        double startY @unit(m) @mutable = default(0m);
        double startZ @unit(m) @mutable = default(0m);
        double endX @unit(m) @mutable = default(0m);
        double endY @unit(m) @mutable = default(0m);
        double endZ @unit(m) @mutable = default(0m);
        bool useRoutePositions @mutable = default(false);
        double routeDuration @unit(s) @mutable = default(0s);
}

simple ScheduledBonnMotionMobility extends BonnMotionMobility
{
    parameters:
        @class(underwaterharbour::objects::ScheduledBonnMotionMobility);
        traceFile @mutable;
}

module TargetObject {
    parameters:
        double x @unit(m) = default(6200m);
        double y @unit(m) = default(0m);
        double z @unit(m) = default(-5m);
        double sourceLevelDb @unit(dB) = default(183dB);
        double sourcePower @unit(W) = default(1.2977W);
        double noiseCenterFrequency @unit(Hz) = default(510Hz);
        double noiseBandwidth @unit(Hz) = default(980Hz);
        string mobilityType = default("StationaryMobility");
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
        noiseSource: ScheduledFerryNoiseSource {
            parameters:
                x = parent.x;
                y = parent.y;
                z = parent.z;
                radioMediumModule = "^.^.radioMedium";
                antenna.mobilityModule = "^.^.mobility";
                sleepInterval = 0s;
                transmitter.duration = 31d;
                transmitter.centerFrequency = parent.noiseCenterFrequency;
                transmitter.bandwidth = parent.noiseBandwidth;
                transmitter.power = parent.sourcePower;
                transmitter.typename = "underwaterharbour.objects.ScheduledFerryNoiseTransmitter";
        }
}
