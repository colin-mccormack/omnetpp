package omnetpp.simulations.ArcticSurveillance;

import arcticsurveillance.nodes.ArcticSurveillanceAcousticNode;
import arcticsurveillance.nodes.ArcticSurveillanceReceiver;
import common.acoustic.UnderwaterRadioMedium;
import inet.node.ethernet.Eth100M;
import inet.node.inet.StandardHost;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;
import common.objects.TargetObject;
import arcticsurveillance.visualization.ArcticSurveillancePositionVisualizer;

network ArcticSurveillanceNetwork
{
    parameters:
        @display("bgb=2200,2400,#145d77,#145d77,1");
        int fixedNodeCount = default(3);
        bool enableObstruction = default(false);
    submodules:
        radioMedium: UnderwaterRadioMedium { @display("p=1000,1200;i=block/tunnel;t=Shared acoustic channel"); }
        obstruction: TargetObject if enableObstruction;
        sceneVisualizer: SceneCanvasVisualizer { @display("p=2050,1250;i=block/app;is=vs;t=Scene projection"); }
        battery[fixedNodeCount]: ArcticSurveillanceAcousticNode {
            parameters:
                @display("i=device/antennatower;is=vs");
        }
        receiver: ArcticSurveillanceReceiver {
            parameters:
                x = 0m;
                y = 0m;
                z = -100m;
                @display("i=device/antennatower;t=Acoustic receiver / Ethernet host");
        }
        terminalHost: StandardHost {
            parameters:
                numEthInterfaces = 1;
                hasUdp = true;
                mobility.typename = "StationaryMobility";
                mobility.initFromDisplayString = false;
                mobility.updateFromDisplayString = false;
                mobility.initialX = 1700m;
                mobility.initialY = 600m;
                mobility.initialZ = 0m;
                @display("i=device/server;t=Ethernet terminal");
        }
        positionVisualizer: ArcticSurveillancePositionVisualizer { @display("p=1950,1050;i=misc/marker;is=vs;t="); }
        configurator: Ipv4NetworkConfigurator {
            @display("p=1950,1150;i=block/cogwheel;is=vs");
        }
    connections:
        receiver.ethg[0] <--> Eth100M <--> terminalHost.ethg[0];
}
