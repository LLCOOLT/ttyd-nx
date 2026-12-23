#pragma once

// Splitting a string at a separator (in the code after the fade unit).

#include <string>
#include <vector>

#include "types.h"

namespace util {

/** Appends the non-empty pieces of `str` between the `separator` characters to `out`. */
void Split(std::vector<std::string>& out, const std::string& str, char separator);

}  // namespace util
