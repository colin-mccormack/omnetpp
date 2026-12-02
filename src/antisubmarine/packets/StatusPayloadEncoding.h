#ifndef ANTISUBMARINE_STATUS_PAYLOAD_ENCODING_H
#define ANTISUBMARINE_STATUS_PAYLOAD_ENCODING_H

#include <cstdint>
#include <string>
#include <vector>

#include <omnetpp.h>

#include "../../common/packets/AcousticNodeStatusDetection_m.h"

namespace antisubmarine::acoustic::payload {

int64_t toSentAtNanoseconds(omnetpp::simtime_t time);
void validateStatusPayload(const std::string& nodeId, int payloadBytes);
int64_t decodeSentAtNanoseconds(const std::vector<uint8_t>& bytes);
std::vector<uint8_t> encodeStatusPayload(const std::string& nodeId,
        int64_t sentAtNanoseconds, int meanDisturbancePowerDeciDbm,
        int signalPresentMilliseconds, bool detectorSampleAvailable, int payloadBytes);
std::vector<uint8_t> encodeStatusPayload(const ::AcousticNodeStatusDetection& status, int payloadBytes);

} // namespace antisubmarine::acoustic::payload

#endif
