// The field's map link manager (wld::fld::maplink::Manager).

#include <string.h>

#include <cmath>
#include <list>
#include <new>
#include <stdio.h>

#include "as/context.h"
#include "as/manager.h"
#include "as/string.h"
#include "fade/fade.h"
#include "fake.h"
#include "fs/elf_file.h"
#include "fs/manager.h"
#include "math/angle.h"
#include "math/math.h"
#include "nn/os/os_Thread.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/chr/handle.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/gmap/state.h"
#include "wld/fld/manager.h"
#include "wld/fld/maplink/ctrl/link_bero.h"
#include "wld/fld/maplink/ctrl/link_bero_door.h"
#include "wld/fld/maplink/ctrl/link_dokan.h"
#include "wld/fld/maplink/ctrl/link_door.h"
#include "wld/fld/maplink/ctrl/link_event.h"
#include "wld/fld/maplink/ctrl/link_goal_block.h"
#include "wld/fld/maplink/ctrl/link_pitfall.h"
#include "wld/fld/maplink/ctrl/link_save_block.h"
#include "wld/fld/maplink/ctrl/link_stair_down.h"
#include "wld/fld/maplink/ctrl/link_stair_up.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/handle.h"
#include "wld/fld/find_function.h"
#include "wld/fld/state.h"
#include "sys/system.h"
#include "wld/res/res.h"
#include "wld/res/res_script.h"

namespace as {
// FAKE: a copy of Manager::findScript (src/as/handle/handle.cpp) as a function of its own.
ScriptHandle FindScriptAtLink(Manager* manager, const char* name);
}  // namespace as

namespace wld {
namespace fld {
namespace maplink {

Manager::Manager()
    : m_OwnsScript(false), m_Flags(0), m_ArriveSide(0), m_Step(0), m_Count(0), m_EnterName(""), m_EntryBeroName(""), m_ArriveId(""), m_DownDokanCount(0), m_Started(false), m_CourseCaption(true), m_Ready(false), m_LastStageId(""), m_LastCourseId(""), m_LastMapId(""), m_LastEnterNode(""), m_LastExitNode("") {
    m_ExitLink.clear();
    m_EnterLink.clear();
    m_EnterContext.reset();
    m_ExitContext.reset();
    m_ExitEventContext.reset();
    m_Ctrls[LINK_TYPE_BERO] = new ctrl::LinkBero;
    m_Ctrls[LINK_TYPE_BERO_BG] = new ctrl::LinkBero;
    m_Ctrls[LINK_TYPE_BERO_DOOR_BG] = new ctrl::LinkBeroDoor;
    m_Ctrls[LINK_TYPE_DOKAN] = new ctrl::LinkDokan;
    m_Ctrls[LINK_TYPE_DOKAN_BG] = new ctrl::LinkDokan;
    m_Ctrls[LINK_TYPE_DOOR] = new ctrl::LinkDoor;
    m_Ctrls[LINK_TYPE_GOAL] = new ctrl::LinkGoalBlock;
    m_Ctrls[LINK_TYPE_SAVE] = new ctrl::LinkSaveBlock;
    m_Ctrls[LINK_TYPE_EVENT] = new ctrl::LinkEvent;
    m_Ctrls[LINK_TYPE_PITFALL] = new ctrl::LinkPitfall;
    m_Ctrls[LINK_TYPE_PITFALL_BG] = new ctrl::LinkPitfall;
    m_Ctrls[LINK_TYPE_STAIR_UP] = new ctrl::LinkStairUp;
    m_Ctrls[LINK_TYPE_STAIR_DOWN] = new ctrl::LinkStairDown;
    clearLinks();
}

Manager::~Manager() {
    if (m_OwnsScript) {
        if (m_Script.get() != nullptr) {
            as::g_Manager->releaseScript(m_Script);
        }
        m_OwnsScript = false;
    }
    for (s32 i = 0; i < LINK_TYPE_COUNT; i++) {
        if (m_Ctrls[i] != nullptr) {
            delete m_Ctrls[i];
        }
        m_Ctrls[i] = nullptr;
    }
}

/** The type of the link kind `kind`, one of the tables' Japanese names (the start of it is enough for most). */
s32 Manager::getLinkType(const char* kind) {
    if (strncmp(kind, "ベロ", strlen("ベロ")) == 0) {
        return LINK_TYPE_BERO;
    }
    if (strncmp(kind, "背景ベロ", strlen("背景ベロ")) == 0) {
        return LINK_TYPE_BERO_BG;
    }
    if (strncmp(kind, "背景ドアベロ", strlen("背景ドアベロ")) == 0) {
        return LINK_TYPE_BERO_DOOR_BG;
    }
    if (strncmp(kind, "土管", strlen("土管")) == 0) {
        return LINK_TYPE_DOKAN;
    }
    if (strncmp(kind, "背景土管", strlen("背景土管")) == 0) {
        return LINK_TYPE_DOKAN_BG;
    }
    if (strncmp(kind, "ドア", strlen("ドア")) == 0) {
        return LINK_TYPE_DOOR;
    }
    if (strncmp(kind, "ゴール", strlen("ゴール")) == 0) {
        return LINK_TYPE_GOAL;
    }
    if (strncmp(kind, "セーブ", strlen("セーブ")) == 0) {
        return LINK_TYPE_SAVE;
    }
    if (strncmp(kind, "イベント", strlen("イベント")) == 0) {
        return LINK_TYPE_EVENT;
    }
    if (strncmp(kind, "落とし穴", strlen("落とし穴")) == 0) {
        return LINK_TYPE_PITFALL;
    }
    if (strncmp(kind, "背景落とし穴", strlen("背景落とし穴")) == 0) {
        return LINK_TYPE_PITFALL_BG;
    }
    if (strncmp(kind, "階段：上り", strlen("階段：上り")) == 0) {
        return LINK_TYPE_STAIR_UP;
    }
    if (strncmp(kind, "階段：下り", strlen("階段：下り")) == 0) {
        return LINK_TYPE_STAIR_DOWN;
    }
    return -1;
}

/**
 * The place the player walks to as he arrives by the link `index`; false when it has none. With
 * `checkGround` it is set on the ground.
 */
bool Manager::getGoalPos(s32 index, f32& x, f32& y, f32& z, bool checkGround) {
    LinkNode* link = get(index);
    if (link == nullptr) {
        x = 0.0f;
        y = 0.0f;
        z = 0.0f;
        return false;
    }
    wld::Handle<LinkNode> handle(link);
    const char* goal = link->m_GoalLocate.c_str();
    if (*goal == 0) {
        return false;
    }
    if (strcmp(goal, "none") == 0) {
        return false;
    }
    math::Vec3 pos = g_Manager->m_ColManager->getBoundingShapePos(goal);
    // FAKE: the lookup of the handle's object as a function of its own, so that its result is tested for null.
    math::Vec3 size = g_Manager->m_ColManager->getBoundingShapeSize(
        static_cast<LinkNode*>(util::GetHandleObject(handle))->goalLocateOrNull());
    if (!checkGround) {
        x = pos.get_x();
        y = pos.get_y() - size.get_y();
        z = pos.get_z();
        return true;
    }
    CollisionSegment segment;
    segment.m_Start = pos;
    math::Vec3 end = pos;
    end.set_y(pos.get_y() + -100.0f);
    segment.m_End = end;
    CollisionResult result;
    bool hit = g_CollisionScene->checkFloor(segment, &result);
    if (hit) {
        x = pos.get_x();
        y = result.m_Hit.m_Pos.get_y();
        z = pos.get_z();
    } else {
        z = 0.0f;
        y = 0.0f;
        x = 0.0f;
    }
    return hit;
}

/** The side of the map a link of type `type` is on. */
static s32 GetLinkSide(s32 type) {
    switch (type) {
    case LINK_TYPE_BERO_BG:
    case LINK_TYPE_BERO_DOOR_BG:
    case LINK_TYPE_DOKAN_BG:
    case LINK_TYPE_PITFALL_BG:
        return Manager::SIDE_BACK;
    default:
        return Manager::SIDE_FRONT;
    }
}

/** Whether the player walks out through a link of type `type`. */
static bool IsWalkLink(s32 type) {
    switch (type) {
    case LINK_TYPE_BERO:
    case LINK_TYPE_BERO_BG:
    case LINK_TYPE_BERO_DOOR_BG:
    case LINK_TYPE_DOKAN:
    case LINK_TYPE_DOKAN_BG:
    case LINK_TYPE_PITFALL:
    case LINK_TYPE_PITFALL_BG:
        return true;
    default:
        return false;
    }
}

/** The name of the loaded map. */
// FAKE: a helper for the name, so that its address is formed early.
static inline const char* MapName(gmap::Gmap* gmap) {
    return gmap->m_Name;
}

/**
 * Leaves the map by the link `name`: keeps the link and works out the map and the link to arrive at.
 * `start` is true for a link the player walked into.
 */
void Manager::exit(const char* name, bool start) {
    LinkNode* link = find(name);
    m_Flags &= ~FLAG_EXIT_EVENT;
    const char* nextMap = link->nextMapOrNull();
    gmap::Gmap* gmap = g_Manager->m_GmapManager->getGmap();
    const char* mapName = MapName(gmap);
    // A link to the loaded map that the player walks through keeps what the player entered by.
    bool keepEnter = false;
    if (!link->m_ForceChange && strcmp(nextMap, mapName) == 0) {
        s32 type = link->getType();
        if (start && IsWalkLink(type)) {
            m_Flags |= FLAG_EXIT_CANCEL;
            keepEnter = true;
        } else if (type == LINK_TYPE_GOAL) {
            m_Flags |= FLAG_EXIT_CANCEL;
        } else {
            m_Flags &= ~FLAG_EXIT_CANCEL;
        }
    } else {
        m_Flags &= ~FLAG_EXIT_CANCEL;
    }
    if (!keepEnter) {
        m_EnterName = static_cast<const char*>(nullptr);
        m_EnterLink.clear();
    }
    switch (link->getType()) {
    case LINK_TYPE_BERO:
    case LINK_TYPE_BERO_BG:
    case LINK_TYPE_BERO_DOOR_BG:
    case LINK_TYPE_DOKAN:
    case LINK_TYPE_DOKAN_BG:
    case LINK_TYPE_DOOR:
    case LINK_TYPE_PITFALL:
    case LINK_TYPE_PITFALL_BG:
    case LINK_TYPE_STAIR_UP:
    case LINK_TYPE_STAIR_DOWN: {
        m_ExitLink.copy(*link);
        m_Flags |= FLAG_EXIT;
        m_ArriveId = m_ExitLink.nameOrNull();
        LinkNode* next = find(m_ExitLink.nextNameOrNull());
        if (next != nullptr) {
            m_ArriveSide = GetLinkSide(getLinkType(next->m_Kind.c_str()));
        } else {
            m_ArriveSide = SIDE_FRONT;
        }
        break;
    }
    case LINK_TYPE_GOAL:
        m_ExitLink.copy(*link);
        m_Flags |= FLAG_EXIT;
        m_ArriveId = m_ExitLink.nameOrNull();
        m_ArriveSide = SIDE_FRONT;
        break;
    case LINK_TYPE_EVENT:
        m_ExitLink.copy(*link);
        m_Flags |= FLAG_EXIT;
        m_ArriveId = m_ExitLink.nameOrNull();
        m_ArriveSide = SIDE_FRONT;
        break;
    default:
        break;
    }
}

/** The link a map without links is entered by. */
static LinkData s_DebugLink = {
    "__debug",
    "__debug",
    "__debug",
    "__debug:__debug",
    false,
    "マリオ",
    "ベロ",
    "__debug",
    0.0f,
    "none",
    "none",
    "",
    "",
    "",
    false,
    "none",
    0,
    false,
    false,
    "",
    "",
    "",
    0,
    false,
    "none",
    "none",
    {false, false},
    "OFF",
};

/** The link every map has: the one the player arrives by after loading a save. */
static LinkData s_SaveLink = {
    "map_default",
    "__save",
    "map_default",
    "",
    false,
    "マリオ",
    "セーブ",
    "",
    0.0f,
    "none",
    "none",
    "",
    "",
    "",
    false,
    "none",
    0,
    false,
    false,
    "",
    "",
    "",
    0,
    false,
    "none",
    "none",
    {false, false},
    "OFF",
};

/** The declaration of the script function `func`. */
static inline as::string FunctionDecl(const char* func) {
    char decl[256];
    sprintf(decl, "void %s(void)", func);
    return as::string(decl);
}

/** The name of the script thread of the link event `kind` of the map `map`. */
static inline as::string EventName(const char* map, const char* kind) {
    char name[256];
    sprintf(name, "%s_%s", map, kind);
    return as::string(name);
}

/** Marks the handle as seen by others. */
// FAKE: makes no code; after it the compiler has to read the handle again after every call.
static inline void Capture(as::ScriptHandle& script) {
    (void)__builtin_annotation(reinterpret_cast<uintptr_t>(&script), "fake");
}

/** handle = ScriptHandle(script), written out (constructor and operator=). */
// FAKE: written out with the marks below, so that the handle table's entry is read again where the game does it.
static inline __attribute__((always_inline)) void SetScript(as::ScriptHandle& handle, as::Script* script) {
    as::Script* ptr = nullptr;
    u32 slot;
    as::HandleEntry* entry;
    if (script != nullptr) {
        slot = script->m_HandleIndex;
        if (slot != as::HandlePtr::INVALID_INDEX) {
            entry = as::g_HandleTable + slot;
            FAKE_VALUE(entry);  // FAKE: the entry pointer stays a value of its own
            as::HandlePtr* registered = entry->ptr;
            FAKE_CLOBBER();  // FAKE: memory is read again after this
            if (registered == script) {
                goto found;
            }
        }
    }
    handle.m_Serial = 0;
    handle.m_Index = as::HandlePtr::INVALID_INDEX;
    goto done;
found:
    {
        u64 serial = as::g_HandleTable[slot].serial;
        handle.m_Index = slot;
        handle.m_Serial = serial;
        as::HandlePtr* live = entry->ptr;
        if (live != nullptr) {
            u64 offset = slot * sizeof(as::HandleEntry);
            FAKE_VALUE2(offset, serial);  // FAKE: the offset and the serial stay values of their own
            const u64* current =
                reinterpret_cast<const u64*>(reinterpret_cast<const char*>(as::g_HandleTable) + offset);
            ptr = *current == serial ? static_cast<as::Script*>(live) : nullptr;
        }
    }
done:
    handle.m_Ptr = ptr;
}

/** handle = ContextHandle(context), written out (constructor and operator=). */
// FAKE: the entry's address is formed as a number and hidden, so that its pointer and its serial are read
// twice.
static inline __attribute__((always_inline)) void SetContext(as::ContextHandle& handle, as::Context* context) {
    as::Context* ptr = nullptr;
    u32 slot;
    uintptr_t entry;
    if (context != nullptr) {
        slot = context->m_HandleIndex;
        if (slot != as::HandlePtr::INVALID_INDEX) {
            entry = reinterpret_cast<uintptr_t>(as::g_HandleTable + slot);
            if (*reinterpret_cast<as::HandlePtr**>(entry + offsetof(as::HandleEntry, ptr)) == context) {
                goto found;
            }
        }
    }
    handle.m_Serial = 0;
    handle.m_Index = as::HandlePtr::INVALID_INDEX;
    goto done;
found:
    {
        u64 offset = slot * sizeof(as::HandleEntry);
        FAKE_VALUE(offset);  // FAKE: both reads of the serial share one offset
        const u64* current = reinterpret_cast<const u64*>(reinterpret_cast<const char*>(as::g_HandleTable) + offset);
        u64 serial = *current;
        handle.m_Index = slot;
        handle.m_Serial = serial;
        FAKE_VALUE(entry);  // FAKE: the entry pointer stays a value of its own
        as::HandlePtr* live = *reinterpret_cast<as::HandlePtr**>(entry + offsetof(as::HandleEntry, ptr));
        if (live != nullptr) {
            ptr = *current == serial ? static_cast<as::Context*>(live) : nullptr;
        }
    }
done:
    handle.m_Ptr = ptr;
}

/**
 * Leaves the map by the link `name` from an event: runs the exit function of the map's script, or the
 * links' own.
 */
void Manager::exitEvent(gmap::Gmap* gmap, const char* name, s32 priority) {
    exit(name, false);
    if (m_ExitLink.nameOrNull() == nullptr) {
        return;
    }
    // FAKE: the exit function is looked up here and not used, as in the game.
    (void)m_ExitLink.getExitFunc();
    if (m_ExitEventContext.get() != nullptr) {
        return;
    }
    m_ExitEventContext.reset();
    // The exit function is looked up in the map's script, then in the links' own.
    as::ScriptHandle mapScript;
    Capture(mapScript);
    if (gmap != nullptr) {
        SetScript(mapScript, gmap->m_ScriptRes.getAs<res::ResScript>()->m_Script.get());
    }
    if (as::g_Manager->findFunction(mapScript, FunctionDecl(m_ExitLink.getExitFunc()).c_str()) != nullptr) {
        m_ExitEventContext = as::g_Manager->createNamedContext(EventName(name, "exit").c_str(), mapScript,
                                                               FunctionDecl(m_ExitLink.getExitFunc()).c_str(),
                                                               priority, RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
    } else {
        as::string decl = FunctionDecl(m_ExitLink.getExitFunc());
        as::ScriptHandle script = as::FindScriptAtLink(as::g_Manager, "fld_map_mapLink");
        Capture(script);
        if (as::g_Manager->findFunction(script, decl.c_str()) == nullptr) {
            script.reset();
        }
        m_ExitEventContext = as::g_Manager->createNamedContext(EventName(name, "exit").c_str(), script,
                                                               decl.c_str(),
                                                               priority, RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
    }
    as::Context* context = m_ExitEventContext.get();
    if (context == nullptr) {
        return;
    }
    SetContext(m_ExitContext, context);
    m_Ctrls[m_ExitLink.getType()]->setupExit(as::ContextHandle(m_ExitEventContext.get()), &m_ExitLink);
    as::g_Manager->executeContext(m_ExitEventContext);
}

/** Brings Mario into the map by the link he arrives at: stops him and runs the arrival script. */
void Manager::enterEvent() {
    gmap::Gmap* gmap = g_Manager->m_GmapManager->getGmap();
    g_Manager->m_PlayerManager->find("mario")->changeAnime("静止", 0, 0.0f, false, false);
    m_Started = false;
    if (!g_Manager->m_ViewerMode) {
        gmap->m_StateManager->change(gmap::GMAP_STATE_INIT);
    }
    pouch::CountDown& countDown = pouch::g_PouchData->countDown;
    if (countDown.flags & pouch::COUNTDOWN_RUNNING) {
        countDown.flags &= ~(pouch::COUNTDOWN_STOPPED | pouch::COUNTDOWN_PAUSED);
    }
    if (m_EntryBeroName.c_str_or_null() == nullptr) {
        return;
    }
    player::Player* mario = g_Manager->m_PlayerManager->find("mario");
    mario->m_StopWait->requestStop(mario, "MapEntry Stop", as::ContextHandle(), false, true, 800, false, true,
                                   false, true);
    mario->m_SystemCtrl->type = player::SYSTEM_CTRL_MAP_ENTRY;
    // The link the player enters by: the one named, else the map's first, else the debug link.
    LinkNode* link = find(m_EntryBeroName.c_str_or_null());
    bool save = false;
    if (link == nullptr) {
        if (m_Count != 0) {
            link = m_Links[0];
        } else {
            m_DefaultLink = LinkNode(s_DebugLink);
            link = &m_DefaultLink;
        }
    } else {
        const char* linkName = link->m_Name.c_str();
        if (*linkName != 0) {
            m_LastEnterNode = linkName;
        }
        if (strcmp(m_EntryBeroName.c_str(), "__save") == 0) {
            // After loading a save the player arrives where it was saved.
            char locate[256];
            sprintf(locate, "*%.2f,%.2f,%.2f", m_ArrivePos[0], m_ArrivePos[1], m_ArrivePos[2]);
            link->m_Locate = locate;
            link->m_Angle = m_ArrivePos[3];
            save = true;
        }
    }
    const char* func = link->getEnterFunc();
    if (save) {
        LinkNode* saveLink = find("@save");
        if (saveLink != nullptr) {
            func = saveLink->getEnterFuncOutOfLine();
        }
    }
    // The enter function is looked up in the map's script, then in the links' own; without it the
    // default of the link's type runs.
    if (as::g_Manager->findFunction(gmap->m_ScriptRes.getAs<res::ResScript>()->getScript(),
                                    FunctionDecl(func).c_str()) != nullptr) {
        m_EnterContext = as::g_Manager->createNamedContext(
            EventName(m_EntryBeroName.c_str_or_null(), "entry").c_str(),
            gmap->m_ScriptRes.getAs<res::ResScript>()->getScript(), FunctionDecl(func).c_str(),
            ENTER_EVENT_PRIORITY, RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
    } else {
        as::string decl = FunctionDecl(func);
        m_EnterContext = as::g_Manager->createNamedContext(
            EventName(m_EntryBeroName.c_str_or_null(), "entry").c_str(), m_Script, decl.c_str(),
            ENTER_EVENT_PRIORITY, RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
    }
    if (m_EnterContext.get() == nullptr) {
        as::string decl = FunctionDecl(GetDefaultEnterFunc(link->getType()));
        m_EnterContext = as::g_Manager->createNamedContext(
            EventName(m_EntryBeroName.c_str_or_null(), "entry").c_str(), m_Script, decl.c_str(),
            ENTER_EVENT_PRIORITY, RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
    }
    m_Ctrls[link->getType()]->setupEnter(as::ContextHandle(m_EnterContext.get()), link);
    m_Flags = (m_Flags & ~FLAG_EXIT_CANCEL) | FLAG_ENTER;
    if (m_EnterContext.get() != nullptr) {
        as::g_Manager->executeContext(m_EnterContext);
    }
}

// FAKE: noinline: the gmap natives call these two.
__attribute__((noinline)) const char* Manager::getExitFadeOut(const char* name) {
    LinkNode* link = find(name);
    if (link == nullptr) {
        return nullptr;
    }
    const char* fade = link->m_ExitFadeOut.c_str();
    return *fade != 0 ? fade : nullptr;
}

// FAKE: noinline, so that it stays a call, as in the game.
__attribute__((noinline)) const char* Manager::getNextFadeIn(const char* name) {
    LinkNode* link = find(name);
    if (link == nullptr) {
        return nullptr;
    }
    const char* fade = link->m_NextFadeIn.c_str();
    return *fade != 0 ? fade : nullptr;
}

/** Of the links that share a locator only `name` stays open. */
void Manager::selectSameLocateLink(const char* name) {
    if (name == nullptr) {
        return;
    }
    LinkNode* link = find(name);
    if (link == nullptr) {
        return;
    }
    wld::Handle<LinkNode> handle(link);
    const char* locate = link->locateOrNull();
    if (locate == nullptr) {
        return;
    }
    // Cancels the exit cases of every link at the same locator, then takes back the link's own.
    for (size_t i = 0; m_Count > i; i++) {
        LinkNode* other = m_Links[i];
        const char* otherLocate = other->locateOrNull();
        if (otherLocate != nullptr && strcmp(otherLocate, locate) == 0) {
            const char* otherName = other->nameOrNull();
            const char* func = other->getExitFunc();
            // FAKE: hides that func is not null, so that cases::Manager::cancel stays a call.
            FAKE_VALUE(func);
            g_Manager->m_CasesManager->cancel(otherName, nullptr, func);
        }
    }
    // FAKE: the lookup of the handle's object as a function of its own, so that its result is tested for null.
    LinkNode* self = static_cast<LinkNode*>(util::GetHandleObject(handle));
    const char* selfName = self->nameOrNull();
    // The link's own exit function.
    const char* func = self->m_ExitFunc.c_str();
    if (*func == 0) {
        func = GetDefaultExitFunc(self->getTypeOutOfLine());
    }
    g_Manager->m_CasesManager->uncancel(selfName, nullptr, func);
}

/** The links of the map called `map` in the data module `file`, or null. */
static inline const MapLinkData* FindMapLinksIn(fs::ElfFile* file, const char* map) {
    const MapLinkData* data =
        static_cast<const MapLinkData*>(file->getSymbol("wld::fld::data::maplink::s_mapLink"));
    if (data == nullptr) {
        return nullptr;
    }
    const s32* num = static_cast<const s32*>(file->getSymbol("wld::fld::data::maplink::mapLink_num"));
    if (num == nullptr || *num >= 1) {
        const MapLinkData* first =
            static_cast<const MapLinkData*>(file->getSymbol("wld::fld::data::maplink::s_mapLink"));
        if (first != nullptr && static_cast<s32>(first->m_Count) >= 1) {
            for (; data->m_Map != nullptr; data++) {
                if (strcmp(data->m_Map, map) == 0) {
                    return data;
                }
            }
        }
    }
    return nullptr;
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) const MapLinkData* FindMapLinks(fs::ElfFile* file, const char* map) {
    if (file == nullptr) {
        return nullptr;
    }
    return FindMapLinksIn(file, map);
}

/** Looks up the link `name` of the map `map`, in the common links too, and keeps it as the one to arrive at. */
void Manager::setEnterLink(const char* map, const char* name) {
    res::ResElf* mapElf = g_Manager->m_MapElf.get();
    if (mapElf != nullptr && mapElf->m_File != nullptr) {
        const MapLinkData* data = FindMapLinksIn(mapElf->m_File, map);
        res::ResElf* commonElf = g_Manager->m_CommonElf.get();
        const MapLinkData* common = FindMapLinks(commonElf != nullptr ? commonElf->m_File : nullptr, "cmn");
        const LinkData* link = nullptr;
        if (data != nullptr && name != nullptr) {
            if (*name != 0) {
                for (u32 i = 0; i < data->m_Count; i++) {
                    if (strcmp(data->m_Links[i].m_Name, name) == 0) {
                        link = &data->m_Links[i];
                        break;
                    }
                }
                if (link == nullptr) {
                    for (u32 i = 0; i < common->m_Count; i++) {
                        if (strcmp(common->m_Links[i].m_Name, name) == 0) {
                            link = &common->m_Links[i];
                            break;
                        }
                    }
                }
            }
        } else if (data != nullptr) {
            if (name == nullptr || *name == 0) {
                link = data->m_Links;
            }
        }
        if (link != nullptr) {
            m_EnterLink.~LinkNode();
            new (&m_EnterLink) LinkNode(*link);
            m_EnterName = data->m_Map;
            const char* nextMap = m_EnterLink.nextMapOrNull();
            if (nextMap != nullptr && strncmp(nextMap, "WORLDMAP", 8) == 0) {
                m_ArriveSide = ARRIVE_LINK;
            }
            m_ArriveSide = m_EnterLink.getType() == LINK_TYPE_SAVE ? ARRIVE_SAVE : ARRIVE_LINK;
            switch (m_EnterLink.getType()) {
            case LINK_TYPE_BERO_BG:
            case LINK_TYPE_BERO_DOOR_BG:
            case LINK_TYPE_DOKAN_BG:
            case LINK_TYPE_PITFALL_BG:
                pouch::g_PouchData->entryMode = ENTRY_MODE_NONE;
                break;
            default:
                break;
            }
            const char* kind = m_EnterLink.m_PlayerKind.c_str();
            if (strcmp(kind, "ピーチ") == 0) {
                pouch::g_PouchData->requestSide = pouch::SIDE_PEACH;
            } else if (strcmp(kind, "クッパ") == 0 || strcmp(kind, "2Dクッパ") == 0) {
                pouch::g_PouchData->requestSide = pouch::SIDE_KOOPA;
            } else if (strcmp(kind, "ペーパー") == 0) {
                pouch::g_PouchData->entryMode = ENTRY_MODE_PAPER;
            } else if (strcmp(kind, "ロール") == 0) {
                pouch::g_PouchData->entryMode = ENTRY_MODE_ROLL;
            } else if (strcmp(kind, "ボート") == 0) {
                pouch::g_PouchData->entryMode = ENTRY_MODE_SHIP;
            }
            return;
        }
        m_EnterName = map;
        if (name == nullptr) {
        } else if (*name == '*') {
            sscanf(name, "*%f,%f,%f,%f", &m_ArrivePos[0], &m_ArrivePos[1], &m_ArrivePos[2], &m_ArrivePos[3]);
        }
    }
    m_ArriveSide = ARRIVE_NONE;
}

/** Replaces the links by the ones of the map `map`, and adds the save link. */
void Manager::load(fs::ElfFile* file, const char* map) {
    clearLinks();
    const MapLinkData* data = FindMapLinks(file, map);
    if (data == nullptr) {
        return;
    }
    const LinkData* links = data->m_Links;
    if (links->m_Name == nullptr) {
        return;
    }
    u32 count = data->m_Count;
    if (count != 0) {
        u32 i = 0;
        do {
            addLink(links[i]);
        } while (++i < count);
    }
    addLink(s_SaveLink);
    for (size_t i = 0; i < m_Count; i++) {
        LinkNode* node = m_Links[i];
        if (strcmp(node->getExitFunc(), "invalid") != 0) {
            m_Ctrls[node->getType()]->entry(node);
        }
    }
    for (size_t i = 0; m_Count > i; i++) {
        selectSameLocateLink(m_Links[m_Count - 1 - i]->nameOrNull());
    }
}

/**
 * Starts the links of a map: loads the script, picks the link to arrive at and, unless `keepLinks`, loads
 * the map's links.
 */
void Manager::start(fs::ElfFile* file, fs::ElfFile* commonFile, const char* name, bool keepLinks) {
    loadScript();
    switch (m_ArriveSide) {
    case SIDE_FRONT:
    case SIDE_BACK:
        // The link the exit leads to, or the exit itself when it leads to the world map.
        m_EntryBeroName = m_ExitLink.nextNameOrNull();
        if (m_EntryBeroName.c_str_or_null() != nullptr && strcmp(m_EntryBeroName.c_str(), "WORLDMAP") == 0) {
            m_EntryBeroName = m_ExitLink.nameOrNull();
        }
        break;
    case ARRIVE_NONE:
        m_EnterLink.m_Name = "__save";
        // fallthrough
    case ARRIVE_LINK:
    case ARRIVE_SAVE: {
        const char* enter = m_EnterLink.m_Name.c_str();
        if (*enter != 0) {
            m_EntryBeroName = enter;
        } else {
            m_Flags = (m_Flags & ~FLAG_EXIT_CANCEL) | FLAG_ENTER;
            fade::Manager* fade = fade::g_Manager;
            if (fade->m_HasNextRun && fade->m_NextRunChannel == 0) {
                fade->run(0, fade->m_NextRunName.c_str(), fade->m_NextRunMsec, math::Vec3());
                fade->m_HasNextRun = false;
            } else {
                fade->run(0, "black_in", 500, math::Vec3());
            }
        }
        if (!keepLinks) {
            // FAKE: the map's name is read once more here and not used, as in the game.
            (void)m_EnterName.c_str_or_null();
        }
        break;
    }
    default:
        break;
    }
    if (!keepLinks) {
        load(file, m_EnterName.c_str());
        loadCommon(commonFile);
    }
    m_Ready = true;
}

/** Runs the exit setup of the link's type and keeps the link's name as the last one left by. */
void Manager::startExit(const as::ContextHandle* context, LinkNode* link) {
    if (link == nullptr || context == nullptr || context->get() == nullptr) {
        return;
    }
    m_LastExitNode = link->nameOrNull();
    m_Ctrls[link->getType()]->setupExit(as::ContextHandle(context->get()), link);
}

/** Puts Mario at the link he arrives at. */
void Manager::placePlayer() {
    if (m_EntryBeroName.empty()) {
        return;
    }
    player::Player* mario = player::g_Manager->find("mario");
    if (mario == nullptr) {
        return;
    }
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;
    getPos(findIndex(m_EntryBeroName.c_str()), x, y, z, true);
    mario->setPos(x, y, z);
    if (mario->m_GroundInfo != nullptr) {
        mario->m_GroundInfo->isResolved = false;
    }
    if (mario->m_HitObj != nullptr) {
        mario->m_HitObj->isResolved = false;
    }
    mario->m_GroundHitIndex = -1;
    mario->applyEntryMode();
}

void Manager::loadCommon(fs::ElfFile* file) {
    const MapLinkData* data = FindMapLinks(file, "cmn");
    if (data == nullptr) {
        return;
    }
    size_t first = m_Count;
    const LinkData* links = data->m_Links;
    u32 count = data->m_Count;
    for (u32 i = 0; i < count; i++) {
        addLink(links[i]);
    }
    for (size_t i = first; i < m_Count; i++) {
        LinkNode* node = m_Links[i];
        if (strcmp(node->getExitFunc(), "invalid") != 0) {
            m_Ctrls[node->getType()]->entry(node);
        }
    }
}

/** Loads and builds the script of the links, waiting for it. */
void Manager::loadScript() {
    if (m_Script.get() != nullptr) {
        as::g_Manager->releaseScript(m_Script);
    }
    m_Script = as::g_Manager->openScriptNow("contents:/script/wld/fld/map/fld_map_maplink.bin", false, true);
    while (!as::g_Manager->buildScript(m_Script, false)) {
        nn::os::SleepThread(nn::TimeSpan::FromMilliSeconds(1));
    }
}

/** Whether the context of `handle` is running. */
static inline bool IsRunning(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

/** The step the exit goes on with once the field runs. */
static inline s32 GetExitStep(u32 flags) {
    s32 step = (flags & Manager::FLAG_EXIT_EVENT) != 0 ? Manager::STEP_EXIT_WAIT_EVENT : Manager::STEP_EXIT_START;
    if ((flags & Manager::FLAG_EXIT_CANCEL) != 0) {
        step = Manager::STEP_CANCEL_START;
    }
    return step;
}

void Manager::update() {
    switch (m_Step) {
    case STEP_IDLE:
        if ((m_Flags & FLAG_ENTER) == 0) {
            return;
        }
        m_Step = STEP_ENTER_START;
        break;
    case STEP_ENTER_START:
        m_Step = STEP_ENTER;
        break;
    case STEP_ENTER: {
        if (IsRunning(m_EnterContext)) {
            return;
        }
        m_Flags &= ~FLAG_ENTER;
        m_EnterContext.reset();
        m_Step = STEP_ENTER_END;
        player::Player* player = g_Manager->m_PlayerManager->find("mario");
        player->m_StopWait->restart(player, "MapEntry Stop", false);
        sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_BERO;
        return;
    }
    case STEP_ENTER_END:
        m_Step = STEP_FIELD;
        break;
    case STEP_FIELD: {
        if ((m_Flags & FLAG_EXIT) == 0) {
            return;
        }
        if (g_Manager->m_StateManager->m_Current->m_Id == fld::STATE_FIELD_MAIN) {
            s32 step = GetExitStep(m_Flags);
            m_Step = step;
            if (step == STEP_CANCEL_START) {
                return;
            }
            pouch::CountDown& countDown = pouch::g_PouchData->countDown;
            if ((countDown.flags & pouch::COUNTDOWN_RUNNING) != 0) {
                countDown.flags |= pouch::COUNTDOWN_STOPPED | pouch::COUNTDOWN_PAUSED;
            }
            if (m_Step == STEP_EXIT_START) {
                sys::SetSystemFlag(sys::SYSTEM_FLAG_BERO, true);
            }
            return;
        }
        as::Context* context = m_ExitContext.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
            context->m_PauseCount++;
        }
        m_Step = STEP_EXIT_WAIT_FIELD;
        break;
    }
    case STEP_EXIT_WAIT_FIELD: {
        if (g_Manager->m_StateManager->m_Current->m_Id != fld::STATE_FIELD_MAIN) {
            return;
        }
        as::Context* context = m_ExitContext.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING &&
            context->m_PauseCount != 0) {
            context->m_PauseCount--;
        }
        m_Step = GetExitStep(m_Flags);
        break;
    }
    case STEP_EXIT_WAIT_EVENT:
        if ((m_Flags & FLAG_EXIT_EVENT) != 0) {
            return;
        }
        m_Step = STEP_EXIT_START;
        break;
    case STEP_EXIT_START:
        m_Step = STEP_EXIT;
        break;
    case STEP_EXIT: {
        bool running = IsRunning(m_ExitContext);
        u32 flags = m_Flags;
        if (running) {
            if ((flags & FLAG_EXIT_CANCEL) == 0) {
                return;
            }
            sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_BERO;
            m_Step = STEP_CANCEL_START;
            break;
        }
        m_Flags = flags & ~(FLAG_EXIT | FLAG_EXIT_EVENT | FLAG_EXIT_CANCEL);
        m_ExitContext.reset();
        m_Step = STEP_EXIT_ACTION;
        gmap::Gmap* gmap = gmap::g_Manager->getGmap();
        if (!gmap->m_ExitActionRun) {
            gmap->m_ActionScripts.run(gmap::GMAP_ACTION_EXIT, RUN_CTRL_FIELD_ENV);
            gmap->m_ActionScripts.releaseEnded(1);
            gmap->m_ExitActionRun = true;
        }
        return;
    }
    case STEP_EXIT_ACTION: {
        gmap::Gmap* gmap = gmap::g_Manager->getGmap();
        if (gmap->m_Preparing) {
            return;
        }
        if (gmap->m_ActionScripts.isRunning(gmap::GMAP_ACTION_EXIT)) {
            return;
        }
        m_Step = STEP_EXIT_END;
        break;
    }
    case STEP_EXIT_END:
        m_Step = STEP_IDLE;
        return;
    case STEP_CANCEL_START:
        m_Step = STEP_CANCEL;
        m_EntryBeroName = m_ExitLink.nextNameOrNull();
        return;
    case STEP_CANCEL: {
        bool running = IsRunning(m_ExitContext);
        u32 flags = m_Flags;
        if (running) {
            if ((flags & FLAG_EXIT_CANCEL) != 0) {
                return;
            }
            m_Step = STEP_EXIT_START;
            break;
        }
        m_Flags = flags & ~(FLAG_EXIT | FLAG_EXIT_EVENT | FLAG_EXIT_CANCEL);
        m_Step = STEP_CANCEL_END;
        break;
    }
    case STEP_CANCEL_END: {
        m_Step = STEP_FIELD;
        u32 flags = m_Flags;
        m_ExitContext.reset();
        m_Flags = flags & ~FLAG_EXIT;
        break;
    }
    }
}

/** The link of a handle, or null. */
// FAKE: the lookup of the handle's object as a function of its own, so that its result is tested for null.
static inline LinkNode* HandleNode(const wld::Handle<LinkNode>& handle) {
    return static_cast<LinkNode*>(util::GetHandleObject(handle));
}

/**
 * The place of the link `index`: the save point, the door's locator, or the link's bounding shape. False
 * when there is none. With `checkGround` it is set on the ground.
 */
bool Manager::getPos(s32 index, f32& x, f32& y, f32& z, bool checkGround) {
    LinkNode* link = get(index);
    if (link == nullptr) {
        x = 0.0f;
        y = 0.0f;
        z = 0.0f;
        return false;
    }
    wld::Handle<LinkNode> handle(link);
    if (link->getType() == LINK_TYPE_SAVE) {
        x = m_ArrivePos[0];
        y = m_ArrivePos[1];
        z = m_ArrivePos[2];
        return true;
    }
    if (HandleNode(handle)->getType() == LINK_TYPE_DOOR) {
        const char* locate = HandleNode(handle)->locateOrNull();
        chr::ChrHandle ch = chr::GetManagerHandle(locate, chr::ChrHandle());
        math::Vec3 p = ch.get()->m_Position;
        x = p.get_x();
        y = p.get_y();
        z = p.get_z();
        return true;
    }
    const char* enter = HandleNode(handle)->m_EnterLocate.c_str();
    math::Vec3 pos(0.0f, 0.0f, 0.0f);
    if (*enter == 0 || strcmp(enter, "none") == 0) {
        if (strcmp(HandleNode(handle)->locateOrNull(), "none") != 0 &&
            *HandleNode(handle)->locateOrNull() != 0) {
            pos = g_Manager->m_ColManager->getBoundingShapePos(HandleNode(handle)->locateOrNull());
            g_Manager->m_ColManager->getBoundingShapeSize(HandleNode(handle)->locateOrNull());
        }
    } else {
        pos =
            g_Manager->m_ColManager->getBoundingShapePos(HandleNode(handle)->enterLocateOrNull());
        g_Manager->m_ColManager->getBoundingShapeSize(HandleNode(handle)->enterLocateOrNull());
    }
    if (std::isnan(pos.get_y())) {
        pos = math::Vec3(0.0f, 0.0f, 0.0f);
    }
    if (checkGround) {
        CollisionSegment segment;
        segment.m_Start = pos;
        math::Vec3 end = pos;
        end.set_y(pos.get_y() + -100.0f);
        segment.m_End = end;
        CollisionResult result;
        u64 mask = COL_FLAG_IGNORE_PLAYER_MASK;
        player::Player* mario = player::GetMario();
        if (mario != nullptr && mario->m_Pera->m_Type == chr::PERA_SHIP) {
            mask = mario->getCollisionMask();
        }
        bool hit = g_CollisionScene->checkSegment(&result, segment, nullptr, mask);
        x = pos.get_x();
        y = hit ? result.m_Hit.m_Pos.get_y() - 0.0001f : pos.get_y();
        z = pos.get_z();
        return hit;
    }
    x = pos.get_x();
    y = pos.get_y();
    z = pos.get_z();
    return true;
}

/** The partners that are on the field and ready. */
// FAKE: party::Manager::getActivePartyList written out: the game has it inlined here.
static inline std::list<party::Party*> ActivePartyList(party::Manager* manager) {
    std::list<party::Party*> parties;
    for (chr::Chr& chr : manager->m_ChrList) {
        bool active = chr.m_ExistState != chr::EXIST_STATE_REMOVED && chr.m_StateReady;
        if (active) {
            parties.push_back(chr::DynamicCast<party::Party>(&chr));
        }
    }
    return parties;
}

/** Puts Mario and his partner at the link they arrive at, facing the way it leads. */
void Manager::disposPlayer() {
    if (m_EntryBeroName.empty()) {
        return;
    }
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;
    getPos(findIndex(m_EntryBeroName.c_str()), x, y, z, true);
    u32 index = findIndex(m_EntryBeroName.c_str());
    math::Vec3 vec(0.0f, 0.0f, -1.0f);
    LinkNode* link = get(index);
    s32 linkType = LINK_TYPE_COUNT;
    if (link != nullptr) {
        linkType = getLinkType(link->m_Kind.c_str());
        f32 rad = nn::util::DegreeToRadian(link->getDirection());
        f32 s = std::sin(rad);
        f32 c = std::cos(rad);
        vec = math::Vec3(s + c * 0.0f, 0.0f, s * 0.0f - c);
        vec.Normalize();
    }
    std::list<party::Party*> parties = ActivePartyList(g_Manager->m_PartyManager);
    f32 px = x;
    f32 py = y;
    f32 pz = z;
    math::Vec3 pos(px, py, pz);
    if (parties.begin() != parties.end()) {
        if (linkType == LINK_TYPE_BERO) {
            s32 idx = 1;
            for (party::Party* party : parties) {
                math::Vec3 p = pos - vec * (static_cast<f32>(idx) * 2.5f);
                party->setPos(p.get_x(), p.get_y(), p.get_z());
                if (pouch::g_PouchData->entryMode == ENTRY_MODE_PAPER) {
                    if (party->m_ModelLoads.m_MotionSource != nullptr &&
                        std::strcmp(party->m_ModelLoads.m_MotionName.c_str(), "ペーパーモード") != 0) {
                        party->m_ModelLoads.m_MotionName = "ペーパーモード";
                        party->m_ModelLoads.reload();
                    }
                    party->m_StyleFlags |= chr::STYLE_SLIT_MODE;
                    if (party->m_Pera != nullptr) {
                        party->m_Pera->update();
                    }
                }
                idx++;
            }
        } else {
            for (party::Party* party : parties) {
                party->setPos(px, py, pz);
                if (pouch::g_PouchData->entryMode == ENTRY_MODE_PAPER) {
                    if (party->m_ModelLoads.m_MotionSource != nullptr &&
                        std::strcmp(party->m_ModelLoads.m_MotionName.c_str(), "ペーパーモード") != 0) {
                        party->m_ModelLoads.m_MotionName = "ペーパーモード";
                        party->m_ModelLoads.reload();
                    }
                    party->m_StyleFlags |= chr::STYLE_SLIT_MODE;
                    if (party->m_Pera != nullptr) {
                        party->m_Pera->update();
                    }
                }
            }
        }
    }
}

void Manager::reset() {
    m_ArriveSide = 0;
    m_Step = STEP_IDLE;
    m_ExitLink.clear();
    m_EnterLink.clear();
    m_EnterName = static_cast<const char*>(nullptr);
    if (m_Elf.m_File != nullptr) {
        m_Elf.m_File->m_Manager->release(m_Elf.m_File);
        m_Elf.m_File = nullptr;
    }
    clearLinks();
    if (m_Flags & FLAG_ENTER) {
        m_Flags &= ~FLAG_ENTER;
        as::g_Manager->stopContext(m_EnterContext, true);
        m_EnterContext.reset();
    }
    if (m_Flags & FLAG_EXIT) {
        m_Flags &= ~FLAG_EXIT;
        as::Context* context = m_ExitContext.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
            as::g_Manager->stopContext(m_ExitContext, true);
        }
        m_ExitContext.reset();
    }
    m_EntryBeroName = static_cast<const char*>(nullptr);
    m_ArriveId = static_cast<const char*>(nullptr);
    m_Started = false;
    m_LastStageId = "";
    m_LastCourseId = "";
    m_LastEnterNode = "";
    m_LastExitNode = "";
}

/** The link number `index`, or null. */
LinkNode* Manager::get(u32 index) {
    if (index >= m_Count) {
        return nullptr;
    }
    return util::GetRegistered(m_Links[index]);
}

}  // namespace maplink
}  // namespace fld
}  // namespace wld
