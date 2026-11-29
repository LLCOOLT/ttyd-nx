#include "snd/fnd/crc32_list.h"

#include "snd/fnd/fast_alloc.h"

namespace snd {
namespace fnd {

// 0x710003b7dc (and the deleting destructor, 0x710003b830)
Crc32List::List::~List() {
    Destroy();
    nn::os::FinalizeMutex(&m_Mutex);
}

}  // namespace fnd
}  // namespace snd
