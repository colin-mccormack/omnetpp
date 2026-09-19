#include "CableLink.h"

using namespace omnetpp;

namespace underwaterharbor::cable {

void CableLink::initialize()
{
    const double length = par("length").doubleValue();
    const double propagationSpeed = par("propagationSpeed").doubleValue();

    if (length <= 0)
        throw cRuntimeError(this, "Cable length must be greater than zero.");

    if (propagationSpeed <= 0)
        throw cRuntimeError(this, "Propagation speed must be greater than zero.");

    setDelay(length / propagationSpeed);
    cDatarateChannel::initialize();
}

} // namespace underwaterharbor::cable

Define_Channel(underwaterharbor::cable::CableLink);