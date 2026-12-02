package underwaterharbour.terminal;

import inet.applications.udpapp.UdpSink;

simple AcousticTerminalSink extends UdpSink
{
    parameters:
        @class(AcousticTerminalSink);
        string packetLogFile = default("");
        @signal[statusPacketsReceived](type=long);
        @signal[alertPacketsReceived](type=long);
        @signal[packetsPhyErrorDropped](type=long);
        @statistic[statusPacketsReceived](title="status packets received by terminal"; unit=packets; source=statusPacketsReceived; record=count);
        @statistic[alertPacketsReceived](title="alert packets received by terminal"; unit=packets; source=alertPacketsReceived; record=count);
        @statistic[packetsPhyErrorDropped](title="PHY-error-marked UDP packets dropped by terminal"; unit=packets; source=packetsPhyErrorDropped; record=count);
        @signal[reportReceivedPowerDbm](type=double);
        @statistic[reportReceivedPowerDbm](title="received power in passive detection report"; unit=dBm; source=reportReceivedPowerDbm; record=vector);
}
