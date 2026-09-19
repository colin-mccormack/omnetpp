package underwaterharbor.nodes;

simple CableNode
{
    parameters:
        int nodeId;
        bool sendEnabled = default(false);
        int destinationId = default(-1);
        int packetBytes @unit(B) = default(20B);
        double startTime @unit(s) = default(0s);
        double sendInterval @unit(s) = default(60s);
        int packetCount = default(10);

        @class(underwaterharbor::nodes::CableNode);

        @signal[packetSent](type="long");
        @signal[packetRelayed](type="long");
        @signal[packetReceived](type="long");
        @signal[packetDropped](type="long");
        @signal[endToEndDelay](type="simtime_t");

        @statistic[packetSent](
            title="packets sent";
            unit=packet;
            record=count;
            interpolationmode=none
        );

        @statistic[packetRelayed](
            title="packets relayed";
            unit=packet;
            record=count;
            interpolationmode=none
        );

        @statistic[packetReceived](
            title="packets received";
            unit=packet;
            record=count;
            interpolationmode=none
        );

        @statistic[packetDropped](
            title="packets dropped";
            unit=packet;
            record=count;
            interpolationmode=none
        );

        @statistic[endToEndDelay](
            title="end-to-end delay";
            unit=s;
            record=vector,mean,min,max;
            interpolationmode=none
        );

        @display("i=device/pc");
    gates:
        inout port[];
}