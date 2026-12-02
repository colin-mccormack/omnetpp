package antisubmarine.nodes;

import inet.physicallayer.wireless.apsk.packetlevel.ApskScalarRadio;
import inet.node.inet.StandardHost;
import antisubmarine.acoustic.AntiSubmarineApp;

module AntiSubmarineReceiver extends StandardHost
{
    parameters:
        string nodeId = default("receiver");
        double x @unit(m) = default(1700m);
        double y @unit(m) = default(600m);
        double z @unit(m) = default(-100m);
        double bitrate @unit(bps) = default(1kbps);
        string packetLogFile = default("");
        string terminalDestination = default("terminalHost");
        int terminalPort = default(5000);
        double receiverPerStart = default(-1);
        double receiverPerEnd = default(-1);
        double receiverPerStartTime @unit(s) = default(-1s);
        double receiverPerEndTime @unit(s) = default(-1s);
        mobility.typename = "StationaryMobility";
        mobility.initFromDisplayString = false;
        mobility.updateDisplayString = false;
        mobility.initialX = x;
        mobility.initialY = y;
        mobility.initialZ = z;
        hasUdp = true;
        numEthInterfaces = 1;
        @display("i=device/antennatower;t=Acoustic receiver / Ethernet gateway");
    gates:
        input acousticRadioIn @loose;
    submodules:
        radio: ApskScalarRadio {
            parameters:
                radioMediumModule = "^.^.radioMedium";
                antenna.mobilityModule = "^.^.mobility";
                initialRadioMode = "receiver";
                transmitter.bitrate = parent.bitrate;
                receiver.ignoreInterference = false;
        }
        acousticApp: AntiSubmarineApp {
            parameters:
                role = "receiver";
                nodeId = parent.nodeId;
                packetLogFile = parent.packetLogFile;
                bitrate = parent.bitrate;
                terminalDestination = parent.terminalDestination;
                terminalPort = parent.terminalPort;
                receiverPerStart = parent.receiverPerStart;
                receiverPerEnd = parent.receiverPerEnd;
                receiverPerStartTime = parent.receiverPerStartTime;
                receiverPerEndTime = parent.receiverPerEndTime;
        }
    connections allowunconnected:
        acousticRadioIn --> radio.radioIn;
        radio.upperLayerOut --> acousticApp.in;
        acousticApp.socketOut --> at.in++;
        acousticApp.socketIn <-- at.out++;
}
