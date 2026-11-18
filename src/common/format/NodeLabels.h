#ifndef __ACOUSTIC_NODE_LABELS_H
#define __ACOUSTIC_NODE_LABELS_H

#include <string>

namespace acousticcommon::format {

/** Maps AntiSubmarine IDs n0-n6 to the shared display labels a-g. */
std::string displayNodeLabel(const std::string& nodeId);

/** Replaces mobile[index] and battery[index] module paths with labels a-g. */
std::string displayNodePath(const std::string& path);

} // namespace acousticcommon::format

#endif
