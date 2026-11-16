#ifndef __COMMON_FORMAT_TEXTENCODING_H
#define __COMMON_FORMAT_TEXTENCODING_H

#include <cstdint>
#include <string>
#include <vector>

namespace acousticcommon::format {

/**
 * Escapes text as one quoted CSV field.
 * @param value Text to encode.
 * @return Quoted text with embedded quotes doubled.
 */
std::string csvEscape(const std::string& value);

/**
 * Encodes bytes as lowercase hexadecimal text.
 * @param bytes Bytes to format.
 * @return Two hexadecimal digits for each input byte.
 */
std::string bytesToHex(const std::vector<uint8_t>& bytes);

} // namespace acousticcommon::format

#endif
