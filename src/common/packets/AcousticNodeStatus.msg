import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

// Typed acoustic status payload. Its modeled on-medium payload length is 20 B.
class AcousticNodeStatus extends inet::FieldsChunk {
    string nodeId;       // battery identifier (a-g)
    simtime_t sentAt;    // simulation time when generated (s)
}
