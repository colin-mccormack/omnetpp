package omnetpp.simulations.harborprotection;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.Eth100M;
import inet.node.inet.StandardHost;
import underwaterharbor.nodes.AcousticReadyRouter;

network HarborProtectionNetwork
{
    parameters:
        @display("bgi=1000,300");
    submodules:
        r1: AcousticReadyRouter {
            parameters:
                numEthInterfaces = 1;
                @display("p=200,150;i=device/router");
        }
        r2: AcousticReadyRouter {
            parameters:
                numEthInterfaces = 2;
                @display("p=425,150;i=device/router");
        }
        r3: AcousticReadyRouter {
            parameters:
                numEthInterfaces = 2;
                @display("p=650,150;i=device/router");
        }
        terminalHost: StandardHost {
            parameters:
                numEthInterfaces = 1;
                @display("p=875,150;i=device/server");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=100,50");
        }
    connections:
        r1.ethg[0] <--> Eth100M <--> r2.ethg[0];
        r2.ethg[1] <--> Eth100M <--> r3.ethg[0];
        r3.ethg[1] <--> Eth100M <--> terminalHost.ethg[0];
}
