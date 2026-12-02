package antisubmarine.nodes;

import inet.physicallayer.wireless.apsk.packetlevel.ApskScalarRadio;
import antisubmarine.acoustic.AntiSubmarineApp;
import antisubmarine.mobility.CircularBounceMobility;
import common.acoustic.PassiveAcousticDetector;

module AntiSubmarineAcousticNode
{
    parameters:
        string role = default("mobile");
        string nodeId = default("");
        double x @unit(m) = default(0m);
        double y @unit(m) = default(0m);
        double z @unit(m) = default(-100m);
        double speed @unit(mps) = default(0mps);
        double boundaryRadius @unit(m) = default(15km);
        double circleCenterX @unit(m) = default(1700m);
        double circleCenterY @unit(m) = default(600m);
        double initialMovementHeading @unit(deg) = default(0deg);
        double statusReportInterval @unit(s) = default(0s);
        double fastReportInterval @unit(s) = default(0s);
        int fastPayloadBytes = default(180);
        double linkRange @unit(m) = default(5km);
        // Qtenv overlay uses the same configured nominal range as forwarding.
        double communicationRange @unit(m) = default(5km);
        double bitrate @unit(bps) = default(1kbps);
        double alohaMaxBackoff @unit(s) = default(5s);
        double receiverPerStart = default(-1);
        double receiverPerEnd = default(-1);
        double receiverPerStartTime @unit(s) = default(-1s);
        double receiverPerEndTime @unit(s) = default(-1s);
        double detectionThresholdPower @unit(W) = default(10nW);
        @display("i=device/antennatower;is=vs");
    gates:
        input radioIn @loose;
    submodules:
        mobility: CircularBounceMobility {
            parameters:
                subjectModule = "^";
                initialX = parent.x;
                initialY = parent.y;
                initialZ = parent.z;
                speed = parent.speed;
                boundaryRadius = parent.boundaryRadius;
                circleCenterX = parent.circleCenterX;
                circleCenterY = parent.circleCenterY;
                initialMovementHeading = parent.initialMovementHeading;
                updateInterval = 1s;
                updateDisplayString = true;
        }
        radio: ApskScalarRadio {
            parameters:
                radioMediumModule = "^.^.radioMedium";
                antenna.mobilityModule = "^.^.mobility";
                initialRadioMode = "transceiver";
                transmitter.bitrate = parent.bitrate;
                receiver.ignoreInterference = false;
        }
        app: AntiSubmarineApp {
            parameters:
                role = parent.role;
                nodeId = parent.nodeId;
                statusReportInterval = parent.statusReportInterval;
                fastReportInterval = parent.fastReportInterval;
                fastPayloadBytes = parent.fastPayloadBytes;
                linkRange = parent.linkRange;
                bitrate = parent.bitrate;
                alohaMaxBackoff = parent.alohaMaxBackoff;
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
        app.in <-- radio.upperLayerOut;
        app.detectionIn <-- detector.detectionOut;
}
