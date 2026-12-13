package underwaterharbour.acoustic;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

simple AcousticGatewayApp extends SimpleModule like IApp
{
    parameters:
        @class(AcousticGatewayApp);
        string destination;
        int destPort;
        bool packetTrace = default(false);
        double receiverPerStart = default(-1);
        double receiverPerEnd = default(-1);
        double receiverPerStartTime @unit(s) = default(-1s);
        double receiverPerEndTime @unit(s) = default(-1s);
        @display("i=block/app;t=Acoustic gateway");
        @signal[framesReceiverPerDropped](type=long);
        @signal[framesPhyErrorDropped](type=long);
        @signal[interferenceDetected](type=long);
        @signal[receivedSignalPowerDbm](type=double);
        @signal[minimumSnirDb](type=double);
        @signal[statusPacketsReceived](type=long);
        @signal[alertPacketsReceived](type=long);
        @signal[statusPacketsForwarded](type=long);
        @signal[alertPacketsForwarded](type=long);
        @statistic[statusPacketsReceived](title="status packets accepted by gateway"; unit=packets; source=statusPacketsReceived; record=count);
        @statistic[alertPacketsReceived](title="alert packets accepted by gateway"; unit=packets; source=alertPacketsReceived; record=count);
        @statistic[statusPacketsForwarded](title="status packets sent to UDP"; unit=packets; source=statusPacketsForwarded; record=count);
        @statistic[alertPacketsForwarded](title="alert packets sent to UDP"; unit=packets; source=alertPacketsForwarded; record=count);
        @statistic[receivedSignalPowerDbm](title="received acoustic signal power"; unit=dBm; record=vector);
        @statistic[minimumSnirDb](title="minimum acoustic SNIR"; unit=dB; record=vector);
        @statistic[framesReceiverPerDropped](title="receiver-PER-dropped acoustic copies"; unit=frames; source=framesReceiverPerDropped; record=count);
        @statistic[framesPhyErrorDropped](title="PHY-error-marked acoustic copies dropped"; unit=frames; source=framesPhyErrorDropped; record=count);
        @statistic[interferenceDetected](title="node-detected PHY-error frames"; unit=frames; source=interferenceDetected; record=count);
    gates:
        input acousticIn;
        input socketIn;
        output socketOut;
}
