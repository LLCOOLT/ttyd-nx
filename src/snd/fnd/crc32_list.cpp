#include "snd/fnd/crc32_list.h"

namespace snd {
namespace fnd {

// 0x710002da74
Crc32List::~Crc32List() {
    if (m_Initialized) {
        m_List.Destroy();
        m_Initialized = false;
    }
}

}  // namespace fnd
}  // namespace snd
