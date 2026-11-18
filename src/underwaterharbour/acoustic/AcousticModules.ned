package underwaterharbour.acoustic;

import inet.applications.contract.IApp;
import inet.applications.udpapp.UdpSink;
import inet.common.SimpleModule;
import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.apsk.packetlevel.ApskScalarRadio;

simple BatteryAcousticApp
{
    parameters:
        string routeMap = default("a=r1;b=a;c=r2;d=r3;e=r3;f=r3;g=r2");
        double bitrate @unit(bps) = default(5kbps);
        double slotDuration @unit(s) = default(125ms);
        int tdmaSlotCount = default(7);
        double batteryLifetime @unit(s) = default(30d);
        double statusReportInterval @unit(s) = default(1200s);
        double receiverPerStart = default(-1);
        double receiverPerEnd = default(-1);
        double receiverPerStartTime @unit(s) = default(-1s);
        double receiverPerEndTime @unit(s) = default(-1s);
        @display("i=misc/listen;is=vs;t=Battery");
        @signal[framesTransmitted](type=long);
        @signal[framesReceiverPerDropped](type=long);
        @signal[framesPhyErrorDropped](type=long);
        @signal[interferenceDetected](type=long);
        @signal[receivedSignalPowerDbm](type=double);
        @signal[minimumSnirDb](type=double);
        @signal[statusPacketsGenerated](type=long);
        @signal[alertPacketsGenerated](type=long);
        @signal[statusPacketsForwarded](type=long);
        @signal[alertPacketsForwarded](type=long);
        @statistic[statusPacketsGenerated](title="generated status packets"; unit=packets; source=statusPacketsGenerated; record=count);
        @statistic[alertPacketsGenerated](title="generated alert packets"; unit=packets; source=alertPacketsGenerated; record=count);
        @statistic[statusPacketsForwarded](title="status packets forwarded by battery"; unit=packets; source=statusPacketsForwarded; record=count);
        @statistic[alertPacketsForwarded](title="alert packets forwarded by battery"; unit=packets; source=alertPacketsForwarded; record=count);
        @statistic[framesTransmitted](title="locally TDMA-transmitted acoustic frames"; unit=frames; source=framesTransmitted; record=count);
        @statistic[framesReceiverPerDropped](title="receiver-PER-dropped acoustic copies"; unit=frames; source=framesReceiverPerDropped; record=count);
        @statistic[framesPhyErrorDropped](title="PHY-error-marked acoustic copies dropped"; unit=frames; source=framesPhyErrorDropped; record=count);
        @statistic[interferenceDetected](title="node-detected PHY-error frames"; unit=frames; source=interferenceDetected; record=count);
        @statistic[receivedSignalPowerDbm](title="received acoustic signal power"; unit=dBm; record=vector);
        @statistic[minimumSnirDb](title="minimum acoustic SNIR"; unit=dB; record=vector);
    gates:
        input in;
        output out;
        input detectionIn;
}

module BatteryAcousticNode
{
    parameters:
        string routeMap = default("a=r1;b=a;c=r2;d=r3;e=r3;f=r3;g=r2");
        double x @unit(m) = default(0m);
        double y @unit(m) = default(0m);
        double z @unit(m) = default(0m);
        double bitrate @unit(bps) = default(5kbps);
        double slotDuration @unit(s) = default(125ms);
        int tdmaSlotCount = default(7);
        double batteryLifetime @unit(s) = default(30d);
        double statusReportInterval @unit(s) = default(1200s);
        // Qtenv guide only; detections use locally measured received power.
        double sensingRadius @unit(m) = default(1km);
        double noiseSampleInterval @unit(s) = default(1s);
        double alertInterval @unit(s) = default(30s);
        double detectionThresholdPower @unit(W) = default(65nW);
        double minimumSignalPresentTime @unit(s) = default(500ms);
        double receiverPerStart = default(-1);
        double receiverPerEnd = default(-1);
        double receiverPerStartTime @unit(s) = default(-1s);
        double receiverPerEndTime @unit(s) = default(-1s);
        @display("i=misc/listen;is=vs;t=Battery");
    gates:
        input radioIn @loose;
    submodules:
        mobility: StationaryMobility {
            parameters:
                initFromDisplayString = false;
                // INET mobility owns the physical 3D position; the app only projects x/y for Qtenv.
                updateDisplayString = false;
                initialX = parent.x;
                initialY = parent.y;
                initialZ = parent.z;
        }
        app: BatteryAcousticApp {
            parameters:
                routeMap = parent.routeMap;
                bitrate = parent.bitrate;
                slotDuration = parent.slotDuration;
                tdmaSlotCount = parent.tdmaSlotCount;
                statusReportInterval = parent.statusReportInterval;
                batteryLifetime = parent.batteryLifetime;
                receiverPerStart = parent.receiverPerStart;
                receiverPerEnd = parent.receiverPerEnd;
                receiverPerStartTime = parent.receiverPerStartTime;
                receiverPerEndTime = parent.receiverPerEndTime;
        }
        sensor: AcousticPassiveSensorApp {
            parameters:
                sampleInterval = parent.noiseSampleInterval;
                alertInterval = parent.alertInterval;
        }
        radio: ApskScalarRadio {
            parameters:
                radioMediumModule = "^.^.radioMedium";
                antenna.mobilityModule = "^.^.mobility";
                initialRadioMode = "transceiver";
                transmitter.bitrate = parent.bitrate;
                transmitter.headerLength = 8b;
                receiver.ignoreInterference = false;
        }
    connections:
        app.out --> radio.upperLayerIn;
        app.in <-- radio.upperLayerOut;
        sensor.detectionOut --> app.detectionIn;
        radioIn --> radio.radioIn;
}

simple AcousticGatewayApp extends SimpleModule like IApp
{
    parameters:
        @class(AcousticGatewayApp);
        string destination;
        int destPort;
        @display("i=block/app;t=Acoustic gateway");
        @signal[framesReceiverPerDropped](type=long);
        @signal[framesPhyErrorDropped](type=long);
        @signal[interferenceDetected](type=long);
        @signal[receivedSignalPowerDbm](type=double);
        @signal[minimumSnirDb](type=double);
        @signal[statusPacketsReceived](type=long);
        @signal[alertPacketsReceived](type=long);
        @signal[statusPacketsForwarded](type=long);
        @signal[alertPacketsForwarded](type=long);
        @statistic[statusPacketsReceived](title="status packets accepted by gateway"; unit=packets; source=statusPacketsReceived; record=count);
        @statistic[alertPacketsReceived](title="alert packets accepted by gateway"; unit=packets; source=alertPacketsReceived; record=count);
        @statistic[statusPacketsForwarded](title="status packets sent to UDP"; unit=packets; source=statusPacketsForwarded; record=count);
        @statistic[alertPacketsForwarded](title="alert packets sent to UDP"; unit=packets; source=alertPacketsForwarded; record=count);
        @statistic[receivedSignalPowerDbm](title="received acoustic signal power"; unit=dBm; record=vector);
        @statistic[minimumSnirDb](title="minimum acoustic SNIR"; unit=dB; record=vector);
        @statistic[framesReceiverPerDropped](title="receiver-PER-dropped acoustic copies"; unit=frames; source=framesReceiverPerDropped; record=count);
        @statistic[framesPhyErrorDropped](title="PHY-error-marked acoustic copies dropped"; unit=frames; source=framesPhyErrorDropped; record=count);
        @statistic[interferenceDetected](title="node-detected PHY-error frames"; unit=frames; source=interferenceDetected; record=count);
    gates:
        input acousticIn;
        input socketIn;
        output socketOut;
}

simple AcousticTerminalSink extends UdpSink
{
    parameters:
        @class(AcousticTerminalSink);
        string packetLogFile = default("");
        @signal[statusPacketsReceived](type=long);
        @signal[alertPacketsReceived](type=long);
        @signal[packetsPhyErrorDropped](type=long);
        @statistic[statusPacketsReceived](title="status packets received by terminal"; unit=packets; source=statusPacketsReceived; record=count);
        @statistic[alertPacketsReceived](title="alert packets received by terminal"; unit=packets; source=alertPacketsReceived; record=count);
        @statistic[packetsPhyErrorDropped](title="PHY-error-marked UDP packets dropped by terminal"; unit=packets; source=packetsPhyErrorDropped; record=count);
        @signal[reportReceivedPowerDbm](type=double);
        @statistic[reportReceivedPowerDbm](title="received power in passive detection report"; unit=dBm; source=reportReceivedPowerDbm; record=vector);
}

simple AcousticPassiveSensorApp
{
    parameters:
        @class(AcousticPassiveSensorApp);
        double sampleInterval @unit(s) = default(1s);
        double alertInterval @unit(s) = default(30s);
        @display("i=block/sensor;t=Passive acoustic sensor");
        @signal[acousticNoiseSamples](type=long);
        @signal[acousticDetections](type=long);
        @statistic[acousticNoiseSamples](title="one-second acoustic noise samples"; unit=samples; source=acousticNoiseSamples; record=count);
        @statistic[acousticDetections](title="positive passive acoustic detections"; unit=detections; source=acousticDetections; record=count);
        @signal[acousticNoisePowerDbm](type=double);
        @statistic[acousticNoisePowerDbm](title="one-second mean acoustic noise power including background"; unit=dBm; source=acousticNoisePowerDbm; record=vector);
        @signal[acousticDisturbancePowerDbm](type=double);
        @statistic[acousticDisturbancePowerDbm](title="one-second mean packetless acoustic disturbance power including background"; unit=dBm; source=acousticDisturbancePowerDbm; record=vector);
        @signal[acousticSignalPresentSeconds](type=double);
        @statistic[acousticSignalPresentSeconds](title="signal-present time in one-second sample"; unit=s; source=acousticSignalPresentSeconds; record=vector);
        @signal[boatDetected](type=long);
        @statistic[boatDetected](title="local acoustic disturbance detection decision"; unit=boolean; source=boatDetected; record=vector);
    gates:
        output detectionOut;
}

simple AcousticCoverageVisualizer
{
    parameters:
        @class(AcousticCoverageVisualizer);
        @display("i=misc/sensor;t=Acoustic coverage");
}
