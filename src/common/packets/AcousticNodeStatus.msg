import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

// Wire layouts: Harbour 1 B ID + 8 B timestamp + 11 B padding = 20 B;
// AntiSubmarine 2 B ID + 8 B timestamp + 50/170 B padding = 60/180 B.
// hopHistory is simulation metadata and contributes 0 wire bytes.
class AcousticNodeStatus extends inet::FieldsChunk {
    string nodeId; // @byte(1 Harbour; 2 AntiSubmarine) ASCII source-node ID.
    simtime_t sentAt; // @byte(8) Signed nanoseconds, big-endian.
    string hopHistory; // 0 bytes on wire; diagnostic metadata.
}
