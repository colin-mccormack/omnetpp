#include "ArcticDetectionReport.h"

namespace arcticsurveillance::packets {

/** Initializes a new fixed-size detection report chunk. */
ArcticDetectionReport::ArcticDetectionReport()
{
    setChunkLength(inet::b(64));
}

/** Copies all modeled report fields from another detection report. */
ArcticDetectionReport::ArcticDetectionReport(const ArcticDetectionReport& other) :
    inet::FieldsChunk(other), nodeId(other.nodeId), sequence(other.sequence), sentAt(other.sentAt),
    hopHistory(other.hopHistory), boatDetected(other.boatDetected),
    receivedPowerDbm(other.receivedPowerDbm), signalPresentSeconds(other.signalPresentSeconds)
{}

/** Returns a heap-allocated copy of this detection report. */
ArcticDetectionReport *ArcticDetectionReport::dup() const
{
    return new ArcticDetectionReport(*this);
}

} // namespace arcticsurveillance::packets
