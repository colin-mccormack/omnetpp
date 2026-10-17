package underwaterharbor.acoustic;

import inet.applications.contract.IApp;
import inet.applications.udpapp.UdpSink;
import inet.common.SimpleModule;
import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.apsk.packetlevel.ApskScalarRadio;
import inet.physicallayer.wireless.common.medium.ScalarRadioMedium;

simple BatteryAcousticApp
{
    parameters:
        string routeMap = default("a=r1;b=a;c=r2;d=r3;e=r3;f=r3;g=r2");
        double bitrate @unit(bps) = default(5kbps);
        double slotDuration @unit(s) = default(125ms);
        int tdmaSlotCount = default(7);
        double batteryLifetime @unit(s) = default(30d);
        double statusReportInterval @unit(s) = default(1200s);
        @display("i=misc/listen;is=vs;t=Battery");
        @signal[framesGenerated](type=long);
        @signal[framesForwarded](type=long);
        @signal[framesQueued](type=long);
        @signal[framesTransmitted](type=long);
        @signal[framesReceiverPerDropped](type=long);
        @signal[framesPhyErrorDropped](type=long);
        @signal[framesIgnored](type=long);
        @signal[batteryExpired](type=long);
        @signal[statusPacketsGenerated](type=long);
        @signal[alertPacketsGenerated](type=long);
        @signal[acousticDetections](type=long);
        @signal[statusPacketsForwarded](type=long);
        @signal[alertPacketsForwarded](type=long);
        @statistic[statusPacketsGenerated](title="generated status packets"; unit=packets; source=statusPacketsGenerated; record=count);
        @statistic[alertPacketsGenerated](title="generated alert packets"; unit=packets; source=alertPacketsGenerated; record=count);
        @statistic[acousticDetections](title="positive passive acoustic detections"; unit=detections; source=acousticDetections; record=count);
        @statistic[statusPacketsForwarded](title="status packets forwarded by battery"; unit=packets; source=statusPacketsForwarded; record=count);
        @statistic[alertPacketsForwarded](title="alert packets forwarded by battery"; unit=packets; source=alertPacketsForwarded; record=count);
        @statistic[framesGenerated](title="generated acoustic packets"; unit=frames; source=framesGenerated; record=count);
        @statistic[framesForwarded](title="forwarded acoustic packets"; unit=frames; source=framesForwarded; record=count);
        @statistic[framesQueued](title="locally TDMA-queued acoustic frames"; unit=frames; source=framesQueued; record=count);
        @statistic[framesTransmitted](title="locally TDMA-transmitted acoustic frames"; unit=frames; source=framesTransmitted; record=count);
        @statistic[framesReceiverPerDropped](title="receiver-PER-dropped acoustic copies"; unit=frames; source=framesReceiverPerDropped; record=count);
        @statistic[framesPhyErrorDropped](title="PHY-error-marked acoustic copies dropped"; unit=frames; source=framesPhyErrorDropped; record=count);
        @statistic[framesIgnored](title="non-next-hop acoustic copies ignored"; unit=frames; source=framesIgnored; record=count);
        @statistic[batteryExpired](title="battery expiry events"; unit=events; source=batteryExpired; record=count);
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
        double sensingRadius @unit(m) = default(1km);
        double listeningInterval @unit(s) = default(30s);
        double listeningWindow @unit(s) = default(1s);
        double ambientNoiseLevelDb @unit(dB) = default(90dB);
        double detectionMarginDb @unit(dB) = default(20dB);
        double minimumReceivedLevelDb @unit(dB) = default(110dB);
        // Independent uniform error applied to horizontal bearing and elevation.
        double passiveBearingError @unit(deg) = default(2deg);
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
        }
        sensor: AcousticPassiveSensorApp {
            parameters:
                checkInterval = parent.listeningInterval;
                listeningWindow = parent.listeningWindow;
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

module UnderwaterRadioMedium extends ScalarRadioMedium
{
    parameters:
        double packetErrorRate = default(0.5);
        communicationCache.typename = "MapCommunicationCache";
        @display("i=block/tunnel;t=Underwater radio medium");
}

simple AcousticGatewayApp extends SimpleModule like IApp
{
    parameters:
        @class(AcousticGatewayApp);
        string destination;
        int destPort;
        @display("i=block/app;t=Acoustic gateway");
        @signal[framesReceived](type=long);
        @signal[framesForwarded](type=long);
        @signal[framesIgnored](type=long);
        @signal[framesReceiverPerDropped](type=long);
        @signal[framesPhyErrorDropped](type=long);
        @signal[statusPacketsReceived](type=long);
        @signal[alertPacketsReceived](type=long);
        @signal[statusPacketsForwarded](type=long);
        @signal[alertPacketsForwarded](type=long);
        @statistic[statusPacketsReceived](title="status packets accepted by gateway"; unit=packets; source=statusPacketsReceived; record=count);
        @statistic[alertPacketsReceived](title="alert packets accepted by gateway"; unit=packets; source=alertPacketsReceived; record=count);
        @statistic[statusPacketsForwarded](title="status packets sent to UDP"; unit=packets; source=statusPacketsForwarded; record=count);
        @statistic[alertPacketsForwarded](title="alert packets sent to UDP"; unit=packets; source=alertPacketsForwarded; record=count);
        @statistic[framesReceived](title="acoustic frames received"; unit=frames; source=framesReceived; record=count);
        @statistic[framesForwarded](title="UDP acoustic packets forwarded"; unit=frames; source=framesForwarded; record=count);
        @statistic[framesIgnored](title="non-destination acoustic copies ignored"; unit=frames; source=framesIgnored; record=count);
        @statistic[framesReceiverPerDropped](title="receiver-PER-dropped acoustic copies"; unit=frames; source=framesReceiverPerDropped; record=count);
        @statistic[framesPhyErrorDropped](title="PHY-error-marked acoustic copies dropped"; unit=frames; source=framesPhyErrorDropped; record=count);
    gates:
        input acousticIn;
        input socketIn;
        output socketOut;
}

simple AcousticTerminalSink extends UdpSink
{
    parameters:
        @class(AcousticTerminalSink);
        double correlationWindow @unit(s) = default(1s);
        @signal[statusPacketsReceived](type=long);
        @signal[alertPacketsReceived](type=long);
        @signal[packetsPhyErrorDropped](type=long);
        @statistic[statusPacketsReceived](title="status packets received by terminal"; unit=packets; source=statusPacketsReceived; record=count);
        @statistic[alertPacketsReceived](title="alert packets received by terminal"; unit=packets; source=alertPacketsReceived; record=count);
        @statistic[packetsPhyErrorDropped](title="PHY-error-marked UDP packets dropped by terminal"; unit=packets; source=packetsPhyErrorDropped; record=count);
        @signal[obstructionEstimateX](type=double);
        @signal[obstructionEstimateY](type=double);
        @signal[obstructionEstimateZ](type=double);
        @signal[obstructionReportCount](type=long);
        @signal[obstructionContributorCount](type=long);
        @signal[obstructionFitResidual](type=double);
        @statistic[obstructionEstimateX](title="estimated obstruction x coordinate"; unit=m; source=obstructionEstimateX; record=vector);
        @statistic[obstructionEstimateY](title="estimated obstruction y coordinate"; unit=m; source=obstructionEstimateY; record=vector);
        @statistic[obstructionEstimateZ](title="estimated obstruction z coordinate"; unit=m; source=obstructionEstimateZ; record=vector);
        @statistic[obstructionReportCount](title="reports used for obstruction estimate"; unit=reports; source=obstructionReportCount; record=vector);
        @statistic[obstructionContributorCount](title="battery contributors per obstruction estimate"; unit=batteries; source=obstructionContributorCount; record=vector);
        @statistic[obstructionFitResidual](title="obstruction fit residual"; unit=m; source=obstructionFitResidual; record=vector);
        @signal[reportReceivedLevelDb](type=double);
        @signal[reportEstimatedBearingDeg](type=double);
        @signal[reportEstimatedElevationDeg](type=double);
        @statistic[reportReceivedLevelDb](title="received level in passive detection report"; unit=dB; source=reportReceivedLevelDb; record=vector);
        @statistic[reportEstimatedBearingDeg](title="estimated bearing in passive detection report"; unit=deg; source=reportEstimatedBearingDeg; record=vector);
        @statistic[reportEstimatedElevationDeg](title="estimated elevation in passive detection report"; unit=deg; source=reportEstimatedElevationDeg; record=vector);
}

simple AcousticPassiveSensorApp
{
    parameters:
        @class(AcousticPassiveSensorApp);
        double checkInterval @unit(s) = default(30s);
        double listeningWindow @unit(s) = default(1s);
        @display("i=block/sensor;t=Passive acoustic sensor");
        @signal[listeningChecks](type=long);
        @signal[acousticDetections](type=long);
        @statistic[listeningChecks](title="completed passive listening windows"; unit=windows; source=listeningChecks; record=count);
        @statistic[acousticDetections](title="positive passive acoustic detections"; unit=detections; source=acousticDetections; record=count);
    gates:
        output detectionOut;
}

simple AcousticCoverageVisualizer
{
    parameters:
        @class(AcousticCoverageVisualizer);
        @display("i=misc/sensor;t=Acoustic coverage");
}
