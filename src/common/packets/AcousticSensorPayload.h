#ifndef __COMMON_PACKETS_ACOUSTICSENSORPAYLOAD_H
#define __COMMON_PACKETS_ACOUSTICSENSORPAYLOAD_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

#include <omnetpp.h>

namespace acousticcommon::packets {

struct AcousticSensorReading {
    bool available = false;
    double disturbancePowerDbm = 0;
    double signalPresentSeconds = 0;
};

/** Maps the project's n0..n6 labels to their one-byte wire codes. */
inline uint8_t acousticNodeIdToWire(const std::string& nodeId)
{
    if (nodeId.size() != 2 || nodeId[0] != 'n' || nodeId[1] < '0' || nodeId[1] > '6')
        throw omnetpp::cRuntimeError("acoustic node ID must be n0 through n6, got '%s'", nodeId.c_str());
    return static_cast<uint8_t>(nodeId[1] - '0');
}

/** Converts a one-byte acoustic node code back to its project label. */
inline std::string acousticNodeIdFromWire(uint8_t nodeId)
{
    if (nodeId > 6)
        throw omnetpp::cRuntimeError("acoustic node ID wire code %u is outside 0..6", nodeId);
    return "n" + std::to_string(nodeId);
}

/**
 * Packs the 26-bit application field: signed 0.1 dBm in the high 11 bits and
 * signal-present milliseconds in the low 15 bits. The otherwise-unused
 * combination (-102.4 dBm, 32.767 s) denotes that no completed sample exists.
 */
inline uint32_t encodeAcousticSensorReading(double disturbancePowerDbm,
        double signalPresentSeconds, bool available)
{
    int powerDeciDbm = -1024;
    int durationMilliseconds = 32767;
    if (available) {
        if (!std::isfinite(disturbancePowerDbm) || !std::isfinite(signalPresentSeconds) ||
                signalPresentSeconds < 0)
            throw omnetpp::cRuntimeError("acoustic sensor reading must be finite with nonnegative duration");
        const double clampedPowerDbm = std::clamp(disturbancePowerDbm, -102.4, 102.3);
        powerDeciDbm = static_cast<int>(std::lround(clampedPowerDbm * 10));
        const double milliseconds = std::round(signalPresentSeconds * 1000);
        durationMilliseconds = static_cast<int>(std::clamp(milliseconds, 0.0, 32767.0));
        if (powerDeciDbm == -1024 && durationMilliseconds == 32767)
            durationMilliseconds = 32766; // Avoid the reserved unavailable code point.
    }

    const uint32_t powerBits = static_cast<uint32_t>(powerDeciDbm) & 0x7ff;
    return (powerBits << 15) | static_cast<uint32_t>(durationMilliseconds);
}

/** Unpacks and sign-extends the 11-bit power value; throws on excess bits. */
inline AcousticSensorReading decodeAcousticSensorReading(uint32_t data)
{
    if (data >= (1u << 26))
        throw omnetpp::cRuntimeError("acoustic sensor data exceeds its 26-bit field");

    const int powerBits = static_cast<int>((data >> 15) & 0x7ff);
    int powerDeciDbm = (powerBits & 0x400) ? powerBits - 0x800 : powerBits;
    AcousticSensorReading reading;
    const int durationMilliseconds = static_cast<int>(data & 0x7fff);
    if (powerDeciDbm == -1024 && durationMilliseconds == 32767)
        return reading;

    reading.available = true;
    reading.disturbancePowerDbm = powerDeciDbm / 10.0;
    reading.signalPresentSeconds = durationMilliseconds / 1000.0;
    return reading;
}

/** Applies the terminal's configured acoustic power-and-duration rule. */
inline bool isAcousticDetection(const AcousticSensorReading& reading,
        double thresholdPowerWatts, double minimumSignalPresentSeconds)
{
    if (!reading.available)
        return false;
    const double thresholdDbm = 10 * std::log10(thresholdPowerWatts / 0.001);
    return reading.disturbancePowerDbm >= thresholdDbm &&
            reading.signalPresentSeconds >= minimumSignalPresentSeconds;
}

} // namespace acousticcommon::packets

#endif
