#include "StatusPayloadEncoding.h"

#include <cmath>
#include <limits>

#include <omnetpp.h>

namespace antisubmarine::acoustic::payload {

/** Converts a nonnegative simulation time to signed nanoseconds. */
int64_t toSentAtNanoseconds(omnetpp::simtime_t time)
{
    const double value = time.dbl() * 1e9;
    if (!std::isfinite(value) || value < 0 ||
            value > static_cast<double>(std::numeric_limits<int64_t>::max()))
        throw omnetpp::cRuntimeError("status generation time cannot be represented as signed nanoseconds");
    return static_cast<int64_t>(std::llround(value));
}

/** Validates the node identifier and minimum status payload size. */
void validateStatusPayload(const std::string& nodeId, int payloadBytes)
{
    if (nodeId.size() != 2 || static_cast<unsigned char>(nodeId[0]) > 0x7f ||
            static_cast<unsigned char>(nodeId[1]) > 0x7f)
        throw omnetpp::cRuntimeError("AntiSubmarine status requires a two-byte ASCII nodeId");
    if (payloadBytes < 19)
        throw omnetpp::cRuntimeError("AntiSubmarine status payload must be at least 19 bytes");
}

/** Decodes the send-time field from a status payload header. */
int64_t decodeSentAtNanoseconds(const std::vector<uint8_t>& bytes)
{
    if (bytes.size() < 10)
        throw omnetpp::cRuntimeError("AntiSubmarine status payload is shorter than its 10-byte header");
    uint64_t value = 0;
    for (size_t i = 2; i < 10; ++i)
        value = (value << 8) | bytes[i];
    return static_cast<int64_t>(value);
}

/** Encodes detector readings and node identity into the status payload bytes. */
std::vector<uint8_t> encodeStatusPayload(const std::string& nodeId,
        int64_t sentAtNanoseconds, int meanDisturbancePowerDeciDbm,
        int signalPresentMilliseconds, bool detectorSampleAvailable, int payloadBytes)
{
    validateStatusPayload(nodeId, payloadBytes);
    std::vector<uint8_t> bytes(payloadBytes, 0);
    bytes[0] = static_cast<uint8_t>(nodeId[0]);
    bytes[1] = static_cast<uint8_t>(nodeId[1]);
    const uint64_t encodedTime = static_cast<uint64_t>(sentAtNanoseconds);
    for (int i = 0; i < 8; ++i)
        bytes[2 + i] = static_cast<uint8_t>(encodedTime >> (56 - 8 * i));
    const auto encodeInt32 = [&bytes](size_t offset, int32_t value) {
        const uint32_t encoded = static_cast<uint32_t>(value);
        for (int i = 0; i < 4; ++i)
            bytes[offset + i] = static_cast<uint8_t>(encoded >> (24 - 8 * i));
    };
    encodeInt32(10, meanDisturbancePowerDeciDbm);
    encodeInt32(14, signalPresentMilliseconds);
    bytes[18] = detectorSampleAvailable ? 1 : 0;
    return bytes;
}

/** Encodes a typed status message into its fixed-size byte representation. */
std::vector<uint8_t> encodeStatusPayload(const ::AcousticNodeStatusDetection& status, int payloadBytes)
{
    return encodeStatusPayload(status.getNodeId(), toSentAtNanoseconds(status.getSentAt()),
            status.getMeanDisturbancePowerDeciDbm(), status.getSignalPresentMilliseconds(),
            status.getDetectorSampleAvailable(), payloadBytes);
}

} // namespace antisubmarine::acoustic::payload
