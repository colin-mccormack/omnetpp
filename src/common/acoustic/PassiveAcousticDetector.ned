package common.acoustic;

simple PassiveAcousticDetector
{
    parameters:
        @class(acousticcommon::acoustic::PassiveAcousticDetector);
        string nodeId = default("");
        double sampleInterval @unit(s) = default(1s);
        double alertInterval @unit(s) = default(30s);
        bool aggregatePositiveSamples = default(false);
        double detectionThresholdPower @unit(W) = default(10nW);
        double minimumSignalPresentTime @unit(s) = default(500ms);
        bool matchPacketlessSignalsToRadioBand = default(false);
        @display("i=block/sensor;t=Passive acoustic detector");
        @signal[acousticNoiseSamples](type=long);
        @statistic[acousticNoiseSamples](title="passive acoustic noise samples"; unit=samples; source=acousticNoiseSamples; record=count);
        @signal[acousticDetections](type=long);
        @statistic[acousticDetections](title="positive passive acoustic detections"; unit=detections; source=acousticDetections; record=count);
        @signal[acousticNoisePowerDbm](type=double);
        @statistic[acousticNoisePowerDbm](title="mean total received power"; unit=dBm; source=acousticNoisePowerDbm; record=vector);
        @signal[acousticDisturbancePowerDbm](type=double);
        @statistic[acousticDisturbancePowerDbm](title="mean packetless disturbance power"; unit=dBm; source=acousticDisturbancePowerDbm; record=vector);
        @signal[acousticSignalPresentSeconds](type=double);
        @statistic[acousticSignalPresentSeconds](title="packetless signal-present time"; unit=s; source=acousticSignalPresentSeconds; record=vector);
        @signal[boatDetected](type=long);
        @statistic[boatDetected](title="local passive boat-detection decision"; unit=boolean; source=boatDetected; record=vector);
    gates:
        output detectionOut;
}
