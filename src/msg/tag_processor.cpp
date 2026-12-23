// msg::TagProcessor's own unit: main has its code after the library templates that end msg::Message's unit,
// and Message's constructor reaches the vtable through the GOT. Process and CalculateRect are still in
// src/msg/message.cpp.

#include <stddef.h>

#include "types.h"

#include "msg/text_writer.h"

namespace msg {

TagProcessor::~TagProcessor() = default;

}  // namespace msg
