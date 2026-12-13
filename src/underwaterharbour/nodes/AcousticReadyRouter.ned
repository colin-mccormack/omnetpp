package underwaterharbour.nodes;

import inet.node.inet.Router;
import inet.physicallayer.wireless.apsk.packetlevel.ApskScalarRadio;
import underwaterharbour.acoustic.AcousticGatewayApp;
import common.nodes.PacketHopHistoryHook;

//
// An INET router with an optional custom-acoustic gateway. The gateway accepts
// an AcousticFrame and immediately hands its payload to INET UDP forwarding.
//
module AcousticReadyRouter extends Router
{
    parameters:
        double acousticX @unit(m) = default(0m);
        double acousticY @unit(m) = default(0m);
        double acousticZ @unit(m) = default(0m);
        string gatewayDestination = default("");
        int gatewayDestPort = default(-1);
        double receiverPerStart = default(-1);
        double receiverPerEnd = default(-1);
        double receiverPerStartTime @unit(s) = default(-1s);
        double receiverPerEndTime @unit(s) = default(-1s);
        // Router inherits mobility from INET NodeBase; configure that instance.
        mobility.typename = "StationaryMobility";
        mobility.initFromDisplayString = false;
        mobility.updateFromDisplayString = false;
        // Acoustic coordinates remain physical; AcousticGatewayApp owns the Qtenv projection.
        mobility.updateDisplayString = false;
        mobility.initialX = acousticX;
        mobility.initialY = acousticY;
        mobility.initialZ = acousticZ;
    gates:
        input acousticRadioIn @loose; // Allow unconnected input gates
    submodules:
        acousticRadio: ApskScalarRadio {
            parameters:
                radioMediumModule = "^.^.radioMedium";
                antenna.mobilityModule = "^.^.mobility";
                initialRadioMode = "transceiver";
                receiver.ignoreInterference = false;
        }
        acousticGateway: AcousticGatewayApp {
            parameters:
                destination = parent.gatewayDestination;
                destPort = parent.gatewayDestPort;
                receiverPerStart = parent.receiverPerStart;
                receiverPerEnd = parent.receiverPerEnd;
                receiverPerStartTime = parent.receiverPerStartTime;
                receiverPerEndTime = parent.receiverPerEndTime;
                @display("p=100,100;i=block/app");
        }
        hopHistory: PacketHopHistoryHook {
            parameters:
                networkProtocolModule = "^.ipv4.ip";
                @display("p=100,160;i=block/app;t=Hop history");
        }
    connections allowunconnected:
        acousticRadioIn --> acousticRadio.radioIn;
        acousticRadio.upperLayerOut --> acousticGateway.acousticIn;
        acousticGateway.socketOut --> at.in++;
        acousticGateway.socketIn <-- at.out++;
}
