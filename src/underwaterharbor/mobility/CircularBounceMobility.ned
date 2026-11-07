package underwaterharbor.mobility;

import inet.mobility.base.MobilityBase;

simple CircularBounceMobility extends MobilityBase
{
    parameters:
        @class(underwaterharbor::mobility::CircularBounceMobility);
        double speed @unit(mps);
        double boundaryRadius @unit(m);
        double circleCenterX @unit(m);
        double circleCenterY @unit(m);
        double initialMovementHeading @unit(deg);
        double initialX @unit(m) = default(0m);
        double initialY @unit(m) = default(0m);
        double initialZ @unit(m) = default(0m);
        double updateInterval @unit(s) = default(1s);
        bool faceForward = default(true);
}
