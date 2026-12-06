// ui::hud::UseItem, the window that asks whether to use an item (unit ui/hud/use_item,
// 0x71009b2ff8).

#include "ui/hud/items.h"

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

static std::string SlotLocator(s32 slot);

// 0x71009b3d08
void UseItem::update() {
    static const UseItemParty s_Parties[7] = {
        {1, "name_party0", {}},
        {2, "name_party1", {}},
        {5, "name_party4", {}},
        {4, "name_party3_naming", {}},
        {6, "name_party5", {}},
        {3, "name_party2", {}},
        {7, "name_party6", {}},
    };

    if (!prepare()) {
        return;
    }

    auto& cursor = *reinterpret_cast<s32*>(&pad_49c);
    auto& timer = *reinterpret_cast<s32*>(&pad_4a0);
    auto& cursorPos = *reinterpret_cast<math::Vec2*>(&pad_4a8[1]);
    const UseItemParty** partySlots = reinterpret_cast<const UseItemParty**>(pad_4b9 + 0x17);

    auto isBusyAnim = [](Layer& layer) -> bool {
        if (layer.m_Parts.empty()) {
            return false;
        }
        return !layer.isPartAnimEnd(nullptr, 0);
    };

    auto getItemData = [this]() -> const wld::fld::item::ItemData* {
        const wld::fld::item::ItemData* data = static_cast<const wld::fld::item::ItemData*>(
            g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
        return data != nullptr ? &data[m_Item] : nullptr;
    };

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
        playSlotAnim(0, (hp < maxHp && hp < 6) ? "Hp_Pinch" : "Hp_Default", 1, false);
        playSlotAnim(0, (fp < maxFp && fp < 6) ? "Fp_Pinch" : "Fp_Default", 3, false);

        for (std::map<gfx::lct::Locator*, BindModel*>::iterator it = m_Layer.m_PartModels.begin();
             it != m_Layer.m_PartModels.end(); ++it) {
            if (std::strcmp("Lct_MAR", it->first->m_Name) == 0) {
                if (it->second != nullptr) {
                    g_Manager->setIconTexture(it->second->m_Obj->getG3dModel(), "Cmn_Dummy_AM", "Fullbody_MAR");
                }
                break;
            }
        }
        #pragma clang loop unroll(full)
        for (s32 i = 0; i < 7; i++) {
            std::string lct = "Lct_Party" + std::to_string(i + 1);
            m_Layer.playPartAnim(lct.c_str(), "Btn_Select_UseItem_Default", 0, false, false, false);
            m_Layer.setText(lct.c_str(), "Txt_", "Wdw_Select_UseItem_01", s_Parties[i].name, nullptr, nullptr, nullptr);
        }

        if (m_PartyCount > 0) {
            s32 following = pouch->followingParty;
            s32 slot = 1;
            const UseItemParty* firstParty = nullptr;
            #pragma clang loop unroll(full)
            for (s32 i = 0; i < 7; i++) {
                if (s_Parties[i].party == following) {
                    firstParty = &s_Parties[i];
                    break;
                }
            }
            if (firstParty != nullptr) {
                setPartyStatus(slot++, firstParty);
            }
            #pragma clang loop unroll(full)
            for (s32 i = 0; i < 7; i++) {
                if (s_Parties[i].party != following) {
                    setPartyStatus(slot++, &s_Parties[i]);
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
        if (!isBusyAnim(m_Window)) {
            m_Busy = 3;
        }
        break;
    case 3: {
        u32 trigger = hid::g_Manager->m_PadTrigger;
        if (trigger & 0x2) {
            const char* se = m_FromMenu ? "SE_SYS_Menu_Item_Cancel" : "SE_SYS_Cancel";
            snd::se::Play("", se, snd::Fade(0.0f), 0.0f, 1.0f);
            m_Item = 0;
            m_Busy = 0;
            m_Result = 2;
            break;
        }
        pouch::PouchData* pouch = pouch::g_PouchData;
        if (trigger & 0x1) {
            const char* se = m_FromMenu ? "SE_SYS_Menu_Item_Decide_Use" : "SE_SYS_Decide_Middle";
            snd::se::Play("", se, snd::Fade(0.0f), 0.0f, 1.0f);

            s32 following = pouch->followingParty;
            s32 slotCount = 0;
            #pragma clang loop unroll(full)
            for (s32 i = 0; i < 7; i++) {
                if (s_Parties[i].party == following) {
                    partySlots[slotCount++] = &s_Parties[i];
                }
            }
            #pragma clang loop unroll(full)
            for (s32 i = 0; i < 7; i++) {
                s32 p = s_Parties[i].party;
                if (p != following && pouch->party[p].joined && !pouch->party[p].away) {
                    partySlots[slotCount++] = &s_Parties[i];
                }
            }

            const wld::fld::item::ItemData* itemData = getItemData();
            s32 addHp = itemData != nullptr ? itemData->hpGain : 0;
            s32 addFp = itemData != nullptr ? itemData->fpGain : 0;
            s32 addStarFp = itemData != nullptr ? itemData->spGain : 0;

            s16 newHp;
            s16 maxHp;
            if (cursor >= 1) {
                pouch::PouchParty& party = pouch->party[partySlots[cursor - 1]->party];
                s16 prevHp = party.hp;
                maxHp = party.maxHp;
                s32 sum = prevHp + addHp;
                if (sum > maxHp) {
                    sum = maxHp;
                }
                party.hp = static_cast<s16>(sum);
                if (prevHp >= 1 && party.hp <= 0) {
                    if (wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) {
                        // check direction
                        (void)mario->m_Direction.isLeft();
                    }
                }
                newHp = party.hp;
            } else {
                s16 prevHp = pouch->hp;
                maxHp = pouch->maxHp;
                s32 sum = prevHp + addHp;
                if (sum > maxHp) {
                    sum = maxHp;
                }
                pouch->hp = static_cast<s16>(sum);
                newHp = pouch->hp;
            }

            {
                s16 prevFp = pouch->fp;
                s16 maxFp = pouch->maxFp;
                s32 sum = prevFp + addFp;
                if (sum > maxFp) {
                    sum = maxFp;
                }
                pouch->fp = static_cast<s16>(sum);
            }
            {
                s16 prevSp = pouch->ap;
                s16 maxSp = pouch->maxAp;
                s32 sum = prevSp + addStarFp;
                if (sum < 0) {
                    sum = 0;
                }
                if (sum > maxSp) {
                    sum = maxSp;
                }
                pouch->ap = static_cast<s16>(sum);
            }

            s16 curFp = pouch->fp;
            s16 maxFp = pouch->maxFp;
            if (addHp != 0) {
                playSlotAnim(cursor, (newHp < maxHp && newHp < 6) ? "Hp_Pinch" : "Hp_Default", 1, false);
                playSlotAnim(cursor, "Hp_Change", 2, true);
            }
            if (addFp != 0) {
                playSlotAnim(0, (curFp < maxFp && curFp < 6) ? "Fp_Pinch" : "Fp_Default", 3, false);
                playSlotAnim(0, "Fp_Change", 4, true);
            }
            timer = 0;
            m_Busy = 4;
            m_Result = 1;
            const char* useSe = itemData != nullptr ? *reinterpret_cast<const char* const*>(itemData->pad_68) : nullptr;
            if (useSe != nullptr) {
                snd::se::Play("", useSe, snd::Fade(0.0f), 0.0f, 1.0f);
            }
            playSlotAnim(cursor, "Push", 0, false);
        } else {
            u32 repeat = hid::g_Manager->m_PadRepeat;
            s32 prevCursor = cursor;
            if (repeat & 0x88000) {
                cursor--;
                if (cursor < 0) {
                    cursor = m_PartyCount;
                    if (!(trigger & 0x88000) && m_PartyCount > prevCursor) {
                        cursor = prevCursor;
                    }
                }
            } else if (repeat & 0x110000) {
                cursor++;
                if (cursor > m_PartyCount) {
                    cursor = 0;
                    if (!(trigger & 0x110000) && prevCursor > 0) {
                        cursor = prevCursor;
                    }
                }
            } else {
                if (m_FromMenu && (pouch->buttonTrigger & 1)) {
                    m_Result = 3;
                    close();
                }
            }

            if (prevCursor != cursor) {
                if (prevCursor >= 0) {
                    playSlotAnim(prevCursor, "Default", 0, false);
                }
                if (cursor >= 0) {
                    playSlotAnim(cursor, "Select", 0, false);
                }
                const char* se = m_FromMenu ? "SE_SYS_Menu_Cursor_S" : "SE_SYS_Cursor";
                snd::se::Play("", se, snd::Fade(0.0f), 0.0f, 1.0f);
            }
        }

        std::string slotLct = SlotLocator(cursor);
        math::Vec3 pos = m_Layer.getLocatorPos(slotLct.c_str(), "Lct_C_");
        cursorPos.x = pos.get_x();
        cursorPos.y = pos.get_y();
        if (m_Cursor.m_Model != nullptr) {
            m_Cursor.m_Model->m_Translate = pos._v;
        }
        m_Cursor.show();
        break;
    }
    case 4: {
        bool busy = false;
        #pragma clang loop unroll(full)
        for (s32 i = 0; i < 7; i++) {
            std::string lct = SlotLocator(i);
            for (std::map<gfx::lct::Locator*, BindModel*>::iterator it = m_Layer.m_PartModels.begin();
                 it != m_Layer.m_PartModels.end(); ++it) {
                if (std::strcmp(lct.c_str(), it->first->m_Name) == 0 && it->second != nullptr) {
                    if (it->second->m_Obj != nullptr && it->second->m_Obj->m_AnimSet != nullptr) {
                        // check anim playing
                        if (isBusyAnim(m_Layer)) {
                            busy = true;
                        }
                    }
                    break;
                }
            }
        }
        if (!busy) {
            m_Cursor.hide();
            m_Window.playAnim("Wdw_Common_Out", 0, false, false, false);
            m_Busy = 6;
        }
        break;
    }
    case USE_ITEM_CLOSE:
        m_Cursor.hide();
        m_Window.playAnim("Wdw_Common_Out", 0, false, false, false);
        m_Busy = 6;
        break;
    case 6:
        if (!isBusyAnim(m_Window)) {
            m_Layer.hide();
            m_Window.hide();
            m_Busy = 0;
        }
        break;
    }

    if (m_Busy != 0) {
        pouch::PouchData* pouch = pouch::g_PouchData;
        s32 following = pouch->followingParty;
        s32 slotCount = 0;
        #pragma clang loop unroll(full)
        for (s32 i = 0; i < 7; i++) {
            if (s_Parties[i].party == following) {
                partySlots[slotCount++] = &s_Parties[i];
            }
        }
        #pragma clang loop unroll(full)
        for (s32 i = 0; i < 7; i++) {
            s32 p = s_Parties[i].party;
            if (p != following && pouch->party[p].joined && !pouch->party[p].away) {
                partySlots[slotCount++] = &s_Parties[i];
            }
        }

        for (s32 i = 0; i <= m_PartyCount; i++) {
            if (i == 0) {
                if (timer % 10 >= 6 || cursor != 0) {
                    m_Layer.setPartText("Lct_MAR", "Txt_Hp_Num1", "Wdw_Select_UseItem_05", pouch->hp, 0, 0, 0);
                    m_Layer.setPartText("Lct_MAR", "Txt_Hp_Num2", "Wdw_Select_UseItem_05", pouch->maxHp, 0, 0, 0);
                    m_Layer.setPartText("Lct_MAR", "Txt_Fp_Num1", "Wdw_Select_UseItem_05", pouch->fp, 0, 0, 0);
                    m_Layer.setPartText("Lct_MAR", "Txt_Fp_Num2", "Wdw_Select_UseItem_05", pouch->maxFp, 0, 0, 0);
                } else {
                    const wld::fld::item::ItemData* itemData = getItemData();
                    if (itemData != nullptr && itemData->fpGain != 0) {
                        m_Layer.setPartText("Lct_MAR", "Txt_Hp_Num1", "Wdw_Select_UseItem_05", pouch->hp, 0, 0, 0);
                        m_Layer.setPartText("Lct_MAR", "Txt_Hp_Num2", "Wdw_Select_UseItem_05", pouch->maxHp, 0, 0, 0);
                        m_Layer.setPartText("Lct_MAR", "Txt_Fp_Num1", nullptr);
                        m_Layer.setPartText("Lct_MAR", "Txt_Fp_Num2", nullptr);
                    } else {
                        m_Layer.setPartText("Lct_MAR", "Txt_Hp_Num1", "Wdw_Select_UseItem_05", pouch->hp, 0, 0, 0);
                        m_Layer.setPartText("Lct_MAR", "Txt_Hp_Num2", "Wdw_Select_UseItem_05", pouch->maxHp, 0, 0, 0);
                        m_Layer.setPartText("Lct_MAR", "Txt_Fp_Num1", "Wdw_Select_UseItem_05", pouch->fp, 0, 0, 0);
                        m_Layer.setPartText("Lct_MAR", "Txt_Fp_Num2", "Wdw_Select_UseItem_05", pouch->maxFp, 0, 0, 0);
                    }
                }
            } else {
                if (timer % 10 >= 6 && i == cursor) {
                    setPartyStatus(i, nullptr);
                } else {
                    setPartyStatus(i, partySlots[i - 1]);
                }
            }
        }
    }

    m_Window.update();
    m_Cursor.update();
}

static std::string SlotLocator(s32 slot);

// 0x71009b5990
void UseItem::playSlotAnim(s32 slot, const char* anim, s32 channel, bool force) {
    std::string lct = SlotLocator(slot);
    std::string name;
    name = std::string(slot == 0 ? "Btn_Select_UseItemMAR_" : "Btn_Select_UseItem_") + std::string(anim);
    m_Layer.playPartAnim(lct.c_str(), name.c_str(), channel, force, false, false);
}

// The locator of the window's slot `slot`: Mario's, or partner `slot`'s.
// 0x71009b5870
// FAKE: noinline (docs/FAKES.md).
__attribute__((noinline)) static std::string SlotLocator(s32 slot) {
    if (slot == 0) {
        return "Lct_MAR";
    }
    return std::string("Lct_Party") + std::to_string(slot);
}

}  // namespace hud
}  // namespace ui
