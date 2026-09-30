package underwaterharbor.acoustic;

import inet.applications.contract.IApp;
import inet.applications.udpapp.UdpSink;
import inet.common.SimpleModule;
import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.common.medium.UnitDiskRadioMedium;
import inet.physicallayer.wireless.generic.GenericUnitDiskRadio;

simple BatteryAcousticApp
{
    parameters:
        string routeMap = default("a=r1;b=a;c=r2;d=r3;e=r3;f=r3;g=r2");
        double bitrate @unit(bps) = default(5kbps);
        double slotDuration @unit(s) = default(125ms);
        int tdmaSlotCount = default(7);
        double batteryLifetime @unit(s) = default(30d);
        double statusReportInterval @unit(s) = default(1200s);
        double alertInterval @unit(s) = default(30s);
        @display("i=misc/listen;is=vs;t=Battery");
        @signal[framesGenerated](type=long);
        @signal[framesForwarded](type=long);
        @signal[framesQueued](type=long);
        @signal[framesTransmitted](type=long);
        @signal[framesReceiverPerDropped](type=long);
        @signal[framesIgnored](type=long);
        @signal[batteryExpired](type=long);
        @signal[statusPacketsGenerated](type=long);
        @signal[alertPacketsGenerated](type=long);
        @signal[statusPacketsForwarded](type=long);
        @signal[alertPacketsForwarded](type=long);
        @statistic[statusPacketsGenerated](title="generated status packets"; unit=packets; source=statusPacketsGenerated; record=count);
        @statistic[alertPacketsGenerated](title="generated alert packets"; unit=packets; source=alertPacketsGenerated; record=count);
        @statistic[statusPacketsForwarded](title="status packets forwarded by battery"; unit=packets; source=statusPacketsForwarded; record=count);
        @statistic[alertPacketsForwarded](title="alert packets forwarded by battery"; unit=packets; source=alertPacketsForwarded; record=count);
        @statistic[framesGenerated](title="generated acoustic packets"; unit=frames; source=framesGenerated; record=count);
        @statistic[framesForwarded](title="forwarded acoustic packets"; unit=frames; source=framesForwarded; record=count);
        @statistic[framesQueued](title="locally TDMA-queued acoustic frames"; unit=frames; source=framesQueued; record=count);
        @statistic[framesTransmitted](title="locally TDMA-transmitted acoustic frames"; unit=frames; source=framesTransmitted; record=count);
        @statistic[framesReceiverPerDropped](title="receiver-PER-dropped acoustic copies"; unit=frames; source=framesReceiverPerDropped; record=count);
        @statistic[framesIgnored](title="non-next-hop acoustic copies ignored"; unit=frames; source=framesIgnored; record=count);
        @statistic[batteryExpired](title="battery expiry events"; unit=events; source=batteryExpired; record=count);
    gates:
        input in;
        output out;
}

module BatteryAcousticNode
{
    parameters:
        string routeMap = default("a=r1;b=a;c=r2;d=r3;e=r3;f=r3;g=r2");
        double x @unit(m) = default(0m);
        double y @unit(m) = default(0m);
        double bitrate @unit(bps) = default(5kbps);
        double slotDuration @unit(s) = default(125ms);
        int tdmaSlotCount = default(7);
        double batteryLifetime @unit(s) = default(30d);
        double statusReportInterval @unit(s) = default(1200s);
        double alertInterval @unit(s) = default(30s);
        double communicationRange @unit(m) = default(1km);
        @display("i=misc/listen;is=vs;t=Battery");
    gates:
        input radioIn @loose;
    submodules:
        mobility: StationaryMobility {
            parameters:
                initFromDisplayString = false;
                // Physical x/y stays in mobility; BatteryAcousticApp owns Qtenv projection.
                updateDisplayString = false;
                initialX = parent.x;
                initialY = parent.y;
        }
        app: BatteryAcousticApp {
            parameters:
                routeMap = parent.routeMap;
                bitrate = parent.bitrate;
                slotDuration = parent.slotDuration;
                tdmaSlotCount = parent.tdmaSlotCount;
                batteryLifetime = parent.batteryLifetime;
                statusReportInterval = parent.statusReportInterval;
                alertInterval = parent.alertInterval;
        }
        radio: GenericUnitDiskRadio {
            parameters:
                radioMediumModule = "^.^.radioMedium";
                antenna.mobilityModule = "^.^.mobility";
                initialRadioMode = "transceiver";
                transmitter.bitrate = parent.bitrate;
                // GenericUnitDiskRadio requires a non-empty PHY header.
                transmitter.headerLength = 8b;
                transmitter.analogModel.communicationRange = parent.communicationRange;
                receiver.ignoreInterference = true;
        }
    connections:
        app.out --> radio.upperLayerIn;
        app.in <-- radio.upperLayerOut;
        radioIn --> radio.radioIn;
}

module UnderwaterRadioMedium extends UnitDiskRadioMedium
{
    parameters:
        double packetErrorRate = default(0);
        communicationCache.typename = "MapCommunicationCache";
        @display("i=block/tunnel;t=Underwater radio medium");
}

simple AcousticGatewayApp extends SimpleModule like IApp
{
    parameters:
        @class(AcousticGatewayApp);
        string destination;
        int destPort;
        @display("i=block/app;t=Acoustic gateway");
        @signal[framesReceived](type=long);
        @signal[framesForwarded](type=long);
        @signal[framesIgnored](type=long);
        @signal[framesReceiverPerDropped](type=long);
        @signal[statusPacketsReceived](type=long);
        @signal[alertPacketsReceived](type=long);
        @signal[statusPacketsForwarded](type=long);
        @signal[alertPacketsForwarded](type=long);
        @statistic[statusPacketsReceived](title="status packets accepted by gateway"; unit=packets; source=statusPacketsReceived; record=count);
        @statistic[alertPacketsReceived](title="alert packets accepted by gateway"; unit=packets; source=alertPacketsReceived; record=count);
        @statistic[statusPacketsForwarded](title="status packets sent to UDP"; unit=packets; source=statusPacketsForwarded; record=count);
        @statistic[alertPacketsForwarded](title="alert packets sent to UDP"; unit=packets; source=alertPacketsForwarded; record=count);
        @statistic[framesReceived](title="acoustic frames received"; unit=frames; source=framesReceived; record=count);
        @statistic[framesForwarded](title="UDP acoustic packets forwarded"; unit=frames; source=framesForwarded; record=count);
        @statistic[framesIgnored](title="non-destination acoustic copies ignored"; unit=frames; source=framesIgnored; record=count);
        @statistic[framesReceiverPerDropped](title="receiver-PER-dropped acoustic copies"; unit=frames; source=framesReceiverPerDropped; record=count);
    gates:
        input acousticIn;
        input socketIn;
        output socketOut;
}

simple AcousticTerminalSink extends UdpSink
{
    parameters:
        @class(AcousticTerminalSink);
        @signal[statusPacketsReceived](type=long);
        @signal[alertPacketsReceived](type=long);
        @statistic[statusPacketsReceived](title="status packets received by terminal"; unit=packets; source=statusPacketsReceived; record=count);
        @statistic[alertPacketsReceived](title="alert packets received by terminal"; unit=packets; source=alertPacketsReceived; record=count);
}
