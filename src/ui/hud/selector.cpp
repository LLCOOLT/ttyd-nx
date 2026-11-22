// The HUD's level-up and counter helpers and the selector (ui::hud::Selector).

#include "ui/hud/selector.h"

#include "pouch/pouch.h"

using pouch::g_PouchData;

namespace ui {
namespace hud {

void SetMarioLevel(s16 hp, s16 fp, s16 bp, bool* badgeClear) {
    pouch::PouchData* pouch = g_PouchData;
    pouch->maxHpBase = hp;
    pouch->maxFpBase = fp;
    pouch->maxBp = bp;
    pouch->reviseMarioParam();
    pouch->hp = pouch->maxHp;
    pouch->fp = pouch->maxFp;
    if (pouch->unallocatedBp < 0) {
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (g_PouchData->equipBadges[i] != pouch::ITEM_NULL) {
                std::string& badge = g_PouchData->equipBadges[i];
                if (badge != pouch::ITEM_NULL) {
                    badge = pouch::ITEM_NULL;
                }
            }
        }
        g_PouchData->reviseMarioParam();
        *badgeClear = true;
        return;
    }
    *badgeClear = false;
}

Selector::Cell::~Cell() {
    if (m_Node != nullptr) {
        g_SceneNodes->removeNode(m_Node);
    }
}

bool Selector::prepare() { return true; }

}  // namespace hud
}  // namespace ui
