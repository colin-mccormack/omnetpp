import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

// Shared typed alert payload; applications set the modeled payload length for their scenario.
class AcousticNodeAlert extends inet::FieldsChunk {
    char nodeId;                    // battery identifier (a-g)
    long sentAtMs;                  // alert creation time (ms)
    int xMeters;                    // battery east-west coordinate (m)
    int yMeters;                    // battery north-south coordinate (m)
    int batteryTtlSec;              // remaining battery lifetime (s)
    int detectionCount;              // 1 when detected; 0 for a completed negative check
    long meanDetectionTimeMs;         // positive check completion time (ms); 0 when not detected
    int receivedPowerDeciDbm;         // mean locally received power in 0.1 dBm units; -2000 means no signal observed
    string hopHistory;                // diagnostic node/receive/send history; not part of modeled payload bytes
}
