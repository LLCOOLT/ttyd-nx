#include "snd/fnd/crc32_list.h"

namespace snd {
namespace fnd {

Crc32List::~Crc32List() {
    if (m_Initialized) {
        m_List.Destroy();
        m_Initialized = false;
    }
}

}  // namespace fnd
}  // namespace snd
