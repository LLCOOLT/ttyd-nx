// The field's item manager (wld::fld::item::Manager) and the item lookups of the field's data.

#include <ctype.h>
#include <string.h>

#include <new>
#include <string>

#include "as/string.h"
#include "dbg/mobj_key.h"
#include "fs/elf_file.h"
#include "pouch/switch.h"
#include "wld/fld/data.h"
#include "wld/fld/item/action.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/manager.h"
#include "wld/manager.h"
#include "wld/res/res.h"

namespace wld {
namespace fld {
namespace item {

// The item type (the index of Manager::getAction) of each item kind, from ITEM_KIND_KEY_NORMAL
// on (0x7100d2b4ec).
// TODO: the values (.rodata 0x7100d2b4ec, 20 words).
extern const s32 s_KindTypes[20];

// The size of the item pool's slots.
const size_t ITEM_SLOT_SIZE = 0x1090;

// 0x7100558de8
void Manager::remove(chr::Chr* chr) {
    m_ChrList.erase(*chr);
    Item* item = chr::DynamicCast<Item>(chr);
    item->~Item();
    m_ItemAlloc.Free(item);
}

// 0x7100558e7c
ItemHandle Manager::entry(const SetupParam* param) {
    // An item whose get flag is already set is not made again.
    if (param->getFlag != nullptr && pouch::g_Switch->getGswf(param->getFlag)) {
        return ItemHandle();
    }
    Item* item = new (m_ItemAlloc.Alloc()) Item(this);
    item->setup(param);
    m_ChrList.push_front(*item);
    return ItemHandle(item);
}

// 0x7100558f9c
Action* Manager::getAction(s32 type) {
    static action::IconAction s_IconAction;
    static action::PouchAction s_PouchAction;
    static action::KeyItemAction s_KeyItemAction;
    switch (type) {
    case 3:
    case 5:
    case 6:
        return &s_PouchAction;
    case 4:
        return &s_KeyItemAction;
    default:
        return &s_IconAction;
    }
}

// 0x71005590a4
void Manager::setUseEvent(const as::string& id) {
    for (UseEvent& event : m_UseEvents) {
        if (event.itemId == id) {
            event.itemId.clear();
            event.funcName.clear();
            return;
        }
    }
}

// 0x71005585ec
void Manager::clearUseEvents() {
    m_UseEvents[0].itemId = as::string("");
    m_UseEvents[0].funcName = as::string("");
    m_UseEvents[1].itemId = as::string("");
    m_UseEvents[1].funcName = as::string("");
}

// 0x71005586f0
std::string MakeDisposGetFlag(const std::string& map, const std::string& name) {
    std::string upper(map);
    for (size_t i = 0; i < map.size(); i++) {
        upper[i] = static_cast<char>(toupper(map[i]));
    }
    return "GSWF_" + upper + "_" + name;
}

// 0x7100558b3c
bool Manager::isDisposGot(const DisposData* dispos) {
    const char* flag = dispos->getFlag;
    if (flag != nullptr) {
        if (strncmp(flag, "GSWF_", 5) == 0) {
            return pouch::g_Switch->getGswf(flag);
        }
        if (strncmp(flag, "LSWF_", 5) == 0) {
            return pouch::g_Switch->getLswf("COURCE", flag);
        }
        return false;
    }
    std::string map(dispos->map);
    std::string name(dispos->name);
    return pouch::g_Switch->getGswf(MakeDisposGetFlag(map, name).c_str());
}

// 0x7100557ac8
void Manager::drawDebugName() {
    if (m_DrawDebugName <= 0) {
        return;
    }
    // TODO: the labels of the items, grouped as chr::Manager::drawDebugName groups them, with
    // the item's state and get flags (2852 bytes; the release build draws nothing).
}

// 0x7100559200
s32 GetCollectState(const ItemData* data) {
    u32 kind = data->kind - 1;
    return kind < 20 ? s_KindTypes[kind] : 0;
}

// 0x7100559230
s32 GetType(const char* id) {
    const ItemData* data = GetData(id);
    if (data == nullptr) {
        return 0;
    }
    u32 kind = data->kind - 1;
    return kind < 20 ? s_KindTypes[kind] : 0;
}

// 0x7100559360
void UseItem(ItemHandle item, const std::string& id) {
    const ItemData* data = GetData(id.c_str());
    (void)data;
    // TODO: the star pieces ("IC_STAR") and Bowser's coins ("ITEM_IMM_COIN_KPA",
    // "ITEM_USE_COIN_KPA") add to their counts; the others start "void
    // player_recovery_item(string, int, int)" of the "player_default" script as the context
    // "<id>_item_recovery" with the item as its owner, passing the HP and FP the item restores
    // (2820 bytes; three copies of the context start for Mario, the partner and both).
}

// 0x7100559e70
std::string GetCollectedFlag(const as::string& id) {
    std::string flag;
    flag.append("SysItem_");
    flag.append(std::string(id.c_str()));
    flag.append("_Collected");
    return flag;
}

// 0x7100559fb0
bool SetCollected(const as::string& id) {
    std::string flag = GetCollectedFlag(id);
    bool collected = pouch::g_Switch->getGswf(flag.c_str());
    pouch::g_Switch->setGswf(flag.c_str(), true);
    return !collected;
}

// 0x710055a070
bool IsCollected(const as::string& id) {
    return pouch::g_Switch->getGswf(GetCollectedFlag(id).c_str());
}

// 0x710055b420
const ItemData* GetData(const char* id) {
    res::ResElf* elf = g_Wld->m_ItemData.getAs<res::ResElf>();
    return elf->m_File->findRecord<ItemData>("wld::fld::data::s_Data", id);
}

}  // namespace item

namespace data {

// 0x710055e160
const ObjData* FindMobjData(const char* id) {
    // The map's own and the common map objects first, then the field's.
    fld::Manager* manager = fld::g_Manager;
    if (manager->m_MapModelElfs[1] != nullptr && manager->m_MapModelElfs[1]->m_File != nullptr) {
        const ObjData* data =
            manager->m_MapModelElfs[1]->m_File->findRecord<ObjData>("wld::fld::data::s_mobjData", id);
        if (data != nullptr) {
            return data;
        }
    }
    if (manager->m_TestMobjElf != nullptr && manager->m_TestMobjElf->m_File != nullptr) {
        const ObjData* data =
            manager->m_TestMobjElf->m_File->findRecord<ObjData>("wld::fld::data::s_mobjData", id);
        if (data != nullptr) {
            return data;
        }
    }
    fs::ElfFile* file = g_Wld->m_MobjData.getAs<res::ResElf>()->m_File;
    if (file == nullptr) {
        return nullptr;
    }
    return file->findRecord<ObjData>("wld::fld::data::s_mobjData", id);
}

// 0x710055e300
const ObjData* FindAobjData(const char* id) {
    fs::ElfFile* file = g_Wld->m_AobjData.getAs<res::ResElf>()->m_File;
    return file->findRecord<ObjData>("wld::fld::data::s_aobjData", id);
}

}  // namespace data
}  // namespace fld
}  // namespace wld

namespace dbg {
namespace mobj {

// 0x7100558890
void CollectedManager::collect(const CollectKey* key) {
    const char* flag = key->flagGroupId;
    if (flag != nullptr) {
        if (strncmp(flag, "GSWF_", 5) == 0) {
            pouch::g_Switch->setGswf(flag, true);
            return;
        }
        if (strncmp(flag, "LSWF_", 5) == 0) {
            pouch::g_Switch->setLswf("COURCE", flag, true);
        }
        return;
    }
    std::string map(key->mapId);
    std::string name(key->disposId);
    pouch::g_Switch->setGswf(wld::fld::item::MakeDisposGetFlag(map, name).c_str(), true);
}

}  // namespace mobj
}  // namespace dbg
