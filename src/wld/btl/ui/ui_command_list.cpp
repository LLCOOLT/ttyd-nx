// The list of commands that opens from a ring entry (unit wld/btl/ui/ui_command_list,
// 0x71007d00ac).

#include <cstring>

#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/data.h"

namespace wld {
namespace btl {
namespace ui {

// The delays the buttons come in with (frames, one button after the other).
static const f32 s_InDelays[COMMAND_LIST_BUTTON_MAX] = {-2.0f, -4.0f, -6.0f, -8.0f, -10.0f, -12.0f, -14.0f};

// The frames a step of the list takes (a fifth of the status blink time).
static inline s32 GetStepFrames() {
    return pouch::g_PouchData->statusBlinkTime / 5;
}

// The list's work as each open leaves it: every button comes in after its delay.
static inline void ResetButtons(UICommandList* list) {
    list->m_ScrollState = COMMAND_LIST_SCROLL_NONE;
    list->m_ScrollFrame = 0;
    list->m_Scroll = 0.0f;
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        list->m_ButtonFlags[i] = 0;
        list->m_ButtonState[i] = COMMAND_LIST_BUTTON_IN;
        list->m_ButtonTimer[i] = s_InDelays[i];
        list->m_ButtonOffset[i] = 0.0f;
    }
}

// The ring behind the list: shown and its buttons brought back (`back` clear), or its buttons put
// back at once (a list that returns to the ring).
static inline void ReturnRing(bool back, bool keepGrow) {
    UIRingCommand* ring = g_BattleWork->m_UIManager->getUI<UIRingCommand>();
    if (!back) {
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
            ring->m_ButtonTimer[index] = 0.0f;
            ring->m_ButtonSlot[index] = i;
            ring->m_ButtonFlags[index] = RING_BUTTON_FLAG_DRAW;
            if (i == cursor->m_Num - 1) {
                ring->m_ButtonState[index] = 1;
                ring->m_Buttons[index].m_Layer->changeAnime("Btn_Main_In2", 0, 1, 0.0f);
            } else {
                ring->m_ButtonState[index] = 11;
            }
            ring->m_Buttons[index].m_Layer->show();
            ring->m_Buttons[index].m_TextSet = false;
        }
        return;
    }
    // The ring stays closed behind the list: the cursor's button waits at the moved locator (or
    // flies there while the menu's event runs), the others shrink.
    CommandCursor* cursor = ring->m_Cursor;
    s32 index = cursor->m_Index;
    for (s32 i = 0; i < cursor->m_Num; i++) {
        index = index + 1 < cursor->m_Num ? index + 1 : 0;
        ring->m_ButtonTimer[index] = 0.0f;
        ring->m_ButtonSlot[index] = i;
        ring->m_ButtonFlags[index] = RING_BUTTON_FLAG_DRAW;
        bool started = g_BattleWork->m_Command->m_EventStarted != 0;
        if (i != cursor->m_Num - 1) {
            ring->m_ButtonState[index] = started ? 11 : 10;
        } else {
            ring->m_ButtonState[index] = started ? 2 : 0;
        }
    }
}

// The layout, the cursor and the scroll arrows as a list opens, the buttons' icons cleared.
static inline void ShowList(UICommandList* list, s32 num) {
    list->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    list->m_Layout->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    list->m_Layout->hideLocator("Num_Audience");
    list->m_Layout->show();
    list->m_Cursor->changeAnime("Cursor_Finger1_Loop", 0, 0, 0.0f);
    list->m_Cursor->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    list->m_Cursor->show();
    list->m_ScrollArrow->changeAnime("Scroll_Arrow_Loop", 1, 0, 0.0f);
    list->m_ScrollArrow->changeAnime("Scroll_Arrow_Type", 0, 0, 0.0f);
    list->m_ScrollArrow->setAnimeFrame(0.0f, 0);
    list->m_ScrollArrow->setAnimeSpeed(0.0f, 0);
    list->m_ScrollArrow->show();
    for (s64 i = 0; i < num; i++) {
        list->m_Buttons[i].m_Layout->deleteAnime(2);
        if (i > 5) {
            break;
        }
    }
    list->m_Visible = true;
}

// 0x71007d00ac
UICommandList::UICommandList(Manager* manager) : UIBase(manager) {
    m_Layout = nullptr;
    m_Cursor = nullptr;
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        UICommandListButton& button = m_Buttons[i];
        button.m_Layout = nullptr;
        button.m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        button.m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
        button.m_Cost = 0;
        button.m_Count = 0;
        button.m_Icon = nullptr;
        button.m_Enable = false;
        std::memset(button.m_Texts, 0, sizeof(button.m_Texts) + 2);
    }
    m_ScrollArrow = nullptr;
    m_State = 0;
    m_Help = nullptr;
    // FIXME: main clears 0x133 bytes from 0x66d8 (the selection's cost to the buttons' alpha).
    std::memset(&m_SelectCostType, 0, 0x133);
}

// 0x71007d02ec
UICommandList::~UICommandList() {}

// 0x71007d4e54
const UIType* UICommandList::getType() {
    return GetStaticType();
}

// 0x71007d0584
void UICommandList::entry() {
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        m_Buttons[i].m_NameSet = false;
        m_Buttons[i].m_PointSet = false;
    }
    m_State = 0;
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
        button.m_NameSet = false;
        button.m_PointSet = false;
        for (s32 j = 0; j < COMMAND_LIST_TEXT_MAX; j++) {
            button.m_Texts[j][0] = 0;
        }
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

// 0x71007d0bc0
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

// 0x71007d0c8c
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
        for (s64 i = 0; i < entries->m_Num; i++) {
            if (!m_Buttons[i].m_Layout->isAnimeLoopTiming(2)) {
                return;
            }
            m_Buttons[i].m_Layout->hide();
            if (i > 5) {
                break;
            }
        }
        m_Layout->hide();
        m_Cursor->hide();
        m_ScrollArrow->hide();
        for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
            m_Buttons[i].m_Layout->hide();
        }
        // TODO: sets bit 0 of the flags (+0x68) of the layout's two scissor objects
        // (gfx::models::ScissorObj is not mapped).
        m_Ready = false;
        m_State = COMMAND_LIST_STATE_END;
        break;
    }
    }
}

// 0x71007d0ed0
void UICommandList::draw() {
    if (m_State < COMMAND_LIST_KIND_WEAPON || m_State > COMMAND_LIST_KIND_MONOSIRI) {
        UIBase::draw();
        return;
    }
    // TODO: a 3.5 KB function. Its known steps:
    // - keeps the kind of list drawn (0x66e4) and hides the list (y -1000) when the command
    //   work's flag of that kind is clear (m_Flags bits 8, 12, 13 and 18 for kinds 2 to 5);
    // - places button i between the locators Lct_Btn_Sub1 and Lct_Btn_Sub2, m_Scroll rows down,
    //   at z -50 with its scale, and hides the buttons with an empty name;
    // - for the button under the cursor, puts the finger cursor on its locator Lct_C_ (z -45)
    //   and copies its name and icon into m_SelectName and m_SelectIcon, with the kind of its
    //   cost (1 FP, 2 SP, 3 none) and the cost in m_SelectCostType and m_SelectCost;
    // - gives each button its icon (the icon texture's material Mt_Icon) and writes its name
    //   once (Battle_Btn_Sub_Skill into Txt_Skill, Txt_Skill_Shadow, Txt_Skill_Disable) and its
    //   numbers once (Battle_Btn_Sub_Point01/02/03 or their _Null forms into Txt_Point,
    //   Txt_Point_Shadow, Txt_Point_Select, Txt_Point_Disable; Txt_Point_HP and its shadow for
    //   the partner change, which also plays Btn_Sub_Type);
    // - places the scroll arrows on Lct_ScrollArrow and shows them while the list is longer
    //   than the buttons.
    UIBase::draw();
}

// 0x71007d1ca4
void UICommandList::hide() {
    m_Layout->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Layout->hide();
    m_Cursor->hide();
    m_ScrollArrow->hide();
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        m_Buttons[i].m_Layout->hide();
    }
}

// 0x71007d1d6c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from CommandWork::openWeaponList.
__attribute__((noinline)) void UICommandList::open(CommandCursor* cursor, CommandWeapon* weapons, s32 mode) {
    CommandWork* command = g_BattleWork->m_Command;
    m_Entries = cursor;
    command->m_RingTurning = false;
    ResetButtons(this);
    m_Weapons = weapons;
    m_OpenIndex = cursor->m_Index;
    ReturnRing(mode & 1, (mode >> 2) & 1);
    ShowList(this, cursor->m_Num);
    m_State = COMMAND_LIST_KIND_WEAPON;
    updateWeapon();
}

// 0x71007d2160
void UICommandList::openOperation(s32 back) {
    BattleWork* wp = g_BattleWork;
    CommandWork* command = wp->m_Command;
    unit::BTLUNIT* attacker = wp->m_Units[wp->m_AttackUnitId];
    CommandCursor* cursor =
        attacker->m_KindId == unit::KIND_ID_MARIO ? &command->m_MarioOperation : &command->m_PartyOperation;
    m_Entries = cursor;
    command->m_RingTurning = false;
    ResetButtons(this);
    m_OpenIndex = cursor->m_Index;
    ReturnRing(back & 1, false);
    ShowList(this, cursor->m_Num);
    m_State = COMMAND_LIST_KIND_OPERATION;
    updateOperation();
}

// 0x71007d2484
void UICommandList::openChangeParty(s32 back) {
    CommandWork* command = g_BattleWork->m_Command;
    CommandCursor* cursor = &command->m_Cursors[COMMAND_CURSOR_CHANGE_PARTY];
    m_Entries = cursor;
    command->m_RingTurning = false;
    ResetButtons(this);
    m_OpenIndex = cursor->m_Index;
    ReturnRing(back & 1, false);
    ShowList(this, cursor->m_Num);
    if (back & 1) {
        m_Layout->setAnimeFrame(999.0f, 0);
    }
    m_State = COMMAND_LIST_KIND_CHANGE_PARTY;
    updateChangeParty();
}

// 0x71007d27ac
void UICommandList::openChangePartyKeep(s32 back) {
    CommandWork* command = g_BattleWork->m_Command;
    CommandCursor* cursor = &command->m_Cursors[COMMAND_CURSOR_CHANGE_PARTY];
    m_Entries = cursor;
    command->m_RingTurning = false;
    ResetButtons(this);
    m_OpenIndex = cursor->m_Index;
    ReturnRing(back & 1, false);
    ShowList(this, cursor->m_Num);
    m_State = COMMAND_LIST_KIND_CHANGE_PARTY;
    updateChangeParty();
}

// 0x71007d2ab0
void UICommandList::openMultiItem(s32 back) {
    CommandWork* command = g_BattleWork->m_Command;
    CommandCursor* cursor = &command->m_Cursors[COMMAND_CURSOR_MULTI_ITEM];
    m_Entries = cursor;
    command->m_RingTurning = false;
    ResetButtons(this);
    m_OpenIndex = cursor->m_Index;
    ReturnRing(back & 1, false);
    ShowList(this, cursor->m_Num);
    m_State = COMMAND_LIST_KIND_MULTI_ITEM;
    updateMultiItem();
}

// 0x71007d2db4
void UICommandList::openMonosiri(s32 back) {
    CommandWork* command = g_BattleWork->m_Command;
    CommandCursor* cursor = &command->m_Cursors[COMMAND_CURSOR_SPECIAL];
    m_Entries = cursor;
    command->m_RingTurning = false;
    ResetButtons(this);
    m_OpenIndex = cursor->m_Index;
    ReturnRing(back & 1, false);
    ShowList(this, cursor->m_Num);
    m_State = COMMAND_LIST_KIND_MONOSIRI;
    updateMonosiri();
}

// Takes an entry into `button`: its texts are written again when the name changed, its numbers
// when the cost or the count changed. Gives whether the button's enable changed.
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

// The icon a button shows: the coin for an entry without one.
static inline const char* GetButtonIcon(const char* icon) {
    return std::strcmp(icon, "ICON_ID_NONE") == 0 ? "ICON_ID_ITEM_COIN" : icon;
}

// 0x71007d30b8
void UICommandList::updateWeapon() {
    CommandCursor* cursor = m_Entries;
    BattleWork* wp = g_BattleWork;
    unit::BTLUNIT* attacker = wp->getUnit(wp->m_AttackUnitId);
    CommandWork* command = wp->m_Command;
    data::WEAPON* selected = m_Weapons[cursor->m_Index].m_Weapon;
    updateScroll();
    bool changed = false;
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        s32 index = (s32)m_Scroll + i;
        UICommandListButton& button = m_Buttons[i];
        if (index >= cursor->m_Num) {
            button.m_Name = "";
            continue;
        }
        CommandWeapon& entry = m_Weapons[index];
        s32 cost = entry.m_Weapon != nullptr ? attacker->getWeaponCost(entry.m_Weapon) : 0;
        s32 count = entry.m_Weapon != nullptr ? entry.m_Weapon->m_SpCost : 0;
        changed |= SetButtonEntry(button, entry.m_Enable, command->m_Weapons[index].m_Icon, entry.m_Name, cost,
                                  count);
    }
    if (changed) {
        // The buttons' enables changed: take every entry again, with fresh texts.
        updateScroll();
        for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
            s32 index = i + (s32)m_Scroll;
            UICommandListButton& button = m_Buttons[i];
            button.m_Name = "";
            if (index >= cursor->m_Num) {
                continue;
            }
            CommandWeapon& entry = m_Weapons[index];
            button.m_Enable = entry.m_Enable;
            button.m_Icon = command->m_Weapons[index].m_Icon;
            button.m_Name = entry.m_Name;
            button.m_Cost = entry.m_Weapon != nullptr ? attacker->getWeaponCost(entry.m_Weapon) : 0;
            button.m_Count = entry.m_Weapon != nullptr ? entry.m_Weapon->m_SpCost : 0;
            button.m_NameSet = false;
            button.m_PointSet = false;
        }
    }
    // The help: the item's for an item's weapon, else the weapon's.
    m_Help = nullptr;
    const fld::item::ItemData* item = nullptr;
    if (selected == nullptr) {
        item = fld::data::GetItemData(m_Weapons[cursor->m_Index].m_ItemId);
    } else if (selected->m_ItemId != nullptr && std::strcmp(selected->m_ItemId, "ITEM_NULL") != 0) {
        item = fld::data::GetItemData(selected->m_ItemId);
    } else {
        // TODO: main also takes the item's help when the weapon is the one of the current item
        // (the weapon table's StringFind of the GOT's item id, 0x7100f0e468).
        m_Help = selected->m_MsgExplain;
        return;
    }
    m_Help = item != nullptr ? item->contentsLabel : nullptr;
}

// 0x71007d35b0
void UICommandList::updateOperation() {
    CommandCursor* cursor = m_Entries;
    CommandWork* command = g_BattleWork->m_Command;
    updateScroll();
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        s32 index = (s32)m_Scroll + i;
        UICommandListButton& button = m_Buttons[i];
        if (index >= cursor->m_Num) {
            button.m_Name = "";
            continue;
        }
        CommandOperation& entry = command->m_Operations[index];
        // FIXME: main tests the icon of the operation at the button's index, not the entry's.
        const char* icon = std::strcmp(command->m_Operations[i].m_Icon, "ICON_ID_NONE") == 0 ? "ICON_ID_ITEM_COIN"
                                                                                            : entry.m_Icon;
        SetButtonEntry(button, entry.m_Enable, icon, entry.m_Name, entry.m_Cost, 0);
    }
    m_Help = nullptr;
    m_Help = command->m_Operations[cursor->m_Index].m_Help;
}

// 0x71007d3864
void UICommandList::updateChangeParty() {
    CommandCursor* cursor = m_Entries;
    CommandWork* command = g_BattleWork->m_Command;
    updateScroll();
    bool changed = false;
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        s32 index = (s32)(m_Scroll + (f32)i);
        UICommandListButton& button = m_Buttons[i];
        if (index >= cursor->m_Num) {
            button.m_Name = "";
            continue;
        }
        CommandParty& entry = command->m_ChangeParty[index];
        changed |= SetButtonEntry(button, entry.m_Enable, GetButtonIcon(entry.m_Icon), entry.m_Name, entry.m_Cost,
                                  entry.m_Count);
    }
    if (changed) {
        updateScroll();
        for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
            s32 index = (s32)(m_Scroll + (f32)i);
            UICommandListButton& button = m_Buttons[i];
            button.m_Name = "";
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

// 0x71007d3bfc
void UICommandList::updateMultiItem() {
    CommandCursor* cursor = m_Entries;
    CommandWork* command = g_BattleWork->m_Command;
    updateScroll();
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        s32 index = (s32)m_Scroll + i;
        UICommandListButton& button = m_Buttons[i];
        if (index >= cursor->m_Num) {
            button.m_Name = "";
            continue;
        }
        CommandMultiItem& entry = command->m_MultiItems[index];
        // FIXME: as in updateOperation, main tests the icon of the entry at the button's index.
        const char* icon = std::strcmp(command->m_MultiItems[i].m_Icon, "ICON_ID_NONE") == 0 ? "ICON_ID_ITEM_COIN"
                                                                                            : entry.m_Icon;
        SetButtonEntry(button, entry.m_Enable, icon, entry.m_Name, entry.m_Cost, 0);
    }
    m_Help = nullptr;
    const char* help = command->m_MultiItems[cursor->m_Index].m_Help;
    if (help != nullptr) {
        m_Help = help;
        return;
    }
    // TODO: without a help main clears the global at 0x71025c1840 and, when its word at +8 is
    // set, zeroes that word, sets the byte at +0xd and stores 10.0f at +0x10 (an inlined reset
    // of the help window; not identified).
}

// 0x71007d3f00
void UICommandList::updateMonosiri() {
    CommandCursor* cursor = m_Entries;
    CommandWork* command = g_BattleWork->m_Command;
    updateScroll();
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        s32 index = (s32)m_Scroll + i;
        UICommandListButton& button = m_Buttons[i];
        if (index >= cursor->m_Num) {
            button.m_Name = "";
            continue;
        }
        CommandMonosiri& entry = command->m_MonosiriList[index];
        // FIXME: as in updateOperation, main tests the icon of the entry at the button's index.
        const char* icon = std::strcmp(command->m_MonosiriList[i].m_Icon, "ICON_ID_NONE") == 0 ? "ICON_ID_ITEM_COIN"
                                                                                              : entry.m_Icon;
        SetButtonEntry(button, entry.m_Enable, icon, entry.m_Name, 0, 0);
    }
    m_Help = nullptr;
    m_Help = command->m_MonosiriList[cursor->m_Index].m_Help;
}

// 0x71007d418c
void UICommandList::end(s32 mode) {
    if (m_State <= 7 && ((1 << m_State) & 0xc1)) {
        return;  // off, closing or closed
    }
    UICommandListEntries* entries = m_Entries;
    bool push = mode & 1;
    m_Cursor->hide();
    m_ScrollArrow->hide();
    for (s64 i = 0; i < entries->m_Num; i++) {
        UILayer* layout = m_Buttons[i].m_Layout;
        if (std::strcmp(layout->getAnimeName(1), "Btn_Sub_Select") == 0) {
            layout->changeAnime(push ? "Btn_Sub_Push" : "Btn_Sub_Out", 2, 0, 0.0f);
        } else if (std::strcmp(layout->getAnimeName(1), "Btn_Sub_DisableSelect") == 0) {
            layout->changeAnime(push ? "Btn_Sub_DisablePush" : "Btn_Sub_Out", 2, 0, 0.0f);
        }
        if (i > 5) {
            break;
        }
    }
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        m_ButtonFlags[i] = 0;
        m_ButtonState[i] = COMMAND_LIST_BUTTON_OUT;
        m_ButtonTimer[i] = -2.0f * (f32)i;
        m_ButtonOffset[i] = 0.0f;
    }
    m_ButtonTimer[0] = 0.0f;
    if (!push) {
        // TODO: clears the action command help's message and, when the help window is up,
        // closes it (0x71025c1840-0x71025c1850, not mapped).
    }
    m_State = COMMAND_LIST_STATE_OUT;
}

// 0x71007d43ac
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
    m_Ready = true;
}

// The buttons all in the state `state` count as settled.
static inline bool AllButtonsIn(const UICommandList* list, s32 state) {
    s32 n = 0;
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        if (list->m_ButtonState[i] == state) {
            n++;
        }
    }
    return n == COMMAND_LIST_BUTTON_MAX;
}

// 0x71007d4698
void UICommandList::updateScroll() {
    CommandCursor* cursor = m_Entries;
    CommandWork* command = g_BattleWork->m_Command;
    s32 top = cursor->m_Top;
    s32 num = cursor->m_Num;
    s32 shown = num > 5 ? 6 : num;
    // Keeps the cursor inside the rows shown.
    s32 newTop = top;
    if (cursor->m_Index <= top) {
        newTop = cursor->m_Index - 1;
    } else if (top + shown - 1 <= cursor->m_Index) {
        newTop = cursor->m_Index - shown + 2;
    }
    if (newTop < 0) {
        newTop = 0;
    } else if (newTop > num - shown) {
        newTop = num - shown;
    }
    cursor->m_Top = newTop;

    s32 state = m_ScrollState;
    if (state >= 10 && state <= 13) {
        if (AllButtonsIn(this, COMMAND_LIST_BUTTON_SHOWN)) {
            m_ScrollState = COMMAND_LIST_SCROLL_SETTLED;
            m_Scroll = (f32)cursor->m_Top;
        }
    } else if (state == COMMAND_LIST_SCROLL_SETTLED) {
        command->m_RingTurning = true;
        m_Scroll = (f32)cursor->m_Top;
    } else if (state == COMMAND_LIST_SCROLL_NONE) {
        command->m_RingTurning = false;
        m_Scroll = (f32)cursor->m_Top;
        // Settled once the ring's buttons have gone and every button is in.
        UIRingCommand* ring = g_BattleWork->m_UIManager->getUI<UIRingCommand>();
        s32 ringNum = ring->m_Cursor->m_Num;
        s32 gone = 0;
        for (s32 i = 0; i < ringNum; i++) {
            if (ring->m_ButtonState[i] == 11 || ring->m_ButtonState[i] == 1) {
                gone++;
            }
        }
        if (gone == ringNum && AllButtonsIn(this, COMMAND_LIST_BUTTON_SHOWN)) {
            m_ScrollState = COMMAND_LIST_SCROLL_SETTLED;
        }
    } else {
        updateButtons();
        return;
    }

    // Starts a scroll when the top moved.
    s32 buttonState;
    bool turning;
    f32 to;
    if (num < 6 || !(num >= 7 && num - 6 == top && cursor->m_Top == 0 && cursor->m_Index != 1) &&
                       !(num >= 7 && top == 0 && cursor->m_Top == num - 6 && cursor->m_Index != 5)) {
        if (cursor->m_Top == top + 1) {
            m_ScrollState = 10;
            buttonState = COMMAND_LIST_BUTTON_SCROLL_DOWN;
            to = (f32)cursor->m_Top;
        } else if (cursor->m_Top == top - 1) {
            m_ScrollState = 11;
            buttonState = COMMAND_LIST_BUTTON_SCROLL_UP;
            to = (f32)(top - 1);
        } else {
            updateButtons();
            return;
        }
        m_ScrollFrame = 0;
        m_ScrollFrom = (f32)top;
        turning = true;
    } else if (num - 6 == top) {
        // From the bottom round to the top.
        m_ScrollState = 12;
        m_ScrollFrame = 0;
        m_ScrollFrom = (f32)(num - 6);
        buttonState = COMMAND_LIST_BUTTON_SCROLL_TOP;
        to = 0.0f;
        turning = false;
    } else {
        // From the top round to the bottom.
        m_ScrollState = 13;
        m_ScrollFrame = 0;
        m_ScrollFrom = 0.0f;
        buttonState = COMMAND_LIST_BUTTON_SCROLL_BOTTOM;
        to = (f32)(num - 6);
        turning = false;
    }
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        m_ButtonState[i] = buttonState;
    }
    m_ScrollTo = to;
    for (s32 i = 0; i < COMMAND_LIST_BUTTON_MAX; i++) {
        m_ButtonTimer[i] = 0.0f;
    }
    command->m_RingTurning = turning;
    updateButtons();
}

// The button's select or default pose (channel 1), by whether the cursor is on its entry.
static inline void SetButtonPose(UICommandListButton& button, bool selected) {
    const char* anime;
    if (!button.m_Enable) {
        anime = selected ? "Btn_Sub_DisableSelect" : "Btn_Sub_Disable";
    } else {
        anime = selected ? "Btn_Sub_Select" : "Btn_Sub_Default";
    }
    button.m_Layout->changeAnime(anime, 1, 0, 0.0f);
}

// 0x71007d4a0c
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
                IntplValue(90.0f, 0.0f, 0, (s32)m_ButtonTimer[i], GetStepFrames(), false);
                m_ButtonFlags[i] |= COMMAND_LIST_BUTTON_FLAG_DRAW;
                button.m_Layout->changeAnime("Btn_Sub_In", 2, 0, 0.0f);
                button.m_Layout->changeAnime(button.m_Enable ? "Btn_Sub_Default" : "Btn_Sub_Disable", 1, 0, 0.0f);
                button.m_Layout->show();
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
            SetButtonPose(button, i + (s32)m_Scroll == cursor->m_Index);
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
                s32 extra = cursor->m_Num - 6;
                if (extra < 0) {
                    extra = cursor->m_Num - 5;
                }
                frames = (extra >> 1) + 12;
            }
            m_ButtonTimer[i] += pouch::g_PouchData->fieldTimeStep;
            m_ButtonFlags[i] |= COMMAND_LIST_BUTTON_FLAG_DRAW;
            m_Scroll = IntplValue(m_ScrollFrom, m_ScrollTo, 4, (s32)m_ButtonTimer[i], frames, false);
            if (!button.m_Enable) {
                button.m_Layout->changeAnime("Btn_Sub_Disable", 1, 0, 0.0f);
            } else {
                button.m_Layout->changeAnime(i + (s32)m_Scroll == cursor->m_Index ? "Btn_Sub_Select" : "Btn_Sub_Default",
                                             1, 0, 0.0f);
            }
            if ((f32)frames < m_ButtonTimer[i]) {
                m_ButtonState[i] = COMMAND_LIST_BUTTON_SHOWN;
                m_ButtonTimer[i] = 0.0f;
            }
            break;
        }
        }
    }
}

// 0x71007d4eec
UIEnemyName::UIEnemyName(Manager* manager) : UIBase(manager) {
    m_Layout = nullptr;
    m_Button = nullptr;
    std::memset(m_SkillText, 0, sizeof(m_SkillText));
    std::memset(m_PointText, 0, sizeof(m_PointText));
    for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
        Name& name = m_Names[i];
        name.m_Layer = nullptr;
        // TODO: the position (0x10) and scale (0x20, 1) in Name::pad_8 are cleared too.
        name.m_Name = nullptr;
        name.m_Count = 0;
        name.m_IsEnemy = true;
        std::memset(name.m_Text, 0, sizeof(name.m_Text));
    }
    for (s32 i = 0; i < ENEMY_NAME_MAX; i++) {
        // TODO: and each cursor's position and scale (Cursor::pad_8).
        m_Cursors[i].m_Layer = nullptr;
    }
    m_FirstSelect = false;
    m_State = ENEMY_NAME_STATE_NONE;
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
