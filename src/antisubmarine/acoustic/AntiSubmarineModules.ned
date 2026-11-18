package antisubmarine.acoustic;

import inet.physicallayer.wireless.apsk.packetlevel.ApskScalarRadio;
import inet.applications.udpapp.UdpSink;
import inet.node.inet.Router;
import antisubmarine.mobility.CircularBounceMobility;
import common.nodes.PacketHopHistoryHook;

simple AntiSubmarineApp
{
    parameters:
        @class(antisubmarine::acoustic::AntiSubmarineApp);
        string role;
        string nodeId = default("");
        string packetLogFile = default("");
        string terminalDestination = default("");
        int terminalPort = default(-1);
        double alohaMaxBackoff @unit(s) = default(5s);
        double statusReportInterval @unit(s) = default(0s);
        double fastReportInterval @unit(s) = default(0s);
        int fastPayloadBytes = default(180);
        double linkRange @unit(m) = default(5km);
        double bitrate @unit(bps) = default(1kbps);
        @signal[status60PacketsGenerated](type=long);
        @signal[status180PacketsGenerated](type=long);
        @signal[reportsReceivedAtRelay](type=long);
        @signal[reportsForwardedByRelay](type=long);
        @signal[receiverPerDrops](type=long);
        @signal[phyErrorDrops](type=long);
        @statistic[status60PacketsGenerated](title="60 B status reports generated"; unit=packets; source=status60PacketsGenerated; record=count);
        @statistic[status180PacketsGenerated](title="180 B reports generated"; unit=packets; source=status180PacketsGenerated; record=count);
        @statistic[reportsReceivedAtRelay](title="unique reports accepted by relay"; unit=packets; source=reportsReceivedAtRelay; record=count);
        @statistic[reportsForwardedByRelay](title="reports forwarded by relay"; unit=packets; source=reportsForwardedByRelay; record=count);
        @statistic[receiverPerDrops](title="receiver-side packet error drops"; unit=frames; source=receiverPerDrops; record=count);
        @statistic[phyErrorDrops](title="PHY error-marked frames dropped"; unit=frames; source=phyErrorDrops; record=count);
        @display("i=block/app;t=Anti-submarine reporting");
    gates:
        input in;
        output out;
        input socketIn;
        output socketOut;
}

simple AntiSubmarineTerminalSink extends UdpSink
{
    parameters:
        @class(antisubmarine::acoustic::AntiSubmarineTerminalSink);
        string packetLogFile = default("");
        @signal[reportsReceivedAtCollector](type=long);
        @signal[endToEndDelay](type=simtime_t);
        @statistic[reportsReceivedAtCollector](title="reports received by collection point"; unit=packets; source=reportsReceivedAtCollector; record=count);
        @statistic[endToEndDelay](title="report generation-to-collection delay"; unit=s; source=endToEndDelay; record=vector,mean);
}

module AntiSubmarineRelay extends Router
{
    parameters:
        string nodeId = default("relay");
        double x @unit(m) = default(1700m);
        double y @unit(m) = default(600m);
        double z @unit(m) = default(-100m);
        double linkRange @unit(m) = default(5km);
        double bitrate @unit(bps) = default(1kbps);
        double alohaMaxBackoff @unit(s) = default(5s);
        string packetLogFile = default("");
        string terminalDestination = default("terminalHost");
        int terminalPort = default(5000);
        mobility.typename = "StationaryMobility";
        mobility.initFromDisplayString = false;
        mobility.updateDisplayString = false;
        mobility.initialX = x;
        mobility.initialY = y;
        mobility.initialZ = z;
        hasUdp = true;
        numEthInterfaces = 1;
        @display("i=device/router;t=Acoustic relay / Ethernet gateway");
    gates:
        input acousticRadioIn @loose;
    submodules:
        radio: ApskScalarRadio {
            parameters:
                radioMediumModule = "^.^.radioMedium";
                antenna.mobilityModule = "^.^.mobility";
                initialRadioMode = "transceiver";
                transmitter.bitrate = parent.bitrate;
                receiver.ignoreInterference = false;
        }
        acousticApp: AntiSubmarineApp {
            parameters:
                role = "relay";
                nodeId = parent.nodeId;
                linkRange = parent.linkRange;
                bitrate = parent.bitrate;
                alohaMaxBackoff = parent.alohaMaxBackoff;
                packetLogFile = parent.packetLogFile;
                terminalDestination = parent.terminalDestination;
                terminalPort = parent.terminalPort;
        }
        hopHistory: PacketHopHistoryHook {
            parameters:
                networkProtocolModule = "^.ipv4.ip";
                @display("p=100,160;i=block/app;t=Hop history");
        }
    connections allowunconnected:
        acousticRadioIn --> radio.radioIn;
        radio.upperLayerOut --> acousticApp.in;
        acousticApp.out --> radio.upperLayerIn;
        acousticApp.socketOut --> at.in++;
        acousticApp.socketIn <-- at.out++;
}

module AntiSubmarineAcousticNode
{
    parameters:
        string role = default("mobile");
        string nodeId = default("");
        double x @unit(m) = default(0m);
        double y @unit(m) = default(0m);
        double z @unit(m) = default(-100m);
        double speed @unit(mps) = default(0mps);
        double boundaryRadius @unit(m) = default(15km);
        double circleCenterX @unit(m) = default(1700m);
        double circleCenterY @unit(m) = default(600m);
        double initialMovementHeading @unit(deg) = default(0deg);
        double statusReportInterval @unit(s) = default(0s);
        double fastReportInterval @unit(s) = default(0s);
        int fastPayloadBytes = default(180);
        double linkRange @unit(m) = default(5km);
        double bitrate @unit(bps) = default(1kbps);
        double alohaMaxBackoff @unit(s) = default(5s);
        @display("i=device/antennatower;is=vs");
    gates:
        input radioIn @loose;
    submodules:
        mobility: CircularBounceMobility {
            parameters:
                subjectModule = "^";
                initialX = parent.x;
                initialY = parent.y;
                initialZ = parent.z;
                speed = parent.speed;
                boundaryRadius = parent.boundaryRadius;
                circleCenterX = parent.circleCenterX;
                circleCenterY = parent.circleCenterY;
                initialMovementHeading = parent.initialMovementHeading;
                updateInterval = 1s;
                updateDisplayString = true;
        }
        radio: ApskScalarRadio {
            parameters:
                radioMediumModule = "^.^.radioMedium";
                antenna.mobilityModule = "^.^.mobility";
                initialRadioMode = "transceiver";
                transmitter.bitrate = parent.bitrate;
                receiver.ignoreInterference = false;
        }
        app: AntiSubmarineApp {
            parameters:
                role = parent.role;
                nodeId = parent.nodeId;
                statusReportInterval = parent.statusReportInterval;
                fastReportInterval = parent.fastReportInterval;
                fastPayloadBytes = parent.fastPayloadBytes;
                linkRange = parent.linkRange;
                bitrate = parent.bitrate;
                alohaMaxBackoff = parent.alohaMaxBackoff;
        }
    connections allowunconnected:
        radioIn --> radio.radioIn;
        app.out --> radio.upperLayerIn;
        app.in <-- radio.upperLayerOut;
}
