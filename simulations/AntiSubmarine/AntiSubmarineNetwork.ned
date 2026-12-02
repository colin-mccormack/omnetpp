package omnetpp.simulations.AntiSubmarine;

import antisubmarine.nodes.AntiSubmarineAcousticNode;
import antisubmarine.nodes.AntiSubmarineReceiver;
import antisubmarine.terminal.AntiSubmarineTerminalSink;
import common.acoustic.UnderwaterRadioMedium;
import inet.node.ethernet.Eth100M;
import inet.node.inet.StandardHost;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;
import common.objects.TargetObject;
import common.visualization.CommunicationRangeVisualizer;

network AntiSubmarineNetwork
{
    parameters:
        @display("bgb=2200,1400,#145d77,#145d77,1");
        int mobileNodeCount = default(7);
        bool enableObstruction = default(false);
    submodules:
        radioMedium: UnderwaterRadioMedium { @display("p=1000,1200;i=block/tunnel;t=Shared acoustic channel"); }
        obstruction: TargetObject if enableObstruction;
        sceneVisualizer: SceneCanvasVisualizer { @display("p=2050,1250;i=block/app;is=vs;t=Scene projection"); }
        communicationRangeVisualizer: CommunicationRangeVisualizer { @display("p=1950,1300;i=misc/sensor;is=vs;t=Communication ranges"); }
        mobile[mobileNodeCount]: AntiSubmarineAcousticNode {
            parameters:
                role = "mobile";
                @display("p=100,100;i=device/antennatower;is=vs");
        }
        receiver: AntiSubmarineReceiver {
            parameters:
                @display("p=1100,650;i=device/antennatower;t=Fixed acoustic receiver");
        }
        terminalHost: StandardHost {
            parameters:
                numEthInterfaces = 1;
                hasUdp = true;
                mobility.typename = "StationaryMobility";
                mobility.initFromDisplayString = false;
                mobility.initialX = 1700m;
                mobility.initialY = 600m;
                mobility.initialZ = 0m;
                @display("p=1100,570;i=device/server;t=Ethernet terminal");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=1950,1150;i=block/cogwheel;is=vs");
        }
    connections:
        receiver.ethg[0] <--> Eth100M <--> terminalHost.ethg[0];
}
