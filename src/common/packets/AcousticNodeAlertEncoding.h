#ifndef __COMMON_PACKETS_ACOUSTICNODEALERTENCODING_H
#define __COMMON_PACKETS_ACOUSTICNODEALERTENCODING_H

#include <cstdint>
#include <type_traits>
#include <vector>

#include "AcousticNodeAlert_m.h"

namespace acousticcommon::packets {

/** Encodes an AcousticNodeAlert as its fixed 64-byte big-endian wire payload. */
inline std::vector<uint8_t> encodeAcousticNodeAlert(const AcousticNodeAlert& alert)
{
    std::vector<uint8_t> bytes;
    bytes.reserve(64);
    bytes.push_back(static_cast<uint8_t>(alert.getNodeId()));
    const auto append = [&bytes](auto value) {
        using Integer = decltype(value);
        using Unsigned = typename std::make_unsigned<Integer>::type;
        const Unsigned bits = static_cast<Unsigned>(value);
        for (int shift = (sizeof(Integer) - 1) * 8; shift >= 0; shift -= 8)
            bytes.push_back(static_cast<uint8_t>((bits >> shift) & 0xff));
    };
    append(static_cast<int64_t>(alert.getSentAtMs()));
    append(static_cast<int32_t>(alert.getXMeters()));
    append(static_cast<int32_t>(alert.getYMeters()));
    append(static_cast<int32_t>(alert.getBatteryTtlSec()));
    append(static_cast<int32_t>(alert.getDetectionCount()));
    append(static_cast<int64_t>(alert.getMeanDetectionTimeMs()));
    append(static_cast<int32_t>(alert.getReceivedPowerDeciDbm()));
    bytes.resize(64, 0);
    return bytes;
}

} // namespace acousticcommon::packets

#endif
