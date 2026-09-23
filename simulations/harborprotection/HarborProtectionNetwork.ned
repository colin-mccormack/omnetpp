package omnetpp.simulations.harborprotection;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.Eth100M;
import inet.node.inet.StandardHost;
import underwaterharbor.nodes.AcousticReadyRouter;
import underwaterharbor.acoustic.BatteryAcousticNode;
import underwaterharbor.acoustic.AcousticChannel;

network HarborProtectionNetwork
{
    parameters:
        @display("bgi=1000,500");
        bool enableAcoustic = default(false);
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
        battery[7]: BatteryAcousticNode if enableAcoustic {
            @display("p=100,350,r,110,7,0;i=device/sensor");
        }
        acousticChannel: AcousticChannel if enableAcoustic {
            @display("p=500,440;i=block/wrx");
        }
    connections:
        r1.ethg[0] <--> Eth100M <--> r2.ethg[0];
        r2.ethg[1] <--> Eth100M <--> r3.ethg[0];
        r3.ethg[1] <--> Eth100M <--> terminalHost.ethg[0];
        for i=0..6, if enableAcoustic {
            battery[i].out --> acousticChannel.fromBattery[i];
            battery[i].in <-- acousticChannel.toBattery[i];
        }
        acousticChannel.toGateway[0] --> r1.acousticIn[0] if enableAcoustic;
        acousticChannel.toGateway[1] --> r2.acousticIn[0] if enableAcoustic;
        acousticChannel.toGateway[2] --> r3.acousticIn[0] if enableAcoustic;
}
