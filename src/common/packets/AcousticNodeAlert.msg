import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

// Wire layout: 1 + 8 + 4 + 4 + 4 + 4 + 8 + 4 = 37 B of encoded fields;
// 27 B of zero padding brings the total modeled payload to 64 B.
// hopHistory is simulation metadata and contributes 0 wire bytes.
class AcousticNodeAlert extends inet::FieldsChunk {
    char nodeId; // @byte(1) Battery identifier (a-g).
    long sentAtMs; // @byte(8) Alert creation time in milliseconds, signed big-endian.
    int xMeters; // @byte(4) Battery east-west coordinate in metres, signed big-endian.
    int yMeters; // @byte(4) Battery north-south coordinate in metres, signed big-endian.
    int batteryTtlSec; // @byte(4) Remaining battery lifetime in seconds, signed big-endian.
    int detectionCount; // @byte(4) 1 for detection; 0 for completed negative check, signed big-endian.
    long meanDetectionTimeMs; // @byte(8) Mean timestamp of positive 1 s samples in this alert window, signed big-endian; 0 otherwise.
    int receivedPowerDeciDbm; // @byte(4) Mean received power in 0.1 dBm units, signed big-endian.
    string hopHistory; // 0 bytes on wire; diagnostic metadata.
}
