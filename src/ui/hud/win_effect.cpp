// The menu's effect helpers that main inlines at link time only (it has no copy of them).

#include "eft/emitter.h"
#include "ui/hud/hud.h"
#include "ui/hud/win_model.h"

namespace ui {
namespace hud {

void winEffectUnbind(eft::Effect* effect) {
    for (u32 i = 0; i < static_cast<u32>(effect->m_EmitterCount); i++) {
        eft::Emitter* emitter = effect->m_Emitters[i];
        if (emitter != nullptr && emitter->m_Bind != nullptr) {
            emitter->m_Bind->unbind();
        }
    }
}

void winLogListSelect(s32 list, s32 row) {
    if (list == 0) {
        g_WinWork.logBadgeList.selected = row;
    } else if (list == 1) {
        g_WinWork.logFoodList.selected = row;
    }
}

}  // namespace hud
}  // namespace ui
