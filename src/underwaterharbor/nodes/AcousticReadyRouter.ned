package underwaterharbor.nodes;

import inet.node.inet.Router;

//
// An INET Router with a reserved boundary for a future acoustic interface.
//
// The acoustic gate vector defaults to zero and is intentionally not connected
// to the INET protocol stack in this baseline. A later change must provide and
// validate the acoustic MAC, PHY, propagation, and energy components before an
// acoustic interface is enabled.
//
module AcousticReadyRouter extends Router
{
    parameters:
        int numAcousticInterfaces = default(0);
    gates:
        inout acoustic[numAcousticInterfaces] @allowUnconnected;
}
