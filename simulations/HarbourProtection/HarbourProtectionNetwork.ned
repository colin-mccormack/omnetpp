package omnetpp.simulations.HarbourProtection;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.Eth100M;
import inet.node.inet.StandardHost;
import underwaterharbour.nodes.AcousticReadyRouter;
import underwaterharbour.nodes.BatteryAcousticNode;
import common.acoustic.UnderwaterRadioMedium;
import common.objects.TargetObject;
import common.visualization.CommunicationRangeVisualizer;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;

network HarbourProtectionNetwork
{
    parameters:
        @display("bgb=2200,1400,#145d77,#145d77,1");
        bool enableAcoustic = default(false);
        bool enableObstruction = default(true);
    submodules:
        radioMedium: UnderwaterRadioMedium if enableAcoustic { @display("p=900,1050;i=block/tunnel"); }
        obstruction: TargetObject if enableAcoustic && enableObstruction;
        sceneVisualizer: SceneCanvasVisualizer if enableAcoustic { @display("p=1950,1250;i=block/app;is=vs;t=Scene projection"); }
        communicationRangeVisualizer: CommunicationRangeVisualizer if enableAcoustic;
        r1: AcousticReadyRouter { parameters: numEthInterfaces = 1; @display("p=400,600;i=device/router"); }
        r2: AcousticReadyRouter { parameters: numEthInterfaces = 2; @display("p=750,600;i=device/router"); }
        r3: AcousticReadyRouter { parameters: numEthInterfaces = 2; @display("p=1100,600;i=device/router"); }
        terminalHost: StandardHost {
            parameters:
                numEthInterfaces = 1;
                // INET mobility writes this fixed physical position to the Qtenv display.
                mobility.typename = "StationaryMobility";
                mobility.initFromDisplayString = false;
                @display("p=1700,600;i=device/server");
        }
        configurator: Ipv4NetworkConfigurator { @display("p=1950,1150;i=block/cogwheel;is=vs;t="); }
        // INET StationaryMobility supplies each battery's configured x/y/z position.
        battery[7]: BatteryAcousticNode if enableAcoustic { @display("p=90,390;i=device/antennatower;is=vs"); }
    connections:
        r1.ethg[0] <--> Eth100M <--> r2.ethg[0];
        r2.ethg[1] <--> Eth100M <--> r3.ethg[0];
        r3.ethg[1] <--> Eth100M <--> terminalHost.ethg[0];
}
