import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

// AntiSubmarine 2 B ID + 8 B timestamp + 4 B mean disturbance power + 4 B
// signal-present duration + 1 B sample-valid flag; remainder is zero padding.
// hopHistory is simulation metadata and contributes 0 wire bytes.
class AcousticNodeStatusDetection extends inet::FieldsChunk {
    string nodeId; // @byte(2) ASCII AntiSubmarine source-node ID.
    simtime_t sentAt; // @byte(8) Signed nanoseconds, big-endian.
    int meanDisturbancePowerDeciDbm; // @byte(4) Mean packetless disturbance power in 0.1 dBm units, signed big-endian.
    int signalPresentMilliseconds; // @byte(4) Packetless signal-present duration in milliseconds, signed big-endian.
    bool detectorSampleAvailable; // @byte(1) False until the first completed detector report.
    string hopHistory; // 0 bytes on wire; diagnostic metadata.
}
