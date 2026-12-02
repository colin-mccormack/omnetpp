package underwaterharbour.nodes;

import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.apsk.packetlevel.ApskScalarRadio;
import underwaterharbour.acoustic.BatteryAcousticApp;
import common.acoustic.PassiveAcousticDetector;

module BatteryAcousticNode
{
    parameters:
        string routeMap = default("a=r1;b=a;c=r2;d=r3;e=r3;f=r3;g=r2");
        string nodeId = default("");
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
        // Qtenv communication-range overlay only; does not limit radio reception.
        double communicationRange @unit(m) = default(1km);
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
        detector: PassiveAcousticDetector {
            parameters:
                nodeId = parent.nodeId;
                sampleInterval = parent.noiseSampleInterval;
                alertInterval = parent.alertInterval;
                detectionThresholdPower = parent.detectionThresholdPower;
                minimumSignalPresentTime = parent.minimumSignalPresentTime;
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
        detector.detectionOut --> app.detectionIn;
        radioIn --> radio.radioIn;
}
