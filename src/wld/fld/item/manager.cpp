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

chr::ChrHandle ItemHandle::toChrHandle() const {
    return chr::ChrHandle(get());
}

Manager::Manager(cam::RoadData* road)
    : chr::Manager(road),
      m_DropItemMax(0x100),
      m_DisposItemMax(0xff),
      m_VanishCount(false),
      reserved_59(false),
      reserved_5a(false),
      reserved_5c(0),
      m_DropDisabled(false),
      m_CommonEventDisabled(false) {
    m_ItemAlloc.Initialize(0x400, 0x20);
}

Manager::~Manager() {
    m_ItemAlloc.Finalize();
}

// The size of the item pool's slots.
const size_t ITEM_SLOT_SIZE = 0x1090;

void Manager::remove(chr::Chr* chr) {
    m_ChrList.erase(*chr);
    Item* item = chr::DynamicCast<Item>(chr);
    item->~Item();
    m_ItemAlloc.Free(item);
}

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

Action* Manager::getAction(s32 type) {
    static action::IconAction s_IconAction;
    static action::PouchAction s_PouchAction;
    static action::KeyItemAction s_KeyItemAction;
    if (type == ITEM_TYPE_BADGE || type == ITEM_TYPE_TRASH) {
        return &s_PouchAction;
    }
    if (type == ITEM_TYPE_KEY_ITEM) {
        return &s_KeyItemAction;
    }
    if (type == ITEM_TYPE_POUCH) {
        return &s_PouchAction;
    }
    return &s_IconAction;
}

void Manager::setUseEvent(const as::string& id) {
    for (UseEvent& event : m_UseEvents) {
        if (event.itemId == id) {
            event.itemId.clear();
            event.funcName.clear();
            return;
        }
    }
}

void Manager::clearUseEvents() {
    for (UseEvent& event : m_UseEvents) {
        event = {as::string(""), as::string("")};
    }
}

std::string MakeDisposGetFlag(const std::string& map, const std::string& name) {
    std::string upper(map);
    std::transform(map.begin(), map.end(), upper.begin(), ::toupper);
    return "GSWF_" + upper + "_$$ITEM_" + name;
}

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

// FAKE: `used` keeps the table one of pointers; the compiler would store it as offsets.
__attribute__((used)) static const char* const s_ItemStateNames[ITEM_STATE_NUM] = {
    "EntryWait",
    "WaitOrder",
    "Entry",
    "Bound",
    "EscapeBound",
    "Fall",
    "Rise",
    "WaterFall",
    "Wait",
    "Reaction",
    "AroundReaction",
    "GetAction",
    "GetQuick",
    "NoTouchGetQuick",
    "Pause",
    "Zombie",
    "OutSideControl",
};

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
            if (chr->isCheckToHitMapLower() && !chr->isGrounded()) {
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
            } else if (item->m_VanishType == VANISH_TYPE_TIME) {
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

s32 GetItemType(const ItemData* data) {
    switch (data->kind) {
    case ITEM_KIND_IMMEDIATELY:
        return ITEM_TYPE_IMMEDIATELY;
    case ITEM_KIND_KEY_NORMAL:
    case ITEM_KIND_KEY_KEY:
    case ITEM_KIND_KEY_STAGE:
    case ITEM_KIND_KEY_STARSTONE:
        return ITEM_TYPE_KEY_ITEM;
    case ITEM_KIND_USE_NORMAL:
    case ITEM_KIND_USE_ATTACK:
    case ITEM_KIND_USE_DEFENCE:
    case ITEM_KIND_USE_SUPPORT:
    case ITEM_KIND_USE_RECOVERY:
    case ITEM_KIND_USE_OTHER:
    case ITEM_KIND_USE_COOK:
        return ITEM_TYPE_POUCH;
    case ITEM_KIND_TRASH:
        return ITEM_TYPE_TRASH;
    case ITEM_KIND_BADGE_JUMP:
    case ITEM_KIND_BADGE_HAMMER:
    case ITEM_KIND_BADGE_COMMAND:
    case ITEM_KIND_BADGE_PARAM:
    case ITEM_KIND_BADGE_STATUS:
    case ITEM_KIND_BADGE_OTHER:
        return ITEM_TYPE_BADGE;
    case ITEM_KIND_ICON:
        return ITEM_TYPE_ICON;
    default:
        return ITEM_TYPE_NONE;
    }
}

/** The type of the item called `id`, ITEM_TYPE_NONE for an unknown one. */
s32 GetType(const char* id) {
    const ItemData* data = GetData(id);
    if (data == nullptr) {
        return ITEM_TYPE_NONE;
    }
    return GetItemType(data);
}

/** The flag of an item that has been collected. */
// FAKE: the name is ours and nothing calls it, so it is not in the game. A function like it must have been here: the
// string functions it uses are in this file's part of the game.
as::string MakeCollectedFlag(const as::string& id) {
    return "SysItem_" + id + "_Collected";
}

/** The loaded script called `name`, or an empty handle. */
// FAKE: the body of as::Manager::findScript, written out for UseItem.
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

/** Sets a script call's argument to a string. */
// FAKE: the string goes by value, so that each branch of UseItem has one of its own.
static inline void SetArgString(as::Context* context, u32 index, as::string value) {
    context->m_ScriptContext->SetArgObject(index, &value);
}

/** The name "<prefix>_<suffix>" of a script thread. */
// FAKE: a function of its own, so that the text's buffer is free again before the context runs.
static inline as::string MakeContextName(const std::string& prefix, const char* suffix) {
    char name[256];
    sprintf(name, "%s_%s", prefix.c_str(), suffix);
    return as::string(name);
}

/** Sets a script call's argument. */
static inline void SetArgDWord(as::Context* context, u32 index, u32 value) {
    context->m_ScriptContext->SetArgDWord(index, value);
}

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
                                              "void player_recovery_item(string, int, int)",
                                              0, RUN_CTRL_MENU, as::CONTEXT_MAIN_THREAD);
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
                                              "void player_recovery_item(string, int, int)",
                                              0, RUN_CTRL_MENU, as::CONTEXT_MAIN_THREAD);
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
                                              "void player_recovery_item(string, int, int)",
                                              0, RUN_CTRL_MENU, as::CONTEXT_MAIN_THREAD);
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

std::string GetCollectedFlag(const as::string& id) {
    std::string flag("");
    flag.append("SysItem_");
    flag.append(std::string(id.c_str()));
    flag.append("_Collected");
    return flag;
}

bool SetCollected(const as::string& id) {
    std::string flag = GetCollectedFlag(id);
    bool collected = pouch::g_Switch->getGswf(flag.c_str());
    pouch::g_Switch->setGswf(flag.c_str(), true);
    return !collected;
}

bool IsCollected(const as::string& id) {
    std::string flag = GetCollectedFlag(id);
    return pouch::g_Switch->getGswf(flag.c_str());
}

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

const mobj::MobjData* FindMobjData(const char* id) {
    // The map's own and the common map objects first, then the field's.
    if (fld::g_Manager->m_MapModelElfs[1] != nullptr && fld::g_Manager->m_MapModelElfs[1]->m_File != nullptr) {
        const mobj::MobjData* data =
            fld::g_Manager->m_MapModelElfs[1]->m_File->findRecord<mobj::MobjData>("wld::fld::data::s_mobjData", id);
        if (data != nullptr) {
            return data;
        }
    }
    if (fld::g_Manager->m_TestMobjElf != nullptr && fld::g_Manager->m_TestMobjElf->m_File != nullptr) {
        const mobj::MobjData* data =
            fld::g_Manager->m_TestMobjElf->m_File->findRecord<mobj::MobjData>("wld::fld::data::s_mobjData", id);
        if (data != nullptr) {
            return data;
        }
    }
    fs::ElfFile* file = g_Wld->m_MobjData.getAs<res::ResElf>()->m_File;
    if (file == nullptr) {
        return nullptr;
    }
    return file->findRecord<mobj::MobjData>("wld::fld::data::s_mobjData", id);
}

const mobj::MobjData* FindAobjData(const char* id) {
    fs::ElfFile* file = g_Wld->m_AobjData.getAs<res::ResElf>()->m_File;
    return file->findRecord<mobj::MobjData>("wld::fld::data::s_aobjData", id);
}

}  // namespace data
}  // namespace fld
}  // namespace wld

namespace dbg {
namespace mobj {

/**
 * Sets the flag that says the item placed in the map was taken: the item's own GSWF or LSWF, else one named
 * after the map and the item.
 */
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
