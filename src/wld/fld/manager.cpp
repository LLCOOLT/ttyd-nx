#include "wld/fld/manager.h"

#include "pouch/pouch.h"
#include "wld/fld/npc/manager.h"

namespace wld {
namespace fld {

bool Manager::isBattle() const {
    if (m_InBattle) {
        return true;
    }
    if (static_cast<s32>(m_NpcManager->m_BattleEntries.size()) > 0) {
        return true;
    }
    if (m_BattleStarting) {
        return true;
    }
    return pouch::g_PouchData->gameoverNoCheck;
}

}  // namespace fld
}  // namespace wld
