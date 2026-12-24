#include "snd/fnd/crc32_list.h"

namespace snd {
namespace fnd {

/** Frees the list, if it was made. */
Crc32List::~Crc32List() {
    if (m_Initialized) {
        m_List.Destroy();
        m_Initialized = false;
    }
}

}  // namespace fnd
}  // namespace snd
