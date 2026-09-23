package underwaterharbor.nodes;

import inet.node.inet.Router;
import inet.physicallayer.wireless.generic.GenericUnitDiskRadio;
import underwaterharbor.acoustic.AcousticGatewayApp;

//
// An INET router with an optional custom-acoustic gateway. The gateway accepts
// an AcousticFrame and immediately hands its payload to INET UDP forwarding.
//
module AcousticReadyRouter extends Router
{
    parameters:
        int numAcousticInterfaces = default(0);
        double acousticX @unit(m) = default(0m);
        double acousticY @unit(m) = default(0m);
        string gatewayDestination = default("");
        int gatewayDestPort = default(-1);
        // Router inherits mobility from INET NodeBase; configure that instance.
        mobility.typename = "StationaryMobility";
        mobility.initFromDisplayString = false;
        // Acoustic coordinates remain physical; AcousticGatewayApp owns the Qtenv projection.
        mobility.updateDisplayString = false;
        mobility.initialX = acousticX;
        mobility.initialY = acousticY;
    gates:
        input acousticRadioIn @loose;
    submodules:
        acousticRadio: GenericUnitDiskRadio if numAcousticInterfaces > 0 {
            parameters:
                radioMediumModule = "^.^.radioMedium";
                antenna.mobilityModule = "^.^.mobility";
                initialRadioMode = "transceiver";
                transmitter.bitrate = 5kbps;
                // GenericUnitDiskRadio requires a non-empty PHY header.
                transmitter.headerLength = 8b;
                transmitter.analogModel.communicationRange = 1km;
                receiver.ignoreInterference = true;
        }
        acousticGateway: AcousticGatewayApp if numAcousticInterfaces > 0 {
            parameters:
                destination = parent.gatewayDestination;
                destPort = parent.gatewayDestPort;
                @display("p=100,100;i=block/app");
        }
    connections allowunconnected:
        acousticRadioIn --> acousticRadio.radioIn if numAcousticInterfaces > 0;
        acousticRadio.upperLayerOut --> acousticGateway.acousticIn if numAcousticInterfaces > 0;
        acousticGateway.socketOut --> at.in++ if numAcousticInterfaces > 0;
        acousticGateway.socketIn <-- at.out++ if numAcousticInterfaces > 0;
}
