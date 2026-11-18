#include <iomanip>
#include <sstream>

#include "AcousticHopHistory.h"

namespace acoustichops {

// Convert simulation time to a stable decimal string for the terminal log.
std::string formatTime(omnetpp::simtime_t time)
{
    std::ostringstream out;
    out << std::setprecision(17) << time.dbl();
    return out.str();
}

// Start a hop entry; its send-time field remains empty until transmission.
void appendOpenHop(std::string& history, const std::string& node, omnetpp::simtime_t received)
{
    if (!history.empty())
        history += ';';
    history += node + "|" + formatTime(received) + "|";
}

// Fill in the send time of the most recently opened hop entry.
void closeOpenHop(std::string& history, omnetpp::simtime_t sent)
{
    const std::string::size_type separator = history.rfind('|');
    if (separator == std::string::npos || separator + 1 != history.size())
        throw omnetpp::cRuntimeError("packet hop history has no open hop to close");
    history += formatTime(sent);
}

} // namespace acoustichops
