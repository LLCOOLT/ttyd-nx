#pragma once

// Game code outside the script natives that the natives call. None of it is decompiled yet, and
// its areas have no headers of their own: these declarations move there when they are written.
// Addresses are given for each; invented names are recorded in docs/NAME_PROVENANCE.md. Globals
// that main reaches directly from other units are declared hidden.

#include <arm_neon.h>
#include <string.h>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "as/handle.h"
#include "as/string.h"
#include "hid/base_pad.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "nn/mem/mem_StandardAllocator.h"
#include "nn/os/os_ReaderWriterLock.h"
#include "nn/os/os_TimerEvent.h"
#include "nn/settings/settings_Language.h"
#include "sys/time/manager.h"
#include "types.h"
#include "util/handle.h"
#include "wld/handle.h"

// The field and its characters: include/wld/fld, include/wld/chr.
#include "wld/fld/cases/manager.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"

namespace sys {

// The game's language (0x710251c740) and its IETF tag, as last made by sys::GetLanguageIETF
// (0x710251c748).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) nn::settings::Language g_Language;
extern __attribute__((visibility("hidden"))) nn::settings::LanguageCode g_LanguageCode;

// Sets or clears system flags (0x71003298a0): setting one also takes it out of
// g_SystemFlagsIgnored and updates the script contexts' flags; clearing one ignores it.
void SetSystemFlag(u32 flags, bool on);

namespace time {

// The time manager, as kept with the other start-up objects (0x7102525028; g_Manager holds it too).
extern Manager* g_TimeManager;

}  // namespace time
}  // namespace sys

// ui: handles to field characters and maps, which script natives take by value (script types chr::Handle,
// player::Handle, npc::Handle, item::Handle, gmap::Handle; RTTI names). Only declared.
namespace wld {
namespace chr {
class Chr;
class ChrHandle;
}  // namespace chr
namespace fld {
namespace player {
class PlayerHandle;
}  // namespace player
namespace npc {
class NpcHandle;
}  // namespace npc
namespace item {
class ItemHandle;
}  // namespace item
namespace gmap {
class Gmap;
class GmapHandle;
}  // namespace gmap
}  // namespace fld
}  // namespace wld

// ui: the game's input manager, as far as the debug natives read it.
namespace hid {

// Bits of the button masks of hid::Manager, in the order the script's hid natives test them.
const u32 PAD_A = 1u << 0;
const u32 PAD_B = 1u << 1;
const u32 PAD_X = 1u << 2;
const u32 PAD_Y = 1u << 3;
const u32 PAD_STICK_L = 1u << 4;
const u32 PAD_STICK_R = 1u << 5;
const u32 PAD_MINUS = 1u << 6;
const u32 PAD_PLUS = 1u << 7;
const u32 PAD_START = 1u << 8;
const u32 PAD_SELECT = 1u << 9;
const u32 PAD_ZL = 1u << 10;
const u32 PAD_ZR = 1u << 11;
const u32 PAD_L = 1u << 12;
const u32 PAD_R = 1u << 13;
const u32 PAD_TOUCH = 1u << 14;
const u32 PAD_UP = 1u << 15;
const u32 PAD_DOWN = 1u << 16;
const u32 PAD_LEFT = 1u << 17;
const u32 PAD_RIGHT = 1u << 18;
const u32 PAD_LS_UP = 1u << 19;
const u32 PAD_LS_DOWN = 1u << 20;
const u32 PAD_LS_LEFT = 1u << 21;
const u32 PAD_LS_RIGHT = 1u << 22;
const u32 PAD_RS_UP = 1u << 23;
const u32 PAD_RS_DOWN = 1u << 24;
const u32 PAD_RS_LEFT = 1u << 25;
const u32 PAD_RS_RIGHT = 1u << 26;


// One bit per button (the game's own order, not nn::hid's).
struct Buttons {
    u32 a : 1;
    u32 b : 1;
    u32 x : 1;
    u32 y : 1;
    u32 pad_4 : 6;
    u32 zL : 1;
    u32 zR : 1;
    u32 l : 1;
    u32 r : 1;
    u32 pad_14 : 1;
    u32 up : 1;
    u32 down : 1;
    u32 left : 1;
    u32 right : 1;
    u32 lsUp : 1;
    u32 lsDown : 1;
    u32 lsLeft : 1;
    u32 lsRight : 1;
    u32 rsUp : 1;
    u32 rsDown : 1;
    u32 rsLeft : 1;
    u32 rsRight : 1;
    u32 pad_27 : 5;
};

// The input manager (RTTI hid::Manager; 0x4a0 bytes, constructed at start-up by 0x7100311c18).
class Manager {
public:
    // Builds the pads, reads which controllers are connected and the operation mode
    // (0x7100311e28).
    Manager();
    // Updates the three pads and copies the joy pad's buttons and sticks to m_PadHold onward;
    // then follows the controllers being connected and the operation mode (0x7100311ed4).
    bool main();

    // The pads the manager owns, built in place: a hid::DebugPad at 0 (the manager's own button
    // masks are its BasePad fields), a hid::JoyPad at 0x1b0 and a hid::DebugInput at 0x2e0.
    struct Pads {
        Pads() {}
        DebugPad m_DebugPad;      // 0x000
        JoyPad m_JoyPad;          // 0x1b0
        DebugInput m_DebugInput;  // 0x2e0
        u8 pad_3e8[0x3f0 - 0x3e8];
    };
    union {
        Pads m_Pads;
        // The fields of the pads that the rest of the game reads, by offset.
        struct {
            u8 pad_0[0x8];
            Buttons m_Hold;     // held this frame
            Buttons m_Repeat;   // held, with key repeat
            Buttons m_Trigger;  // pressed this frame
            Buttons m_Release;  // released this frame
            u8 pad_18[0x2b8 - 0x18];
            // The controller vibration (snd::TargetVibration makes its players on its motors).
            class JoyVibration* m_JoyVibration;  // 0x2b8
            u8 pad_2c0[0x2c1 - 0x2c0];
            // maps: the console is in handheld mode.
            bool m_IsHandheld;
            // A Pro Controller (full key) is in use: the menus show its button pictures.
            bool m_IsFullKey;  // 0x2c2
            u8 pad_2c3[0x3f0 - 0x2c3];
        };
    };
    // maps: the buttons the script's hid natives test (PAD_*): held, repeating, just pressed and
    // just released, in the same bit order as Buttons.
    u32 m_PadHold = 0;
    u32 m_PadRepeat = 0;
    u32 m_PadTrigger = 0;
    u32 m_PadRelease = 0;
    // maps: the left stick's x and y, then the right stick's.
    float32x4_t m_Sticks = {};
    u8 m_ReadStartSelect = 0;  // 0x410: + and - count as buttons too (JoyPad::read); nothing here sets it
    u8 reserved_411 = 1;
    u8 pad_412[0x418 - 0x412];
    // The lock of m_ResumeCount (the notification thread counts a resume under it).
    nn::os::ReaderWriterLock m_ResumeLock;  // 0x418
    s32 m_ResumeCount = 0;                  // 0x448: set to 1 on a resume notification
    u8 pad_44c[0x450 - 0x44c];
    nn::os::TimerEventType m_Timer;         // 0x450
    // Set when the console is docked (sys::NotificationMessage).
    bool m_IsConsoleMode;                   // 0x490
    bool m_No1Connected;                    // 0x491
    bool m_HandheldConnected;               // 0x492
    bool m_DisconnectPending;               // 0x493
    bool m_OperationMode;                   // 0x494
};
static_assert(sizeof(Manager) == 0x4a0, "Manager layout");
static_assert(offsetof(Manager, m_IsConsoleMode) == 0x490, "Manager layout");
static_assert(offsetof(Manager, m_OperationMode) == 0x494, "Manager layout");
static_assert(sizeof(Manager::Pads) == 0x3f0, "Manager::Pads layout");
static_assert(offsetof(Manager::Pads, m_DebugInput) == 0x2e0, "Manager::Pads layout");

// 0x7102525058.
extern Manager* g_Manager;

}  // namespace hid

// The ui classes the natives use.
#include "ui/hud/selector.h"
#include "ui/manager.h"

// ---- maps: classes of other areas that the map and miscellaneous natives use ----------------

// The allocator the map scripts' natives take their work from (0x710254cb90). Hidden: main reaches
// it directly from the natives.
extern __attribute__((visibility("hidden"))) nn::mem::StandardAllocator g_ScriptAllocator;

// The value from `start` to `end` at `time` of `duration` on curve `type` (0 is linear), looping
// when `loop` is set (0x71003fdf70).
f32 IntplValue(f32 start, f32 end, s32 type, s32 time, s32 duration, bool loop);

namespace fs {
class ElfFile;
}

// The field's map links (RTTI wld::fld::maplink::Manager, wld::fld::maplink::LinkNode): the doors,
// pipes and exits of the map. Only what the natives use is mapped.
namespace wld {
namespace fld {
namespace maplink {

// One link of a map's link table (wld::fld::data::maplink::s_mapLink in the map's data module;
// 0xc8 bytes). A null string leaves the link's setting empty.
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

// The links of one map; the table ends with a null map name.
struct MapLinkData {
    const char* m_Map;
    u32 m_Count;
    const LinkData* m_Links;
};

// The links of the map called `map` in the data module `file`, or null (0x7100567bb0).
const MapLinkData* FindMapLinks(fs::ElfFile* file, const char* map);

class LinkNode : public HandlePtr {
public:
    // An empty link (inline: main builds the manager's links in place, 0x710055ee84).
    LinkNode() : HandlePtr(HANDLE_TYPE_WORLD) { clear(); }
    // A link with the settings of `data` (0x710055e3a8).
    explicit LinkNode(const LinkData& data);
    // Inline: the vtable has no key function, so the two units that use it both reach it through
    // the GOT, as in main (0x710055e958).
    ~LinkNode() override { clear(); }

    // The link's name, or null when it has none.
    const char* nameOrNull() const {
        const char* name = m_Name.c_str();
        return *name != 0 ? name : nullptr;
    }
    // gmap: the same for the map the link leads to.
    const char* nextNameOrNull() const {
        const char* name = m_NextName.c_str();
        return *name != 0 ? name : nullptr;
    }
    // gmap: the same for the link's locator.
    const char* locateOrNull() const {
        const char* name = m_Locate.c_str();
        return *name != 0 ? name : nullptr;
    }

    // gmap: the direction the link faces, in degrees (0x710055ed28).
    f32 getDirection();

    std::string m_Name;
    // The map the link leads to, or none (compared with the loaded map's name by exit).
    std::string m_NextMap;  // 0x28
    // gmap: the map the link leads to (LinkGetNextName).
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
    // gmap::LinkCheckWalk: whether the player walks through the link, while the player's event
    // flag 1 or 2 is set.
    bool m_Walk[2];  // 0x198
    u8 pad_19a[0x19c - 0x19a];
    // The link's LINK_TYPE_*, worked out from m_Kind when first needed (-1 until then).
    s32 m_LinkType;  // 0x19c
    // gmap: the fades of the map change (LinkGetExitFadeOut, LinkGetNextFadeIn).
    std::string m_ExitFadeOut;  // 0x1a0
    std::string m_NextFadeIn;   // 0x1b8
    bool m_Option;              // 0x1d0

    // The same for the locator of the point the player walks to.
    const char* goalLocateOrNull() const {
        const char* name = m_GoalLocate.c_str();
        return *name != 0 ? name : nullptr;
    }
    // gmap: the same for the link's entry locator.
    const char* enterLocateOrNull() const {
        const char* name = m_EnterLocate.c_str();
        return *name != 0 ? name : nullptr;
    }
    // The same for the map the link leads to.
    const char* nextMapOrNull() const {
        const char* name = m_NextMap.c_str();
        return *name != 0 ? name : nullptr;
    }

    // Copies every setting of `link` (0x7100560154).
    void copy(const LinkNode& link);
    // Empties every setting (0x710055e71c).
    void clear();

    // The link's LINK_TYPE_*.
    s32 getType();
    // The same, out of line (0x710055ee34).
    s32 getTypeOutOfLine();
    // getEnterFunc with getType out of line.
    const char* getEnterFuncOutOfLine();
    // The script functions run when the player enters and leaves by the link: its own, else the
    // default of its type.
    const char* getEnterFunc();
    const char* getExitFunc();
};
static_assert(sizeof(LinkNode) == 0x1d8, "LinkNode layout");
static_assert(offsetof(LinkNode, m_NextMap) == 0x28, "LinkNode layout");
static_assert(offsetof(LinkNode, m_DirSub) == 0xf8, "LinkNode layout");
static_assert(offsetof(LinkNode, m_DokanAnimIndex) == 0x160, "LinkNode layout");
static_assert(offsetof(LinkNode, m_Option) == 0x1d0, "LinkNode layout");

// The kinds of link (the script's gmap::LinkType_* constants, and the default enter and exit
// functions).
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

// What the links of one type do (RTTI wld::fld::maplink::ctrl::CtrlBase; LinkBero, LinkDokan,
// LinkDoor, ... derive from it).
class CtrlBase {
public:
    // FAKE: inline, with a body that is not empty: the vtable store stays in the D2 but dies in the
    // derived deleting destructors (setupEnter, the first virtual defined out of line, keeps the
    // vtable in ctrl_base.cpp).
    virtual ~CtrlBase() {
        ;
    }
    // Sets up the event cases of `link` when the map's links are loaded.
    virtual void entry(LinkNode* link) = 0;
    // Slots 3 and 4: hand `link` to the script thread `context` that runs the link's enter or
    // exit function (0x7100579488, 0x71005795d0 by default).
    virtual void setupEnter(as::ContextHandle context, LinkNode* link);
    virtual void setupExit(as::ContextHandle context, LinkNode* link);
};

// The callback of the cases the links set up: leaves the map by the link the case is named after,
// with the script thread that ran the case (0x7100579718).
void ExitByCase(cases::Obj* obj);

}  // namespace ctrl

class Manager;

// The map link manager, as the field keeps it next to its other managers (0x7102579b00; the
// field's initialisation sets it).
extern __attribute__((visibility("hidden"))) Manager* g_Instance;

namespace ctrl {

}  // namespace ctrl

class Manager {
public:
    // m_Flags bits.
    static const u32 FLAG_ENTER = 1u << 0;         // the player is being brought in
    static const u32 FLAG_EXIT = 1u << 1;          // m_ExitLink is set
    static const u32 FLAG_EXIT_EVENT = 1u << 16;   // cleared by exit
    static const u32 FLAG_EXIT_CANCEL = 1u << 17;  // gmap::LinkExitCancel

    // m_ArriveSide values.
    static const s32 ARRIVE_LINK = 1;  // by a link (setEnterLink)
    static const s32 SIDE_FRONT = 2;
    static const s32 SIDE_BACK = 3;
    static const s32 ARRIVE_SAVE = 4;  // by a save block
    static const s32 ARRIVE_NONE = 5;  // by no link of the table

    // The number of link types (LINK_TYPE_*).
    static const s32 LINK_TYPE_COUNT = 13;

    // gmap: the link the player is leaving by, or null when there is none.
    LinkNode* getExitLink() { return m_ExitLink.nameOrNull() != nullptr ? &m_ExitLink : nullptr; }

    // gmap: the index of the link called `name`, or -1.
    s32 findIndex(const char* name) {
        s32 index = -1;
        // An s32 counter (widened by IndVars): main keeps the -1 in the result's register across the loop
        // and copies i into it only when found (LinkGetPos, LinkGetGoalPos, placePlayer).
        for (s32 i = 0; i < m_Count; i++) {
            if (strcmp(name, m_Links[i]->nameOrNull()) == 0) {
                index = i;
                break;
            }
        }
        return index;
    }
    // gmap: the link called `name`, or null.
    LinkNode* find(const char* name) {
        u32 index = findIndex(name);
        if (index >= m_Count) {
            return nullptr;
        }
        return util::GetRegistered(m_Links[index]);
    }

    // The link `index`, or null. Out of line (maplink/manager.cpp; main inlines it everywhere): ThinLTO
    // inlines it into other units only at the link, so their callers keep its null paths in front of
    // the first access (mri::CountMapLinks reads the name of a link that may be null).
    LinkNode* get(u32 index);

    // gmap: where the link `index` puts the player, on the ground when `checkGround` is set
    // (0x7100560298), and the point it walks to (0x7100560a0c; false when there is none).
    bool getPos(s32 index, f32& x, f32& y, f32& z, bool checkGround);
    bool getGoalPos(s32 index, f32& x, f32& y, f32& z, bool checkGround);
    // Places the player and the partners at the link they enter by (fld::Manager::disposMap;
    // 0x7100561918).
    void disposPlayer();
    // Makes the link called `name` of the map `map` the one the player enters by (0x7100560da8).
    // Without such a link the player arrives at no link; a name "*x,y,z,angle" gives the place.
    void setEnterLink(const char* map, const char* name);
    // Builds the links of the map `map` from the data module `file` and a save link, and sets
    // each one up (0x7100561320).
    void load(fs::ElfFile* file, const char* map);
    // Brings the player into the map: loads the links' script, picks the link the player enters
    // by and, unless `keepLinks`, builds the links of `file` (the map `m_EnterName`) and the common
    // ones of `commonFile`. `name` is not read (0x710056113c).
    void start(fs::ElfFile* file, fs::ElfFile* commonFile, const char* name, bool keepLinks);
    // Hands the link the player leaves by to the script thread `context` that runs its exit
    // function (0x7100563954).
    void startExit(const as::ContextHandle* context, LinkNode* link);
    // Puts the player at the link it enters by (m_EntryBeroName), in the map's entry form
    // (0x71005617e0).
    void placePlayer();
    // Adds the links every map has (the table "cmn" of the data module `file`) and sets them up
    // (0x7100561620).
    void loadCommon(fs::ElfFile* file);
    // Adds a link with the settings of `data`.
    // Deletes the links.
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
        m_Step = 0;
    }
    void addLink(const LinkData& data) {
        LinkNode* link = new LinkNode(data);
        m_Links[m_Count] = link;
        if (strcmp("土管：下", data.m_Kind) == 0) {
            m_DownDokans[m_DownDokanCount] = link;
            m_DownDokanCount++;
        }
        m_Count++;
    }
    // The LINK_TYPE_* of a link of kind `kind` (0x7100561ee0).
    s32 getLinkType(const char* kind);
    // The priority of the script context ExitEvent starts.
    static const s32 EXIT_EVENT_PRIORITY = 0x10;

    // Leaves the map by the link called `name`, starting the map change when `start` is set
    // (gmap::Exit; 0x7100562de4).
    // Forgets the map's links, enter and exit, and stops the link scripts (0x7100562c10).
    void reset();
    // Runs a step of the sequences that bring the player in and take the player out by a link
    // (0x710055fc88; the field's update calls it every frame).
    void update();
    // Loads and builds the script of the links' default functions (0x710055fb74).
    void loadScript();
    void exit(const char* name, bool start);
    // The same, then runs the link's exit function as a script of `owner` (gmap::ExitEvent;
    // 0x7100563180).
    void exitEvent(gmap::Gmap* gmap, const char* name, s32 priority);
    // Brings the player in by the link m_EntryBeroName: stops the player and runs the link's enter
    // function (0x7100562094).
    void enterEvent();
    // The priority of the script context enterEvent starts.
    static const s32 ENTER_EVENT_PRIORITY = 1;
    // Selects the links that share the locator of the link called `name` (0x7100563aa4).
    void selectSameLocateLink(const char* name);
    // The fades of the map change by the link called `name`, or null (0x7100563d6c, 0x7100563e64).
    const char* getExitFadeOut(const char* name);
    const char* getNextFadeIn(const char* name);

    // Builds the links' controls and empties the links (0x710055ee84).
    Manager();
    virtual ~Manager();  // 0x710055f7f0

    void initialize() {
        if (!m_OwnsScript) {
            m_OwnsScript = true;
        }
    }

    // The destructor releases m_Script while set.
    bool m_OwnsScript;  // 0x8
    u8 pad_9[0xc - 0x9];
    u32 m_Flags;
    // The side of the map the player arrives on: SIDE_FRONT, or SIDE_BACK when the link the exit
    // leads to is a background one.
    s32 m_ArriveSide;  // 0x10
    // The step of the sequence that brings the player into the map.
    s32 m_Step;  // 0x14
    LinkNode* m_Links[0x80];
    size_t m_Count;
    // gmap: a copy of the link the player is leaving by (empty name when there is none).
    LinkNode m_ExitLink;  // 0x420
    as::string m_EnterName;  // 0x5f8
    // A copy of the link the player entered by; exit empties it.
    LinkNode m_EnterLink;  // 0x610
    // gmap: the link the player entered the map by ("__save" after loading a save; GetEntryBeroName,
    // IsSaveEntry).
    as::string m_EntryBeroName;  // 0x7e8
    // gmap: the arrival point of the map (GetArriveID).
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
    // Where the player arrives without a link: x, y, z and the angle.
    f32 m_ArrivePos[4];  // 0x9a8
    ctrl::CtrlBase* m_Ctrls[LINK_TYPE_COUNT];  // 0x9b8
    // The links of kind "土管：下" (a pipe that leads down).
    LinkNode* m_DownDokans[0x80];  // 0xa20
    size_t m_DownDokanCount;       // 0xe20
    // Cleared by reset and with m_Ready; nothing in main sets it.
    bool m_Started;  // 0xe28
    bool m_CourseCaption;  // 0xe29: gmap::EnableCourseCaption, DisableCourseCaption
    // The links of the map have been set up (0x710056113c); the field clears it on leaving.
    bool m_Ready;  // 0xe2a
    u8 pad_e2b[0xe30 - 0xe2b];
    // gmap: where the player came from (GetLastStageId, GetLastCourseId, GetLastMapId) and the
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

// The function run by default when the player enters by a link of type `type`.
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

// The function run by default when the player leaves by a link of type `type`.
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

// The field's collision (wld::fld::col::Manager) is in wld/fld/col/manager.h.

namespace maplink {

}  // namespace maplink
}  // namespace fld
}  // namespace wld


// What a hit face carries besides its geometry, as CFaceHitQuery::FaceInfo (0x18 bytes):
// checkSegmentScene copies the face's info into it whole.
struct CollisionHitInfo {
    u64 m_Attribute;             // 0x00
    u32 m_Word28;                // 0x08
    u32 m_Face;                  // 0x0c
    u16 m_Material;              // 0x10: the mesh hit (SegmentHit::m_Mesh); CollisionHit sets it
    u8 pad_12[0x18 - 0x12];
};
static_assert(sizeof(CollisionHitInfo) == 0x18, "CollisionHitInfo layout");
static_assert(offsetof(CollisionHitInfo, m_Material) == 0x10, "CollisionHitInfo layout");

// The hit of a CollisionResult: the face's info as a base (main copies it apart from the
// distance after it), then where the segment met the face.
struct CollisionHit : CollisionHitInfo {
    // The "no mesh" material is set after the vectors are zeroed.
    CollisionHit() { m_Material = 0xfffe; }

    f32 m_HitDistance;           // 0x18
    math::Vec3 m_Normal;         // 0x20
    math::Vec3 m_Pos;            // 0x30
    math::Vec3 m_Contact;        // 0x40
};
static_assert(sizeof(CollisionHit) == 0x50, "CollisionHit layout");
static_assert(offsetof(CollisionHit, m_HitDistance) == 0x18, "CollisionHit layout");
static_assert(offsetof(CollisionHit, m_Contact) == 0x40, "CollisionHit layout");

// The collision test of a segment against the field's collision (0x7100212f34, beside the
// CCollisionScene code). Only what the natives use is mapped.
struct CollisionResult {
    const void* m_Object = nullptr;
    f32 m_Distance = __FLT_MAX__;
    u8 pad_c[0x10 - 0xc];
    const char* m_Shape = nullptr;  // 0x10: the name of the part or mesh hit
    // 0x18-0x20 is an alignment hole: main's copies skip it.
    alignas(16) CollisionHit m_Hit;  // 0x20
};
static_assert(sizeof(CollisionResult) == 0x70, "CollisionResult");

struct CollisionSegment {
    CollisionSegment() {}
    CollisionSegment(const math::Vec3& start, const math::Vec3& end) : m_Start(start), m_End(end) {}

    math::Vec3 m_Start;
    math::Vec3 m_End;
};

// A non-virtual wrapper around the field's collision. The class has no RTTI of its own; its name is in
// the type of the std::bind that StartGame makes of its main (0x7100ec0958).
class CollisionMap;  // global/c_collision_scene.h
struct FaceHitList;  // global/c_collision_scene.h
struct FaceHitListDeleter;
namespace collision {
class Manager {
public:
    // True when `segment` hits something of the kinds in `mask`; `result` gets the nearest hit.
    bool checkSegment(CollisionResult* result, const CollisionSegment& segment, const void* ignore, u64 mask);
    // The same against the floor kinds (0x7100212e6c).
    bool checkFloor(const CollisionSegment& segment, CollisionResult* result);
    // Drops the map's collision data (0x710021203c).
    void unload();
    // Makes `mesh` the map's collision: a new CheckCTree for the scene (main only has it inlined in
    // MapBase::load; the name is invented).
    void setMesh(const std::shared_ptr<collision::mesh::MeshData>& mesh);
    // The same as checkSegment without a mask (0x7100213068).
    bool checkSegment(CollisionResult* result, const CollisionSegment& segment, const void* ignore);
    // The frame task of the collision (empty; "g_Collision->main", 0x71002122b8).
    void main();
    // Refills the map's safety zones around `pos` (0x7100213524; script SearchSafetyZone).
    s32 searchSafetyZone(math::Vec3& out, const math::Vec3& pos, f32 width, f32 height, f32 depth,
                         const math::Vec3& dir, u64 mask, u32 flags);
    // The shape test of the shapes `a` and `b` (holders with their std::type_info at 0x08) on the
    // data `dataA` and `dataB`; with `pos`, the test that also gives the hit position (0x710021400c).
    bool checkShapes(const void* a, const void* b, const void* dataA, const void* dataB, math::Vec3* pos);
    // The collision step of the frame for the characters `chrs` (0x71002142a4).
    void update(const std::vector<wld::chr::Chr*>& chrs);
    // The faces of kinds `mask` the segment from `start` to `end` meets, at most `max`; null when
    // there are none (0x710021f664).
    std::unique_ptr<FaceHitList, FaceHitListDeleter> collectFaces(const math::Vec3& start, const math::Vec3& end,
                                                                   u64 mask, u32 max);

    CollisionMap* m_Scene;       // 0x00
    wld::chr::HitShape* m_MapHitShape;  // 0x08
};
static_assert(sizeof(Manager) == 0x10, "Manager layout");
static_assert(offsetof(Manager, m_MapHitShape) == 0x8, "Manager layout");
}  // namespace collision
// The name most of the code knows it by.
typedef collision::Manager CollisionWorld;

// The collision kinds the field's floor tests use.
const u64 COLLISION_MASK_FLOOR = 0x0210b6c004318b15;

// The field's collision (0x7102525078).
extern CollisionWorld* g_CollisionScene;
// btl: classes of other areas that the battle natives use.
#include "wld/handle.h"
// Script value types the battle natives take or return; the battle code only passes them on.
namespace as {
class ContextHandle;  // script type as::ContextHandle
class Variable;       // script type as::Variable
}  // namespace as
namespace eft {
class Handle;  // script type eft::Handle
}  // namespace eft
namespace snd {
class VoiceHandle;  // script type snd::VoiceHandle
}  // namespace snd
// Handles registered under the script namespaces of the field (chr, npc, party); their C++
// classes are not known yet.
namespace chr {
class Handle;
}  // namespace chr
namespace npc {
class Handle;
}  // namespace npc
namespace party {
class Handle;
}  // namespace party

// ---- field states: sound functions the field's states call ----------------------------------
namespace snd {
// Whether the sound groups pushed last are loaded (0x7100089810).
bool IsGroupLoaded();
}  // namespace snd

// ---- maps (end_00, gor_*, ...): declarations of other areas the map natives use --------------
namespace as {
// The script engine the manager creates at start-up (0x7102502488); end_00's dictionaries look
// their key array type up in it.
extern asIScriptEngine* g_ScriptEngine;
}  // namespace as

// ---- chr natives: classes of other areas that the character natives use -----------------------
// A sound actor: what voices play from.
#include "snd/actor.h"

// ---- cases: the checks of the field's event cases (wld::fld::cases::Check_*) -----------------
// A check holds no state: the cases natives share one instance of each (instance()).
namespace wld {
namespace fld {
namespace cases {

// A case that runs when the script asks (cases::DbgEntryTest).
class Check_DbgTest : public ObjCheck {
public:
    bool check(Obj* obj, chr::Chr* chr) override;
    static Check_DbgTest* instance() {
        static Check_DbgTest s_Instance;
        return &s_Instance;
    }
};

// A character touches a hit object.
class Check_HitObjTrigger : public ObjCheck {
public:
    struct Param {
        Param() : m_Flags(0) {}
        // Cleared as one halfword by the constructor.
        union {
            u16 m_Flags;
            struct {
                bool m_Touching;  // 0x0: touched last frame
                bool m_Pending;   // 0x1: the touch waits for the case to run (cleared by run)
            };
        };
    };

    bool check(Obj* obj, chr::Chr* chr) override;  // 0x7100571640
    void run(Obj* obj, chr::Chr* chr) override;    // 0x71005717e4
    static Check_HitObjTrigger* instance() {
        static Check_HitObjTrigger s_Instance;
        return &s_Instance;
    }
};
static_assert(sizeof(Check_HitObjTrigger::Param) == 0x2, "Check_HitObjTrigger::Param layout");
static_assert(offsetof(Check_HitObjTrigger::Param, m_Pending) == 0x1, "Check_HitObjTrigger::Param layout");

// A character crosses the centre of a hit object along X.
class Check_CrossObjCenterX : public ObjCheck {
public:
    struct Param {
        Param() : m_Left(false), m_Right(false), m_Side(0) {}
        bool m_Left;   // 0x0
        bool m_Right;  // 0x1
        u8 m_Side;     // 0x2
    };

    bool check(Obj* obj, chr::Chr* chr) override;  // 0x71008b7088
    void run(Obj* obj, chr::Chr* chr) override;    // 0x71008b7b5c
    static Check_CrossObjCenterX* instance() {
        static Check_CrossObjCenterX s_Instance;
        return &s_Instance;
    }
};
static_assert(sizeof(Check_CrossObjCenterX::Param) == 0x3, "Check_CrossObjCenterX::Param layout");
static_assert(offsetof(Check_CrossObjCenterX::Param, m_Side) == 0x2, "Check_CrossObjCenterX::Param layout");

// A character leaves a hit object.
class Check_HitObjRelease : public ObjCheck {
public:
    struct Param {
        Param() : m_Flags(0) {}
        // Cleared as one halfword by the constructor.
        union {
            u16 m_Flags;
            struct {
                bool m_Touching;  // 0x0: touched last frame
                bool m_Pending;   // 0x1: the release waits for the case to run (cleared by run)
            };
        };
    };

    bool check(Obj* obj, chr::Chr* chr) override;  // 0x710057146c
    void run(Obj* obj, chr::Chr* chr) override;    // 0x71005715d4
    static Check_HitObjRelease* instance() {
        static Check_HitObjRelease s_Instance;
        return &s_Instance;
    }
};
static_assert(sizeof(Check_HitObjRelease::Param) == 0x2, "Check_HitObjRelease::Param layout");
static_assert(offsetof(Check_HitObjRelease::Param, m_Pending) == 0x1, "Check_HitObjRelease::Param layout");

// A character pushes against a hit object for a time.
class Check_HitObjPushMsec : public ObjCheck {
public:
    struct Work {
        explicit Work(f32 msec) : m_Elapsed(0) { m_Msec = msec; }
        f32 m_Msec;
        f32 m_Elapsed;  // the milliseconds pushed so far (check adds the frame's)
    };

    bool check(Obj* obj, chr::Chr* chr) override;
    static Check_HitObjPushMsec* instance() {
        static Check_HitObjPushMsec s_Instance;
        return &s_Instance;
    }
};

// The script opens the pause menu.
class Check_CallMenu : public ObjCheck {
public:
    bool check(Obj* obj, chr::Chr* chr) override;
    static Check_CallMenu* instance() {
        static Check_CallMenu s_Instance;
        return &s_Instance;
    }
};

// The player calls the partner.
class Check_CallParty : public ObjCheck {
public:
    bool check(Obj* obj, chr::Chr* chr) override;
    static Check_CallParty* instance() {
        static Check_CallParty s_Instance;
        return &s_Instance;
    }
};

// The areas of the area checks (names provisional; what sets them is not known): a box turned
// by a matrix, given by its half sizes, its centre and the matrix's rows, and a sphere.
struct AreaBox {
    f32 m_HalfSize[3];
    u8 pad_c[0x10 - 0xc];
    const math::Vec3* m_Center;  // 0x10
    const f32 (*m_Rows)[4];      // 0x18: three rows of a 3x4 matrix, the translation last
};
static_assert(offsetof(AreaBox, m_Rows) == 0x18, "AreaBox layout");
struct AreaSphere {
    math::Vec3 m_Center;
    f32 m_Radius;  // 0x10
};
static_assert(sizeof(AreaSphere) == 0x20, "AreaSphere layout");
static_assert(offsetof(AreaSphere, m_Radius) == 0x10, "AreaSphere layout");

// A character enters the area of a hit object.
class Check_HitObjAreaIn : public ObjCheck {
public:
    // FIXME: the layout was a math::Vec3, a character and the flag; the checks (0x7100570c84,
    // 0x71005710a8) read a pointer at 0, the box at 8, the sphere at 0x10 and the flag at 0x18.
    struct Param {
        Param() : m_Hit(nullptr), m_Box(nullptr), m_Sphere(nullptr), m_Inside(false) {}
        void* m_Hit;                 // 0x00: cleared when the case is set up
        const AreaBox* m_Box;        // 0x08
        const AreaSphere* m_Sphere;  // 0x10
        bool m_Inside;               // 0x18: inside last frame
    };

    void onEntry(Obj* obj) override;               // 0x7100570c0c
    bool check(Obj* obj, chr::Chr* chr) override;  // 0x7100570c84
    static Check_HitObjAreaIn* instance() {
        static Check_HitObjAreaIn s_Instance;
        return &s_Instance;
    }
};
static_assert(sizeof(Check_HitObjAreaIn::Param) == 0x20, "Check_HitObjAreaIn::Param layout");
static_assert(offsetof(Check_HitObjAreaIn::Param, m_Inside) == 0x18, "Check_HitObjAreaIn::Param layout");

// A character leaves the area of a hit object.
class Check_HitObjAreaOut : public ObjCheck {
public:
    // The same layout as Check_HitObjAreaIn::Param (see its FIXME).
    struct Param {
        Param() : m_Hit(nullptr), m_Box(nullptr), m_Sphere(nullptr), m_Inside(false) {}
        void* m_Hit;
        const AreaBox* m_Box;
        const AreaSphere* m_Sphere;
        bool m_Inside;
    };

    void onEntry(Obj* obj) override;               // 0x7100571030
    bool check(Obj* obj, chr::Chr* chr) override;  // 0x71005710a8
    static Check_HitObjAreaOut* instance() {
        static Check_HitObjAreaOut s_Instance;
        return &s_Instance;
    }
};

// A script value becomes true: a bool, an as::Variable or what a script function returns.
class Check_VariableIsTrue : public ObjCheck {
public:
    class Param {
    public:
        Param()
            : m_Variable(nullptr),
              m_Flag(nullptr),
              m_Getter(nullptr),
              m_GetterContext(nullptr),
              m_Script(),
              m_Context(),
              m_Value(false),
              m_Changed(false),
              m_Done(false) {}
        virtual ~Param() {
            if (m_Getter != nullptr) {
                m_Getter->Release();
            }
            delete[] m_GetterContext;
        }

        // Reads the value from what `getter` returns, run in the calling script (0x7100571a84).
        void setGetter(asIScriptFunction* getter);

        as::Variable* m_Variable;      // 0x8
        bool* m_Flag;                  // 0x10
        asIScriptFunction* m_Getter;   // 0x18
        u8* m_GetterContext;           // 0x20
        as::ScriptHandle m_Script;     // 0x28: the script the getter runs in
        as::ContextHandle m_Context;   // 0x40: the context that runs the getter
        bool m_Value;    // 0x58
        bool m_Changed;  // 0x59
        // Set when the case has run; ResetVariableIsTrue clears it.
        bool m_Done;  // 0x5a
    };

    bool check(Obj* obj, chr::Chr* chr) override;  // 0x7100571c94
    void run(Obj* obj, chr::Chr* chr) override;    // 0x7100571eb8
    static Check_VariableIsTrue* instance() {
        static Check_VariableIsTrue s_Instance;
        return &s_Instance;
    }
};
static_assert(sizeof(Check_VariableIsTrue::Param) == 0x60, "Check_VariableIsTrue::Param layout");
static_assert(offsetof(Check_VariableIsTrue::Param, m_Done) == 0x5a, "Check_VariableIsTrue::Param layout");

// The player talks to a character: the access balloon shows over it.
class Check_Access : public ObjCheck {
public:
    struct Param {
        explicit Param(s32 balloon) : m_BalloonType(balloon) {}
        s32 m_BalloonType;  // the balloon shown (script chr::BalloonType_*)
    };

    void onEntry(Obj* obj) override;                 // 0x710056fa04
    bool check(Obj* obj, chr::Chr* chr) override;    // 0x710056fb00
    void onCancel(Obj* obj) override;                // 0x710056fc78
    void onUncancel(Obj* obj) override;              // 0x710056fcc8
    // Shows the balloon of `obj` over the character its locator names (0x710056fa20).
    static void ShowBalloon(Obj* obj);
    // Out of line (check_access.cpp): EntryAccessCore and shop's Setup_core reach the instance's
    // guard directly, as a static promoted by the link-time import.
    static Check_Access* instance();
};

}  // namespace cases
}  // namespace fld
}  // namespace wld

// ---- window and msg natives: the HUD counters and the select window's opening -----------------
#include "ui/hud/select_window.h"

namespace ui {
namespace hud {

// The kinds of counter the HUD shows over the window natives (CounterWork::kind).
const s32 COUNTER_COIN = 0;
const s32 COUNTER_SHINE = 1;       // shine sprites (pouch superCoin)
const s32 COUNTER_STAR_PIECE = 2;

// The counter the window natives open (0x7102604840): which entry of g_CounterEntries shows it,
// and the value it shows, which runs towards the pouch's.
struct CounterWork {
    s32 entry;
    s32 value;
    u32 frame;  // 0x8: the value moves on odd frames (CounterDisp)
    s32 kind;  // COUNTER_*
};
static_assert(sizeof(CounterWork) == 0x10, "CounterWork layout");
static_assert(offsetof(CounterWork, frame) == 0x8, "CounterWork layout");

// One counter window of the HUD (0x68 bytes).
struct CounterDesc;
struct CounterEntry {
    u32 flags;  // COUNTER_ENTRY_*
    s32 state;  // COUNTER_STATE_*
    s32 timer;
    s32 alpha;      // 0x0c: 0-255
    f32 scale;      // 0x10
    f32 offset;     // 0x14: the slide of the opening and closing
    s32 rect[4];    // 0x18: x, y, width and height (from the desc)
    const CounterDesc* desc;  // 0x28
    void* work;     // 0x30: the window's work (CounterWork for a counter)
    s32 priority;   // 0x38: draw priority
    u8 pad_3c[0x40 - 0x3c];
    std::string text;  // 0x40: cleared when the window opens; the help text of a help window
    union {
        u64 param;  // 0x58: cleared when the window opens (GC WinMgrEntry param)
        struct {
            s32 scroll;  // 0x58: the first help line shown (two at a time)
            s32 lines;   // 0x5c: the help text's lines
        };
    };
    u8 pad_60[0x68 - 0x60];
};
static_assert(sizeof(CounterEntry) == 0x68, "CounterEntry layout");
static_assert(offsetof(CounterEntry, desc) == 0x28, "CounterEntry layout");
static_assert(offsetof(CounterEntry, lines) == 0x5c, "CounterEntry layout");
// What kind of window an entry is (GC WinMgrDesc; 0x7100ef2d00 for the counters).
struct CounterDesc {
    s32 openStyle;  // 0x00: 0 slides, 1 fades, 2 appears at once
    s32 type;       // 0x04: window border style
    s32 margin;     // 0x08: frame margin
    s32 rect[4];    // 0x0c: copied to CounterEntry::rect
    u32 color;      // 0x1c: window color
    void (*main)(CounterEntry* entry);  // 0x20
    void (*disp)(CounterEntry* entry);  // 0x28
};
static_assert(sizeof(CounterDesc) == 0x30, "CounterDesc layout");
static_assert(offsetof(CounterDesc, disp) == 0x28, "CounterDesc layout");
const s32 COUNTER_ENTRY_COUNT = 32;
const u32 COUNTER_ENTRY_ACTIVE = 0x1;
const u32 COUNTER_ENTRY_SHOWN = 0x2;
const u32 COUNTER_ENTRY_ANIMATING = 0x4;
const u32 COUNTER_ENTRY_CLOSING = 0x8;
const s32 COUNTER_STATE_OPEN = 1;
const s32 COUNTER_STATE_CLOSE = 2;

// The HUD's counter windows (0x7102604888). Hidden: main reaches it directly from the natives.
extern __attribute__((visibility("hidden"))) CounterEntry* g_CounterEntries;

// Opens the counter of `kind` and gives its work (0x71009710d0).
void OpenCounter(s32 kind, CounterWork** work);
// Opens the select window of `kind` and gives its work (0x7100971d10).
// Runs the item select window over the items `items` (indices into the item table, -1 ends the
// list), creating it first when `create`; true once an item is chosen, given in `item` and `cursor`
// (0x7100970980).
s32 RunItemSelectWindow(bool create, void** work, const s32* items, s32* item, s32* cursor, std::string title);
SelectWork* OpenSelectWindow(const SelectValue& kind, s32 addItem, s32 useAddItem, bool allowCancel, bool restoreCursor);
// Opens the item select window over `items` (indices into the item table, -1 ends the list),
// with `addItem` listed first when not empty (0x7100970770).
void OpenItemSelectWindow(const s32* items, std::string addItem);
// Opens the item select window of kind `type`, with `addItem` listed first when not empty, and
// gives its work (0x7100970860).
void OpenItemSelectIndexWindow(void** work, s32 type, std::string addItem);
// Runs the select window of kind `type`, opening it first when `create`; true once a row is
// chosen, given in `index` and its label in `label` (0x7100970b10).
s32 RunSelectWindow(bool create, void** work, s32 type, s32* index, std::string* label, bool restoreCursor);
// The same for a window SelectIndex_Create opened (0x7100970de0).
s32 RunOpenedSelectWindow(bool create, void** work, s32* index, std::string* label);

}  // namespace hud
}  // namespace ui
