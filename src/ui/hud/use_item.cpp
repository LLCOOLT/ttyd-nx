// ui::hud::UseItem, the window that asks whether to use an item (unit ui/hud/use_item,
// 0x71009b2ff8).

#include "ui/hud/items.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <string>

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

// UseItem::m_Busy: opening, and closing.
const s32 USE_ITEM_OPEN = 1;
const s32 USE_ITEM_CLOSE = 5;

UseItem::UseItem(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("UseItem");
    m_Layer.setup("Wdw_Select_UseItem", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Layer.setOnLoaded([this] { m_Layer.hide(); });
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
        m_Cursor.hide();
    });
}

// 0x71009b35f0
// FAKE: noinline keeps the deleting destructor calling this one, as in the original.
__attribute__((noinline)) UseItem::~UseItem() {
    m_Layer.finalize();
    m_Window.finalize();
    m_Cursor.finalize();
    g_SceneNodes->removeNode(m_Node);
}

// 0x71009b37d8
void UseItem::close() { m_Busy = USE_ITEM_CLOSE; }

// 0x71009b37e4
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

static bool InParty(const pouch::PouchParty& member) { return member.joined && !member.away; }

// 0x71009b3838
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

// The full-body picture of the party member `party`.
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

// 0x71009b3928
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


// wld::fld::data::GetItemData, which main inlines here.
// FAKE: always_inline (docs/FAKES.md); plain inline keeps it out of line.
__attribute__((always_inline)) static inline const wld::fld::item::ItemData* UseItemData(s32 index) {
    const wld::fld::item::ItemData* table = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    return table != nullptr ? &table[index] : nullptr;
}

// 0x71009b3d08
void UseItem::update() {
    const UseItemParty* parties = g_UseItemParties;
    auto& cursor = *reinterpret_cast<s32*>(&pad_49c);
    auto& timer = *reinterpret_cast<s32*>(&pad_4a0);
    auto& cursorPos = *reinterpret_cast<math::Vec2*>(&pad_4a8[1]);

    if (prepare()) {
        switch (m_Busy) {
        case USE_ITEM_OPEN: {
            cursor = 0;
            timer = 0;
            m_Window.show();
            m_Window.playAnim("Wdw_Common_In", 0, false, false, false);
            m_Layer.show();
            m_Layer.playAnim("Wdw_Select_UseItem_Gain", 0, false, false, false);
            m_Layer.setAnimFrame(0, static_cast<f32>(m_PartyCount));
            m_Layer.setAnimSpeed(0, 0.0f);

            m_Layer.playPartAnim("Lct_MAR", "Btn_Select_UseItemMAR_Default", 0, false, false, false);
            m_Layer.setText("Lct_MAR", "Txt_", "Wdw_Select_UseItem_01", "name_mario", nullptr, nullptr, nullptr);
            pouch::PouchData* pouch = pouch::g_PouchData;
            s16 hp = pouch->hp;
            s16 maxHp = pouch->maxHp;
            s16 fp = pouch->fp;
            s16 maxFp = pouch->maxFp;
            m_Layer.setPartText("Lct_MAR", "Txt_Hp_Num1", "Wdw_Select_UseItem_05", hp, 0, 0, 0);
            m_Layer.setPartText("Lct_MAR", "Txt_Hp_Num2", "Wdw_Select_UseItem_05", maxHp, 0, 0, 0);
            m_Layer.setPartText("Lct_MAR", "Txt_Fp_Num1", "Wdw_Select_UseItem_05", fp, 0, 0, 0);
            m_Layer.setPartText("Lct_MAR", "Txt_Fp_Num2", "Wdw_Select_UseItem_05", maxFp, 0, 0, 0);
            playSlotAnim(0, hp < maxHp && hp < 6 ? "Hp_Pinch" : "Hp_Default", 1, false);
            playSlotAnim(0, fp < maxFp && fp < 6 ? "Fp_Pinch" : "Fp_Default", 3, false);
            for (std::map<gfx::lct::Locator*, BindModel*>::iterator it = m_Layer.m_PartModels.begin();
                 it != m_Layer.m_PartModels.end(); ++it) {
                if (std::strcmp("Lct_MAR", it->first->m_Name) == 0) {
                    if (it->second != nullptr) {
                        g_Manager->setIconTexture(it->second->m_Obj->getG3dModel(), "Cmn_Dummy_AM", "Fullbody_MAR");
                    }
                    break;
                }
            }

            for (s32 i = 0; i < 7; i++) {
                std::string lct = "Lct_Party" + std::to_string(i + 1);
                m_Layer.playPartAnim(lct.c_str(), "Btn_Select_UseItem_Default", 0, false, false, false);
                m_Layer.setText(lct.c_str(), "Txt_", "Wdw_Select_UseItem_01", parties[i].name, nullptr, nullptr,
                                nullptr);
            }

            if (m_PartyCount > 0) {
                // The partner following Mario comes first, then the others in table order.
                s32 following = pouch::g_PouchData->followingParty;
                for (s32 i = 0; i < 7; i++) {
                    if (parties[i].party == following) {
                        setPartyStatus(1, &parties[i]);
                        break;
                    }
                }
                s32 slot = 2;
                for (s32 i = 0; i < 7; i++) {
                    if (parties[i].party != following) {
                        setPartyStatus(slot++, &parties[i]);
                    }
                }
            }
            if (cursor >= 0) {
                playSlotAnim(cursor, "Select", 0, false);
            }
            m_Busy = 2;
            break;
        }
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
        case 3: {
            // Written as a lambda: inlined, its temporaries (the Fades) get lifetimes and share slots.
            [&] {
                u32 trigger = hid::g_Manager->m_PadTrigger;
                if (trigger & 0x2) {
                    snd::se::Play("", m_FromMenu ? "SE_SYS_Menu_Item_Cancel" : "SE_SYS_Cancel", snd::Fade(0.0f), 0.0f,
                                  1.0f);
                    m_Item = 0;
                    m_Busy = 0;
                    m_Result = 2;
                } else if (trigger & 0x1) {
                    snd::se::Play("", m_FromMenu ? "SE_SYS_Menu_Item_Decide_Use" : "SE_SYS_Decide_Middle",
                                  snd::Fade(0.0f), 0.0f, 1.0f);
                    pouch::PouchData* pouch = pouch::g_PouchData;
                    u32 slotCount = 0;
                    for (s32 i = 0; i < 7; i++) {
                        if (parties[i].party == pouch->followingParty) {
                            m_PartySlots[slotCount++] = &parties[i];
                        }
                    }
                    for (s32 i = 0; i < 7; i++) {
                        s32 p = parties[i].party;
                        if (p != pouch->followingParty && pouch->party[p].joined && !pouch->party[p].away) {
                            m_PartySlots[slotCount++] = &parties[i];
                        }
                    }

                    s16 hp;
                    s16 maxHp;
                    if (cursor - 1 >= 0) {
                        s32 member = m_PartySlots[cursor - 1]->party;
                        pouch::PouchParty& party = pouch->party[member];
                        party.hp = std::min<s16>(party.hp + UseItemData(m_Item)->hpGain, party.maxHp);
                        pouch::PouchData* data = pouch::g_PouchData;
                        data->fp = std::min<s16>(data->fp + UseItemData(m_Item)->fpGain, data->maxFp);
                        data = pouch::g_PouchData;
                        data->ap = std::min<s16>(std::max<s16>(0, data->ap + UseItemData(m_Item)->spGain), data->maxAp);
                        hp = pouch::g_PouchData->party[member].hp;
                        maxHp = pouch::g_PouchData->party[member].maxHp;
                    } else {
                        s16 oldHp = pouch->hp;
                        pouch->hp = std::min<s16>(pouch->hp + UseItemData(m_Item)->hpGain, pouch->maxHp);
                        if (oldHp > 0 && pouch->hp <= 0) {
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
                        data->fp = std::min<s16>(data->fp + UseItemData(m_Item)->fpGain, data->maxFp);
                        data = pouch::g_PouchData;
                        data->ap = std::min<s16>(std::max<s16>(0, data->ap + UseItemData(m_Item)->spGain), data->maxAp);
                        hp = pouch::g_PouchData->hp;
                        maxHp = pouch::g_PouchData->maxHp;
                    }
                    s16 fp = pouch::g_PouchData->fp;
                    s16 maxFp = pouch::g_PouchData->maxFp;
                    if (UseItemData(m_Item)->hpGain != 0) {
                        playSlotAnim(cursor, hp < maxHp && hp < 6 ? "Hp_Pinch" : "Hp_Default", 1, false);
                        playSlotAnim(cursor, "Hp_Change", 2, true);
                    }
                    if (UseItemData(m_Item)->fpGain != 0) {
                        playSlotAnim(0, fp < maxFp && fp < 6 ? "Fp_Pinch" : "Fp_Default", 3, false);
                        playSlotAnim(0, "Fp_Change", 4, true);
                    }
                    timer = 0;
                    m_Busy = 4;
                    m_Result = 1;
                    snd::se::Play("", *reinterpret_cast<const char* const*>(UseItemData(m_Item)->pad_68),
                                  snd::Fade(0.0f), 0.0f, 1.0f);
                    playSlotAnim(cursor, "Push", 0, false);
                } else {
                    u32 repeat = hid::g_Manager->m_PadRepeat;
                    s32 prev = cursor;
                    s32 next = prev;
                    if (repeat & 0x88000) {
                        next = prev - 1;
                        cursor = next;
                        if (next < 0) {
                            next = m_PartyCount;
                            cursor = next;
                            if (!(trigger & 0x88000) && next > prev) {
                                next = prev;
                                cursor = next;
                            }
                        }
                    } else if (repeat & 0x110000) {
                        next = prev >= m_PartyCount ? 0 : prev + 1;
                        if (!(trigger & 0x110000) && next < prev) {
                            next = prev;
                        }
                        cursor = next;
                    } else if (m_FromMenu && (pouch::g_PouchData->buttonTrigger & 1)) {
                        m_Result = 3;
                        m_Item = 0;
                        close();
                    }
                    if (prev != next) {
                        if (prev >= 0) {
                            playSlotAnim(prev, "Default", 0, false);
                        }
                        if (next >= 0) {
                            playSlotAnim(next, "Select", 0, false);
                        }
                        snd::se::Play("", m_FromMenu ? "SE_SYS_Menu_Cursor_S" : "SE_SYS_Cursor", snd::Fade(0.0f), 0.0f,
                                      1.0f);
                    }
                }

                // The finger points at the selected slot.
                std::string lct = "Lct_MAR";
                if (cursor > 0) {
                    lct = "Lct_Party" + std::to_string(cursor);
                }
                math::Vec3 pos = m_Layer.getLocatorPos(lct.c_str(), "Lct_C_");
                cursorPos.x = pos.get_x();
                cursorPos.y = pos.get_y();
                if (m_Cursor.m_Model != nullptr) {
                    m_Cursor.m_Model->m_Translate = pos._v;
                }
                m_Cursor.show();
            }();
            break;
        }
        case 4: {
            // Waits for the slots' HP and FP change animations.
            bool ended = true;
            for (s32 i = 0; i < 7; i++) {
                if (!m_Layer.isPartAnimEnd(SlotLocator(i).c_str(), 2)) {
                    ended = false;
                    break;
                }
                if (i == 0 && !m_Layer.isPartAnimEnd(std::string("Lct_MAR").c_str(), 4)) {
                    ended = false;
                    break;
                }
            }
            if (ended) {
                m_Busy = 0;
            }
            break;
        }
        case USE_ITEM_CLOSE:
            m_Cursor.hide();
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
            m_Layer.hide();
            m_Window.hide();
            m_Busy = 0;
            break;
        }
    }

    if (m_Busy != 0) {
        pouch::PouchData* pouch = pouch::g_PouchData;
        u32 slotCount = 0;
        for (s32 i = 0; i < 7; i++) {
            if (parties[i].party == pouch->followingParty) {
                m_PartySlots[slotCount++] = &parties[i];
            }
        }
        for (s32 i = 0; i < 7; i++) {
            s32 p = parties[i].party;
            if (p != pouch->followingParty && pouch->party[p].joined && !pouch->party[p].away) {
                m_PartySlots[slotCount++] = &parties[i];
            }
        }

        // The selected slot's numbers blink.
        for (s32 i = 0; i <= m_PartyCount; i++) {
            if (i == 0) {
                if (timer % 10 >= 6 && cursor == 0) {
                } else if (UseItemData(m_Item)->fpGain != 0 && timer % 10 >= 6) {
                    std::string lct = "Lct_MAR";
                    m_Layer.setPartText(lct.c_str(), "Txt_Hp_Num1", "Wdw_Select_UseItem_05", pouch::g_PouchData->hp,
                                        0, 0, 0);
                    m_Layer.setPartText(lct.c_str(), "Txt_Hp_Num2", "Wdw_Select_UseItem_05",
                                        pouch::g_PouchData->maxHp, 0, 0, 0);
                    m_Layer.setPartText(lct.c_str(), "Txt_Fp_Num1", nullptr);
                    m_Layer.setPartText(lct.c_str(), "Txt_Fp_Num2", nullptr);
                } else {
                    std::string lct = "Lct_MAR";
                    m_Layer.setPartText(lct.c_str(), "Txt_Hp_Num1", "Wdw_Select_UseItem_05", pouch::g_PouchData->hp,
                                        0, 0, 0);
                    m_Layer.setPartText(lct.c_str(), "Txt_Hp_Num2", "Wdw_Select_UseItem_05",
                                        pouch::g_PouchData->maxHp, 0, 0, 0);
                    m_Layer.setPartText(lct.c_str(), "Txt_Fp_Num1", "Wdw_Select_UseItem_05", pouch::g_PouchData->fp,
                                        0, 0, 0);
                    m_Layer.setPartText(lct.c_str(), "Txt_Fp_Num2", "Wdw_Select_UseItem_05",
                                        pouch::g_PouchData->maxFp, 0, 0, 0);
                }
            } else if (timer % 10 >= 6 && i == cursor) {
                setPartyStatus(i, nullptr);
            } else {
                setPartyStatus(i, m_PartySlots[i - 1]);
            }
        }
    }

    m_Window.update();
    m_Cursor.update();
}

std::string SlotLocator(s32 slot);

// 0x71009b5990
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

// The locator of the window's slot `slot`: Mario's, or partner `slot`'s.
// 0x71009b5870
// Not static: main returns the string through x8 with the slot in w0 (a static one becomes fastcc,
// sret pointer in x0).
// FAKE: noinline (docs/FAKES.md).
__attribute__((noinline)) std::string SlotLocator(s32 slot) {
    if (slot == 0) {
        return "Lct_MAR";
    }
    return std::string("Lct_Party") + std::to_string(slot);
}

}  // namespace hud
}  // namespace ui
