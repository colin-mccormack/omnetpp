import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

// Passive-acoustic report. Distances and coordinates are integer metres.
// The application models a 62 B payload plus a 1 B radio header (63 B total).
class AcousticNodeAlert extends inet::FieldsChunk {
    char nodeId;                    // battery identifier (a-g)
    long sentAtMs;                  // alert creation time (ms)
    int xMeters;                    // battery east-west coordinate (m)
    int yMeters;                    // battery north-south coordinate (m)
    int batteryTtlSec;              // remaining battery lifetime (s)
    int detectionCount;              // positive listening windows summarized
    int estimatedRangeMeters;        // estimated 3D slant range to source (m)
    int obstructionXMeters;          // estimated x coordinate from 3D range and both bearings (m)
    int obstructionYMeters;          // estimated y coordinate from 3D range and both bearings (m)
    int obstructionZMeters;          // estimated z coordinate from 3D range and elevation bearing (m)
    long meanDetectionTimeMs;         // detection time used for cross-node correlation (ms)
    int receivedLevelDeciDb;          // received acoustic level in 0.1 dB units
    int estimatedBearingCentiDeg;     // bearing counterclockwise from +x in 0.01 degree units
    int estimatedElevationCentiDeg;   // elevation above horizontal in signed 0.01 degree units
}
