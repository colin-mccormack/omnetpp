package omnetpp.simulations.harborprotection;

import underwaterharbor.cable.CableLink;
import underwaterharbor.nodes.CableNode;

network HarborProtectionNetwork
{
    parameters:
        double cableLength @unit(m) = default(1km);
        double cablePropagationSpeed @unit(mps) = default(2e8mps);
        double cableDatarate @unit(bps) = default(10Mbps);

        int packetBytes @unit(B) = default(20B);
        int packetCount = default(10);
        double packetStartTime @unit(s) = default(0s);
        double packetInterval @unit(s) = default(60s);

        @display("bgi=1000,300");
    submodules:
        node1: CableNode {
            parameters:
                nodeId = 1;
                sendEnabled = true;
                destinationId = 3;
                packetBytes = parent.packetBytes;
                packetCount = parent.packetCount;
                startTime = parent.packetStartTime;
                sendInterval = parent.packetInterval;
                @display("p=100,150;i=device/pc");
            gates:
                port[1];
        }

        node2: CableNode {
            parameters:
                nodeId = 2;
                sendEnabled = false;
                @display("p=500,150;i=device/router");
            gates:
                port[2];
        }

        node3: CableNode {
            parameters:
                nodeId = 3;
                sendEnabled = true;
                destinationId = 1;
                packetBytes = parent.packetBytes;
                packetCount = parent.packetCount;
                startTime = parent.packetStartTime;
                sendInterval = parent.packetInterval;
                @display("p=900,150;i=device/pc");
            gates:
                port[1];
        }
    connections:
        node1.port$o[0] --> CableLink {
            length = parent.cableLength;
            propagationSpeed = parent.cablePropagationSpeed;
            datarate = parent.cableDatarate;
        } --> node2.port$i[0];

        node2.port$o[0] --> CableLink {
            length = parent.cableLength;
            propagationSpeed = parent.cablePropagationSpeed;
            datarate = parent.cableDatarate;
        } --> node1.port$i[0];

        node2.port$o[1] --> CableLink {
            length = parent.cableLength;
            propagationSpeed = parent.cablePropagationSpeed;
            datarate = parent.cableDatarate;
        } --> node3.port$i[0];

        node3.port$o[0] --> CableLink {
            length = parent.cableLength;
            propagationSpeed = parent.cablePropagationSpeed;
            datarate = parent.cableDatarate;
        } --> node2.port$i[1];
}