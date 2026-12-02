package arcticsurveillance.terminal;

import inet.applications.udpapp.UdpSink;

simple ArcticSurveillanceTerminalSink extends UdpSink
{
    parameters:
        @class(arcticsurveillance::acoustic::ArcticSurveillanceTerminalSink);
        double detectionThresholdPower @unit(W) = default(10nW);
        double minimumSignalPresentTime @unit(s) = default(500ms);
        string packetLogFile = default("");
        @signal[reportsReceivedAtTerminal](type=long);
        @signal[detectionReportsReceivedAtTerminal](type=long);
        @signal[positiveDetectionsReceivedAtTerminal](type=long);
        @signal[endToEndDelay](type=simtime_t);
        @statistic[reportsReceivedAtTerminal](title="unique reports received by terminal"; unit=packets; source=reportsReceivedAtTerminal; record=count);
        @statistic[detectionReportsReceivedAtTerminal](title="passive detector reports received by terminal"; unit=packets; source=detectionReportsReceivedAtTerminal; record=count);
        @statistic[positiveDetectionsReceivedAtTerminal](title="positive passive detections received by terminal"; unit=detections; source=positiveDetectionsReceivedAtTerminal; record=count);
        @statistic[endToEndDelay](title="report generation-to-terminal delay"; unit=s; source=endToEndDelay; record=vector,mean);
}
