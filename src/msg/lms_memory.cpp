// The heap LibMessageStudio allocates from.

#include <new>

#include "msg/lms.h"

namespace msg {

void* LmsMalloc(size_t size) { return ::operator new(size); }

void LmsFree(void* ptr) { ::operator delete(ptr); }

}  // namespace msg
