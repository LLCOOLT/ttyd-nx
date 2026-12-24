#pragma once

// The field's map links: the doors, pipes and exits of the map, and the manager that brings the player in and
// out by them.

#include <string.h>
#include <string>

#include "as/handle.h"
#include "as/string.h"
#include "collision/hit/hit_place.h"
#include "types.h"
#include "util/handle.h"
#include "wld/fld/cases/manager.h"
#include "wld/fld/manager.h"
#include "wld/handle.h"
#include "wld/res/res.h"

namespace fs {
class ElfFile;
}

namespace wld {
namespace fld {
namespace maplink {

/**
 * One link of a map's link table (wld::fld::data::maplink::s_mapLink in the map's data module; 0xc8 bytes).
 * A null string leaves the link's setting empty.
 */
struct LinkData {
    const char* m_Map;
    const char* m_Name;
    const char* m_NextMap;
    const char* m_NextName;
    bool m_ForceChange;  // 0x20
    const char* m_PlayerKind;
    const char* m_Kind;
    const char* m_Locate;
    f32 m_Angle;  // 0x40
    const char* m_GoalLocate;
    const char* m_EnterLocate;
    const char* m_ExitFadeOut;
    const char* m_NextFadeIn;
    const char* m_DirSub;
    bool m_Option;  // 0x70
    const char* m_Dir;
    s16 m_DoorType;  // 0x80
    bool m_DoorToDoor;
    bool m_DoorDown;
    const char* m_DokanLobj;
    const char* m_DokanAnim;
    const char* m_DokanCamera;
    s32 m_DokanAnimIndex;  // 0xa0
    bool m_DokanReverse;
    // "none" for the default of the link's type.
    const char* m_EnterFunc;
    const char* m_ExitFunc;
    bool m_Walk[2];  // 0xb8
    // "ON" or "OFF"; the link does not read it.
    const char* m_OnOff;
};
static_assert(sizeof(LinkData) == 0xc8, "wld::fld::maplink::LinkData layout");

/** The links of one map; the table ends with a null map name. */
struct MapLinkData {
    const char* m_Map;
    u32 m_Count;
    const LinkData* m_Links;
};

/** The links of the map called `map` in the data module `file`, or null. */
const MapLinkData* FindMapLinks(fs::ElfFile* file, const char* map);

/** A link of the loaded map, with the settings of its LinkData. */
class LinkNode : public HandlePtr {
public:
    // An empty link.
    LinkNode() : HandlePtr(HANDLE_TYPE_WORLD) { clear(); }
    /** A link with the settings of `data`. */
    explicit LinkNode(const LinkData& data);
    // Inline: the class has no key function, so each unit that uses it makes its own vtable.
    ~LinkNode() override { clear(); }

    /** The link's name, or null when it has none. */
    const char* nameOrNull() const {
        const char* name = m_Name.c_str();
        return *name != 0 ? name : nullptr;
    }
    /** The same for the link it leads to. */
    const char* nextNameOrNull() const {
        const char* name = m_NextName.c_str();
        return *name != 0 ? name : nullptr;
    }
    /** The same for the link's locator. */
    const char* locateOrNull() const {
        const char* name = m_Locate.c_str();
        return *name != 0 ? name : nullptr;
    }

    /** The direction the link faces, in degrees. */
    f32 getDirection();

    std::string m_Name;
    // The map the link leads to, or none (compared with the loaded map's name by exit).
    std::string m_NextMap;  // 0x28
    // The link of that map it leads to (gmap::LinkGetNextName).
    std::string m_NextName;
    // The link changes the map even when it leads to the loaded one.
    bool m_ForceChange;  // 0x58
    // Who the player is after the link: "マリオ", "ピーチ", "クッパ", "2Dクッパ", or Mario's
    // "ペーパー", "ロール" and "ボート" forms.
    std::string m_PlayerKind;  // 0x60
    std::string m_Kind;
    std::string m_Locate;  // 0x90 (gmap::LinkGetLocate)
    // The link's angle in degrees, as placed (getDirection).
    f32 m_Angle;  // 0xa8
    // The locators of the point the player walks to (getGoalPos) and of the point the link puts
    // the player at (getPos).
    std::string m_GoalLocate;   // 0xb0
    std::string m_EnterLocate;  // 0xc8
    std::string m_Dir;
    std::string m_DirSub;  // 0xf8
    bool m_DoorToDoor;  // 0x110 (gmap::LinkCheckDoorToDoor)
    bool m_DoorDown;    // 0x111 (gmap::LinkCheckDoorDown)
    u8 pad_112[0x114 - 0x112];
    s32 m_DoorType;  // 0x114 (gmap::LinkGetDoorType)
    // gmap::LinkGetDokanConfig: the pipe's map object, animation and camera.
    std::string m_DokanLobj;    // 0x118
    std::string m_DokanAnim;    // 0x130
    std::string m_DokanCamera;  // 0x148
    s32 m_DokanAnimIndex;       // 0x160
    bool m_DokanReverse;        // 0x164
    // The script functions run when the player enters and leaves by the link; when empty, the
    // default of the link's type runs (gmap::LinkGetFuncEnterName, LinkGetFuncExitName).
    std::string m_EnterFunc;  // 0x168
    std::string m_ExitFunc;   // 0x180
    /**
     * Whether the player walks by itself at the link: as it comes in (player::EVENT_ENTER) and as it leaves
     * (EVENT_EXIT); gmap::LinkCheckWalk.
     */
    bool m_Walk[2];  // 0x198
    u8 pad_19a[0x19c - 0x19a];
    // The link's LINK_TYPE_*, worked out from m_Kind when first needed (-1 until then).
    s32 m_LinkType;  // 0x19c
    // The fades of the map change (LinkGetExitFadeOut, LinkGetNextFadeIn).
    std::string m_ExitFadeOut;  // 0x1a0
    std::string m_NextFadeIn;   // 0x1b8
    bool m_Option;              // 0x1d0

    /** The same for the locator of the point the player walks to. */
    const char* goalLocateOrNull() const {
        const char* name = m_GoalLocate.c_str();
        return *name != 0 ? name : nullptr;
    }
    /** The same for the link's entry locator. */
    const char* enterLocateOrNull() const {
        const char* name = m_EnterLocate.c_str();
        return *name != 0 ? name : nullptr;
    }
    /** The same for the map the link leads to. */
    const char* nextMapOrNull() const {
        const char* name = m_NextMap.c_str();
        return *name != 0 ? name : nullptr;
    }

    /** Copies every setting of `link`. */
    void copy(const LinkNode& link);
    /** Empties every setting. */
    void clear();

    /** The link's LINK_TYPE_*. */
    s32 getType();
    /** The same as getType. */
    s32 getTypeOutOfLine();
    /** The same as getEnterFunc. */
    const char* getEnterFuncOutOfLine();
    /**
     * The script functions run when the player enters and leaves by the link: its own, else the default of
     * its type.
     */
    const char* getEnterFunc();
    const char* getExitFunc();
};
static_assert(sizeof(LinkNode) == 0x1d8, "LinkNode layout");
static_assert(offsetof(LinkNode, m_NextMap) == 0x28, "LinkNode layout");
static_assert(offsetof(LinkNode, m_DirSub) == 0xf8, "LinkNode layout");
static_assert(offsetof(LinkNode, m_DokanAnimIndex) == 0x160, "LinkNode layout");
static_assert(offsetof(LinkNode, m_Option) == 0x1d0, "LinkNode layout");

/**
 * The places of a character's hit (HIT_PLACE_FLAG_*) that the case of a bero, a pit or a stairway answers to besides
 * its own.
 */
const u32 BERO_HIT_PLACES = collision::hit::HIT_PLACE_FLAG_FOOT | collision::hit::HIT_PLACE_FLAG_HEAD |
                            collision::hit::HIT_PLACE_FLAG_STAMP | collision::hit::HIT_PLACE_FLAG_KNOCKUP |
                            collision::hit::HIT_PLACE_FLAG_HIPATTACK |
                            collision::hit::HIT_PLACE_FLAG_JABARAJUMP_HEAD;

/** The kinds of link (the script's gmap::LinkType_* constants, and the default enter and exit functions). */
enum LinkType : s32 {
    LINK_TYPE_BERO = 0,
    LINK_TYPE_BERO_BG = 1,
    LINK_TYPE_BERO_DOOR_BG = 2,
    LINK_TYPE_DOKAN = 3,
    LINK_TYPE_DOKAN_BG = 4,
    LINK_TYPE_DOOR = 5,
    LINK_TYPE_GOAL = 6,
    LINK_TYPE_SAVE = 7,
    LINK_TYPE_EVENT = 8,
    LINK_TYPE_PITFALL = 9,
    LINK_TYPE_PITFALL_BG = 10,
    LINK_TYPE_STAIR_UP = 11,
    LINK_TYPE_STAIR_DOWN = 12,
};

namespace ctrl {

/**
 * What the links of one type do (RTTI wld::fld::maplink::ctrl::CtrlBase; LinkBero, LinkDokan, LinkDoor, ...
 * derive from it).
 */
class CtrlBase {
public:
    // FAKE: inline, with a body that is not empty: the destructors of the derived classes then leave this
    // one's part out, as in the original.
    virtual ~CtrlBase() {
        ;
    }
    /** Sets up the event cases of `link` when the map's links are loaded. */
    virtual void entry(LinkNode* link) = 0;
    /** Hand `link` to the script thread `context` that runs the link's enter or exit function. */
    virtual void setupEnter(as::ContextHandle context, LinkNode* link);
    virtual void setupExit(as::ContextHandle context, LinkNode* link);
};

/**
 * The callback of the cases the links set up: leaves the map by the link the case is named after, with the
 * script thread that ran the case.
 */
void ExitByCase(cases::Obj* obj);

}  // namespace ctrl

class Manager;

// The map link manager, as the field keeps it next to its other managers (the
// field's initialisation sets it).
extern __attribute__((visibility("hidden"))) Manager* g_Instance;

/** The links of the loaded map, and the player's way in and out by them. */
class Manager {
public:
    // m_Flags bits.
    static const u32 FLAG_ENTER = 1u << 0;         // the player is being brought in
    static const u32 FLAG_EXIT = 1u << 1;          // m_ExitLink is set
    static const u32 FLAG_EXIT_EVENT = 1u << 16;   // cleared by exit
    static const u32 FLAG_EXIT_CANCEL = 1u << 17;  // the link leads to the loaded map; gmap::LinkExitCancel

    // m_Step: how far the player's way into the map and out of it is (update).
    enum Step {
        STEP_IDLE = 0,            // waits for the player to be brought in (FLAG_ENTER)
        STEP_ENTER_START = 1,
        STEP_ENTER = 2,           // the enter script runs
        STEP_ENTER_END = 3,
        STEP_FIELD = 4,           // the player is in the map; waits for an exit (FLAG_EXIT)
        STEP_EXIT_WAIT_FIELD = 5, // the exit script is paused until the field runs (STATE_FIELD_MAIN)
        STEP_EXIT_WAIT_EVENT = 6, // until the event that leaves has let go (FLAG_EXIT_EVENT)
        STEP_EXIT_START = 7,      // StateFieldMain sees it and leaves the map
        STEP_EXIT = 8,            // the exit script runs
        STEP_EXIT_ACTION = 9,     // the map's own exit action runs
        STEP_EXIT_END = 10,
        STEP_CANCEL_START = 11,   // the link leads to the loaded map: the map stays
        STEP_CANCEL = 12,         // until the exit script has ended
        STEP_CANCEL_END = 13,
    };

    // m_ArriveSide values.
    static const s32 ARRIVE_LINK = 1;  // by a link (setEnterLink)
    static const s32 SIDE_FRONT = 2;
    static const s32 SIDE_BACK = 3;
    static const s32 ARRIVE_SAVE = 4;  // by a save block
    static const s32 ARRIVE_NONE = 5;  // by no link of the table

    // The number of link types (LINK_TYPE_*).
    static const s32 LINK_TYPE_COUNT = 13;

    /** The link the player is leaving by, or null when there is none. */
    LinkNode* getExitLink() { return m_ExitLink.nameOrNull() != nullptr ? &m_ExitLink : nullptr; }

    /** The index of the link called `name`, or -1. */
    s32 findIndex(const char* name) {
        s32 index = -1;
        for (s32 i = 0; i < m_Count; i++) {
            if (strcmp(name, m_Links[i]->nameOrNull()) == 0) {
                index = i;
                break;
            }
        }
        return index;
    }
    /** The link called `name`, or null. */
    LinkNode* find(const char* name) {
        u32 index = findIndex(name);
        if (index >= m_Count) {
            return nullptr;
        }
        return util::GetRegistered(m_Links[index]);
    }

    /**
     * The link `index`, or null. Defined in src/wld/fld/maplink/manager.cpp.
     */
    // FAKE: not inline, so that other files inline it only at the link and keep its null test
    // (mri::CountMapLinks reads the name of a link that may be null).
    LinkNode* get(u32 index);

    /**
     * Where the link `index` puts the player, on the ground when `checkGround` is set, and the point
     * it walks to (false when there is none).
     */
    bool getPos(s32 index, f32& x, f32& y, f32& z, bool checkGround);
    bool getGoalPos(s32 index, f32& x, f32& y, f32& z, bool checkGround);
    /** Places the player and the partners at the link they enter by (fld::Manager::disposMap). */
    void disposPlayer();
    /**
     * Makes the link called `name` of the map `map` the one the player enters by. Without such a link the
     * player arrives at no link; a name "*x,y,z,angle" gives the place.
     */
    void setEnterLink(const char* map, const char* name);
    /**
     * Builds the links of the map `map` from the data module `file` and a save link, and sets each one up.
     */
    void load(fs::ElfFile* file, const char* map);
    /**
     * Brings the player into the map: loads the links' script, picks the link the player enters by and,
     * unless `keepLinks`, builds the links of `file` (the map `m_EnterName`) and the common ones of
     * `commonFile`. `name` is not read.
     */
    void start(fs::ElfFile* file, fs::ElfFile* commonFile, const char* name, bool keepLinks);
    /** Hands the link the player leaves by to the script thread `context` that runs its exit function. */
    void startExit(const as::ContextHandle* context, LinkNode* link);
    /** Puts the player at the link it enters by (m_EntryBeroName), in the map's entry form. */
    void placePlayer();
    /** Adds the links every map has (the table "cmn" of the data module `file`) and sets them up. */
    void loadCommon(fs::ElfFile* file);
    /** Deletes the links. */
    void clearLinks() {
        for (size_t i = 0; i < m_Count; i++) {
            if (m_Links[i] != nullptr) {
                m_Links[i]->clear();
                if (m_Links[i] != nullptr) {
                    delete m_Links[i];
                }
                m_Links[i] = nullptr;
            }
        }
        m_Count = 0;
        for (size_t i = 0; i < m_DownDokanCount; i++) {
            m_DownDokans[i] = nullptr;
        }
        m_DownDokanCount = 0;
        m_Step = STEP_IDLE;
    }
    /** Adds a link with the settings of `data`. */
    void addLink(const LinkData& data) {
        LinkNode* link = new LinkNode(data);
        m_Links[m_Count] = link;
        if (strcmp("土管：下", data.m_Kind) == 0) {
            m_DownDokans[m_DownDokanCount] = link;
            m_DownDokanCount++;
        }
        m_Count++;
    }
    /** The LINK_TYPE_* of a link of kind `kind`. */
    s32 getLinkType(const char* kind);
    // The priority of the script context ExitEvent starts.
    static const s32 EXIT_EVENT_PRIORITY = 0x10;

    /** Forgets the map's links, enter and exit, and stops the link scripts. */
    void reset();
    /**
     * Runs a step of the sequences that bring the player in and take the player out by a link (the field's
     * update calls it every frame).
     */
    void update();
    /** Loads and builds the script of the links' default functions. */
    void loadScript();
    /** Leaves the map by the link called `name`; `start` is true for a link the player walked into (gmap::Exit). */
    void exit(const char* name, bool start);
    /** The same, then runs the link's exit function as a script of `gmap` (gmap::ExitEvent). */
    void exitEvent(gmap::Gmap* gmap, const char* name, s32 priority);
    /**
     * Brings the player in by the link m_EntryBeroName: stops the player and runs the link's enter function.
     */
    void enterEvent();
    // The priority of the script context enterEvent starts.
    static const s32 ENTER_EVENT_PRIORITY = 1;
    /** Of the links that share the locator of the link called `name` only that one stays open. */
    void selectSameLocateLink(const char* name);
    /** The fades of the map change by the link called `name`, or null. */
    const char* getExitFadeOut(const char* name);
    const char* getNextFadeIn(const char* name);

    // Builds the links' controls and empties the links.
    Manager();
    virtual ~Manager();

    /** From here on the destructor releases the script. */
    void initialize() {
        if (!m_OwnsScript) {
            m_OwnsScript = true;
        }
    }

    // The destructor releases m_Script while set.
    bool m_OwnsScript;  // 0x8
    u8 pad_9[0xc - 0x9];
    u32 m_Flags;
    // How the player arrives: ARRIVE_*, or the side of the map he comes out on: SIDE_FRONT, or SIDE_BACK when the
    // link the exit leads to is a background one. 0 after reset.
    s32 m_ArriveSide;  // 0x10
    s32 m_Step;  // 0x14: STEP_*
    LinkNode* m_Links[0x80];
    size_t m_Count;
    // A copy of the link the player is leaving by (empty name when there is none).
    LinkNode m_ExitLink;  // 0x420
    as::string m_EnterName;  // 0x5f8
    // A copy of the link the player entered by; exit empties it.
    LinkNode m_EnterLink;  // 0x610
    // The link the player entered the map by ("__save" after loading a save; GetEntryBeroName,
    // IsSaveEntry).
    as::string m_EntryBeroName;  // 0x7e8
    // The arrival point of the map (GetArriveID).
    as::string m_ArriveId;  // 0x800
    // The script of the links' default functions (fld_map_maplink.bin).
    as::ScriptHandle m_Script;  // 0x818
    // The script threads that bring the player in, that run the exit link's function, and the
    // exit event's (exitEvent).
    as::ContextHandle m_EnterContext;      // 0x830
    as::ContextHandle m_ExitContext;       // 0x848
    as::ContextHandle m_ExitEventContext;  // 0x860
    // A data module of the links, freed with them.
    res::ResElf m_Elf;  // 0x878
    /** Where the player arrives without a link: x, y, z and the angle. */
    f32 m_ArrivePos[4];  // 0x9a8
    ctrl::CtrlBase* m_Ctrls[LINK_TYPE_COUNT];  // 0x9b8
    /** The links of kind "土管：下" (a pipe that leads down). */
    LinkNode* m_DownDokans[0x80];  // 0xa20
    size_t m_DownDokanCount;       // 0xe20
    // Cleared by reset and with m_Ready. Nothing sets it.
    bool m_Started;  // 0xe28
    bool m_CourseCaption;  // 0xe29: gmap::EnableCourseCaption, DisableCourseCaption
    // The links of the map have been set up; the field clears it on leaving.
    bool m_Ready;  // 0xe2a
    u8 pad_e2b[0xe30 - 0xe2b];
    // Where the player came from (GetLastStageId, GetLastCourseId, GetLastMapId) and the
    // nodes they last entered and left by.
    as::string m_LastStageId;    // 0xe30
    as::string m_LastCourseId;   // 0xe48
    as::string m_LastMapId;      // 0xe60
    as::string m_LastEnterNode;  // 0xe78
    as::string m_LastExitNode;   // 0xe90
    // The link the player enters by when the map has none (a copy of the save link).
    LinkNode m_DefaultLink;  // 0xea8
};
static_assert(sizeof(Manager) == 0x1080, "Manager layout");
static_assert(offsetof(Manager, m_Script) == 0x818, "Manager layout");
static_assert(offsetof(Manager, m_DownDokanCount) == 0xe20, "Manager layout");
static_assert(offsetof(Manager, m_DefaultLink) == 0xea8, "Manager layout");

inline s32 LinkNode::getType() {
    if (m_LinkType < 0) {
        m_LinkType = g_Manager->m_MaplinkManager->getLinkType(m_Kind.c_str());
    }
    return m_LinkType;
}

/** The function run by default when the player enters by a link of type `type`. */
inline const char* GetDefaultEnterFunc(s32 type) {
    switch (type) {
    case LINK_TYPE_BERO_DOOR_BG:
        return "mapLinkEnterDefaultBeroDoor";
    case LINK_TYPE_DOKAN:
    case LINK_TYPE_DOKAN_BG:
        return "mapLinkEnterDefaultDokan";
    case LINK_TYPE_DOOR:
        return "mapLinkEnterDefaultDoor";
    case LINK_TYPE_SAVE:
        return "mapLinkEnterDefaultSave";
    case LINK_TYPE_EVENT:
        return "mapLinkEnterDefaultEvent";
    case LINK_TYPE_PITFALL:
    case LINK_TYPE_PITFALL_BG:
        return "mapLinkEnterDefaultPitfall";
    case LINK_TYPE_STAIR_UP:
        return "mapLinkEnterDefaultStairUp";
    case LINK_TYPE_STAIR_DOWN:
        return "mapLinkEnterDefaultStairDown";
    default:
        return "mapLinkEnterDefaultBero";
    }
}

/** The function run by default when the player leaves by a link of type `type`. */
inline const char* GetDefaultExitFunc(s32 type) {
    switch (type) {
    case LINK_TYPE_BERO_DOOR_BG:
        return "mapLinkExitDefaultBeroDoor";
    case LINK_TYPE_DOKAN:
    case LINK_TYPE_DOKAN_BG:
        return "mapLinkExitDefaultDokan";
    case LINK_TYPE_DOOR:
        return "mapLinkExitDefaultDoor";
    case LINK_TYPE_GOAL:
        return "mapLinkExitDefaultGoal";
    case LINK_TYPE_EVENT:
        return "mapLinkExitDefaultEvent";
    case LINK_TYPE_PITFALL:
    case LINK_TYPE_PITFALL_BG:
        return "mapLinkExitDefaultPitfall";
    case LINK_TYPE_STAIR_UP:
        return "mapLinkExitDefaultStairUp";
    case LINK_TYPE_STAIR_DOWN:
        return "mapLinkExitDefaultStairDown";
    default:
        return "mapLinkExitDefaultBero";
    }
}

inline const char* LinkNode::getEnterFunc() {
    const char* func = m_EnterFunc.c_str();
    if (*func == 0) {
        func = GetDefaultEnterFunc(getType());
    }
    return func;
}

inline const char* LinkNode::getEnterFuncOutOfLine() {
    const char* func = m_EnterFunc.c_str();
    if (*func == 0) {
        func = GetDefaultEnterFunc(getTypeOutOfLine());
    }
    return func;
}

inline const char* LinkNode::getExitFunc() {
    const char* func = m_ExitFunc.c_str();
    if (*func == 0) {
        func = GetDefaultExitFunc(getType());
    }
    return func;
}

}  // namespace maplink

}  // namespace fld
}  // namespace wld
