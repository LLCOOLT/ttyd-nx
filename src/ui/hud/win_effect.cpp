// FAKE: the menu's helpers that main has no copy of. They are in a file of their own so that they
// are inlined only at the link.

#include "eft/emitter.h"
#include "snd/fade.h"
#include "snd/snd.h"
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
        g_WinWork.logBadgeView.selected = row;
    } else if (list == 1) {
        g_WinWork.logFoodView.selected = row;
    }
}

void winLogWindowSlideOut() {
    g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
    snd::se::Play("", "SE_SYS_Menu_Record_Window_Out", snd::Fade(0.0f), 0.0f, 1.0f);
}

}  // namespace hud
}  // namespace ui
