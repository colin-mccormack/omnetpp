import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

// Shared typed status payload; applications set the modeled payload length for their scenario.
class AcousticNodeStatus extends inet::FieldsChunk {
    string nodeId;       // node identifier
    simtime_t sentAt;    // generation time (s)
    string hopHistory;   // diagnostic node/receive/send history; not part of modeled payload bytes
}
