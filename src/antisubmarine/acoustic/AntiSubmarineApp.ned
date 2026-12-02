package antisubmarine.acoustic;

import inet.physicallayer.wireless.apsk.packetlevel.ApskScalarRadio;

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
        double receiverPerStart = default(-1);
        double receiverPerEnd = default(-1);
        double receiverPerStartTime @unit(s) = default(-1s);
        double receiverPerEndTime @unit(s) = default(-1s);
        @signal[status60PacketsGenerated](type=long);
        @signal[status180PacketsGenerated](type=long);
        @signal[reportsReceivedAtReceiver](type=long);
        @signal[reportsForwardedByReceiver](type=long);
        @signal[receiverPerDrops](type=long);
        @signal[phyErrorDrops](type=long);
        @statistic[status60PacketsGenerated](title="60 B status reports generated"; unit=packets; source=status60PacketsGenerated; record=count);
        @statistic[status180PacketsGenerated](title="180 B reports generated"; unit=packets; source=status180PacketsGenerated; record=count);
        @statistic[reportsReceivedAtReceiver](title="unique reports accepted by receiver"; unit=packets; source=reportsReceivedAtReceiver; record=count);
        @statistic[reportsForwardedByReceiver](title="reports forwarded by receiver"; unit=packets; source=reportsForwardedByReceiver; record=count);
        @statistic[receiverPerDrops](title="receiver-side packet error drops"; unit=frames; source=receiverPerDrops; record=count);
        @statistic[phyErrorDrops](title="PHY error-marked frames dropped"; unit=frames; source=phyErrorDrops; record=count);
        @display("i=block/app;t=Anti-submarine reporting");
    gates:
        input in;
        input detectionIn;
        output out;
        input socketIn;
        output socketOut;
}
