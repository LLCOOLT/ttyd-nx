// msg::TagProcessor's own unit: main has its code (0x71002a5e84-0x71002a69c0) after the library templates
// that end msg::Message's unit, and Message's constructor reaches the vtable through the GOT.
// Process and CalculateRect are still in src/msg/message.cpp.

#include <stddef.h>

#include "types.h"

#include "msg/text_writer.h"

namespace msg {

// Its deleting destructor is 0x71002a69c0.
TagProcessor::~TagProcessor() = default;

}  // namespace msg
