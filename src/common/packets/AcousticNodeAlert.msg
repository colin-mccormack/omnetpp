import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

// Passive-acoustic report. Battery coordinates are integer metres.
// The application models a 64 B payload plus a 1 B radio header (65 B total).
class AcousticNodeAlert extends inet::FieldsChunk {
    char nodeId;                    // battery identifier (a-g)
    long sentAtMs;                  // alert creation time (ms)
    int xMeters;                    // battery east-west coordinate (m)
    int yMeters;                    // battery north-south coordinate (m)
    int batteryTtlSec;              // remaining battery lifetime (s)
    int detectionCount;              // positive listening windows summarized
    long meanDetectionTimeMs;         // detection-window completion time (ms; field name retained)
    int receivedLevelDeciDb;          // received acoustic level in 0.1 dB units
}
