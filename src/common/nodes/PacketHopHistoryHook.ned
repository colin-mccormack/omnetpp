package common.nodes;

import inet.common.SimpleModule;

simple PacketHopHistoryHook extends SimpleModule
{
    parameters:
        @class(PacketHopHistoryHook);
        string networkProtocolModule;
}
