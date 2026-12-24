// msg::TagProcessor's destructor, in a file of its own: in the original its code lies behind the library
// templates that end msg::Message's file. Process and CalculateRect are in src/msg/message.cpp.

#include <stddef.h>

#include "types.h"

#include "msg/text_writer.h"

namespace msg {

TagProcessor::~TagProcessor() = default;

}  // namespace msg
