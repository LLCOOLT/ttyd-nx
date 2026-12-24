// ui::hud::TouRanking, the ranking window of the Glitz Pit.

#include "ui/hud/items.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "gfx/srt.h"
#include "math/vector.h"
#include "fake.h"
#include "msg/manager.h"
#include "msg/message.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "script/tou_main.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "ui/hud/selector.h"
#include "ui/ui.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace ui {
namespace hud {

namespace {

/** Stops the rank icon (channel 1) of `unit`. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
inline __attribute__((always_inline)) void StopRankIcon(Layer& unit) {
    if (!unit.m_Parts.empty()) {
        if (gfx::ModelAnim* anim = unit.m_Model->m_Obj->m_AnimSet->m_Anims[1].get()) {
            anim->m_Speed = 0.0f;
        }
    }
}

/** Puts the rank icon (channel 1) of `unit` on `frame`. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
inline __attribute__((always_inline)) void SetRankIconFrame(Layer& unit, f32 frame) {
    if (!unit.m_Parts.empty()) {
        if (gfx::ModelAnim* anim = unit.m_Model->m_Obj->m_AnimSet->m_Anims[1].get()) {
            if (gfx::AnimFrameCtrl* ctrl = anim->m_FrameCtrl) {
                ctrl->m_Frame = ctrl->m_PlayPolicy(frame, ctrl->m_StartFrame, ctrl->m_EndFrame, ctrl->m_UserData);
                anim->m_IsEnded = false;
                anim->m_IsLooped = false;
            }
        }
    }
}

/** Sets the animation speed of `part` on `channel` of `layer`. */
inline void SetPartAnimSpeed(Layer& layer, const char* part, s32 channel, f32 speed) {
    if (BindModel* model = layer.findPartModel(part)) {
        if (gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[channel].get()) {
            anim->m_Speed = speed;
        }
    }
}

}  // namespace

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

TouRanking::~TouRanking() {
    for (Layer& unit : m_Units) {
        unit.finalize();
    }
    m_Cursor.finalize();
    m_Layer.finalize();
    m_Window.finalize();
    g_SceneNodes->removeNode(m_Node);
}

/** Asks the HUD manager to delete the window. */
void TouRanking::close() {
    m_Destroy = true;
}

/** Whether every layout has been built. */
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

/** The rows there are layouts for. */
const s32 ROW_COUNT = 21;
/** The rows the window shows at once. */
const s32 ROWS_SHOWN = 7;

/** Whether the animation on channel 0 of the window has ended (or there is none). */
inline bool IsWindowAnimEnd(const Layer& window) {
    if (window.m_Parts.empty()) {
        return true;
    }
    gfx::ModelAnim* anim = window.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
    return anim == nullptr || anim->isEnd();
}

/**
 * Whether `fighter` is a row of the ranking list; an inactive one is there while Mario fights for the title and once
 * he may fight again.
 */
inline bool IsRankingRow(const tou_main::Fighter& fighter) {
    if (!fighter.inactive) {
        return !fighter.excluded;
    }
    switch (tou_main::GetArenaPhase()) {
    case tou_main::ARENA_PHASE_FIGHTER:
        return true;
    case tou_main::ARENA_PHASE_BEFORE:
    case tou_main::ARENA_PHASE_OVER:
    case tou_main::ARENA_PHASE_RETURNED:
        return false;
    default:
        return true;
    }
}

}  // namespace

/**
 * The animation of the member picture for the row chosen: the fighters above the player are unknown until the
 * player has come back to Rogueport.
 */
const char* MemberAnim(const s32& cursor) {
    if (pouch::g_Switch->getGswf("GSWF_TOU_RE_RETURN_GOR")) {
        return "Wdw_Select_Arena_Member_Open";
    }
    return tou_main::GetPlayerRank() > cursor ? "Wdw_Select_Arena_Member_Unknown" : "Wdw_Select_Arena_Member_Open";
}

/** The row animation of the fighter whose ranking row is `row`: the player's or another's. */
const char* RankingTypeAnim(s32 row) {
    return tou_main::IsListFighterInactive(row) ? "Unit_Select_Arena_Type_Mine" : "Unit_Select_Arena_Type_Enemy";
}

namespace {

/** The keys of `mask` held in `pad`. */
// FAKE: the masked keys go through a value of their own before the test, as in the original.
inline u32 MaskPad(u32 pad, u32 mask) {
    u32 keys = pad & mask;
    FAKE_VALUE(keys);
    return keys;
}

/** Shows every part of `layer`. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
inline __attribute__((always_inline)) void ShowLayer(Layer& layer) {
    for (const std::unique_ptr<BindModel>& part : layer.m_Parts) {
        part->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
    }
    if (layer.m_ScissorTop != nullptr) {
        layer.m_ScissorTop->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
    if (layer.m_ScissorBottom != nullptr) {
        layer.m_ScissorBottom->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
}

/** Hides every part of `layer`. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
inline __attribute__((always_inline)) void HideLayer(Layer& layer) {
    for (const std::unique_ptr<BindModel>& part : layer.m_Parts) {
        part->m_Obj->m_HideFlags |= gfx::RenderObj::HIDE_BY_LAYER;
    }
    if (layer.m_ScissorTop != nullptr) {
        layer.m_ScissorTop->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    }
    if (layer.m_ScissorBottom != nullptr) {
        layer.m_ScissorBottom->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    }
}

/** The place of locator `part` of `layer`, zero when there is none. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
inline __attribute__((always_inline)) const nn::util::Vector3f& LocatorPos(Layer& layer, const char* part) {
    gfx::lct::Locator* locator = layer.findLocator(part);
    if (locator == nullptr) {
        return nn::util::Vector3f::ConstantZero;
    }
    return locator->m_WorldPos;
}

}  // namespace

/** Starts loading the layout of every row; once loaded, a row waits hidden behind the screen. */
void TouRanking::buildModel() {
    const char* name = m_Type != TOU_RANKING_TYPE_RANKING ? "Btn_Select_Arena" : "Unit_Select_Arena";
    // FAKE: a count of its own, hidden from the compiler: the original counts down before it moves to the next row.
    s64 n = ROW_COUNT;
    for (s32 i = 0; n != 0; --n, i++) {
        FAKE_VALUE(n);
        Layer& unit = m_Units[i];
        unit.setup(name, m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
        Layer* layer = &unit;
        unit.setOnLoaded([layer] {
            if (layer->m_Model != nullptr) {
                layer->m_Model->m_Translate = math::Vec3(0.0f, 0.0f, -2000.0f)._v;
            }
            layer->hide();
        });
    }
}

/** Fills the rows in and opens the window. */
void TouRanking::openList() {
    if (!prepare()) {
        return;
    }
    if (m_Type == TOU_RANKING_TYPE_RANKING) {
        m_Layer.setText("Txt_Title", "Wdw_Select_Arena_Title_Ranking");
        m_Layer.setText("Txt_Key", "Wdw_Select_Arena_Key_Ranking");
    } else if (m_Type == TOU_RANKING_TYPE_EXHIBITION) {
        m_Layer.setText("Txt_Title", "Wdw_Select_Arena_Title_Exh");
        m_Layer.setText("Txt_Key", "Wdw_Select_Arena_Key_Exh");
    }
    if (m_Layer.m_Model != nullptr) {
        m_Layer.m_Model->m_Translate = math::Vec3()._v;
    }
    m_Window.attach("Lct_IO", &m_Layer, math::Vec3Static::Zero());
    if (m_Type == TOU_RANKING_TYPE_EXHIBITION) {
        // The exhibition list: the fighters who take part in exhibition matches.
        s32 count = tou_main::GetListFighterCount(true);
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
    } else if (m_Type == TOU_RANKING_TYPE_RANKING) {
        // The ranking: the player against each fighter, by rank.
        s32 count = 0;
        for (s32 i = 0; i < tou_main::g_Ranking.count; i++) {
            if (IsRankingRow(tou_main::g_Ranking.fighters[i])) {
                count++;
            }
        }
        m_Count = std::min(count, ROW_COUNT);
        if (!(m_Count <= 0)) {
            const char* fighter = tou_main::GetListFighterName(0, false);
            Layer& unit = m_Units[0];
            ShowLayer(unit);
            unit.setText("Txt_Mine", "Wdw_Select_Arena_Team", "stg3_tou_sensyu_20", nullptr, nullptr, nullptr);
            unit.setText("Txt_Enemy", "Wdw_Select_Arena_Team", fighter, nullptr, nullptr, nullptr);
            unit.playAnim("Unit_Select_Arena_Default", 0, false, false, false);
            unit.playAnim("Unit_Select_Arena_Icon_Rank", 1, false, false, false);
            StopRankIcon(unit);
            SetRankIconFrame(unit, 2.0f);
            unit.playAnim(RankingTypeAnim(0), 2, false, false, false);
        }
        for (s32 i = 1; i < m_Count; i++) {
            const char* fighter = tou_main::GetListFighterName(i, false);
            Layer& unit = m_Units[i];
            ShowLayer(unit);
            unit.setText("Txt_Mine", "Wdw_Select_Arena_Team", "stg3_tou_sensyu_20", nullptr, nullptr, nullptr);
            unit.setText("Txt_Enemy", "Wdw_Select_Arena_Team", fighter, nullptr, nullptr, nullptr);
            unit.playAnim("Unit_Select_Arena_Default", 0, false, false, false);
            unit.playAnim("Unit_Select_Arena_Icon_Rank", 1, false, false, false);
            // The rank icon stops on its frame: the next ten (1), the rest (0).
            StopRankIcon(unit);
            SetRankIconFrame(unit, i < 11 ? 1.0f : 0.0f);
            unit.setText("Txt_Rank_Num", "Wdw_Select_Arena_RankNum", i, 0, 0, 0, 0);
            unit.playAnim(RankingTypeAnim(i), 2, false, false, false);
        }
        m_Units[m_Choice].playAnim("Unit_Select_Arena_Select", 0, false, false, false);
        m_Layer.playAnim("Wdw_Select_Arena_Type_Ranking", 0, false, false, false);
        m_Layer.playAnim(MemberAnim(m_Choice), 2, false, false, false);
        m_Layer.playAnim(tou_main::GetListFighterSelectMsg(m_Choice, false), 1, false, false, false);
    }
    if (m_Window.m_Model != nullptr) {
        m_Window.m_Model->m_Translate = math::Vec3()._v;
    }
    m_Window.playAnim("Wdw_Common_In", 0, false, false, false);
    snd::se::Play("", "SE_SYS_Arena_Window_Open", snd::Fade(0.0f), 0.0f, 1.0f);
    // The scroll bar, when the rows do not fit.
    if (m_Count > ROWS_SHOWN) {
        f32 ratio = std::fmin(std::fmax((static_cast<f32>(ROWS_SHOWN) / m_Count) * 100.0f, 0.0f), 100.0f);
        m_Layer.playPartAnim("Lct_Scroll", "Scroll_S_On", 0, false, false, false);
        m_Layer.playPartAnim("Lct_Scroll", "Scroll_S_Move", 2, false, false, false);
        SetPartAnimSpeed(m_Layer, "Lct_Scroll", 2, 0.0f);
        m_Layer.playPartAnim("Lct_Scroll", "Scroll_S_Ratio", 1, false, false, false);
        SetPartAnimSpeed(m_Layer, "Lct_Scroll", 1, 0.0f);
        m_Layer.setPartAnimFrame("Lct_Scroll", 1, ratio);
    } else {
        m_Layer.playPartAnim("Lct_Scroll", "Scroll_S_Off", 0, false, false, false);
    }
    m_State = TOU_RANKING_STATE_OPENING;
}

/**
 * Moves the cursor through the list and scrolls it along. A chooses a fighter of the exhibition list, B
 * closes the window.
 */
void TouRanking::selectRow() {
    s32 prev = m_Choice;
    u32 repeat = hid::g_Manager->m_PadRepeat;
    u32 trigger = hid::g_Manager->m_PadTrigger;
    if (repeat & hid::PAD_LEFT) {
        m_Choice -= 6;
        if (m_Choice < 0) {
            m_Choice = 0;
        }
    } else if (repeat & hid::PAD_RIGHT) {
        m_Choice += 6;
        if (m_Choice >= m_Count) {
            m_Choice = m_Count - 1;
        }
    } else if (MaskPad(repeat, hid::PAD_DOWN | hid::PAD_LS_DOWN)) {
        if (MaskPad(trigger, hid::PAD_DOWN | hid::PAD_LS_DOWN) != 0 || m_Choice < m_Count - 1) {
            m_Choice++;
        }
        if (m_Choice >= m_Count) {
            m_Choice = 0;
        }
    } else if (MaskPad(repeat, hid::PAD_UP | hid::PAD_LS_UP)) {
        if ((trigger & (hid::PAD_UP | hid::PAD_LS_UP)) != 0 || m_Choice > 0) {
            m_Choice--;
        }
        if (m_Choice < 0) {
            m_Choice = m_Count - 1;
        }
    } else if (trigger & hid::PAD_A) {
        if (m_Type == TOU_RANKING_TYPE_EXHIBITION) {
            // An exhibition fighter is chosen: the question follows.
            m_State = TOU_RANKING_STATE_QUESTION;
            m_Units[prev].playAnim("Btn_Select_Push", 0, false, false, false);
            snd::se::Play("", "SE_SYS_Arena_Menu_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
            m_Window.playAnim("Wdw_Common_Out", 0, false, false, false);
            snd::se::Play("", "SE_SYS_Arena_Window_Close", snd::Fade(0.0f), 0.0f, 1.0f);
            HideLayer(m_Cursor);
        }
    } else if (trigger & hid::PAD_B) {
        m_State = TOU_RANKING_STATE_CLOSING;
        m_Window.playAnim("Wdw_Common_Out", 0, false, false, false);
        snd::se::Play("", "SE_SYS_Arena_Window_Close", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    // The rows shown follow the cursor, and the list eases there.
    f32 rowTop = LocatorPos(m_Layer, "Lct_Pos_00").GetY();
    f32 rowHeight = LocatorPos(m_Layer, "Lct_Pos_Hight").GetY() - rowTop;
    if (m_Choice < m_Top) {
        m_Top = std::min(m_Top - 1, m_Choice);
    } else if (m_Choice > m_Top + ROWS_SHOWN - 1) {
        m_Top = (m_Choice > m_Top + ROWS_SHOWN ? m_Choice : m_Top + ROWS_SHOWN) - (ROWS_SHOWN - 1);
    }
    f32 target = rowHeight * m_Top;
    f32 step = (target - m_Scroll) * 0.5f;
    m_Scroll = std::fabs(step) > 0.5f ? m_Scroll + step : target;
    if (m_Count > ROWS_SHOWN) {
        f32 ratio = target / (rowHeight * m_Count) * 100.0f;
        m_Layer.setPartAnimFrame("Lct_Scroll", 2, std::fmin(std::fmax(ratio, 0.0f), 100.0f));
    }
    if (prev != m_Choice) {
        Layer& unit = m_Units[m_Choice];
        Layer& last = m_Units[prev];
        s32 type = m_Type;
        if (type == TOU_RANKING_TYPE_RANKING) {
            unit.playAnim("Unit_Select_Arena_Select", 0, false, false, false);
            last.playAnim("Unit_Select_Arena_Default", 0, false, false, false);
            m_Layer.playAnim(MemberAnim(m_Choice), 2, false, false, false);
        } else {
            unit.playAnim("Btn_Select_Select", 0, false, false, false);
            last.playAnim("Btn_Select_Default", 0, false, false, false);
        }
        m_Layer.playAnim(tou_main::GetListFighterSelectMsg(m_Choice, type != 0), 1, false, false, false);
        snd::se::Play("", "SE_SYS_Arena_Menu_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    // The cursor finger points at the chosen row, kept within the rows shown.
    f32 topY = LocatorPos(m_Layer, "Lct_Pos_00").GetY();
    nn::util::Vector3f pos = LocatorPos(m_Units[m_Choice], "Lct_C_");
    if (m_Cursor.m_Model != nullptr) {
        pos.SetY(std::fmin(std::fmax(pos.GetY(), rowHeight * 6.0f + topY), topY));
        m_Cursor.m_Model->m_Translate = pos._v;
    }
}

/** Once the window has closed, opens the message that asks about the chosen fighter. */
void TouRanking::openQuestion() {
    if (!IsWindowAnimEnd(m_Window)) {
        return;
    }
    m_State = TOU_RANKING_STATE_ANSWER;
    {
        msg::MessageParam param = {};
        param.clipScroll = true;
        param.label = "stg3_tou_480";
        param.values[0] = msg::Value(tou_main::GetListFighterName(m_Choice, true));
        param.scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
        msg::Manager* manager = msg::g_Manager;
        msg::Message* message = new msg::Message(manager, param);
        manager->m_Messages.push_back(*message);
        // FAKE: the lookup of msg::Handle::link written out with the type first.
        u32 type = util::HANDLE_TYPE_NONE;
        u32 index = util::HANDLE_INDEX_NONE;
        u64 serial = 0;
        util::HandlePtr* object = nullptr;
        util::HandlePtr* named = (util::HandlePtr*)message;  // a private base of msg::Message
        if (named->m_Index != util::HANDLE_INDEX_NONE) {
            util::HandleSlot& slot = util::g_HandleSlots[named->m_Type][named->m_Index];
            if (slot.object == named) {
                index = named->m_Index;
                serial = slot.serial;
                type = named->m_Type;
                object = named;
            }
        }
        m_Message->m_Serial = serial;
        m_Message->m_Index = index;
        m_Message->m_Type = type;
        m_Message->m_Object = object;
        (*m_Message)->m_Pos.set_z(10.0f);
        (*m_Message)->m_OpenRequest = true;
    }
}

/** Once the message has been read, opens the yes and no choice. */
void TouRanking::openAnswer() {
    msg::Message* message = (*m_Message).operator->();
    if (message->m_State != msg::Message::STATE_IDLE) {
        return;
    }
    m_State = TOU_RANKING_STATE_DECIDE;
    Manager* manager = g_Manager;
    Selector* selector = new Selector(manager);
    manager->m_Items.push_back(*selector);
    m_Selector = selector;
    selector->setup("stg3_tou_480_yn", nullptr, ~0u);
    Selector* s = m_Selector;
    s->m_CellPos = math::Vec3(0.0f, 0.0f, 10.0f);
    for (Selector::Cell* cell : s->m_Cells) {
        const math::Vec3& p = s->m_CellPos;
        cell->m_Pos = math::Vec3(p.get_x(), p.get_y(), p.get_z());
    }
    Selector* s2 = m_Selector;
    s2->m_CanCancel = true;
    s2->m_CancelRow = ((s2->m_Choices & 1) + ((s2->m_Choices >> 1) & 1)) - 1;
    Selector* s3 = m_Selector;
    if (!s3->m_Cells.empty()) {
        s3->m_CursorRow = std::min<s32>(static_cast<s32>(s3->m_Cells.size()) - 1, 0);
    }
    Selector* s4 = m_Selector;
    s4->m_CellsActive = true;
    s4->m_StateActive = true;
    s4->m_Decided = true;
    s4->m_Answered = false;
    s4->m_DecideWait = 2;
    s4->m_AnswerWait = 0;
    s4->m_SkipOpenAnim = false;
}

/** Once the player has answered, closes the question. Yes sets the chosen fighter as the window's result. */
void TouRanking::decideAnswer() {
    if (m_Selector->m_State != Selector::STATE_CLOSED) {
        return;
    }
    if (m_Selector->getChoice() == 0) {
        m_Result = tou_main::GetListFighterNo(m_Choice);
    }
    m_Selector->close();
    msg::Message* message = (*m_Message).operator->();
    message->m_OpenRequest = false;
    if (message->m_State >= msg::Message::STATE_READY) {
        message->m_State = msg::Message::STATE_CLOSE;
    } else {
        message->m_CloseRequest = true;
    }
    message->m_StopOnFinish = true;
    m_State = TOU_RANKING_STATE_REOPEN;
}

/** Ends the window when a fighter was chosen, and opens the list again otherwise. */
void TouRanking::reopen() {
    if (m_Result >= 0) {
        m_Finished = true;
        m_State = TOU_RANKING_STATE_CLOSED;
        return;
    }
    m_Window.playAnim("Wdw_Common_In", 0, false, false, false);
    snd::se::Play("", "SE_SYS_Arena_Window_Open", snd::Fade(0.0f), 0.0f, 1.0f);
    m_State = TOU_RANKING_STATE_OPENING;
}

/** Updates the cursor and the rows, and places the rows by how far the list has scrolled. */
void TouRanking::updateLayers() {
    m_Cursor.update();
    for (s32 i = 0; i < ROW_COUNT; i++) {
        if (!m_Units[i].m_IsAttached) {
            m_Units[i].update();
        }
        if (!m_Units[i].m_Parts.empty()) {
            f32 rowTop = LocatorPos(m_Layer, "Lct_Pos_00").GetY();
            f32 rowHeight = LocatorPos(m_Layer, "Lct_Pos_Hight").GetY() - rowTop;
            for (s32 j = 0; j < ROW_COUNT; j++) {
                if (m_Units[j].m_Model != nullptr) {
                    m_Units[j].m_Model->m_Translate = math::Vec3()._v;
                }
                m_Layer.attach("Lct_Pos_00", &m_Units[j], math::Vec3(0.0f, rowHeight * j - m_Scroll, 0.0f));
            }
        }
    }
}

/** One frame of the window. */
void TouRanking::update() {
    switch (m_State) {
    case TOU_RANKING_STATE_LOAD:
        buildModel();
        m_State = TOU_RANKING_STATE_FILL;
        break;
    case TOU_RANKING_STATE_FILL:
        openList();
        break;
    case TOU_RANKING_STATE_OPENING:
        // The window opening.
        if (IsWindowAnimEnd(m_Window)) {
            m_State = TOU_RANKING_STATE_CHOOSE;
            ShowLayer(m_Cursor);
        }
        break;
    case TOU_RANKING_STATE_QUESTION:
        openQuestion();
        break;
    case TOU_RANKING_STATE_ANSWER:
        openAnswer();
        break;
    case TOU_RANKING_STATE_DECIDE:
        decideAnswer();
        break;
    case TOU_RANKING_STATE_CLOSING:
        if (!IsWindowAnimEnd(m_Window)) {
            break;
        }
        m_Finished = true;
        m_State = TOU_RANKING_STATE_CLOSED;
        break;
    case TOU_RANKING_STATE_REOPEN:
        reopen();
        break;
    case TOU_RANKING_STATE_CHOOSE:
        selectRow();
        break;
    }
    m_Window.update();
    if (!m_Layer.m_IsAttached) {
        m_Layer.update();
    }
    // The ranking's background scrolls with the rows.
    if (m_Type == TOU_RANKING_TYPE_RANKING) {
        gfx::lct::Locator* bg = m_Layer.findLocator("Lct_BG_Pos");
        if (bg != nullptr) {
            bg->m_Translate->setY(-m_Scroll);
        }
    }
    updateLayers();
}

}  // namespace hud
}  // namespace ui
