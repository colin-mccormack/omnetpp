package arcticsurveillance.nodes;

import arcticsurveillance.acoustic.ArcticSurveillanceApp;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.apsk.packetlevel.ApskScalarRadio;

module ArcticSurveillanceReceiver extends StandardHost
{
    parameters:
        string nodeId = default("receiver");
        double x @unit(m) = default(0m);
        double y @unit(m) = default(0m);
        double z @unit(m) = default(-100m);
        double bitrate @unit(bps) = default(1kbps);
        double receiverPerStart = default(-1);
        double receiverPerEnd = default(-1);
        double receiverPerStartTime @unit(s) = default(-1s);
        double receiverPerEndTime @unit(s) = default(-1s);
        double detectionThresholdPower @unit(W) = default(10nW);
        double minimumSignalPresentTime @unit(s) = default(500ms);
        string terminalDestination = default("terminalHost");
        int terminalPort = default(5000);
        mobility.typename = "StationaryMobility";
        mobility.initFromDisplayString = false;
        mobility.updateFromDisplayString = false;
        mobility.updateDisplayString = false;
        mobility.initialX = x;
        mobility.initialY = y;
        mobility.initialZ = z;
        hasUdp = true;
        numEthInterfaces = 1;
        @display("i=device/antennatower;t=Acoustic receiver / Ethernet host");
    gates:
        input acousticRadioIn[3] @loose;
    submodules:
        radio[3]: ApskScalarRadio {
            parameters:
                radioMediumModule = "^.^.radioMedium";
                antenna.mobilityModule = "^.^.mobility";
                initialRadioMode = "receiver";
                transmitter.bitrate = parent.bitrate;
                transmitter.headerLength = 8b;
                receiver.ignoreInterference = false;
        }
        acousticApp: ArcticSurveillanceApp {
            parameters:
                role = "receiver";
                nodeId = parent.nodeId;
                receiverPerStart = parent.receiverPerStart;
                receiverPerEnd = parent.receiverPerEnd;
                receiverPerStartTime = parent.receiverPerStartTime;
                receiverPerEndTime = parent.receiverPerEndTime;
                detectionThresholdPower = parent.detectionThresholdPower;
                minimumSignalPresentTime = parent.minimumSignalPresentTime;
                terminalDestination = parent.terminalDestination;
                terminalPort = parent.terminalPort;
        }
    connections allowunconnected:
        for i=0..2 {
            acousticRadioIn[i] --> radio[i].radioIn;
            radio[i].upperLayerOut --> acousticApp.in++;
        }
        acousticApp.socketOut --> at.in++;
        acousticApp.socketIn <-- at.out++;
}
