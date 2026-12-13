package arcticsurveillance.nodes;

import arcticsurveillance.acoustic.ArcticSurveillanceApp;
import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.apsk.packetlevel.ApskScalarRadio;
import common.acoustic.PassiveAcousticDetector;

module ArcticSurveillanceAcousticNode
{
    parameters:
        string nodeId = default("");
        double x @unit(m) = default(0m);
        double y @unit(m) = default(0m);
        double z @unit(m) = default(-100m);
        double bitrate @unit(bps) = default(1bps);
        double dataReportInterval @unit(s) = default(1h);
        double stopTime @unit(s) = default(30d);
        double receiverPerStart = default(-1);
        double receiverPerEnd = default(-1);
        double receiverPerStartTime @unit(s) = default(-1s);
        double receiverPerEndTime @unit(s) = default(-1s);
        double detectionThresholdPower @unit(W) = default(10nW);
        double minimumSignalPresentTime @unit(s) = default(500ms);
        @display("i=device/antennatower;is=vs");
    gates:
        input radioIn @loose;
    submodules:
        mobility: StationaryMobility {
            parameters:
                initFromDisplayString = false;
                updateFromDisplayString = false;
                updateDisplayString = false;
                initialX = parent.x;
                initialY = parent.y;
                initialZ = parent.z;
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
        app: ArcticSurveillanceApp {
            parameters:
                role = "source";
                nodeId = parent.nodeId;
                bitrate = parent.bitrate;
                reportInterval = parent.dataReportInterval;
                stopTime = parent.stopTime;
                detectionThresholdPower = parent.detectionThresholdPower;
                minimumSignalPresentTime = parent.minimumSignalPresentTime;
                receiverPerStart = parent.receiverPerStart;
                receiverPerEnd = parent.receiverPerEnd;
                receiverPerStartTime = parent.receiverPerStartTime;
                receiverPerEndTime = parent.receiverPerEndTime;
        }
        detector: PassiveAcousticDetector {
            parameters:
                nodeId = parent.nodeId;
                detectionThresholdPower = parent.detectionThresholdPower;
        }
    connections allowunconnected:
        radioIn --> radio.radioIn;
        app.out --> radio.upperLayerIn;
        app.detectionIn <-- detector.detectionOut;
        app.in++ <-- radio.upperLayerOut;
}
