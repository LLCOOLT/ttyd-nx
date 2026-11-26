// The HUD's level-up and counter helpers and the selector (ui::hud::Selector).

#include "ui/hud/selector.h"

#include "pouch/pouch.h"
#include "ui/hud/items.h"
#include "ui/manager.h"
#include "snd/snd.h"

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

void Selector::close() {
    if (m_ShowsExplain && g_Manager->m_Explain != nullptr) {
        g_Manager->m_Explain->out(1);
    }
    for (Cell* cell : m_Cells) {
        delete cell;
    }
    m_Cells.clear();
    pad_6f0 = false;
    pad_6f1 = false;
    m_Decided = false;
    pad_6f4 = false;
    m_RowCount = 0;
    m_Destroy = true;
}

s32 Selector::getChoice() {
    s32 cursor = m_Cursor;
    if (cursor >= 0) {
        s32 index = 0;
        for (s32 i = 0; i < 32; i++) {
            if (m_Choices & (1u << i)) {
                if (cursor == index) {
                    return i;
                }
                index++;
            }
        }
    }
    return cursor;
}

s32 Selector::getChoiceIndex(s32 choice) {
    if (choice == -1) {
        return -1;
    }
    s32 index = 0;
    if (choice >= 0) {
        for (s32 i = 0; i < 32; i++) {
            if (m_Choices & (1u << i)) {
                if (i == choice) {
                    break;
                }
                index++;
            }
        }
    }
    return m_Cells[index]->m_Index;
}

void Selector::setRowCoins(const s32* coins, u32 mask) {
    s32 row = 0;
    for (s32 i = 0; i < 8; i++) {
        if (row >= m_RowCount) {
            break;
        }
        if (mask & (1u << i)) {
            m_Rows[row++].m_Coins = coins[i];
        }
    }
}

void Selector::setRowMonte(const s32* monte, u32 mask) {
    s32 row = 0;
    for (s32 i = 0; i < 8; i++) {
        if (row >= m_RowCount) {
            break;
        }
        if (mask & (1u << i)) {
            m_Rows[row++].m_Monte = monte[i];
        }
    }
}

void Selector::startOut() {
    if (!m_CloseSE.empty()) {
        snd::se::Play("", m_CloseSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    m_CursorFinger.hide();
    m_Window.playAnim("Wdw_Common_Out", 0, false, false, false);
    for (Cell* cell : m_Cells) {
        cell->m_Texts[1] = "";
    }
}

void Selector::playDecideSE(bool cancel) {
    if (cancel) {
        if (!m_CancelSE.empty()) {
            snd::se::Play("CmdUI", m_CancelSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        } else if (!m_DecideSE.empty()) {
            snd::se::Play("CmdUI", m_DecideSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        } else {
            snd::se::Play("CmdUI", "SE_SYS_Decide_Normal", snd::Fade(0.0f), 0.0f, 1.0f);
        }
    } else if (!m_DecideSE.empty()) {
        snd::se::Play("CmdUI", m_DecideSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    } else {
        snd::se::Play("CmdUI", "SE_SYS_Decide_Normal", snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

void Selector::playCancelSE() {
    if (!m_CancelSE.empty()) {
        snd::se::Play("CmdUI", m_CancelSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    } else {
        snd::se::Play("CmdUI", "SE_SYS_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

}  // namespace hud
}  // namespace ui
