package underwaterharbor.acoustic;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

simple BatteryAcousticNode
{
    parameters:
        string routeMap = default("a=r1;b=a;c=r2;d=r3;e=r3;f=r3;g=r2");
        double x @unit(m) = default(0m);
        double y @unit(m) = default(0m);
        double senderPacketErrorRate = default(0);
        double batteryLifetime @unit(s) = default(30d);
        int statusReportLength @unit(B) = default(20B);
        double reportInterval @unit(s) = default(20s);
        @display("i=device/sensor");
        @signal[framesGenerated](type=long);
        @signal[framesForwarded](type=long);
        @signal[batteryExpired](type=long);
        @statistic[framesGenerated](title="generated status reports"; unit=frames; source=framesGenerated; record=count);
        @statistic[framesForwarded](title="forwarded status reports"; unit=frames; source=framesForwarded; record=count);
        @statistic[batteryExpired](title="battery expiry events"; unit=events; source=batteryExpired; record=count);
    gates:
        input in;
        output out;
}

simple AcousticChannel
{
    parameters:
        double bitrate @unit(bps) = default(5kbps);
        double slotDuration @unit(s) = default(125ms);
        double range @unit(m) = default(1km);
        double propagationSpeed @unit(mps) = default(1500mps);
        @display("i=block/wrx");
        @signal[framesQueued](type=long);
        @signal[framesTransmitted](type=long);
        @signal[framesPerDropped](type=long);
        @statistic[framesQueued](title="queued acoustic frames"; unit=frames; source=framesQueued; record=count);
        @statistic[framesTransmitted](title="transmitted acoustic frames"; unit=frames; source=framesTransmitted; record=count);
        @statistic[framesPerDropped](title="PER-dropped acoustic frames"; unit=frames; source=framesPerDropped; record=count);
    gates:
        input fromBattery[7];
        output toBattery[7];
        output toGateway[3];
}

simple AcousticGatewayApp extends SimpleModule like IApp
{
    parameters:
        @class(AcousticGatewayApp);
        string destination;
        int destPort;
        @display("i=block/app");
        @signal[framesReceived](type=long);
        @signal[framesForwarded](type=long);
        @statistic[framesReceived](title="acoustic frames received"; unit=frames; source=framesReceived; record=count);
        @statistic[framesForwarded](title="UDP status reports forwarded"; unit=frames; source=framesForwarded; record=count);
    gates:
        input acousticIn;
        input socketIn;
        output socketOut;
}
