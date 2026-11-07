package omnetpp.simulations.AntiSubmarine;

import underwaterharbor.acoustic.AntiSubmarineAcousticNode;
import common.acoustic.UnderwaterRadioMedium;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;

network AntiSubmarineNetwork
{
    parameters:
        @display("bgb=2200,1400,#145d77,#145d77,1");
        int mobileNodeCount = default(7);
    submodules:
        radioMedium: UnderwaterRadioMedium { @display("p=1000,1200;i=block/tunnel;t=Shared acoustic channel"); }
        sceneVisualizer: SceneCanvasVisualizer { @display("p=2050,1250;i=block/app;is=vs;t=Scene projection"); }
        mobile[mobileNodeCount]: AntiSubmarineAcousticNode {
            parameters:
                role = "mobile";
                @display("p=100,100;i=device/antennatower;is=vs");
        }
        relay: AntiSubmarineAcousticNode {
            parameters:
                role = "relay";
                nodeId = "relay";
                x = 1700m;
                y = 600m;
                z = -100m;
                speed = 0mps;
                @display("p=1100,650;i=device/router;t=Fixed relay");
        }
        collectionPoint: AntiSubmarineAcousticNode {
            parameters:
                role = "collector";
                nodeId = "collectionPoint";
                x = 1700m;
                y = 600m;
                z = 0m;
                speed = 0mps;
                @display("p=1100,600;i=device/server;t=Surface collection point");
        }
}
