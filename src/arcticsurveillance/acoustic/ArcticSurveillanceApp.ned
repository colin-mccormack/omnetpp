package arcticsurveillance.acoustic;

simple ArcticSurveillanceApp
{
    parameters:
        @class(arcticsurveillance::acoustic::ArcticSurveillanceApp);
        string role;
        string nodeId = default("");
        double bitrate @unit(bps) = default(1bps);
        double reportInterval @unit(s) = default(0s);
        double stopTime @unit(s) = default(30d);
        double detectionThresholdPower @unit(W) = default(10nW);
        double minimumSignalPresentTime @unit(s) = default(500ms);
        double receiverPerStart = default(-1);
        double receiverPerEnd = default(-1);
        double receiverPerStartTime @unit(s) = default(-1s);
        double receiverPerEndTime @unit(s) = default(-1s);
        string terminalDestination = default("");
        int terminalPort = default(-1);
        @signal[reportsGenerated](type=long);
        @signal[reportsReceivedAtReceiver](type=long);
        @signal[detectionReportsReceivedAtReceiver](type=long);
        @signal[positiveDetectionsReceivedAtReceiver](type=long);
        @signal[receiverPerDrops](type=long);
        @signal[phyErrorDrops](type=long);
        @statistic[reportsGenerated](title="generated acoustic reports"; unit=packets; source=reportsGenerated; record=count);
        @statistic[reportsReceivedAtReceiver](title="unique reports accepted by acoustic receiver"; unit=packets; source=reportsReceivedAtReceiver; record=count);
        @statistic[detectionReportsReceivedAtReceiver](title="passive detector reports accepted by receiver"; unit=packets; source=detectionReportsReceivedAtReceiver; record=count);
        @statistic[positiveDetectionsReceivedAtReceiver](title="positive passive detections accepted by receiver"; unit=detections; source=positiveDetectionsReceivedAtReceiver; record=count);
        @statistic[receiverPerDrops](title="reports dropped by receiver PER"; unit=packets; source=receiverPerDrops; record=count);
        @statistic[phyErrorDrops](title="PHY-error-marked reports dropped"; unit=packets; source=phyErrorDrops; record=count);
        @display("i=block/app;t=Arctic reporting");
    gates:
        input in[];
        input detectionIn;
        output out;
        input socketIn;
        output socketOut;
}
