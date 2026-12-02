import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;
import common.packets.AcousticNodeData;

namespace arcticsurveillance::packets;

// Wire layout: 30 JANUS header bits, including the 6-bit checksum, plus the
// 34-bit AcousticNodeData (8-bit node ID and 26-bit acoustic sensor reading)
// equals the 64-bit modeled chunk. sequence, sentAt, and hopHistory are
// simulation metadata and contribute 0 wire bits.
class AcousticTransportJanus extends AcousticNodeData {
    chunkLength = inet::b(64);
    uint8_t version; // @bit(4) Version.
    bool mobility; // @bit(1) Mobility flag.
    bool schedule; // @bit(1) Schedule flag.
    bool txRxFlag; // @bit(1) Transmit/receive flag.
    bool forwardCompatibility; // @bit(1) Forward-compatibility flag.
    bool bufferBeforeClassUserId; // @bit(1) Buffer-before-class/user-ID flag.
    uint8_t classUserId; // @bit(8) Class/user ID.
    bool bufferBeforeApplicationType; // @bit(1) Buffer-before-application-type flag.
    uint8_t applicationType; // @bit(4) Application type.
    bool bufferBeforeData; // @bit(1) Buffer-before-data flag.
    bool bufferBeforeChecksum; // @bit(1) Buffer-before-checksum flag.
    uint8_t checksum; // @bit(6) Checksum.

    int sequence; // 0 bits on wire; simulation metadata.
    simtime_t sentAt; // 0 bits on wire; simulation metadata.
    string hopHistory; // 0 bits on wire; diagnostic metadata.
}
