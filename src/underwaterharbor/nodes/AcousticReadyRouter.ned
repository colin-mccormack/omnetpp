package underwaterharbor.nodes;

import inet.node.inet.Router;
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
    gates:
        input acousticIn[numAcousticInterfaces] @allowUnconnected;
    submodules:
        acousticGateway: AcousticGatewayApp if numAcousticInterfaces > 0 {
            parameters:
                destination = parent.gatewayDestination;
                destPort = parent.gatewayDestPort;
                @display("p=100,100;i=block/app");
        }
    connections allowunconnected:
        acousticIn[0] --> acousticGateway.acousticIn if numAcousticInterfaces > 0;
        acousticGateway.socketOut --> at.in++ if numAcousticInterfaces > 0;
        acousticGateway.socketIn <-- at.out++ if numAcousticInterfaces > 0;
}
