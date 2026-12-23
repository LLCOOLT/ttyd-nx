// ui::hud::UseItem, the window that asks whether to use an item (unit ui/hud/use_item).

#include "ui/hud/items.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <string>

#include "fake.h"
#include "math/vector.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "ui/manager.h"
#include "ui/ui.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/data.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/res.h"

namespace ui {
namespace hud {

/** UseItem::m_Busy: opening, and closing. */
const s32 USE_ITEM_OPEN = 1;
const s32 USE_ITEM_CLOSE = 5;

UseItem::UseItem(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("UseItem");
    m_Layer.setup("Wdw_Select_UseItem", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Layer.setOnLoaded([this] { m_Layer.hideOutOfLine(); });
    m_Pos = math::Vec3(440.0f, 90.0f, 200.0f)._v;
    m_Window.setup("Wdw_Common", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Window.attach("Lct_IO", &m_Layer);
    m_Window.setOnLoaded([this] {
        if (m_Window.m_Model != nullptr) {
            m_Window.m_Model->m_Translate = m_Pos + m_WindowOffset._v;
        }
        m_Window.playAnim("Wdw_Common_Out", 0, false, false, false);
        m_Window.setAnimEnd(0);
    });
    m_Cursor.setup("Cursor_Finger", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Cursor.setOnLoaded([this] {
        m_Cursor.playAnim("Cursor_Finger1_Loop", 0, false, false, false);
        m_Cursor.hideOutOfLine();
    });
}

// FAKE: noinline keeps the deleting destructor calling this one, as in the original.
__attribute__((noinline)) UseItem::~UseItem() {
    m_Layer.finalize();
    m_Window.finalize();
    m_Cursor.finalize();
    g_SceneNodes->removeNode(m_Node);
}

/** Has the window close in the next frame. */
void UseItem::close() { m_Busy = USE_ITEM_CLOSE; }

/** Whether the three layouts have been built. */
bool UseItem::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.m_Parts.empty() && !m_Window.m_Parts.empty() && !m_Cursor.m_Parts.empty()) {
        m_Prepared = true;
        return true;
    }
    return false;
}

/** Whether the partner has joined Mario and is not away at the moment. */
static bool InParty(const pouch::PouchParty& member) { return member.joined && !member.away; }

/** Opens the window for the item to use. The pause menu passes true. */
void UseItem::open(bool fromMenu) {
    m_PartyCount = 0;
    m_FromMenu = fromMenu;
    pouch::PouchData* pouch = pouch::g_PouchData;
    for (s32 i = 1; i < pouch::PARTY_COUNT; i++) {
        if (InParty(pouch->party[i])) {
            m_PartyCount++;
        }
    }
    m_Busy = USE_ITEM_OPEN;
}

/** The full-body picture of the party member `party`. */
static const char* FullbodyTexture(s32 party) {
    const char* tex = "Fullbody_KURS";
    switch (party) {
    case 2:
        tex = "Fullbody_NOKT";
        break;
    case 3:
        tex = "Fullbody_BOMB";
        break;
    case pouch::PARTY_YOSHI: {
        // The Yoshi's picture follows its colour.
        u32 color = pouch::g_PouchData->party[pouch::PARTY_YOSHI].color - 1;
        switch (static_cast<s8>(color)) {
        case 0:
            tex = "Fullbody_YOSB02";
            break;
        case 1:
            tex = "Fullbody_YOSB03";
            break;
        case 2:
            tex = "Fullbody_YOSB04";
            break;
        case 3:
            tex = "Fullbody_YOSB05";
            break;
        case 4:
            tex = "Fullbody_YOSB06";
            break;
        case 5:
            tex = "Fullbody_YOSB07";
            break;
        case 6:
        default:
            tex = "Fullbody_YOSB01";
            break;
        }
        break;
    }
    case 5:
        tex = "Fullbody_CLDA";
        break;
    case 6:
        tex = "Fullbody_VVA";
        break;
    case 7:
        tex = "Fullbody_TYUR";
        break;
    }
    return tex;
}

/** Shows the name and HP of partner `party` (null: none) on slot `slot`. */
void UseItem::setPartyStatus(s32 slot, const UseItemParty* party) {
    std::string lct = "Lct_Party" + std::to_string(slot);
    if (party == nullptr) {
        m_Layer.setPartText(lct.c_str(), "Txt_", nullptr);
        m_Layer.setPartText(lct.c_str(), "Txt_Hp_Num1", nullptr);
        m_Layer.setPartText(lct.c_str(), "Txt_Hp_Num2", nullptr);
    } else {
        const pouch::PouchParty& member = pouch::g_PouchData->party[party->party];
        s32 hp = member.hp;
        s32 maxHp = member.maxHp;
        m_Layer.setText(lct.c_str(), "Txt_", "Wdw_Select_UseItem_01", party->name, nullptr, nullptr, nullptr);
        m_Layer.setPartText(lct.c_str(), "Txt_Hp_Num1", "Wdw_Select_UseItem_05", hp, 0, 0, 0);
        m_Layer.setPartText(lct.c_str(), "Txt_Hp_Num2", "Wdw_Select_UseItem_05", maxHp, 0, 0, 0);
        playSlotAnim(slot, hp < maxHp && hp <= 5 ? "Hp_Pinch" : "Hp_Default", 1, false);
        const char* texture = FullbodyTexture(party->party);
        const char* lctName = lct.c_str();
        for (std::map<gfx::lct::Locator*, BindModel*>::iterator it = m_Layer.m_PartModels.begin();
             it != m_Layer.m_PartModels.end(); ++it) {
            if (std::strcmp(lctName, it->first->m_Name) == 0) {
                if (it->second != nullptr) {
                    ui::g_Manager->setIconTexture(it->second->m_Obj->getG3dModel(), "Cmn_Dummy_AM", texture);
                }
                break;
            }
        }
    }
}

std::string SlotLocator(s32 slot);


/** wld::fld::data::GetItemData, which main inlines here. */
// FAKE: always_inline; plain inline keeps it out of line.
__attribute__((always_inline)) static inline const wld::fld::item::ItemData* UseItemData(s32 index) {
    const wld::fld::item::ItemData* table = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    return table != nullptr ? &table[index] : nullptr;
}

/**
 * Non-static helpers: ThinLTO internalizes and inlines them after per-unit TailCallElim runs, keeping the
 * closing m_Cursor.update a tail call.
 */
void UseItemUpdateOpen(UseItem* self, const UseItemParty* parties) {
    auto& cursor = self->m_CursorRow;
    auto& timer = self->m_Timer;
    cursor = 0;
    timer = 0;
    self->m_Window.show();
    self->m_Window.playAnim("Wdw_Common_In", 0, false, false, false);
    self->m_Layer.show();
    self->m_Layer.playAnim("Wdw_Select_UseItem_Gain", 0, false, false, false);
    self->m_Layer.setAnimFrame(0, static_cast<f32>(self->m_PartyCount));
    self->m_Layer.setAnimSpeed(0, 0.0f);

    self->m_Layer.playPartAnim("Lct_MAR", "Btn_Select_UseItemMAR_Default", 0, false, false, false);
    self->m_Layer.setText("Lct_MAR", "Txt_", "Wdw_Select_UseItem_01", "name_mario", nullptr, nullptr, nullptr);
    pouch::PouchData* pouch = pouch::g_PouchData;
    s16 hp = pouch->hp;
    s16 maxHp = pouch->maxHp;
    s16 fp = pouch->fp;
    s16 maxFp = pouch->maxFp;
    self->m_Layer.setPartText("Lct_MAR", "Txt_Hp_Num1", "Wdw_Select_UseItem_05", hp, 0, 0, 0);
    self->m_Layer.setPartText("Lct_MAR", "Txt_Hp_Num2", "Wdw_Select_UseItem_05", maxHp, 0, 0, 0);
    self->m_Layer.setPartText("Lct_MAR", "Txt_Fp_Num1", "Wdw_Select_UseItem_05", fp, 0, 0, 0);
    self->m_Layer.setPartText("Lct_MAR", "Txt_Fp_Num2", "Wdw_Select_UseItem_05", maxFp, 0, 0, 0);
    self->playSlotAnim(0, hp < maxHp && hp < 6 ? "Hp_Pinch" : "Hp_Default", 1, false);
    self->playSlotAnim(0, fp < maxFp && fp < 6 ? "Fp_Pinch" : "Fp_Default", 3, false);
    for (std::map<gfx::lct::Locator*, BindModel*>::iterator it = self->m_Layer.m_PartModels.begin();
         it != self->m_Layer.m_PartModels.end(); ++it) {
        if (std::strcmp("Lct_MAR", it->first->m_Name) == 0) {
            if (it->second != nullptr) {
                g_Manager->setIconTexture(it->second->m_Obj->getG3dModel(), "Cmn_Dummy_AM", "Fullbody_MAR");
            }
            break;
        }
    }

    for (s32 i = 0; i < 7; i++) {
        std::string lct = "Lct_Party" + std::to_string(i + 1);
        self->m_Layer.playPartAnim(lct.c_str(), "Btn_Select_UseItem_Default", 0, false, false, false);
        self->m_Layer.setText(lct.c_str(), "Txt_", "Wdw_Select_UseItem_01", parties[i].name, nullptr, nullptr,
                              nullptr);
    }

    if (self->m_PartyCount > 0) {
        // The partner following Mario comes first, then the others in table order.
        s32 following = pouch::g_PouchData->followingParty;
        s32 found = -1;
        for (s32 i = 0; i < 7; i++) {
            if (parties[i].party == following) {
                found = i;
                break;
            }
        }
        if (found >= 0) {
            self->setPartyStatus(1, &parties[found]);
        }
        s32 slot = 2;
        for (s32 i = 0; i < 7; i++) {
            if (parties[i].party != following) {
                self->setPartyStatus(slot++, &parties[i]);
            }
        }
    }
    if (cursor >= 0) {
        self->playSlotAnim(cursor, "Select", 0, false);
    }
    self->m_Busy = 2;
}

/** The sound of the finger's move. */
static inline void PlaySlotSound(UseItem* self) {
    snd::se::Play("", self->m_FromMenu ? "SE_SYS_Menu_Cursor_S" : "SE_SYS_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
}

/** Moves the finger from slot `prev` to slot `next`: the two slots' animations and the sound. */
static inline void MoveSlot(UseItem* self, s32 prev, s32 next) {
    if (prev != next) {
        if (prev >= 0) {
            self->playSlotAnim(prev, "Default", 0, false);
        }
        if (next >= 0) {
            self->playSlotAnim(next, "Select", 0, false);
        }
        PlaySlotSound(self);
    }
}

/**
 * Handles the buttons while the player picks who gets the item: B cancels, A uses it on the chosen one, up
 * and down move the cursor.
 */
void UseItemUpdateSelect(UseItem* self, const UseItemParty* parties) {
    auto& cursor = self->m_CursorRow;
    auto& timer = self->m_Timer;
    auto& cursorPos = self->m_CursorPos;

    const hid::Manager* pad = hid::g_Manager;
    u32 trigger = pad->m_PadTrigger;
    if (trigger & hid::PAD_B) {
        snd::se::Play("", self->m_FromMenu ? "SE_SYS_Menu_Item_Cancel" : "SE_SYS_Cancel", snd::Fade(0.0f), 0.0f,
                      1.0f);
        self->m_Item = 0;
        self->m_Busy = 0;
        self->m_Result = 2;
    } else {
        // FAKE: main has the address of g_PouchData in a register from here on.
        FAKE_USE_VOLATILE(&pouch::g_PouchData);
        if (trigger & hid::PAD_A) {
            snd::se::Play("", self->m_FromMenu ? "SE_SYS_Menu_Item_Decide_Use" : "SE_SYS_Decide_Middle",
                          snd::Fade(0.0f), 0.0f, 1.0f);
            pouch::PouchData* pouch = pouch::g_PouchData;
            s32 following = pouch->followingParty;
            u32 slotCount = 0;
            for (s32 i = 0; i < 7; i++) {
                if (following == parties[i].party) {
                    self->m_PartySlots[slotCount++] = &parties[i];
                }
            }
            for (s32 i = 0; i < 7; i++) {
                if (following != parties[i].party && InParty(pouch->party[parties[i].party])) {
                    self->m_PartySlots[slotCount++] = &parties[i];
                }
            }

            s16 hp;
            s16 maxHp;
            bool hpLow;
            s32 slot = cursor - 1;
            if (cursor <= 0) {
                u16 beforeHp = pouch->hp;
                const wld::fld::item::ItemData* item = UseItemData(self->m_Item);
                s16 oldHp = pouch->hp;
                s16 limit = pouch->maxHp;
                s32 gained = item->hpGain + beforeHp;
                // FAKE: keeps the sum 32 bits wide, with the gain as its first operand.
                FAKE_VALUE(gained);
                s16 newHp = std::min<s16>(gained, limit);
                pouch->hp = newHp;
                if (oldHp > 0 && newHp <= 0) {
                    if (pouch->gameoverNoCheck) {
                        pouch->gameoverIsLeft = false;
                    } else if (wld::fld::player::g_Manager != nullptr &&
                               wld::fld::player::g_Manager->find("mario") != nullptr) {
                        pouch->gameoverIsLeft =
                            wld::fld::player::g_Manager->find("mario")->m_Direction.isLeft();
                    } else {
                        pouch->gameoverIsLeft = false;
                    }
                }
                pouch::PouchData* data = pouch::g_PouchData;
                s16 oldFp = data->fp;
                s32 newFp = UseItemData(self->m_Item)->fpGain + oldFp;
                if (static_cast<s16>(newFp) > data->maxFp) {
                    newFp = data->maxFp;
                }
                data->fp = newFp;
                data = pouch::g_PouchData;
                s32 ap = data->ap + UseItemData(self->m_Item)->spGain;
                if (static_cast<s16>(ap) < 0) {
                    ap = 0;
                }
                data->ap = std::min<s16>(ap, data->maxAp);
                hp = pouch::g_PouchData->hp;
                maxHp = pouch::g_PouchData->maxHp;
                hpLow = hp < maxHp;
            } else {
                s32 member = self->m_PartySlots[slot]->party;
                pouch::PouchParty& party = pouch->party[member];
                s16 oldHp = party.hp;
                s32 newHp = UseItemData(self->m_Item)->hpGain + oldHp;
                if (static_cast<s16>(newHp) > party.maxHp) {
                    newHp = party.maxHp;
                }
                party.hp = newHp;
                pouch::PouchData* data = pouch::g_PouchData;
                s16 oldFp = data->fp;
                s32 newFp = UseItemData(self->m_Item)->fpGain + oldFp;
                if (static_cast<s16>(newFp) > data->maxFp) {
                    newFp = data->maxFp;
                }
                data->fp = newFp;
                data = pouch::g_PouchData;
                s32 ap = data->ap + UseItemData(self->m_Item)->spGain;
                if (static_cast<s16>(ap) < 0) {
                    ap = 0;
                }
                data->ap = std::min<s16>(ap, data->maxAp);
                hp = pouch::g_PouchData->party[member].hp;
                maxHp = pouch::g_PouchData->party[member].maxHp;
                hpLow = hp < maxHp;
            }
            s16 fp = pouch::g_PouchData->fp;
            s16 maxFp = pouch::g_PouchData->maxFp;
            bool fpPinch = fp < maxFp && fp < 6;
            if (UseItemData(self->m_Item)->hpGain != 0) {
                const char* anim = ((hp < 6) && hpLow) ? "Hp_Pinch" : "Hp_Default";
                self->playSlotAnim(cursor, anim, 1, false);
                self->playSlotAnim(cursor, "Hp_Change", 2, true);
            }
            if (UseItemData(self->m_Item)->fpGain != 0) {
                self->playSlotAnim(0, fpPinch ? "Fp_Pinch" : "Fp_Default", 3, false);
                self->playSlotAnim(0, "Fp_Change", 4, true);
            }
            timer = 0;
            self->m_Busy = 4;
            self->m_Result = 1;
            snd::se::Play("", UseItemData(self->m_Item)->useSE,
                          snd::Fade(0.0f), 0.0f, 1.0f);
            self->playSlotAnim(cursor, "Push", 0, false);
        } else {
            u32 repeat = pad->m_PadRepeat;
            // FAKE: main reads the repeated keys before it sets the mask up, and masks with `and` and `cbz`:
            // FAKE_VALUE keeps the masked values in registers (also below).
            u32 upMask = 0x88000;
            FAKE_VALUE2(upMask, repeat);
            u32 repUp = repeat & upMask;
            FAKE_VALUE(repUp);
            if (repUp != 0) {
                s32 prev = cursor;
                s32 next = prev - 1;
                cursor = next;
                if (prev <= 0) {
                    next = self->m_PartyCount;
                    // FAKE: an empty asm hides `trigger` from the optimiser.
                    FAKE_VALUE(trigger);
                    u32 trigUp = trigger & upMask;
                    FAKE_VALUE(trigUp);
                    cursor = next;
                    if (trigUp == 0 && next > prev) {
                        // FAKE: keeps the store of `prev` from becoming a select.
                        FAKE_BARRIER();
                        next = prev;
                        cursor = next;
                    }
                }
                MoveSlot(self, prev, next);
            } else {
                u32 repDown = repeat & (hid::PAD_DOWN | hid::PAD_LS_DOWN);
                // FAKE: an empty asm hides `repDown` from the optimiser.
                FAKE_VALUE(repDown);
                if (repDown != 0) {
                    u32 trigDown = trigger & (hid::PAD_DOWN | hid::PAD_LS_DOWN);
                    s32 prev = cursor;
                    s32 next = prev >= self->m_PartyCount ? 0 : prev + 1;
                    if (trigDown == 0 && next < prev) {
                        next = prev;
                    }
                    cursor = next;
                    MoveSlot(self, prev, next);
                } else if (self->m_FromMenu) {
                    u32 btn = pouch::g_PouchData->buttonTrigger;
                    // FAKE: keeps the 32-bit load (not a byte).
                    FAKE_VALUE(btn);
                    if (btn & 1) {
                        self->m_Result = 3;
                        self->m_Item = 0;
                        self->close();
                    }
                }
            }
        }
    }

    // The finger points at the selected slot.
    std::string lct = "Lct_MAR";
    if (cursor > 0) {
        lct = "Lct_Party" + std::to_string(cursor);
    }
    math::Vec3 pos = self->m_Layer.getLocatorPos(lct.c_str(), "Lct_C_");
    cursorPos.x = pos.get_x();
    cursorPos.y = pos.get_y();
    if (self->m_Cursor.m_Model != nullptr) {
        self->m_Cursor.m_Model->m_Translate = pos._v;
    }
    self->m_Cursor.show();
}

/** Waits until the changed HP and FP numbers have played their animations, then lets the window go on. */
void UseItemUpdateWaitChange(UseItem* self) {
    bool ended = true;
    for (s32 i = 0; i < 7; i++) {
        if (!self->m_Layer.isPartAnimEnd(SlotLocator(i).c_str(), 2)) {
            ended = false;
            break;
        }
        if (i == 0 && !self->m_Layer.isPartAnimEnd(std::string("Lct_MAR").c_str(), 4)) {
            ended = false;
            break;
        }
    }
    if (ended) {
        self->m_Busy = 0;
    }
}

/** Lists who can get the item, the following partner first, and makes the numbers of the chosen one blink. */
void UseItemUpdateBlink(UseItem* self, const UseItemParty* parties) {
    auto& cursor = self->m_CursorRow;
    auto& timer = self->m_Timer;
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 following = pouch->followingParty;
    u32 slotCount = 0;
    for (s32 i = 0; i < 7; i++) {
        if (following == parties[i].party) {
            self->m_PartySlots[slotCount++] = &parties[i];
        }
    }
    for (s32 i = 0; i < 7; i++) {
        if (following != parties[i].party && InParty(pouch->party[parties[i].party])) {
            self->m_PartySlots[slotCount++] = &parties[i];
        }
    }

    // The selected slot's numbers blink.
    for (s32 i = 0; i <= self->m_PartyCount; i++) {
        s32 mod = timer % 10;
        s32 cur = cursor;
        if (i == 0) {
            if (mod >= 6 && cur == 0) {
            } else if (UseItemData(self->m_Item)->fpGain != 0 && timer % 10 >= 6) {
                std::string lct = "Lct_MAR";
                self->m_Layer.setPartText(lct.c_str(), "Txt_Hp_Num1", "Wdw_Select_UseItem_05", pouch::g_PouchData->hp,
                                          0, 0, 0);
                self->m_Layer.setPartText(lct.c_str(), "Txt_Hp_Num2", "Wdw_Select_UseItem_05",
                                          pouch::g_PouchData->maxHp, 0, 0, 0);
                self->m_Layer.setPartText(lct.c_str(), "Txt_Fp_Num1", nullptr);
                self->m_Layer.setPartText(lct.c_str(), "Txt_Fp_Num2", nullptr);
            } else {
                std::string lct = "Lct_MAR";
                self->m_Layer.setPartText(lct.c_str(), "Txt_Hp_Num1", "Wdw_Select_UseItem_05", pouch::g_PouchData->hp,
                                          0, 0, 0);
                self->m_Layer.setPartText(lct.c_str(), "Txt_Hp_Num2", "Wdw_Select_UseItem_05",
                                          pouch::g_PouchData->maxHp, 0, 0, 0);
                self->m_Layer.setPartText(lct.c_str(), "Txt_Fp_Num1", "Wdw_Select_UseItem_05", pouch::g_PouchData->fp,
                                          0, 0, 0);
                self->m_Layer.setPartText(lct.c_str(), "Txt_Fp_Num2", "Wdw_Select_UseItem_05",
                                          pouch::g_PouchData->maxFp, 0, 0, 0);
            }
        } else if (mod >= 6 && i == cur) {
            self->setPartyStatus(i, nullptr);
        } else {
            self->setPartyStatus(i, self->m_PartySlots[i - 1]);
        }
    }
}

/** One frame of the window: opening, choosing who uses the item, closing. */
void UseItem::update() {
    const UseItemParty* parties = g_UseItemParties;

    if (prepare()) {
        switch (m_Busy) {
        case USE_ITEM_OPEN:
            UseItemUpdateOpen(this, parties);
            break;
        case 2:
            // Waits for the window to come in.
            if (!m_Window.m_Parts.empty()) {
                gfx::ModelAnim* anim = m_Window.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
                if (anim != nullptr && !anim->isEnd()) {
                    break;
                }
            }
            m_Busy = 3;
            break;
        case 3:
            UseItemUpdateSelect(this, parties);
            break;
        case 4:
            UseItemUpdateWaitChange(this);
            break;
        case USE_ITEM_CLOSE:
            m_Cursor.hideOutOfLine();
            m_Window.playAnim("Wdw_Common_Out", 0, false, false, false);
            m_Busy = 6;
            break;
        case 6:
            // Waits for the window to go out.
            if (!m_Window.m_Parts.empty()) {
                gfx::ModelAnim* anim = m_Window.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
                if (anim != nullptr && !anim->isEnd()) {
                    break;
                }
            }
            m_Layer.hideOutOfLine();
            m_Window.hideOutOfLine();
            m_Busy = 0;
            break;
        }
    }

    if (m_Busy != 0) {
        UseItemUpdateBlink(this, parties);
    }

    m_Window.update();
    m_Cursor.update();
}

std::string SlotLocator(s32 slot);

/** Plays animation `anim` on channel `channel` of slot `slot`'s button. */
void UseItem::playSlotAnim(s32 slot, const char* anim, s32 channel, bool force) {
    std::string lct = SlotLocator(slot);
    std::string name;
    if (slot == 0) {
        name = std::string("Btn_Select_UseItemMAR_") + std::string(anim);
    } else {
        name = std::string("Btn_Select_UseItem_") + std::string(anim);
    }
    m_Layer.playPartAnim(lct.c_str(), name.c_str(), channel, force, false, false);
}

/**
 * The locator of the window's slot `slot`: Mario's, or partner `slot`'s. Not static: main returns the string
 * through x8 with the slot in w0 (a static one becomes fastcc, sret pointer in x0).
 */
// FAKE: noinline.
__attribute__((noinline)) std::string SlotLocator(s32 slot) {
    if (slot == 0) {
        return "Lct_MAR";
    }
    return std::string("Lct_Party") + std::to_string(slot);
}

}  // namespace hud
}  // namespace ui
