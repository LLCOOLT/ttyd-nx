// ui::hud::UseItem, the window that asks whether to use an item (unit ui/hud/use_item,
// 0x71009b2ff8).

#include "ui/hud/items.h"

#include <cstring>
#include <map>
#include <string>

#include "math/vector.h"
#include "pouch/pouch.h"
#include "ui/manager.h"
#include "ui/ui.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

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
UseItem::~UseItem() {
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

// 0x71009b3838
void UseItem::open(bool fromMenu) {
    m_PartyCount = 0;
    m_FromMenu = fromMenu;
    pouch::PouchData* pouch = pouch::g_PouchData;
    for (s32 i = 1; i < pouch::PARTY_COUNT; i++) {
        if (pouch->party[i].joined && !pouch->party[i].away) {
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

// 0x71009b3d08
void UseItem::update() {
    if (!prepare()) {
        // TODO: the frame's layer updates below.
        return;
    }
    switch (m_Busy) {
    case USE_ITEM_OPEN:
        // TODO (0x71009b3d60-0x71009b4070): the window comes in ("Wdw_Common_In",
        // "Wdw_Select_UseItem_Gain"), its list is sized to m_PartyCount, Mario's slot "Lct_MAR"
        // shows "name_mario" and his HP and FP ("Hp_Pinch"/"Fp_Pinch" at 5 and below), and each
        // joined partner of the table at 0x7100f0e940 gets a slot (setPartyStatus); the cursor
        // slot plays "Select".
        break;
    case 2:
        // TODO: waits for the window's animation.
        break;
    case 3:
        // TODO (0x71009b4100-0x71009b4ff0): the cursor moves over the slots ("Default"/"Select",
        // SE_SYS_Cursor or SE_SYS_Menu_Cursor_S from the menu); deciding uses the item on the
        // slot's member ("Hp_Change"/"Fp_Change" on the gain, "Push", SE_SYS_Decide_Middle or
        // SE_SYS_Menu_Item_Decide_Use), cancelling plays SE_SYS_Cancel or
        // SE_SYS_Menu_Item_Cancel; the cursor's model follows the slot ("Lct_C_" + slot).
        break;
    case 4:
        // TODO: waits for the gain's animations, then closes.
        break;
    case USE_ITEM_CLOSE:
        m_Window.playAnim("Wdw_Common_Out", 0, false, false, false);
        // TODO: the rest of the close.
        break;
    case 6:
        // TODO: hides the window once its animation ended.
        break;
    default:
        break;
    }
    // TODO (0x71009b4f80-0x71009b5868): the layers' frame (Layer::update) and the slots' statuses
    // refreshed while the window is open.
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
static std::string SlotLocator(s32 slot) {
    if (slot == 0) {
        return "Lct_MAR";
    }
    return "Lct_Party" + std::to_string(slot);
}

}  // namespace hud
}  // namespace ui
