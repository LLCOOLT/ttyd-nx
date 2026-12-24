// Small helpers of the pause menu.
// FAKE: they are in a file of their own: the compiler then inlines them late into the menus, as in the original.

#include "eft/emitter.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "ui/hud/hud.h"
#include "ui/hud/win_model.h"

namespace ui {
namespace hud {

/** Lets go of what the emitters of `effect` follow. */
void winEffectUnbind(eft::Effect* effect) {
    for (u32 i = 0; i < static_cast<u32>(effect->m_EmitterCount); i++) {
        eft::Emitter* emitter = effect->m_Emitters[i];
        if (emitter != nullptr && emitter->m_Bind != nullptr) {
            emitter->m_Bind->unbind();
        }
    }
}

/** Records `row` as the chosen unit of the log's badge (`list` 0) or recipe (1) list. */
void winLogListSelect(s32 list, s32 row) {
    if (list == 0) {
        g_WinWork.logBadgeView.selected = row;
    } else if (list == 1) {
        g_WinWork.logFoodView.selected = row;
    }
}

/** Slides the log's window out with its sound. */
void winLogWindowSlideOut() {
    g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
    snd::se::Play("", "SE_SYS_Menu_Record_Window_Out", snd::Fade(0.0f), 0.0f, 1.0f);
}

}  // namespace hud
}  // namespace ui
