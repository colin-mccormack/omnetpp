#include <iomanip>
#include <sstream>

#include "AcousticHopHistory.h"

namespace acoustichops {

/** Formats simulation time as a stable decimal string for the terminal log. */
std::string formatTime(omnetpp::simtime_t time)
{
    std::ostringstream out;
    out << std::setprecision(17) << time.dbl();
    return out.str();
}

/** Appends a hop entry whose send-time field remains open until transmission. */
void appendOpenHop(std::string& history, const std::string& node, omnetpp::simtime_t received)
{
    if (!history.empty())
        history += ';';
    history += node + "|" + formatTime(received) + "|";
}

/** Closes the latest open hop entry with its transmission time. */
void closeOpenHop(std::string& history, omnetpp::simtime_t sent)
{
    const std::string::size_type separator = history.rfind('|');
    if (separator == std::string::npos || separator + 1 != history.size())
        throw omnetpp::cRuntimeError("packet hop history has no open hop to close");
    history += formatTime(sent);
}

} // namespace acoustichops
