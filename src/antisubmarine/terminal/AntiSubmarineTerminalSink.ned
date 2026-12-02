package antisubmarine.terminal;

import inet.applications.udpapp.UdpSink;

simple AntiSubmarineTerminalSink extends UdpSink
{
    parameters:
        @class(antisubmarine::acoustic::AntiSubmarineTerminalSink);
        string packetLogFile = default("");
        double detectionThresholdPower @unit(W) = default(10nW);
        double minimumSignalPresentTime @unit(s) = default(500ms);
        @signal[reportsReceivedAtCollector](type=long);
        @signal[endToEndDelay](type=simtime_t);
        @statistic[reportsReceivedAtCollector](title="reports received by collection point"; unit=packets; source=reportsReceivedAtCollector; record=count);
        @statistic[endToEndDelay](title="report generation-to-collection delay"; unit=s; source=endToEndDelay; record=vector,mean);
}
