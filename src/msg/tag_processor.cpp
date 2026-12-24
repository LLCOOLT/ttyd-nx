// msg::TagProcessor's destructor, in a file of its own as in the original. Process and CalculateRect, which handle the
// tags, are in src/msg/message.cpp.

#include <stddef.h>

#include "types.h"

#include "msg/text_writer.h"

namespace msg {

TagProcessor::~TagProcessor() = default;

}  // namespace msg
