import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

namespace arcticsurveillance::packets;

// Wire layout: 8-bit numeric node ID plus a 26-bit acoustic sensor reading.
// data packs signed 0.1 dBm disturbance power in bits 25..15 and
// signal-present milliseconds in bits 14..0. The otherwise-unused combination
// (-102.4 dBm, 32.767 s) marks a reading as unavailable.
class AcousticNodeData extends inet::FieldsChunk {
    chunkLength = inet::b(34);
    uint8_t nodeId @packetData @bit(8); // Numeric node code: n0=0 through n6=6.
    uint32_t data @packetData @bit(26); // Packed disturbance power and signal-present duration.
}
