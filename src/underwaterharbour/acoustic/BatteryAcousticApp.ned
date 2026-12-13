package underwaterharbour.acoustic;

simple BatteryAcousticApp
{
    parameters:
        string routeMap = default("a=r1;b=a;c=r2;d=r3;e=r3;f=r3;g=r2");
        double bitrate @unit(bps) = default(5kbps);
        double slotDuration @unit(s) = default(125ms);
        int tdmaSlotCount = default(7);
        bool packetTrace = default(false);
        double batteryLifetime @unit(s) = default(30d);
        double statusReportInterval @unit(s) = default(1200s);
        double receiverPerStart = default(-1);
        double receiverPerEnd = default(-1);
        double receiverPerStartTime @unit(s) = default(-1s);
        double receiverPerEndTime @unit(s) = default(-1s);
        @display("i=misc/listen;is=vs;t=Battery");
        @signal[framesTransmitted](type=long);
        @signal[framesReceiverPerDropped](type=long);
        @signal[framesPhyErrorDropped](type=long);
        @signal[interferenceDetected](type=long);
        @signal[receivedSignalPowerDbm](type=double);
        @signal[minimumSnirDb](type=double);
        @signal[statusPacketsGenerated](type=long);
        @signal[alertPacketsGenerated](type=long);
        @signal[statusPacketsForwarded](type=long);
        @signal[alertPacketsForwarded](type=long);
        @statistic[statusPacketsGenerated](title="generated status packets"; unit=packets; source=statusPacketsGenerated; record=count);
        @statistic[alertPacketsGenerated](title="generated alert packets"; unit=packets; source=alertPacketsGenerated; record=count);
        @statistic[statusPacketsForwarded](title="status packets forwarded by battery"; unit=packets; source=statusPacketsForwarded; record=count);
        @statistic[alertPacketsForwarded](title="alert packets forwarded by battery"; unit=packets; source=alertPacketsForwarded; record=count);
        @statistic[framesTransmitted](title="locally TDMA-transmitted acoustic frames"; unit=frames; source=framesTransmitted; record=count);
        @statistic[framesReceiverPerDropped](title="receiver-PER-dropped acoustic copies"; unit=frames; source=framesReceiverPerDropped; record=count);
        @statistic[framesPhyErrorDropped](title="PHY-error-marked acoustic copies dropped"; unit=frames; source=framesPhyErrorDropped; record=count);
        @statistic[interferenceDetected](title="node-detected PHY-error frames"; unit=frames; source=interferenceDetected; record=count);
        @statistic[receivedSignalPowerDbm](title="received acoustic signal power"; unit=dBm; record=vector);
        @statistic[minimumSnirDb](title="minimum acoustic SNIR"; unit=dB; record=vector);
    gates:
        input in;
        output out;
        input detectionIn;
}
