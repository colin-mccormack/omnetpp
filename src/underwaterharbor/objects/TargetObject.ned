package underwaterharbor.objects;

import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.noise.NoiseSource;

module AcousticNoiseSource extends NoiseSource
{
    parameters:
        double x @unit(m) = default(0m);
        double y @unit(m) = default(0m);
        double z @unit(m) = default(0m);
        mobility.initFromDisplayString = false;
        mobility.updateDisplayString = false;
        mobility.initialX = x;
        mobility.initialY = y;
        mobility.initialZ = z;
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
        mobility: StationaryMobility {
            parameters:
                initFromDisplayString = false;
                updateDisplayString = false;
                initialX = parent.x;
                initialY = parent.y;
                initialZ = parent.z;
        }
        noiseSource: AcousticNoiseSource {
            parameters:
                x = parent.x;
                y = parent.y;
                z = parent.z;
                radioMediumModule = "^.^.radioMedium";
                sleepInterval = 0s;
                transmitter.duration = 31d;
                transmitter.centerFrequency = parent.noiseCenterFrequency;
                transmitter.bandwidth = parent.noiseBandwidth;
                transmitter.power = parent.sourcePower;
        }
}
