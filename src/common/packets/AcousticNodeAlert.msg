import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

// Typed acoustic alert payload. Its modeled on-medium payload length is 64 B.
class AcousticNodeAlert extends inet::FieldsChunk {
    string nodeId;          // battery identifier (a-g)
    simtime_t sentAt;       // simulation time when generated (s)
    double x;               // physical east-west coordinate (m)
    double y;               // physical north-south coordinate (m)
    double batteryTtl;      // remaining simulated battery lifetime (s)
}
