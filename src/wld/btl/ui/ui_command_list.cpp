// The list of commands that opens from a ring entry.

#include <cstring>

#include "fs/gfx_file.h"
#include "gfx/camera.h"
#include "gfx/models/scissor_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/ui_gray_scale_component.h"
#include "math/interp.h"
#include "nn/gfx/gfx_Texture.h"
#include "pouch/pouch.h"
#include "script/game.h"

namespace ui {
namespace hud {
s32 IconGetIndex(const char* name, bool is3d);
}
}  // namespace ui
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/command/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/data.h"

namespace wld {
namespace btl {

/** The weapon of the Cooking item (see seq_command.cpp). */
extern const char* g_ItemWeaponCookingItem;

namespace ui {

extern fs::BntxFile* g_BattleIconFile;

/**
 * The delays the buttons come in with (frames, one button after the other).
 */
// FAKE: neither const nor static, so that the compiler does not join StartList's stores of the flags.
f32 s_InDelays[COMMAND_LIST_BUTTON_MAX] = {-2.0f, -4.0f, -6.0f, -8.0f, -10.0f, -12.0f, -14.0f};

/** The frames a step of the list takes (a fifth of the status blink time). */
static inline s32 GetStepFrames() {
    return pouch::g_PouchData->statusBlinkTime / 5;
}

/**
 * The list's work as it opens on `cursor`'s entries: the scroll reset and every button coming in after its
 * delay.
 */
static inline void StartList(UICommandList* list, CommandWork* command, CommandCursor* cursor) {
    list->m_Entries = cursor;
    list->m_ScrollState = COMMAND_LIST_SCROLL_NONE;
    list->m_ScrollFrame = 0;
    command->m_InputReady = false;
    list->m_OpenIndex = cursor->m_Index;
    list->m_Scroll = 0.0f;
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        list->m_ButtonFlags[i] = 0;
        list->m_ButtonState[i] = COMMAND_LIST_BUTTON_IN;
        list->m_ButtonTimer[i] = s_InDelays[i];
        list->m_ButtonOffset[i] = 0.0f;
    }
}

/**
 * The ring behind the list: shown and its buttons brought back (`back` clear), or its buttons put back at
 * once (a list that returns to the ring). Each branch looks the ring up itself, as in the original.
 */
static inline void ReturnRing(BattleWork* wp, bool back, bool keepGrow) {
    if (!back) {
        UIRingCommand* ring = wp->m_UIManager->getUI<UIRingCommand>();
        ring->show();
        ring = g_BattleWork->m_UIManager->getUI<UIRingCommand>();
        if (!keepGrow) {
            ring->reopen();
            return;
        }
        // The buttons grow back in their places, the cursor's comes back in.
        CommandCursor* cursor = ring->m_Cursor;
        s32 index = cursor->m_Index;
        for (s32 i = 0; i < cursor->m_Num; i++) {
            index = index + 1 < cursor->m_Num ? index + 1 : 0;
            UILayer*& layer = ring->m_Buttons[index].m_Layer;
            ring->m_ButtonTimer[index] = 0.0f;
            ring->m_ButtonSlot[index] = i;
            ring->m_ButtonFlags[index] = RING_BUTTON_FLAG_DRAW;
            if (i == cursor->m_Num - 1) {
                ring->m_ButtonState[index] = RING_BUTTON_CLOSE_MOVED;
                layer->changeAnime("Btn_Main_In2", 0, 1, 0.0f);
            } else {
                ring->m_ButtonState[index] = RING_BUTTON_CLOSE_GONE;
            }
            layer->show();
            ring->m_Buttons[index].m_TextSet = false;
        }
        return;
    }
    // The ring stays closed behind the list: the cursor's button waits at the moved locator (or
    // flies there while the menu's event runs), the others shrink.
    UIRingCommand* ring = g_BattleWork->m_UIManager->getUI<UIRingCommand>();
    CommandCursor* cursor = ring->m_Cursor;
    s32 index = cursor->m_Index;
    for (s32 i = 0; i < cursor->m_Num; i++) {
        index = index + 1 < cursor->m_Num ? index + 1 : 0;
        ring->m_ButtonTimer[index] = 0.0f;
        ring->m_ButtonSlot[index] = i;
        ring->m_ButtonFlags[index] = RING_BUTTON_FLAG_DRAW;
        bool last = i == cursor->m_Num - 1;
        bool started = g_BattleWork->m_Command->m_EventStarted != 0;
        if (!last) {
            ring->m_ButtonState[index] = started ? RING_BUTTON_CLOSE_GONE : RING_BUTTON_CLOSE_SHRINK;
        } else {
            ring->m_ButtonState[index] = started ? RING_BUTTON_CLOSE_JUMP : RING_BUTTON_CLOSE_FLY;
        }
    }
}

/**
 * Shows the layout (at its last frame when `settled`), the cursor and the scroll arrows as a list of `num` entries
 * opens, and clears the icons of its buttons.
 */
#define ShowList(list, num, settled)                                                                           \
    do {                                                                                                       \
        (list)->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);                                                     \
        (list)->m_Layout->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);                                           \
        (list)->m_Layout->hideLocator("Num_Audience");                                                         \
        if (settled) {                                                                                         \
            (list)->m_Layout->setAnimeFrame(999.0f, 0);                                                        \
        }                                                                                                      \
        (list)->m_Layout->show();                                                                              \
        (list)->m_Cursor->changeAnime("Cursor_Finger1_Loop", 0, 0, 0.0f);                                      \
        (list)->m_Cursor->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);                                       \
        (list)->m_Cursor->show();                                                                              \
        (list)->m_ScrollArrow->changeAnime("Scroll_Arrow_Loop", 1, 0, 0.0f);                                   \
        (list)->m_ScrollArrow->changeAnime("Scroll_Arrow_Type", 0, 0, 0.0f);                                   \
        (list)->m_ScrollArrow->setAnimeFrame(0.0f, 0);                                                         \
        (list)->m_ScrollArrow->setAnimeSpeed(0.0f, 0);                                                         \
        (list)->m_ScrollArrow->show();                                                                         \
        _Pragma("clang loop unroll(disable)") for (s32 i = 0; i < (num) && i < COMMAND_LIST_BUTTON_MAX; i++) { \
            (list)->m_Buttons[i].m_Layout->deleteAnime(2);                                                     \
        }                                                                                                      \
        (list)->m_Visible = true;                                                                              \
    } while (0)

UICommandList::UICommandList(Manager* manager)
    : UIBase(manager) {
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        if (i == 0) {
            new (&m_Buttons[0].m_Position) math::Vec3(0.0f, 0.0f, 0.0f);
            m_Layout = nullptr;
            m_Cursor = nullptr;
            // FAKE: annotation: keeps this null apart from the members around it, which are cleared together.
            m_Buttons[0].m_Layout = reinterpret_cast<UILayer*>(__builtin_annotation(0, "fake"));
        }
        new (&m_Buttons[i].m_Scale) math::Vec3(1.0f, 1.0f, 1.0f);
        new (&m_Buttons[i].m_Name) std::string("");
        if (i + 1 < COMMAND_LIST_BUTTON_MAX) {
            m_Buttons[i + 1].m_Layout = nullptr;
        } else {
            m_ScrollArrow = nullptr;
            reinterpret_cast<u8*>(&m_SelectName)[0] = 0;
        }
        std::memset(&m_Buttons[i].m_Cost, 0, 17);
        if (i + 1 < COMMAND_LIST_BUTTON_MAX) {
            new (&m_Buttons[i + 1].m_Position) math::Vec3(0.0f, 0.0f, 0.0f);
        }
        std::memset(m_Buttons[i].m_Texts, 0, sizeof(m_Buttons[i].m_Texts) + 2);
    }
    reinterpret_cast<u8*>(&m_SelectName)[1] = 0;
    new (&m_SelectIcon) std::string("");
    reserved_680c = 0;
    m_Help = nullptr;
    // Clears everything from the selection's cost to the buttons' alpha at once.
    std::memset(&m_SelectCostType, 0, 0x133);
}

UICommandList::~UICommandList() {
    using Str = std::string;
    m_SelectIcon.~Str();
    m_SelectName.~Str();
    for (s32 i = COMMAND_LIST_BUTTON_MAX - 1; i >= 0; i--) {
        m_Buttons[i].~UICommandListButton();
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UICommandList::getType() {
    return GetStaticType();
}

/** Loads the list's window, finger cursor, scroll arrows and buttons. */
void UICommandList::entry() {
    m_State = COMMAND_LIST_STATE_NONE;
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        m_Buttons[i].m_NameSet = false;
        m_Buttons[i].m_PointSet = false;
    }
    m_Layout = new UILayer(m_Manager);
    addChild(m_Layout);
    m_Layout->load("Command_Layout", "ui/battle", "Command_Layout");
    m_Cursor = new UILayer(m_Manager);
    addChild(m_Cursor);
    m_Cursor->load("base", "ui/cmn", "Cursor_Finger1");
    m_ScrollArrow = new UILayer(m_Manager);
    addChild(m_ScrollArrow);
    m_ScrollArrow->load("base", "ui/battle", "Scroll_Arrow");
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        UICommandListButton& button = m_Buttons[i];
        button.m_Layout = nullptr;
        button.m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        button.m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
        button.m_Name = "";
        for (s32 j = 0; j < COMMAND_LIST_TEXT_MAX; j++) {
            button.m_Texts[j][0] = 0;
        }
        button.m_NameSet = false;
        button.m_PointSet = false;
        button.m_Enable = false;
        button.m_Cost = 0;
        button.m_Count = 0;
        button.m_Icon = nullptr;
        button.m_Layout = new UILayer(m_Manager);
        addChild(button.m_Layout);
        button.m_Layout->load("base", "ui/battle", "Btn_Sub");
    }
    m_Layout->createScissor();
    UIBase::entry();
}

/** Frees the list. */
void UICommandList::release() {
    UIBase::release();
    m_ScrollArrow = nullptr;
    for (s32 i = 1; i < COMMAND_LIST_BUTTON_MAX; i++) {
        m_Buttons[i].m_Layout = nullptr;
    }
    m_Buttons[0].m_Layout = nullptr;
    m_Layout = nullptr;
    m_Cursor = nullptr;
}

/** A frame of the list that is open. A closing list disappears once its animations are over. */
void UICommandList::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    switch (m_State) {
    case COMMAND_LIST_KIND_WEAPON:
        updateWeapon();
        return;
    case COMMAND_LIST_KIND_OPERATION:
        updateOperation();
        return;
    case COMMAND_LIST_KIND_CHANGE_PARTY:
        updateChangeParty();
        return;
    case COMMAND_LIST_KIND_MULTI_ITEM:
        updateMultiItem();
        return;
    case COMMAND_LIST_KIND_MONOSIRI:
        updateMonosiri();
        return;
    case COMMAND_LIST_STATE_OUT: {
        // Closed once the layout and every button have played their out animation.
        UICommandListEntries* entries = m_Entries;
        updateButtons();
        if (!m_Layout->isAnimeLoopTiming(0)) {
            return;
        }
        for (s64 i = 0; i < entries->m_Num && i < COMMAND_LIST_BUTTON_MAX; i++) {
            if (!m_Buttons[i].m_Layout->isAnimeLoopTiming(2)) {
                return;
            }
            m_Buttons[i].m_Layout->hide();
        }
        m_Layout->hide();
        m_Cursor->hide();
        m_ScrollArrow->hide();
        for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
            m_Buttons[i].m_Layout->hide();
        }
        UILayer* layout = m_Layout;
        if (layout->m_Scissor != nullptr) {
            layout->m_Scissor->setHiddenByScript(true);
        }
        if (layout->m_ScissorOff != nullptr) {
            layout->m_ScissorOff->setHiddenByScript(true);
        }
        m_Visible = false;
        m_State = COMMAND_LIST_STATE_END;
        break;
    }
    }
}

/** The component that draws `model`, a button's, in grey, or null. */
// FAKE: a function of its own, so that getCurrentObj's empty test stays apart from the search, as in the original.
static gfx::UiGrayScaleComponent* FindGrayScale(gfx::models::DefaultObj* model) {
    return gfx::FindComponent<gfx::UiGrayScaleComponent>(model);
}

/** Draws the open list: its buttons with icon, name and cost, the cursor and the scroll arrows. */
void UICommandList::draw() {
    CommandCursor* cursor;
    // FAKE: m_Kind's address, set in each case: the original reads the kind in the loop through it.
    s32* kind;
    switch (m_State) {
    case COMMAND_LIST_KIND_WEAPON:
        cursor = m_Entries;
        kind = &m_Kind;
        *kind = COMMAND_LIST_KIND_WEAPON;
        break;
    case COMMAND_LIST_KIND_OPERATION:
        cursor = m_Entries;
        kind = &m_Kind;
        *kind = COMMAND_LIST_KIND_OPERATION;
        if (g_BattleWork->m_Command->m_Flags & COMMAND_FLAG_OPERATION_LIST) {
            m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        } else {
            m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
        }
        break;
    case COMMAND_LIST_KIND_CHANGE_PARTY:
        cursor = m_Entries;
        kind = &m_Kind;
        *kind = COMMAND_LIST_KIND_CHANGE_PARTY;
        if (g_BattleWork->m_Command->m_Flags & COMMAND_FLAG_CHANGE_PARTY_LIST) {
            m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        } else {
            m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
        }
        break;
    case COMMAND_LIST_KIND_MULTI_ITEM:
        cursor = m_Entries;
        kind = &m_Kind;
        *kind = COMMAND_LIST_KIND_MULTI_ITEM;
        if (g_BattleWork->m_Command->m_Flags & COMMAND_FLAG_MULTI_ITEM_LIST) {
            m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        } else {
            m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
        }
        break;
    case COMMAND_LIST_KIND_MONOSIRI:
        cursor = m_Entries;
        kind = &m_Kind;
        *kind = COMMAND_LIST_KIND_MONOSIRI;
        if (g_BattleWork->m_Command->m_Flags & COMMAND_FLAG_MONOSIRI_LIST) {
            m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        } else {
            m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
        }
        break;
    default:
        goto base_draw;
    }
    {
        math::Vec3 pos1 = m_Layout->getLocatorWorldPos("Lct_Btn_Sub1");
        math::Vec3 pos2 = m_Layout->getLocatorWorldPos("Lct_Btn_Sub2");
        f32 frac = m_Scroll - static_cast<s32>(m_Scroll);
        f32 stepY = pos1.get_y() - pos2.get_y();
        if (stepY == 0.0f) {
            pos1 = math::Vec3(0.0f, -1000.0f, 0.0f);
            pos2 = math::Vec3(0.0f, -1000.0f, 0.0f);
        }

        nn::gfx::ResTextureFile* iconFile =
            nn::gfx::ResTextureFile::ResCast(g_BattleIconFile->getData());
        m_SelectName.assign("");
        m_SelectIcon.assign("");
        m_SelectCostType = COMMAND_COST_TYPE_NONE;
        m_SelectCost = 0;

        f32 scrollOffset = frac * stepY;
        for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
            UICommandListButton& btn = m_Buttons[i];
            if (!(m_ButtonFlags[i] & COMMAND_LIST_BUTTON_FLAG_DRAW) || btn.m_Name == "") {
                math::Vec3 pos = pos1;
                pos.set_y(pos.get_y() - stepY * static_cast<f32>(i) + scrollOffset);
                pos.set_z(-50.0f);
                btn.m_Layout->m_Position.Set(pos.get_x(), pos.get_y(), pos.get_z());
                btn.m_Layout->m_Scale = btn.m_Scale;
                btn.m_Layout->hide();
                continue;
            }
            math::Vec3 pos;
            pos.set_x(pos1.get_x());
            pos.set_y(pos1.get_y() - stepY * static_cast<f32>(i) + scrollOffset);
            if (static_cast<s32>(m_Scroll) + i == cursor->m_Index) {
                math::Vec3 cPos = btn.m_Layout->getLocatorLocalPos("Lct_C_");
                math::Vec3 cursorPos = pos;
                cursorPos.set_x(cursorPos.get_x() + cPos.get_x());
                cursorPos.set_z(-45.0f);
                m_Cursor->m_Position.Set(cursorPos.get_x(), cursorPos.get_y(), cursorPos.get_z());
                m_SelectName = btn.m_Name;
                m_SelectIcon = btn.m_Icon;
                if (btn.m_Count > 0) {
                    m_SelectCostType = COMMAND_COST_TYPE_STAR_POWER;
                    m_SelectCost = btn.m_Count;
                } else if (btn.m_Cost > 0) {
                    m_SelectCostType = COMMAND_COST_TYPE_FP;
                    m_SelectCost = btn.m_Cost;
                } else {
                    m_SelectCostType = COMMAND_COST_TYPE_FREE;
                    m_SelectCost = 0;
                }
            }
            btn.m_Layout->show();
            pos.set_z(-50.0f);
            btn.m_Layout->m_Position.Set(pos.get_x(), pos.get_y(), pos.get_z());
            btn.m_Layout->m_Scale = btn.m_Scale;
            if (iconFile != nullptr) {
                s32 idx = ::ui::hud::IconGetIndex(btn.m_Icon, false);
                btn.m_Layout->changeMaterialTexture("Mt_Icon", iconFile,
                                                    iconFile->GetResTexture(idx < 0 ? 0 : idx)->GetName());
            }
            if (!btn.m_NameSet) {
                btn.m_NameSet = true;
                btn.m_Layout->setText("Battle_Btn_Sub_Skill", btn.m_Name.c_str(), btn.m_Texts[0], 0x100, "Txt_Skill",
                                      TEXT_FLAG_BLACK | TEXT_FLAG_LEFT, 1.0f);
                btn.m_Layout->setText("Battle_Btn_Sub_Skill", btn.m_Name.c_str(), btn.m_Texts[1], 0x100,
                                      "Txt_Skill_Shadow", TEXT_FLAG_BLACK | TEXT_FLAG_LEFT, 1.0f);
                btn.m_Layout->setText("Battle_Btn_Sub_Skill", btn.m_Name.c_str(), btn.m_Texts[2], 0x100,
                                      "Txt_Skill_Disable", TEXT_FLAG_BLACK | TEXT_FLAG_LEFT, 1.0f);
            }
            if (*kind == COMMAND_LIST_KIND_CHANGE_PARTY) {
                btn.m_Layout->changeAnime("Btn_Sub_Type", 0, 0, 0.0f);
                btn.m_Layout->setAnimeFrame(0.0f, 0);
                btn.m_Layout->setAnimeSpeed(0.0f, 0);
                if (!btn.m_PointSet) {
                    btn.m_PointSet = true;
                    btn.m_Layout->setText("Battle_Btn_Sub_Point03", btn.m_Cost, btn.m_Count, btn.m_Texts[3], 0x100,
                                          "Txt_Point_HP", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                    btn.m_Layout->setText("Battle_Btn_Sub_Point03", btn.m_Cost, btn.m_Count, btn.m_Texts[4], 0x100,
                                          "Txt_Point_HP_Shadow", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                }
            } else if (btn.m_Count >= 1) {
                btn.m_Layout->changeAnime("Btn_Sub_Type", 0, 0, 0.0f);
                btn.m_Layout->setAnimeFrame(2.0f, 0);
                btn.m_Layout->setAnimeSpeed(0.0f, 0);
                if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) {
                    if (!btn.m_PointSet) {
                        btn.m_PointSet = true;
                        const char* label = "Battle_Btn_Sub_Point02_Null";
                        btn.m_Layout->setText(label, "Txt_Point", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                        btn.m_Layout->setText(label, "Txt_Point_Shadow", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                        btn.m_Layout->setText(label, "Txt_Point_Disable", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                        btn.m_Layout->setText(label, "Txt_Point_Select", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                    }
                } else if (!btn.m_PointSet) {
                    btn.m_PointSet = true;
                    const char* label = "Battle_Btn_Sub_Point02";
                    btn.m_Layout->setText(label, btn.m_Count, btn.m_Texts[3], 0x100, "Txt_Point",
                                          TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                    btn.m_Layout->setText(label, btn.m_Count, btn.m_Texts[4], 0x100, "Txt_Point_Shadow",
                                          TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                    btn.m_Layout->setText(label, btn.m_Count, btn.m_Texts[6], 0x100, "Txt_Point_Disable",
                                          TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                    btn.m_Layout->setText(label, btn.m_Count, btn.m_Texts[5], 0x100, "Txt_Point_Select",
                                          TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                }
            } else {
                s32 cost = btn.m_Cost;
                btn.m_Layout->changeAnime("Btn_Sub_Type", 0, 0, 0.0f);
                if (cost >= 1) {
                    btn.m_Layout->setAnimeFrame(1.0f, 0);
                    btn.m_Layout->setAnimeSpeed(0.0f, 0);
                    if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) {
                        if (!btn.m_PointSet) {
                            btn.m_PointSet = true;
                            const char* label = "Battle_Btn_Sub_Point01_Null";
                            btn.m_Layout->setText(label, "Txt_Point", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                            btn.m_Layout->setText(label, "Txt_Point_Shadow", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                            btn.m_Layout->setText(label, "Txt_Point_Disable", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                            btn.m_Layout->setText(label, "Txt_Point_Select", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                        }
                    } else if (!btn.m_PointSet) {
                        btn.m_PointSet = true;
                        const char* label = "Battle_Btn_Sub_Point01";
                        btn.m_Layout->setText(label, btn.m_Cost, btn.m_Texts[3], 0x100, "Txt_Point",
                                              TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                        btn.m_Layout->setText(label, btn.m_Cost, btn.m_Texts[4], 0x100, "Txt_Point_Shadow",
                                              TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                        btn.m_Layout->setText(label, btn.m_Cost, btn.m_Texts[6], 0x100, "Txt_Point_Disable",
                                              TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                        btn.m_Layout->setText(label, btn.m_Cost, btn.m_Texts[5], 0x100, "Txt_Point_Select",
                                              TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                    }
                } else {
                    btn.m_Layout->setAnimeFrame(3.0f, 0);
                    btn.m_Layout->setAnimeSpeed(0.0f, 0);
                }
            }
            if (btn.m_Layout->m_ModelCreated) {
                gfx::models::DefaultObj* model = btn.m_Layout->m_Model->getCurrentObj();
                bool enable = btn.m_Enable;
                if (gfx::UiGrayScaleComponent* gray = FindGrayScale(model)) {
                    if (enable) {
                        gray->setMaterialRate("Mt_Icon", 0.0f);
                    } else {
                        gray->setMaterialRate("Mt_Icon", 1.0f);
                    }
                }
            }
            btn.m_Layout->show();
        }

        if (cursor->m_Num < 7) {
            UILayer* layout = m_Layout;
            if (layout->m_Scissor != nullptr) {
                layout->m_Scissor->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
            }
            if (layout->m_ScissorOff != nullptr) {
                layout->m_ScissorOff->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
            }
        } else {
            f32 height = stepY * 6.0f;
            s32 top = cursor->m_Top;
            s32 maxTop = cursor->m_Num - 6;
            UILayer* layout = m_Layout;
            if (top >= maxTop) {
                height += 64.0f;
            }
            auto calcDepth = [](gfx::Camera* cam, f32 px, f32 py, f32 pz) -> f32 {
                math::Mtx44 vp = cam->m_ViewMtx * cam->m_ProjMtx;
                return px * vp.get_axis_x().get_z() + py * vp.get_axis_y().get_z() +
                       pz * vp.get_axis_z().get_z() + vp.get_axis_w().get_z();
            };
            if (layout->m_Scissor != nullptr) {
                math::Vec3 pos = pos1;
                pos.set_y(stepY * 0.5f + pos.get_y());
                pos.set_x(pos.get_x() - 500.0f);
                gfx::models::ScissorObj* scissor = layout->m_Scissor;
                scissor->m_Scissor[0] = static_cast<s32>(pos.get_x() + 960.0f);
                scissor = layout->m_Scissor;
                scissor->m_Scissor[1] = static_cast<s32>(pos.get_y() + 540.0f - height);
                layout->m_Scissor->m_Scissor[2] = 1000;
                scissor = layout->m_Scissor;
                scissor->m_Scissor[3] = static_cast<s32>(height);
                layout->m_Scissor->m_ElementDepth =
                    calcDepth(layout->m_Scissor->m_Scene->m_Camera, 0.0f, 0.0f, -52.0f);
            }
            layout = m_Layout;
            if (layout->m_ScissorOff != nullptr) {
                layout->m_ScissorOff->m_ElementDepth =
                    calcDepth(layout->m_ScissorOff->m_Scene->m_Camera, 0.0f, 0.0f, -45.0f);
            }
            layout = m_Layout;
            if (layout->m_Scissor != nullptr) {
                layout->m_Scissor->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
            }
            if (layout->m_ScissorOff != nullptr) {
                layout->m_ScissorOff->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
            }
        }

        if (m_Help != nullptr) {
            g_ACHelpDisp.m_Message = m_Help;
            s32 acHelpState;
            if (m_State == COMMAND_LIST_KIND_CHANGE_PARTY) {
                acHelpState = ACHELP_STATE_LIST_PARTY;
            } else if (g_BattleWork->m_Command->m_ActKind == command::ACTCLASS_SUPER_ACTION) {
                acHelpState = ACHELP_STATE_LIST_SPECIAL;
            } else {
                acHelpState = ACHELP_STATE_LIST;
            }
            if (g_ACHelpDisp.m_State != acHelpState) {
                g_ACHelpDisp.m_State = acHelpState;
                g_ACHelpDisp.m_Closing = true;
                g_ACHelpDisp.m_Speed = 10.0f;
            }
        }
        math::Vec3 arrowPos = m_Layout->getLocatorWorldPos("Lct_ScrollArrow");
        if (arrowPos.get_x() == 0.0f && arrowPos.get_y() == 0.0f) {
            arrowPos = math::Vec3(0.0f, -1000.0f, 0.0f);
        }
        m_ScrollArrow->m_Position = math::Vec3(arrowPos.get_x(), arrowPos.get_y(), -44.0f);
        s32 top = cursor->m_Top;
        s32 maxTop = cursor->m_Num - 6;
        if (top <= 0 && top >= maxTop) {
            m_ScrollArrow->setAnimeFrame(3.0f, 0);
        } else if (top >= 1 && top < maxTop) {
            m_ScrollArrow->setAnimeFrame(0.0f, 0);
        } else if (top < maxTop) {
            m_ScrollArrow->setAnimeFrame(1.0f, 0);
        } else {
            m_ScrollArrow->setAnimeFrame(2.0f, 0);
        }
    }
base_draw:
    UIBase::draw();
}

/** Hides the list at once. */
void UICommandList::hide() {
    m_Layout->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Layout->hide();
    m_Cursor->hide();
    m_ScrollArrow->hide();
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        m_Buttons[i].m_Layout->hide();
    }
}

/**
 * Opens the list with the attacks `weapons`. The lowest bit of `mode` and bit 2 are for the ring the list
 * came from.
 */
// FAKE: noinline: the original calls it as a function from CommandWork::openWeaponList.
__attribute__((noinline)) void UICommandList::open(CommandCursor* cursor, CommandWeapon* weapons, s32 mode) {
    BattleWork* wp = g_BattleWork;
    CommandWork* command = wp->m_Command;
    StartList(this, command, cursor);
    m_Weapons = weapons;
    ReturnRing(wp, mode & 1, (mode >> 2) & 1);
    ShowList(this, cursor->m_Num, false);
    m_State = COMMAND_LIST_KIND_WEAPON;
    updateWeapon();
}

/** Opens the list of the operation menu, Mario's or the partner's. */
void UICommandList::openOperation(s32 back) {
    BattleWork* wp = g_BattleWork;
    CommandWork* command = wp->m_Command;
    unit::BTLUNIT* attacker = wp->getUnit(wp->m_AttackUnitId);
    CommandCursor* cursor =
        attacker->m_KindId == UNITKIND_MARIO ? &command->m_MarioOperation : &command->m_PartyOperation;
    StartList(this, command, cursor);
    ReturnRing(wp, back & 1, false);
    ShowList(this, cursor->m_Num, false);
    m_State = COMMAND_LIST_KIND_OPERATION;
    updateOperation();
}

/** Opens the list that changes the partner. */
void UICommandList::openChangeParty(s32 back) {
    BattleWork* wp = g_BattleWork;
    CommandWork* command = wp->m_Command;
    CommandCursor* cursor = &command->m_ChangePartyCursor;
    StartList(this, command, cursor);
    ReturnRing(wp, back & 1, false);
    ShowList(this, cursor->m_Num, back & 1);
    m_State = COMMAND_LIST_KIND_CHANGE_PARTY;
    updateChangeParty();
}

/** Opens the list that changes the partner, always with the list's opening animation. */
void UICommandList::openChangePartyKeep(s32 back) {
    BattleWork* wp = g_BattleWork;
    CommandWork* command = wp->m_Command;
    CommandCursor* cursor = &command->m_ChangePartyCursor;
    StartList(this, command, cursor);
    ReturnRing(wp, back & 1, false);
    ShowList(this, cursor->m_Num, false);
    m_State = COMMAND_LIST_KIND_CHANGE_PARTY;
    updateChangeParty();
}

/** Opens the list of items to use two or three at a time. */
void UICommandList::openMultiItem(s32 back) {
    BattleWork* wp = g_BattleWork;
    CommandWork* command = wp->m_Command;
    CommandCursor* cursor = &command->m_MultiItemCursor;
    StartList(this, command, cursor);
    ReturnRing(wp, back & 1, false);
    ShowList(this, cursor->m_Num, false);
    m_State = COMMAND_LIST_KIND_MULTI_ITEM;
    updateMultiItem();
}

/** Opens the list of the tattle command. */
void UICommandList::openMonosiri(s32 back) {
    BattleWork* wp = g_BattleWork;
    CommandWork* command = wp->m_Command;
    CommandCursor* cursor = &command->m_SpecialCursor;
    StartList(this, command, cursor);
    ReturnRing(wp, back & 1, false);
    ShowList(this, cursor->m_Num, false);
    m_State = COMMAND_LIST_KIND_MONOSIRI;
    updateMonosiri();
}

/**
 * Takes an entry into `button`: its texts are written again when the name changed, its numbers when the cost
 * or the count changed. Gives whether the button's enable changed.
 */
static inline bool SetButtonEntry(UICommandListButton& button, bool enable, const char* icon, const char* name,
                                  s32 cost, s32 count) {
    std::string prev(button.m_Name);
    button.m_Name = "";
    s32 prevCost = button.m_Cost;
    s32 prevCount = button.m_Count;
    bool prevEnable = button.m_Enable;
    button.m_Enable = enable;
    button.m_Icon = icon;
    button.m_Name = name;
    button.m_Cost = cost;
    button.m_Count = count;
    if (prev != button.m_Name) {
        button.m_NameSet = false;
    }
    if (prevCost != cost || prevCount != count) {
        button.m_PointSet = false;
    }
    return prevEnable != enable;
}

/** The icon a button shows: the coin for an entry without one. */
static inline const char* GetButtonIcon(const char* icon) {
    return std::strcmp(icon, "ICON_ID_NONE") == 0 ? "ICON_ID_ITEM_COIN" : icon;
}

/** The frame of a list of moves: scrolls it and gives the buttons their entries. */
void UICommandList::updateWeapon() {
    BattleWork* wp = g_BattleWork;
    CommandCursor* cursor = m_Entries;
    unit::BTLUNIT* attacker = wp->getUnit(wp->m_AttackUnitId);
    CommandWork* command = wp->m_Command;
    data::WEAPON* selected = m_Weapons[cursor->m_Index].m_Weapon;
    updateScroll();
    bool changed = false;
// Kept (possibly original): the loop stays rolled, as in the original.
#pragma clang loop unroll(disable)
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        UICommandListButton& button = m_Buttons[i];
        std::string prev(button.m_Name);
        button.m_Name = "";
        s32 prevCost = button.m_Cost;
        s32 prevCount = button.m_Count;
        s32 index = (s32)m_Scroll + i;
        if (index >= cursor->m_Num) {
            continue;
        }
        if (button.m_Enable != m_Weapons[index].m_Enable) {
            changed = true;
        }
        button.m_Enable = m_Weapons[index].m_Enable;
        button.m_Icon = command->m_Weapons[index].m_Icon;
        button.m_Name = m_Weapons[index].m_Name;
        s32 cost = m_Weapons[index].m_Weapon != nullptr ? attacker->getWeaponCost(m_Weapons[index].m_Weapon) : 0;
        button.m_Cost = cost;
        s32 count = m_Weapons[index].m_Weapon != nullptr ? m_Weapons[index].m_Weapon->m_SpCost : 0;
        button.m_Count = count;
        if (prev != button.m_Name) {
            button.m_NameSet = false;
        }
        if (prevCost != cost || prevCount != count) {
            button.m_PointSet = false;
        }
    }
    if (changed) {
        // The buttons' enables changed: take every entry again, with fresh texts.
        updateScroll();
// Kept (possibly original): the loop stays rolled, as in the original.
#pragma clang loop unroll(disable)
        for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
            UICommandListButton& button = m_Buttons[i];
            button.m_Name = "";
            s32 index = i + (s32)m_Scroll;
            if (index >= cursor->m_Num) {
                continue;
            }
            button.m_Enable = m_Weapons[index].m_Enable;
            button.m_Icon = command->m_Weapons[index].m_Icon;
            button.m_Name = m_Weapons[index].m_Name;
            button.m_Cost =
                m_Weapons[index].m_Weapon != nullptr ? attacker->getWeaponCost(m_Weapons[index].m_Weapon) : 0;
            button.m_Count = m_Weapons[index].m_Weapon != nullptr ? m_Weapons[index].m_Weapon->m_SpCost : 0;
            button.m_NameSet = false;
            button.m_PointSet = false;
        }
    }
    // The help: the item's for an item's weapon, else the weapon's (the item's label is read without a null test).
    m_Help = nullptr;
    const fld::item::ItemData* item;
    if (selected == nullptr) {
        item = fld::data::GetItemData(m_Weapons[cursor->m_Index].m_ItemId);
    } else if (selected->m_ItemId != nullptr && std::strcmp(selected->m_ItemId, "ITEM_NULL") != 0) {
        m_Help = fld::data::GetItemData(selected->m_ItemId)->contentsLabel;
        return;
    } else if (selected == data::GetWeapon(g_ItemWeaponCookingItem)) {
        item = fld::data::GetItemData(m_Weapons[cursor->m_Index].m_ItemId);
    } else {
        m_Help = selected->m_MsgExplain;
        return;
    }
    m_Help = item->contentsLabel;
}

/** Fills the buttons with the entries of the operation menu around the scroll position. */
void UICommandList::updateOperation() {
    CommandWork* command = g_BattleWork->m_Command;
    CommandCursor* cursor = m_Entries;
    updateScroll();
// Kept (possibly original): the loop stays rolled, as in the original.
#pragma clang loop unroll(disable)
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        UICommandListButton& button = m_Buttons[i];
        std::string prev(button.m_Name);
        button.m_Name = "";
        s32 prevCost = button.m_Cost;
        s32 prevCount = button.m_Count;
        s32 index = (s32)m_Scroll + i;
        if (index >= cursor->m_Num) {
            continue;
        }
        CommandOperation& entry = command->m_Operations[index];
        button.m_Enable = entry.m_Enable;
        // BUG: this tests the icon of the operation at the button's index, not the entry's.
        const char* icon = std::strcmp(command->m_Operations[i].m_Icon, "ICON_ID_NONE") == 0 ? "ICON_ID_ITEM_COIN"
                                                                                             : entry.m_Icon;
        button.m_Icon = icon;
        button.m_Name = entry.m_Name;
        button.m_Cost = entry.m_Cost;
        button.m_Count = 0;
        if (prev != button.m_Name) {
            button.m_NameSet = false;
        }
        if (prevCost != button.m_Cost || prevCount != 0) {
            button.m_PointSet = false;
        }
    }
    m_Help = nullptr;
    m_Help = command->m_Operations[cursor->m_Index].m_Help;
}

/** Fills the buttons with the partners around the scroll position. */
void UICommandList::updateChangeParty() {
    CommandWork* command = g_BattleWork->m_Command;
    CommandCursor* cursor = m_Entries;
    updateScroll();
    bool changed = false;
// Kept (possibly original): the loop stays rolled, as in the original.
#pragma clang loop unroll(disable)
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        UICommandListButton& button = m_Buttons[i];
        std::string prev(button.m_Name);
        button.m_Name = "";
        s32 prevCost = button.m_Cost;
        s32 prevCount = button.m_Count;
        s32 index = (s32)(m_Scroll + (f32)i);
        if (index >= cursor->m_Num) {
            continue;
        }
        CommandParty& entry = command->m_ChangeParty[index];
        if (button.m_Enable != entry.m_Enable) {
            changed = true;
        }
        button.m_Enable = entry.m_Enable;
        button.m_Icon = GetButtonIcon(entry.m_Icon);
        button.m_Name = entry.m_Name;
        button.m_Cost = entry.m_Cost;
        button.m_Count = entry.m_Count;
        if (prev != button.m_Name) {
            button.m_NameSet = false;
        }
        if (prevCost != button.m_Cost || prevCount != button.m_Count) {
            button.m_PointSet = false;
        }
    }
    if (changed) {
        updateScroll();
// Kept (possibly original): the loop stays rolled, as in the original.
#pragma clang loop unroll(disable)
        for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
            UICommandListButton& button = m_Buttons[i];
            button.m_Name = "";
            s32 index = (s32)(m_Scroll + (f32)i);
            if (index >= cursor->m_Num) {
                continue;
            }
            CommandParty& entry = command->m_ChangeParty[index];
            button.m_Enable = entry.m_Enable;
            button.m_Icon = GetButtonIcon(entry.m_Icon);
            button.m_Name = entry.m_Name;
            button.m_Cost = entry.m_Cost;
            button.m_Count = entry.m_Count;
            button.m_NameSet = false;
            button.m_PointSet = false;
        }
    }
    m_Help = nullptr;
    m_Help = command->m_ChangeParty[cursor->m_Index].m_Help;
}

/** Fills the buttons with the items to use together around the scroll position. */
void UICommandList::updateMultiItem() {
    CommandWork* command = g_BattleWork->m_Command;
    CommandCursor* cursor = m_Entries;
    updateScroll();
// Kept (possibly original): the loop stays rolled, as in the original.
#pragma clang loop unroll(disable)
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        UICommandListButton& button = m_Buttons[i];
        std::string prev(button.m_Name);
        button.m_Name = "";
        s32 prevCost = button.m_Cost;
        s32 prevCount = button.m_Count;
        s32 index = (s32)m_Scroll + i;
        if (index >= cursor->m_Num) {
            continue;
        }
        CommandMultiItem& entry = command->m_MultiItems[index];
        button.m_Enable = entry.m_Enable;
        // BUG: as in updateOperation, this tests the icon of the entry at the button's index.
        const char* icon = std::strcmp(command->m_MultiItems[i].m_Icon, "ICON_ID_NONE") == 0 ? "ICON_ID_ITEM_COIN"
                                                                                             : entry.m_Icon;
        button.m_Icon = icon;
        button.m_Name = entry.m_Name;
        button.m_Cost = entry.m_Cost;
        button.m_Count = 0;
        if (prev != button.m_Name) {
            button.m_NameSet = false;
        }
        if (prevCost != button.m_Cost || prevCount != 0) {
            button.m_PointSet = false;
        }
    }
    m_Help = nullptr;
    const char* help = command->m_MultiItems[cursor->m_Index].m_Help;
    if (help != nullptr) {
        m_Help = help;
        return;
    }
    // Without a help the action command's help display is cleared.
    g_ACHelpDisp.m_Message = nullptr;
    if (g_ACHelpDisp.m_State != ACHELP_STATE_HIDDEN) {
        g_ACHelpDisp.m_State = ACHELP_STATE_HIDDEN;
        g_ACHelpDisp.m_Closing = true;
        g_ACHelpDisp.m_Speed = 10.0f;
    }
}

/** Fills the buttons with the entries of the Tattle list around the scroll position. */
void UICommandList::updateMonosiri() {
    CommandWork* command = g_BattleWork->m_Command;
    CommandCursor* cursor = m_Entries;
    updateScroll();
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        UICommandListButton& button = m_Buttons[i];
        std::string prev(button.m_Name);
        button.m_Name = "";
        s32 prevCost = button.m_Cost;
        s32 prevCount = button.m_Count;
        s32 index = (s32)m_Scroll + i;
        if (index >= cursor->m_Num) {
            continue;
        }
        CommandMonosiri& entry = command->m_MonosiriList[index];
        button.m_Enable = entry.m_Enable;
        // BUG: as in updateOperation, this tests the icon of the entry at the button's index.
        const char* icon = std::strcmp(command->m_MonosiriList[i].m_Icon, "ICON_ID_NONE") == 0 ? "ICON_ID_ITEM_COIN"
                                                                                               : entry.m_Icon;
        button.m_Icon = icon;
        button.m_Name = entry.m_Name;
        button.m_Count = 0;
        button.m_Cost = 0;
        if (prev != button.m_Name) {
            button.m_NameSet = false;
        }
        if (prevCost != 0 || prevCount != 0) {
            button.m_PointSet = false;
        }
    }
    m_Help = nullptr;
    m_Help = command->m_MonosiriList[cursor->m_Index].m_Help;
}

/** Closes the list. */
void UICommandList::end(s32 mode) {
    if (static_cast<u32>(m_State) <= 7 && ((1 << m_State) & 0xc1)) {
        return;  // off, closing or closed
    }
    UICommandListEntries* entries = m_Entries;
    bool push = mode & 1;
    m_Cursor->hide();
    m_ScrollArrow->hide();
    for (s32 i = 0; i < entries->m_Num && i < COMMAND_LIST_BUTTON_MAX; i++) {
        if (std::strcmp(m_Buttons[i].m_Layout->getAnimeName(1), "Btn_Sub_Select") == 0) {
            UIModel* layout = m_Buttons[i].m_Layout;
            // FAKE: the annotations keep the push branch the first one, as in the original.
            if (__builtin_annotation(__builtin_annotation(mode, "mode") & 1, "push") == 1) {
                layout->changeAnime("Btn_Sub_Push", 2, 0, 0.0f);
            } else {
                layout->changeAnime("Btn_Sub_Out", 2, 0, 0.0f);
            }
        } else if (std::strcmp(m_Buttons[i].m_Layout->getAnimeName(1), "Btn_Sub_DisableSelect") == 0) {
            if (push) {
                m_Buttons[i].m_Layout->changeAnime("Btn_Sub_DisablePush", 2, 0, 0.0f);
            } else {
                m_Buttons[i].m_Layout->changeAnime("Btn_Sub_Out", 2, 0, 0.0f);
            }
        }
    }
    // FAKE: clears m_ButtonFlags with four stores, as in the original: the odd addresses and the assumes (always
    // true) keep the compiler from joining them.
    typedef u64 __attribute__((aligned(4))) u64_a4;
    math::Vec3* p = &m_Buttons[0].m_Position;
    *reinterpret_cast<u32*>(reinterpret_cast<u8*>(&p[(0x67ac - 0x210) / 16]) + 12) = 0;
    *reinterpret_cast<u64_a4*>(reinterpret_cast<u8*>(&p[(0x67a4 - 0x210) / 16]) + 4) = 0;
    __builtin_assume(mode != 0x7ffffffe);
    *reinterpret_cast<u64_a4*>(reinterpret_cast<u8*>(&p[(0x679c - 0x210) / 16 - 100]) + 1612) = 0;
    // FAKE: as above: an assume between two of the stores.
    __builtin_assume(mode != 0x7ffffffc);
    *reinterpret_cast<u64_a4*>(reinterpret_cast<u8*>(&p[(0x6794 - 0x210) / 16]) + 4) = 0;
    m_ButtonState[0] = COMMAND_LIST_BUTTON_OUT;
    m_ButtonTimer[0] = 0.0f;
    m_ButtonOffset[0] = 0.0f;
    for (s32 i = 1; i < COMMAND_LIST_BUTTON_MAX; i++) {
        m_ButtonState[i] = COMMAND_LIST_BUTTON_OUT;
        m_ButtonTimer[i] = (f32)(i * -2);
        m_ButtonOffset[i] = 0.0f;
    }
    if (!push) {
        g_ACHelpDisp.m_Message = nullptr;
        if (g_ACHelpDisp.m_State != ACHELP_STATE_HIDDEN) {
            g_ACHelpDisp.m_State = ACHELP_STATE_HIDDEN;
            g_ACHelpDisp.m_Closing = true;
            g_ACHelpDisp.m_Speed = 10.0f;
        }
    }
    m_State = COMMAND_LIST_STATE_OUT;
}

/** Once the layouts are loaded, readies the object. */
void UICommandList::setup() {
    if (!m_Layout->isReady() || !m_Cursor->isReady() || !m_ScrollArrow->isReady()) {
        return;
    }
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        if (!m_Buttons[i].m_Layout->isReady()) {
            return;
        }
    }
    m_Layout->createLocator("Lct_Btn_Main");
    m_Layout->createLocator("Lct_Btn_Main_Moved");
    m_Layout->createLocator("Lct_Btn_Sub1");
    m_Layout->createLocator("Lct_Btn_Sub2");
    m_Layout->createLocator("Num_Audience");
    m_Layout->createLocator("Lct_ScrollArrow");
    m_Layout->hide();
    m_Cursor->hide();
    m_ScrollArrow->hide();
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        m_Buttons[i].m_Layout->createLocator("Lct_C_");
        m_Buttons[i].m_Layout->hide();
    }
    m_SelectName.assign("");
    m_SelectIcon.assign("");
    m_SelectCostType = COMMAND_COST_TYPE_NONE;
    m_SelectCost = 0;
    m_Ready = true;
}

/** Whether every button is in state `state` (COMMAND_LIST_BUTTON_*). */
static inline bool AllButtonsIn(const UICommandList* list, s32 state) {
    s32 n = 0;
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        if (list->m_ButtonState[i] == state) {
            n++;
        }
    }
    return n == COMMAND_LIST_BUTTON_MAX;
}

/** Scrolls the list after its cursor. */
void UICommandList::updateScroll() {
    CommandWork* command = g_BattleWork->m_Command;
    CommandCursor* cursor = m_Entries;
    s32 top = cursor->m_Top;
    s32 num = cursor->m_Num;
    s32 index = cursor->m_Index;
    s32 shown = num < 6 ? num : 6;
    // Keeps the cursor inside the rows shown.
    if (index <= top) {
        cursor->m_Top = index - 1;
    } else if (index >= top + shown - 1) {
        cursor->m_Top = index - shown + 2;
    }
    if (cursor->m_Top < 0) {
        cursor->m_Top = 0;
    }
    if (cursor->m_Top >= num - shown) {
        cursor->m_Top = num - shown;
    }

    switch (m_ScrollState) {
    case COMMAND_LIST_SCROLL_NONE: {
        command->m_InputReady = false;
        m_Scroll = (f32)cursor->m_Top;
        // Settled once the ring's buttons have gone and every button is in.
        UIRingCommand* ring = g_BattleWork->m_UIManager->getUI<UIRingCommand>();
        s32 ringNum = ring->m_Cursor->m_Num;
        s32 gone = 0;
        for (s32 i = 0; i < ringNum; i++) {
            if (ring->m_ButtonState[i] == RING_BUTTON_CLOSE_GONE ||
                ring->m_ButtonState[i] == RING_BUTTON_CLOSE_MOVED) {
                gone++;
            }
        }
        bool allIn = AllButtonsIn(this, COMMAND_LIST_BUTTON_SHOWN);
        if (gone == ringNum && allIn) {
            m_ScrollState = COMMAND_LIST_SCROLL_SETTLED;
        }
        break;
    }
    case COMMAND_LIST_SCROLL_SETTLED:
        command->m_InputReady = true;
        m_Scroll = (f32)cursor->m_Top;
        break;
    case COMMAND_LIST_SCROLL_DOWN:
    case COMMAND_LIST_SCROLL_UP:
    case COMMAND_LIST_SCROLL_TOP:
    case COMMAND_LIST_SCROLL_BOTTOM:
        if (AllButtonsIn(this, COMMAND_LIST_BUTTON_SHOWN)) {
            m_ScrollState = COMMAND_LIST_SCROLL_SETTLED;
            m_Scroll = (f32)cursor->m_Top;
        }
        break;
    default:
        updateButtons();
        return;
    }

    // Starts a scroll when the top moved.
    command = g_BattleWork->m_Command;
    s32 buttonState;
    bool inputReady;
    f32 to;
    if (num >= 6) {
        if (cursor->m_Num >= 7 && cursor->m_Num - 6 == top && cursor->m_Top == 0 && cursor->m_Index != 1) {
            // From the bottom round to the top.
            m_ScrollState = COMMAND_LIST_SCROLL_TOP;
            m_ScrollFrame = 0;
            m_ScrollFrom = (f32)(cursor->m_Num - 6);
            buttonState = COMMAND_LIST_BUTTON_SCROLL_TOP;
            to = 0.0f;
            inputReady = false;
            goto start_scroll;
        }
        if (cursor->m_Num >= 7 && top == 0 && cursor->m_Top == cursor->m_Num - 6 && cursor->m_Index != 5) {
            // From the top round to the bottom.
            m_ScrollState = COMMAND_LIST_SCROLL_BOTTOM;
            m_ScrollFrame = 0;
            m_ScrollFrom = 0.0f;
            buttonState = COMMAND_LIST_BUTTON_SCROLL_BOTTOM;
            to = (f32)(cursor->m_Num - 6);
            inputReady = false;
            goto start_scroll;
        }
    }
    if (cursor->m_Top == top + 1) {
        m_ScrollState = COMMAND_LIST_SCROLL_DOWN;
        m_ScrollFrame = 0;
        m_ScrollFrom = (f32)top;
        buttonState = COMMAND_LIST_BUTTON_SCROLL_DOWN;
        to = (f32)(top + 1);
        inputReady = true;
    } else if (cursor->m_Top == top - 1) {
        m_ScrollState = COMMAND_LIST_SCROLL_UP;
        m_ScrollFrame = 0;
        m_ScrollFrom = (f32)top;
        buttonState = COMMAND_LIST_BUTTON_SCROLL_UP;
        to = (f32)(top - 1);
        inputReady = true;
    } else {
        updateButtons();
        return;
    }

start_scroll:
    m_ScrollTo = to;
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        m_ButtonState[i] = buttonState;
        m_ButtonTimer[i] = 0.0f;
    }
    command->m_InputReady = inputReady;
    updateButtons();
}

/** Moves and fades each button as its state says. */
void UICommandList::updateButtons() {
    CommandCursor* cursor = m_Entries;
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        UICommandListButton& button = m_Buttons[i];
        s32 state = m_ButtonState[i];
        switch (state) {
        case COMMAND_LIST_BUTTON_HIDDEN:
            m_ButtonFlags[i] &= ~COMMAND_LIST_BUTTON_FLAG_DRAW;
            m_ButtonAlpha[i] = 0xff;
            break;
        case COMMAND_LIST_BUTTON_IN:
            // Waits its delay, then comes in.
            m_ButtonFlags[i] &= ~COMMAND_LIST_BUTTON_FLAG_DRAW;
            m_ButtonAlpha[i] = 0xff;
            if (0.0f <= m_ButtonTimer[i] && i != 6) {
                IntplValue(90.0f, 0.0f, math::MOVE_TYPE_LINEAR, (s32)m_ButtonTimer[i], GetStepFrames(), false);
                m_ButtonFlags[i] |= COMMAND_LIST_BUTTON_FLAG_DRAW;
                button.m_Layout->changeAnime("Btn_Sub_In", 2, 0, 0.0f);
                if (button.m_Enable) {
                    button.m_Layout->changeAnime("Btn_Sub_Default", 1, 0, 0.0f);
                    button.m_Layout->show();
                } else {
                    button.m_Layout->changeAnime("Btn_Sub_Disable", 1, 0, 0.0f);
                    button.m_Layout->show();
                }
            }
            m_ButtonTimer[i] += pouch::g_PouchData->fieldTimeStep;
            if ((f32)GetStepFrames() < m_ButtonTimer[i]) {
                m_ButtonState[i] = COMMAND_LIST_BUTTON_SHOWN;
            }
            break;
        case COMMAND_LIST_BUTTON_SHOWN:
            m_ButtonAlpha[i] = 0xff;
            if (i == 6) {
                m_ButtonFlags[6] &= ~COMMAND_LIST_BUTTON_FLAG_DRAW;
            } else {
                m_ButtonFlags[i] |= COMMAND_LIST_BUTTON_FLAG_DRAW;
            }
            if (!button.m_Enable) {
                if (i + (s32)m_Scroll == cursor->m_Index) {
                    button.m_Layout->changeAnime("Btn_Sub_DisableSelect", 1, 0, 0.0f);
                    break;
                }
                button.m_Layout->changeAnime("Btn_Sub_Disable", 1, 0, 0.0f);
                break;
            }
            if (i + (s32)m_Scroll == cursor->m_Index) {
                button.m_Layout->changeAnime("Btn_Sub_Select", 1, 0, 0.0f);
                break;
            }
            button.m_Layout->changeAnime("Btn_Sub_Default", 1, 0, 0.0f);
            break;
        case COMMAND_LIST_BUTTON_OUT:
            if (i + (s32)m_Scroll != cursor->m_Index) {
                button.m_Layout->changeAnime("Btn_Sub_Out", 2, 0, 0.0f);
            }
            m_ButtonTimer[i] += pouch::g_PouchData->fieldTimeStep;
            if ((f32)GetStepFrames() < m_ButtonTimer[i]) {
                m_ButtonState[i] = COMMAND_LIST_BUTTON_GONE;
            }
            break;
        case COMMAND_LIST_BUTTON_SCROLL_DOWN:
        case COMMAND_LIST_BUTTON_SCROLL_UP:
        case COMMAND_LIST_BUTTON_SCROLL_TOP:
        case COMMAND_LIST_BUTTON_SCROLL_BOTTOM: {
            // Scrolls over 12 frames, a wrap round over more the longer the list.
            s32 frames = state == COMMAND_LIST_BUTTON_SCROLL_DOWN || state == COMMAND_LIST_BUTTON_SCROLL_UP ? 12 : 0;
            if (state == COMMAND_LIST_BUTTON_SCROLL_TOP || state == COMMAND_LIST_BUTTON_SCROLL_BOTTOM) {
                frames = (cursor->m_Num - 6) / 2 + 12;
            }
            m_ButtonTimer[i] += pouch::g_PouchData->fieldTimeStep;
            m_ButtonFlags[i] |= COMMAND_LIST_BUTTON_FLAG_DRAW;
            m_Scroll = IntplValue(m_ScrollFrom, m_ScrollTo, math::MOVE_TYPE_DECEL, (s32)m_ButtonTimer[i], frames,
                                  false);
            if (!button.m_Enable) {
                button.m_Layout->changeAnime("Btn_Sub_Disable", 1, 0, 0.0f);
            } else {
                if (i + (s32)m_Scroll == cursor->m_Index) {
                    button.m_Layout->changeAnime("Btn_Sub_Select", 1, 0, 0.0f);
                } else {
                    button.m_Layout->changeAnime("Btn_Sub_Default", 1, 0, 0.0f);
                }
            }
            if (m_ButtonTimer[i] > (f32)frames) {
                m_ButtonState[i] = COMMAND_LIST_BUTTON_SHOWN;
                m_ButtonTimer[i] = 0.0f;
            }
            break;
        }
        }
    }
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
