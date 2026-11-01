// wld::btl::unit::BTLUNIT: the members decompiled so far.

#include "wld/btl/unit/btlunit.h"

namespace wld {
namespace btl {
namespace unit {

const char* BTLUNIT::getTalkSound() const { return m_TalkSound[0] != '\0' ? m_TalkSound : ""; }

const char* BTLUNIT::getDeadSound() const {
    return m_UnitData->m_DeadSound != nullptr ? m_UnitData->m_DeadSound : "";
}

}  // namespace unit
}  // namespace btl
}  // namespace wld
