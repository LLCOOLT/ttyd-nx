// The field's item manager (wld::fld::item::Manager) and the item lookups of the field's data.

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <list>
#include <new>
#include <string>

#include "as/context.h"
#include "as/manager.h"
#include "as/string.h"
#include "dbg/draw_manager.h"
#include "dbg/mobj_key.h"
#include "fs/elf_file.h"
#include "gfx/cam/viewproj.h"
#include "gfx/scene_obj.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "wld/fld/data.h"
#include "wld/fld/find_function.h"
#include "wld/fld/item/action.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/lot.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/manager.h"
#include "wld/res/res.h"

namespace wld {
namespace fld {
namespace item {

// 0x7100557784 (misnamed ChrHandle::ChrHandle(const ItemHandle&) in functions.csv)
chr::ChrHandle ItemHandle::toChrHandle() const {
    return chr::ChrHandle(get());
}

Manager::Manager(cam::RoadData* road)
    : chr::Manager(road),
      m_DropItemMax(0x100),
      m_DisposItemMax(0xff),
      m_VanishCount(false),
      m_Unk59(false),
      m_Unk5a(false),
      m_Unk5c(0),
      m_DropDisabled(false),
      m_CommonEventDisabled(false) {
    m_ItemAlloc.Initialize(0x400, 0x20);
}

// 0x7100557830
Manager::~Manager() {
    m_ItemAlloc.Finalize();
}

// The item type (the index of Manager::getAction) of each item kind, from ITEM_KIND_KEY_NORMAL
// on (0x7100d2b4ec).
extern const s32 s_KindTypes[20] = {
    4, 4, 4, 4, 3, 3, 3, 3, 3, 3,
    3, 6, 5, 5, 5, 5, 5, 5, 1, 2,
};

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
    m_ChrList.push_back(*item);
    return ItemHandle(item);
}

// 0x7100558f9c
Action* Manager::getAction(s32 type) {
    static action::IconAction s_IconAction;
    static action::PouchAction s_PouchAction;
    static action::KeyItemAction s_KeyItemAction;
    if (type == 5 || type == 6) {
        return &s_PouchAction;
    }
    if (type == 4) {
        return &s_KeyItemAction;
    }
    if (type == 3) {
        return &s_PouchAction;
    }
    return &s_IconAction;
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
    for (UseEvent& event : m_UseEvents) {
        event = {as::string(""), as::string("")};
    }
}

// 0x71005586f0
std::string MakeDisposGetFlag(const std::string& map, const std::string& name) {
    std::string upper(map);
    std::transform(map.begin(), map.end(), upper.begin(), ::toupper);
    return "GSWF_" + upper + "_$$ITEM_" + name;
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
    return pouch::g_Switch->getGswf(MakeDisposGetFlag(dispos->map, dispos->name).c_str());
}

// FAKE: `used` keeps the table out of RelLookupTableConverter (one use), so it stays absolute 8-byte entries as main.
__attribute__((used)) static const char* const s_ItemStateNames[ITEM_STATE_NUM] = {
    "EntryWait", "WaitOrder",      "Entry",          "Bound",     "EscapeBound", "Fall",
    "Rise",      "WaterFall",      "Wait",           "Reaction",  "AroundReaction",
    "GetAction", "GetQuick",       "NoTouchGetQuick", "Pause",    "Zombie",
    "OutSideControl",
};

// 0x7100557ac8
void Manager::drawDebugName() {
    if (m_DrawDebugName <= 0) {
        return;
    }
    dbg::g_DrawManager->m_Style2D->m_Mode = 0;
    dbg::g_DrawManager->m_Style2D->m_Color = math::Vec4(0.0f, 0.0f, 0.0f, 0.8f);
    std::list<chr::Chr*> chrs = getChrList();
    std::list<std::list<chr::Chr*>> groups;
    for (chr::Chr*& chr : chrs) {
        if (!isDebugDrawRange(math::Vec3(chr->m_Position)) || !isDebugDrawTarget(chr)) {
            continue;
        }
        bool joined = false;
        for (std::list<chr::Chr*>& group : groups) {
            math::Vec3 d = group.front()->m_Position - chr->m_Position;
            if (d.LengthSquared() <= 1.0f) {
                group.push_back(chr);
                joined = true;
                break;
            }
        }
        if (!joined) {
            std::list<chr::Chr*> group;
            group.push_back(chr);
            groups.push_back(group);
        }
    }
    for (std::list<chr::Chr*>& group : groups) {
        {
            // Not a math::Vec3 of its own: main leaves the result uninitialised before the call.
            nn::util::Vector3fType screen;
            math::Vec3 pos = group.front()->m_Position;
            group.front()->m_ModelLoads.m_Model->m_Scene->m_Camera->calcScreenPos(
                static_cast<math::Vec3*>(&screen), pos);
        }
        for (chr::Chr* chr : group) {
            std::string text;
            std::string state = "";
            if (!chr->m_ModelLoads.m_Model->m_Visible) {
                state += "Hide";
            }
            if (chr->isCheckToHitMapLower() && !chr->isDrawn()) {
                if (state != "") {
                    state += ", ";
                }
                state += "Fly";
            }
            if (state != "") {
                state = " - " + state;
            }
            const char* id = chr->getId();
            text = std::string(chr->m_Name) + (id != nullptr ? "  [" + std::string(id) + "]" : "") +
                   state;
            Item* item = static_cast<Item*>(chr);
            if (m_DrawDebugNameState) {
                text += "\n";
                text += "State[";
                text += s_ItemStateNames[static_cast<u32>(item->m_StateManager->m_Current->m_Id)];
                text += "]";
            } else if (item->m_VanishState == 1) {
                std::string vanish;
                if (GetVanishTime(item, vanish)) {
                    text += "\n";
                    text += "Vanish[";
                    text += vanish;
                    text += "]";
                }
            }
            (void)text;
        }
    }
}

// 0x7100559200
s32 GetCollectState(const ItemData* data) {
    switch (data->kind) {
    case ITEM_KIND_KEY_NORMAL:
    case ITEM_KIND_KEY_KEY:
    case ITEM_KIND_KEY_STAGE:
    case ITEM_KIND_KEY_STARSTONE:
        return 4;
    case ITEM_KIND_USE_NORMAL:
    case ITEM_KIND_USE_ATTACK:
    case ITEM_KIND_USE_DEFENCE:
    case ITEM_KIND_USE_SUPPORT:
    case ITEM_KIND_USE_RECOVERY:
    case ITEM_KIND_USE_OTHER:
    case ITEM_KIND_USE_COOK:
        return 3;
    case ITEM_KIND_TRASH:
        return 6;
    case ITEM_KIND_BADGE_JUMP:
    case ITEM_KIND_BADGE_HAMMER:
    case ITEM_KIND_BADGE_COMMAND:
    case ITEM_KIND_BADGE_PARAM:
    case ITEM_KIND_BADGE_STATUS:
    case ITEM_KIND_BADGE_OTHER:
        return 5;
    case ITEM_KIND_IMMEDIATELY:
        return 1;
    case 20:
        return 2;
    default:
        return 0;
    }
}

// 0x7100559230
s32 GetType(const char* id) {
    const ItemData* data = GetData(id);
    if (data == nullptr) {
        return 0;
    }
    return GetCollectState(data);
}

// FAKE: the name is ours and nothing calls it, so the link drops it. Main places
// std::operator+(const char*, const as::basic_string&) between GetType and UseItem and
// append(const char*, size_t) at the end of this unit, so a function here built a flag name from an
// as::string; the suffix gives append a second user, which keeps it out of line (docs/FAKES.md).
as::string MakeCollectedFlag(const as::string& id) { return "SysItem_" + id + "_Collected"; }

// FAKE: the body of as::Manager::findScript, which main inlines into UseItem, as in party.cpp.
static inline as::ScriptHandle FindScript(as::Manager* manager, const char* name) {
    if (name != nullptr && name[0] != '\0') {
        manager->m_ScriptMutex.Lock();
        for (as::Script* script = manager->m_Scripts; script != nullptr; script = script->m_Next) {
            if (script->m_BuildState >= 0 && strcmp(script->m_Name, name) == 0) {
                manager->m_ScriptMutex.Unlock();
                return as::ScriptHandle(script);
            }
        }
        manager->m_ScriptMutex.Unlock();
    }
    return as::ScriptHandle();
}

// FAKE: UseItem's argument setters. The string goes by value so the temporary gets no lifetime
// markers and keeps a stack slot of its own in each branch, as in main; the int form keeps main's
// load order (docs/FAKES.md).
static inline void SetArgString(as::Context* context, u32 index, as::string value) {
    context->m_ScriptContext->SetArgObject(index, &value);
}

// FAKE: the name buffer in its own scope, so it is dead before the context runs and shares its
// stack slot with executeContext's std::function, as in main (docs/FAKES.md).
static inline as::string MakeContextName(const std::string& prefix, const char* suffix) {
    char name[256];
    sprintf(name, "%s_%s", prefix.c_str(), suffix);
    return as::string(name);
}

static inline void SetArgDWord(as::Context* context, u32 index, u32 value) {
    context->m_ScriptContext->SetArgDWord(index, value);
}

// 0x7100559360
void UseItem(ItemHandle item, const std::string& id) {
    const ItemData* data = GetData(id.c_str());
    if (strcmp(data->id, "IC_STAR") == 0) {
        player::GetMario()->m_StarRequest = true;
        return;
    }
    if (strcmp(data->id, "ITEM_IMM_COIN_KPA") == 0 || strcmp(data->id, "ITEM_USE_COIN_KPA") == 0) {
        return;
    }
    if (data->hpGain != 0) {
        static s32 s_HpCount = 0;
        s32 count = ++s_HpCount;
        std::string prefix = std::string("item") + std::to_string(count).c_str();
        as::ScriptHandle script = FindScript(as::g_Manager, "player_default");
        as::ContextHandle ctx =
            as::g_Manager->createNamedContext(MakeContextName(prefix, "item_recovery").c_str(), script,
                                              "void player_recovery_item(string, int, int)", 0, 0x40, 2);
        ctx->m_Item = item;
        SetArgString(ctx.get(), 0, as::string(id.c_str()));
        SetArgDWord(ctx.operator->(), 1, 0);
        SetArgDWord(ctx.operator->(), 2, data->hpGain);
        as::g_Manager->executeContext(ctx);
        return;
    }
    if (data->fpGain != 0) {
        static s32 s_FpCount = 0;
        s32 count = ++s_FpCount;
        std::string prefix = std::string("item") + std::to_string(count).c_str();
        as::ScriptHandle script = FindScript(as::g_Manager, "player_default");
        as::ContextHandle ctx =
            as::g_Manager->createNamedContext(MakeContextName(prefix, "item_recovery").c_str(), script,
                                              "void player_recovery_item(string, int, int)", 0, 0x40, 2);
        ctx->m_Item = item;
        SetArgString(ctx.get(), 0, as::string(id.c_str()));
        SetArgDWord(ctx.operator->(), 1, 0);
        SetArgDWord(ctx.operator->(), 2, data->fpGain);
        as::g_Manager->executeContext(ctx);
        return;
    }
    if (data->spGain != 0) {
        static s32 s_SpCount = 0;
        s32 count = ++s_SpCount;
        std::string prefix = std::string("item") + std::to_string(count).c_str();
        as::ScriptHandle script = FindScript(as::g_Manager, "player_default");
        as::ContextHandle ctx =
            as::g_Manager->createNamedContext(MakeContextName(prefix, "item_recovery").c_str(), script,
                                              "void player_recovery_item(string, int, int)", 0, 0x40, 2);
        ctx->m_Item = item;
        SetArgString(ctx.get(), 0, as::string(id.c_str()));
        SetArgDWord(ctx.operator->(), 1, 0);
        SetArgDWord(ctx.operator->(), 2, data->spGain);
        as::g_Manager->executeContext(ctx);
        return;
    }
    pouch::PouchData* pouch = pouch::g_PouchData;
    if (pouch->coin == pouch::COIN_MAX) {
        pouch::g_CoinOverflow = true;
    }
    pouch->coin = std::min<s16>(std::max<s16>(pouch->coin + 1, 0), pouch::COIN_MAX);
}

// 0x7100559e70
std::string GetCollectedFlag(const as::string& id) {
    std::string flag("");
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
    std::string flag = GetCollectedFlag(id);
    return pouch::g_Switch->getGswf(flag.c_str());
}

// 0x710055b420
const ItemData* GetData(const char* id) {
    res::ResElf* elf = g_Wld->m_ItemData.getAs<res::ResElf>();
    return elf->m_File->findRecord<ItemData>("wld::fld::data::s_Data", id);
}

const ItemLotData::Entry* PickLotEntry(const ItemLotData* lot, s32 index, u32 weight) {
    // The counts are compared as signed numbers.
    if (static_cast<s32>(lot->totalWeight) < 1) {
        if (lot->fixedNum <= index) {
            return nullptr;
        }
        if (index < 0) {
            return nullptr;
        }
        return &lot->entries[index];
    }
    for (s32 i = 0; i < static_cast<s32>(lot->entryNum); i++) {
        if (i < lot->fixedNum) {
            if (i == index) {
                return &lot->entries[i];
            }
        } else {
            if (weight < lot->entries[i].weight) {
                return &lot->entries[i];
            }
            weight -= lot->entries[i].weight;
        }
    }
    return nullptr;
}

}  // namespace item

namespace data {

// 0x710055e160
const ObjData* FindMobjData(const char* id) {
    // The map's own and the common map objects first, then the field's.
    if (fld::g_Manager->m_MapModelElfs[1] != nullptr && fld::g_Manager->m_MapModelElfs[1]->m_File != nullptr) {
        const ObjData* data =
            fld::g_Manager->m_MapModelElfs[1]->m_File->findRecord<ObjData>("wld::fld::data::s_mobjData", id);
        if (data != nullptr) {
            return data;
        }
    }
    if (fld::g_Manager->m_TestMobjElf != nullptr && fld::g_Manager->m_TestMobjElf->m_File != nullptr) {
        const ObjData* data =
            fld::g_Manager->m_TestMobjElf->m_File->findRecord<ObjData>("wld::fld::data::s_mobjData", id);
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
    pouch::g_Switch->setGswf(wld::fld::item::MakeDisposGetFlag(key->mapId, key->disposId).c_str(), true);
}

}  // namespace mobj
}  // namespace dbg
