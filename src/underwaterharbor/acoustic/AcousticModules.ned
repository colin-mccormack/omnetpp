package underwaterharbor.acoustic;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;
import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.common.medium.UnitDiskRadioMedium;
import inet.physicallayer.wireless.generic.GenericUnitDiskRadio;

simple BatteryAcousticApp
{
    parameters:
        string routeMap = default("a=r1;b=a;c=r2;d=r3;e=r3;f=r3;g=r2");
        double senderPacketErrorRate = default(0);
        double bitrate @unit(bps) = default(5kbps);
        double slotDuration @unit(s) = default(125ms);
        int tdmaSlotCount = default(7);
        double batteryLifetime @unit(s) = default(30d);
        int statusReportLength @unit(B) = default(20B);
        double reportInterval @unit(s) = default(20s);
        @display("i=misc/listen;is=vs;t=Battery");
        @signal[framesGenerated](type=long);
        @signal[framesForwarded](type=long);
        @signal[framesQueued](type=long);
        @signal[framesTransmitted](type=long);
        @signal[framesPerDropped](type=long);
        @signal[framesIgnored](type=long);
        @signal[batteryExpired](type=long);
        @statistic[framesGenerated](title="generated status reports"; unit=frames; source=framesGenerated; record=count);
        @statistic[framesForwarded](title="forwarded status reports"; unit=frames; source=framesForwarded; record=count);
        @statistic[framesQueued](title="locally TDMA-queued acoustic frames"; unit=frames; source=framesQueued; record=count);
        @statistic[framesTransmitted](title="locally TDMA-transmitted acoustic frames"; unit=frames; source=framesTransmitted; record=count);
        @statistic[framesPerDropped](title="sender-PER-dropped acoustic frames"; unit=frames; source=framesPerDropped; record=count);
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
        double senderPacketErrorRate = default(0);
        double bitrate @unit(bps) = default(5kbps);
        double slotDuration @unit(s) = default(125ms);
        int tdmaSlotCount = default(7);
        double batteryLifetime @unit(s) = default(30d);
        int statusReportLength @unit(B) = default(20B);
        double reportInterval @unit(s) = default(20s);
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
                senderPacketErrorRate = parent.senderPacketErrorRate;
                bitrate = parent.bitrate;
                slotDuration = parent.slotDuration;
                tdmaSlotCount = parent.tdmaSlotCount;
                batteryLifetime = parent.batteryLifetime;
                statusReportLength = parent.statusReportLength;
                reportInterval = parent.reportInterval;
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
        @statistic[framesReceived](title="acoustic frames received"; unit=frames; source=framesReceived; record=count);
        @statistic[framesForwarded](title="UDP status reports forwarded"; unit=frames; source=framesForwarded; record=count);
        @statistic[framesIgnored](title="non-destination acoustic copies ignored"; unit=frames; source=framesIgnored; record=count);
    gates:
        input acousticIn;
        input socketIn;
        output socketOut;
}
