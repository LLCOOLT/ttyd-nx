// ui::hud::TouRanking, the ranking window of the Glitz Pit (unit ui/hud/tou_ranking,
// 0x7100ab77dc).

#include "ui/hud/items.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "gfx/srt.h"
#include "math/vector.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "ui/ui.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

// The tournament's fighters and their lists (src/script/tou_main.cpp declares them; no header has
// them yet).
namespace tou_main {
struct Fighter {
    u16 won : 1;
    u16 excluded : 1;
    u16 inactive : 1;
    u16 exhibition : 1;
    u16 pad_4 : 12;
    s32 id;
    s16 score;
    s16 pad_a;
};
struct Ranking {
    s32 count;
    Fighter* fighters;
};
extern __attribute__((visibility("hidden"))) Ranking g_Ranking;  // 0x710260a360
u8 GetArenaPhase();
const char* GetListFighterName(s32 index, bool exhibition);
const char* GetListFighterSelectMsg(s32 index, bool exhibition);
s32 GetListFighterNo(s32 index);
}  // namespace tou_main

namespace ui {
namespace hud {

// 0x7100ab77dc
TouRanking::TouRanking(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("TouRanking");
    m_Window.setup("Wdw_Common", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Layer.setup("Wdw_Select_Arena", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Layer.setOnLoaded([this] {
        if (m_Layer.m_Model != nullptr) {
            m_Layer.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, -2000.0f)._v;
        }
        m_Layer.setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
        m_Layer.findLocator("Lct_BG_Pos")->m_IsEnabled = true;
    });
    m_Cursor.setup("Cursor_Finger", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Cursor.setOnLoaded([this] {
        if (m_Cursor.m_Model != nullptr) {
            m_Cursor.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, -2000.0f)._v;
        }
        m_Cursor.playAnim("Cursor_Finger1_Loop", 0, false, false, false);
    });
}

// 0x7100ab8cd8
TouRanking::~TouRanking() {
    for (Layer& unit : m_Units) {
        unit.finalize();
    }
    m_Cursor.finalize();
    m_Layer.finalize();
    m_Window.finalize();
    g_SceneNodes->removeNode(m_Node);
}

// 0x7100ab90b8
void TouRanking::close() {
    m_Destroy = true;
}

// 0x7100ab90c4
bool TouRanking::prepare() {
    if (m_Window.m_Parts.empty() || m_Layer.m_Parts.empty() || m_Cursor.m_Parts.empty()) {
        return false;
    }
    for (const Layer& unit : m_Units) {
        if (unit.m_Parts.empty()) {
            return false;
        }
    }
    return true;
}

namespace {

const s32 ROW_COUNT = 21;
// The rows the window shows at once.
const s32 ROWS_SHOWN = 7;

inline void PlaySe(const char* name) {
    snd::se::Play("", name, snd::Fade(0.0f), 0.0f, 1.0f);
}

// Whether the animation on channel 0 of the window has ended (or there is none).
inline bool IsWindowAnimEnd(const Layer& window) {
    if (window.m_Parts.empty()) {
        return true;
    }
    gfx::ModelAnim* anim = window.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
    return anim == nullptr || anim->m_FrameCtrl == nullptr || anim->m_IsEnded;
}

// Whether fighter `fighter` is a row of the ranking list.
inline bool IsRankingRow(const tou_main::Fighter& fighter) {
    if (!fighter.inactive) {
        return !fighter.excluded;
    }
    u8 phase = tou_main::GetArenaPhase();
    return phase > 3 || phase == 1;
}

// The rank of the player in the ranking: the fighters counted before the player's row.
inline s32 PlayerRank() {
    s32 rank = 0;
    for (s32 i = 0; i < tou_main::g_Ranking.count; i++) {
        const tou_main::Fighter& fighter = tou_main::g_Ranking.fighters[i];
        if (fighter.excluded) {
            continue;
        }
        if (fighter.inactive) {
            break;
        }
        rank++;
    }
    return rank;
}

// The animation of the member picture for the row chosen: the fighters above the player are
// unknown until the player has come back to Rogueport.
inline const char* MemberAnim(s32 cursor) {
    if (pouch::g_Switch->getGswf("GSWF_TOU_RE_RETURN_GOR")) {
        return "Wdw_Select_Arena_Member_Open";
    }
    return cursor < PlayerRank() ? "Wdw_Select_Arena_Member_Unknown" : "Wdw_Select_Arena_Member_Open";
}

// The row animation of the fighter whose ranking row is `row`: the player's or another's.
inline const char* RankingTypeAnim(s32 row) {
    s32 n = 0;
    for (s32 i = 0; i < tou_main::g_Ranking.count; i++) {
        const tou_main::Fighter& fighter = tou_main::g_Ranking.fighters[i];
        if (!IsRankingRow(fighter)) {
            continue;
        }
        if (n == row) {
            return fighter.inactive ? "Unit_Select_Arena_Type_Mine" : "Unit_Select_Arena_Type_Enemy";
        }
        n++;
    }
    return "Unit_Select_Arena_Type_Enemy";
}

// Shows every part of `layer` (Layer::show inlined).
inline void ShowLayer(Layer& layer) {
    for (const std::unique_ptr<BindModel>& part : layer.m_Parts) {
        part->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
    }
    if (layer.m_ScissorTop != nullptr) {
        layer.m_ScissorTop->m_Flags &= ~Layer::OBJECT_DIRTY;
    }
    if (layer.m_ScissorBottom != nullptr) {
        layer.m_ScissorBottom->m_Flags &= ~Layer::OBJECT_DIRTY;
    }
}

}  // namespace

void TouRanking::buildModel() {
    const char* name = m_Type != 0 ? "Btn_Select_Arena" : "Unit_Select_Arena";
    for (Layer& unit : m_Units) {
        unit.setup(name, m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
        Layer* layer = &unit;
        unit.setOnLoaded([layer] {
            if (layer->m_Model != nullptr) {
                layer->m_Model->m_Translate = math::Vec3(0.0f, 0.0f, -2000.0f)._v;
            }
            layer->refresh();
        });
    }
}

// 0x7100ab924c
void TouRanking::update() {
    switch (m_State) {
    case 0:
        buildModel();
        m_State = 1;
        break;
    case 1: {
        if (!prepare()) {
            break;
        }
        if (m_Type == 1) {
            m_Layer.setText("Txt_Title", "Wdw_Select_Arena_Title_Exh");
            m_Layer.setText("Txt_Key", "Wdw_Select_Arena_Key_Exh");
        } else if (m_Type == 0) {
            m_Layer.setText("Txt_Title", "Wdw_Select_Arena_Title_Ranking");
            m_Layer.setText("Txt_Key", "Wdw_Select_Arena_Key_Ranking");
        }
        if (m_Layer.m_Model != nullptr) {
            m_Layer.m_Model->m_Translate = math::Vec3Static::Zero()._v;
        }
        m_Window.attach("Lct_IO", &m_Layer, math::Vec3Static::Zero());
        if (m_Type == 1) {
            // The exhibition list: the fighters who take part in exhibition matches.
            s32 count = 0;
            for (s32 i = 0; i < tou_main::g_Ranking.count; i++) {
                const tou_main::Fighter& fighter = tou_main::g_Ranking.fighters[i];
                if (!fighter.inactive) {
                    count += fighter.exhibition | (fighter.won && !fighter.excluded);
                }
            }
            m_Count = std::min(count, ROW_COUNT);
            for (s32 i = 0; i < m_Count; i++) {
                const char* fighter = tou_main::GetListFighterName(i, true);
                ShowLayer(m_Units[i]);
                m_Units[i].setText("Txt_", "Wdw_Select_Arena_Team", fighter, nullptr, nullptr, nullptr);
                m_Units[i].playAnim("Btn_Select_Default", 0, false, false, false);
            }
            m_Units[m_Choice].playAnim("Btn_Select_Select", 0, false, false, false);
            m_Layer.playAnim("Wdw_Select_Arena_Type_Exh", 0, false, false, false);
            m_Layer.playAnim("Wdw_Select_Arena_Member_Open", 2, false, false, false);
            m_Layer.playAnim(tou_main::GetListFighterSelectMsg(m_Choice, true), 1, false, false, false);
        } else if (m_Type == 0) {
            // The ranking: the player against each fighter, by rank.
            s32 count = 0;
            for (s32 i = 0; i < tou_main::g_Ranking.count; i++) {
                if (IsRankingRow(tou_main::g_Ranking.fighters[i])) {
                    count++;
                }
            }
            m_Count = std::min(count, ROW_COUNT);
            for (s32 i = 0; i < m_Count; i++) {
                const char* fighter = tou_main::GetListFighterName(i, false);
                Layer& unit = m_Units[i];
                ShowLayer(unit);
                unit.setText("Txt_Mine", "Wdw_Select_Arena_Team", "stg3_tou_sensyu_20", nullptr, nullptr, nullptr);
                unit.setText("Txt_Enemy", "Wdw_Select_Arena_Team", fighter, nullptr, nullptr, nullptr);
                unit.playAnim("Unit_Select_Arena_Default", 0, false, false, false);
                unit.playAnim("Unit_Select_Arena_Icon_Rank", 1, false, false, false);
                // The rank icon stops on its frame: the champion's (2), the next ten (1), the
                // rest (0).
                // TODO: the icon animation's speed is cleared and its frame set through its frame
                // controller's play policy (m_Anims[1]->m_FrameCtrl), clearing m_IsEnded.
                if (i > 0) {
                    unit.setText("Txt_Rank_Num", "Wdw_Select_Arena_RankNum", i, 0, 0, 0, 0);
                }
                unit.playAnim(RankingTypeAnim(i), 2, false, false, false);
            }
            m_Units[m_Choice].playAnim("Unit_Select_Arena_Select", 0, false, false, false);
            m_Layer.playAnim("Wdw_Select_Arena_Type_Ranking", 0, false, false, false);
            m_Layer.playAnim(MemberAnim(m_Choice), 2, false, false, false);
            m_Layer.playAnim(tou_main::GetListFighterSelectMsg(m_Choice, false), 1, false, false, false);
        }
        if (m_Window.m_Model != nullptr) {
            m_Window.m_Model->m_Translate = math::Vec3Static::Zero()._v;
        }
        m_Window.playAnim("Wdw_Common_In", 0, false, false, false);
        PlaySe("SE_SYS_Arena_Window_Open");
        // The scroll bar, when the rows do not fit.
        if (m_Count < 8) {
            m_Layer.playPartAnim("Lct_Scroll", "Scroll_S_Off", 0, false, false, false);
        } else {
            m_Layer.playPartAnim("Lct_Scroll", "Scroll_S_On", 0, false, false, false);
            m_Layer.playPartAnim("Lct_Scroll", "Scroll_S_Move", 2, false, false, false);
            // TODO: the speed of the scroll bar's animation on channel 2 is cleared (and below the
            // one on channel 1).
            f32 ratio = std::fmin((static_cast<f32>(ROWS_SHOWN) / m_Count) * 100.0f, 100.0f);
            m_Layer.playPartAnim("Lct_Scroll", "Scroll_S_Ratio", 1, false, false, false);
            m_Layer.setPartAnimFrame("Lct_Scroll", 1, ratio);
        }
        m_State = 2;
        break;
    }
    case 2:
        // The window opening.
        if (IsWindowAnimEnd(m_Window)) {
            m_State = 3;
            ShowLayer(m_Cursor);
        }
        break;
    case 3: {
        s32 prev = m_Choice;
        u32 repeat = hid::g_Manager->m_PadRepeat;
        u32 trigger = hid::g_Manager->m_PadTrigger;
        if (repeat & hid::PAD_LEFT) {
            m_Choice = prev > 5 ? prev - 6 : 0;
        } else if (repeat & hid::PAD_RIGHT) {
            m_Choice = std::min(prev + 6, m_Count - 1);
        } else if (repeat & (hid::PAD_DOWN | hid::PAD_LS_DOWN)) {
            if ((trigger & (hid::PAD_DOWN | hid::PAD_LS_DOWN)) != 0 || prev < m_Count - 1) {
                m_Choice = prev + 1 >= m_Count ? 0 : prev + 1;
            }
        } else if (repeat & (hid::PAD_UP | hid::PAD_LS_UP)) {
            if ((trigger & (hid::PAD_UP | hid::PAD_LS_UP)) != 0 || prev > 0) {
                m_Choice = prev - 1 < 0 ? m_Count - 1 : prev - 1;
            }
        } else if (trigger & hid::PAD_A) {
            if (m_Type == 1) {
                // An exhibition fighter is chosen: the question follows.
                m_State = 4;
                m_Units[prev].playAnim("Btn_Select_Push", 0, false, false, false);
                PlaySe("SE_SYS_Arena_Menu_Decide");
                m_Window.playAnim("Wdw_Common_Out", 0, false, false, false);
                PlaySe("SE_SYS_Arena_Window_Close");
                m_Cursor.refresh();
            }
        } else if (trigger & hid::PAD_B) {
            m_State = 7;
            m_Window.playAnim("Wdw_Common_Out", 0, false, false, false);
            snd::se::Play("", "SE_SYS_Arena_Window_Close", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        // The rows shown follow the cursor, and the list eases there.
        f32 rowHeight = m_Layer.findLocator("Lct_Pos_Hight")->m_WorldPos.get_y() - m_Layer.findLocator("Lct_Pos_00")->m_WorldPos.get_y();
        if (m_Choice < m_Top) {
            m_Top = std::min(m_Choice, m_Top - 1);
        } else if (m_Choice > m_Top + ROWS_SHOWN - 1) {
            m_Top = std::max(m_Choice, m_Top + ROWS_SHOWN) - (ROWS_SHOWN - 1);
        }
        f32 target = rowHeight * m_Top;
        f32 step = (target - m_Scroll) * 0.5f;
        m_Scroll = std::fabs(step) <= 0.5f ? target : m_Scroll + step;
        if (m_Count > ROWS_SHOWN) {
            f32 ratio = target / (rowHeight * m_Count) * 100.0f;
            m_Layer.setPartAnimFrame("Lct_Scroll", 2, std::fmin(ratio > 0.0f ? ratio : 0.0f, 100.0f));
        }
        if (prev != m_Choice) {
            if (m_Type == 0) {
                m_Units[m_Choice].playAnim("Unit_Select_Arena_Select", 0, false, false, false);
                m_Units[prev].playAnim("Unit_Select_Arena_Default", 0, false, false, false);
                m_Layer.playAnim(MemberAnim(m_Choice), 2, false, false, false);
            } else {
                m_Units[m_Choice].playAnim("Btn_Select_Select", 0, false, false, false);
                m_Units[prev].playAnim("Btn_Select_Default", 0, false, false, false);
            }
            m_Layer.playAnim(tou_main::GetListFighterSelectMsg(m_Choice, m_Type != 0), 1, false, false, false);
            snd::se::Play("", "SE_SYS_Arena_Menu_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        // The cursor finger points at the chosen row, kept within the rows shown.
        f32 topY = m_Layer.findLocator("Lct_Pos_00")->m_WorldPos.get_y();
        const nn::util::Vector3f& choicePos = m_Units[m_Choice].getLocatorPos("Lct_C_", nullptr);
        nn::util::Float3 pos = {choicePos.GetX(), choicePos.GetY(), choicePos.GetZ()};
        if (m_Cursor.m_Model != nullptr) {
            pos.y = std::fmin(std::fmax(pos.y, rowHeight * 6.0f + topY), topY);
            m_Cursor.m_Model->m_Translate = math::Vec3(pos.x, pos.y, pos.z)._v;
        }
        break;
    }
    case 4:
        // The window closed: the question about the chosen fighter.
        if (!IsWindowAnimEnd(m_Window)) {
            break;
        }
        m_State = 5;
        // TODO: a message window is opened with "stg3_tou_480" and the fighter's name
        // (GetListFighterName(m_Choice, true)) inserted, its handle kept at 0x2198 (the window
        // + 0x268c set while it shows); the msg::Message and InsertValues on the stack.
        break;
    case 5:
        // TODO: once the message window (0x2198) waits (its state 0x11), a Selector is made and
        // put on the manager's list (m_Selector, 0x2190) with "stg3_tou_480_yn": its position
        // (0, 0, 10) on it and its cells, its cursor on the first choice; m_State = 6.
        break;
    case 6:
        // TODO: once the selector has closed (Selector::m_State 4): choice 0 takes the fighter
        // (m_Result = GetListFighterNo(m_Choice)); the selector is closed and the message window
        // released (state 0xb, or its flag 0x268d below state 2); m_State = 8.
        break;
    case 7:
        if (!IsWindowAnimEnd(m_Window)) {
            break;
        }
        m_Finished = true;
        m_State = 9;
        break;
    case 8:
        if (m_Result >= 0) {
            m_Finished = true;
            m_State = 9;
            break;
        }
        m_Window.playAnim("Wdw_Common_In", 0, false, false, false);
        PlaySe("SE_SYS_Arena_Window_Open");
        m_State = 2;
        break;
    }
    m_Window.update();
    if (!m_Layer.m_IsAttached) {
        m_Layer.update();
    }
    // The ranking's background scrolls with the rows.
    if (m_Type == 0) {
        gfx::lct::Locator* bg = m_Layer.findLocator("Lct_BG_Pos");
        if (bg != nullptr) {
            bg->m_Translate->setY(-m_Scroll);
        }
    }
    m_Cursor.update();
    for (s32 i = 0; i < ROW_COUNT; i++) {
        if (!m_Units[i].m_IsAttached) {
            m_Units[i].update();
        }
        if (!m_Units[i].m_Parts.empty()) {
            f32 rowHeight =
                m_Layer.findLocator("Lct_Pos_Hight")->m_WorldPos.get_y() - m_Layer.findLocator("Lct_Pos_00")->m_WorldPos.get_y();
            for (s32 j = 0; j < ROW_COUNT; j++) {
                if (m_Units[j].m_Model != nullptr) {
                    m_Units[j].m_Model->m_Translate = math::Vec3Static::Zero()._v;
                }
                m_Layer.attach("Lct_Pos_00", &m_Units[j], math::Vec3(0.0f, rowHeight * j - m_Scroll, 0.0f));
            }
        }
    }
}

}  // namespace hud
}  // namespace ui
