#pragma once

// The field's crowd NPCs (the script namespace `nannpc`): a table of simple NPCs that the script
// names by a six-digit hexadecimal index. The table and its code live outside the natives
// (0x710045bb50 onward). Only what the natives use is mapped; the names are
// the natives'.

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "math/matrix.h"
#include "math/vector.h"
#include "mem/manager.h"
#include "pouch/pouch.h"
#include "types.h"

namespace fs {
class ResFile;
}
namespace gfx {
namespace models {
class ExtObj;
}
}

namespace wld {
namespace fld {
namespace nannpc {

// The paper model of a crowd NPC (the class has no RTTI). It is the NPC's pose of the large
// crowd (MassNpc, one of MassWork::table): AddNpc gives the NPC the pose of its slot.
struct Paper {
    u32 flags;                // 0x00 (nannpc::PpFlagOn, PpFlagOff)
    f32 dir;                  // 0x04: the NPC's direction, negated (UpdateWithAnime)
    f32 shadowY;              // 0x08 (nannpc::SetShadowPos)
    u8 pad_c[0x10 - 0xc];
    math::Mtx44 mtx;          // 0x10: identity until the crowd's job turns it (InitPoses)
    s32 texId;                // 0x50: the entry drawn, the NPC's motion (UpdateWithAnime)
    f32 alpha;                // 0x54: 0 to 1 (end_00's nannpc_set_alpha)
    f32 ry;                   // 0x58 (nannpc::GetPaperRy)
    u8 pad_5c[0x60 - 0x5c];
    f32 reqRy;                // 0x60 (nannpc::GetPaperReqRy)
    u8 pad_64[0x70 - 0x64];
    math::Vec3 pos;           // 0x70: the NPC's position, or y -1000 while it is hidden
    math::Vec3 scale;         // 0x80
    f32 basePosX;             // 0x90
    f32 basePosY;             // 0x94
    f32 rotX;                 // 0x98
    f32 rotZ;                 // 0x9c
    f32 rotCenterX;           // 0xa0
    f32 rotCenterY;           // 0xa4
    bool fixPeraDir;          // 0xa8 (nannpc::FixPeraDir)
    bool fixPeraDirChanged;   // 0xa9
};
static_assert(sizeof(Paper) == 0xb0, "Paper layout");
static_assert(offsetof(Paper, scale) == 0x80, "Paper layout");
static_assert(offsetof(Paper, fixPeraDirChanged) == 0xa9, "Paper layout");

// The number of script work values of a crowd NPC (nannpc::GetWork, SetWork).
const s32 WORK_COUNT = 6;

// One crowd NPC (0xf0 bytes).
struct NanNpc {
    char name[0x10];          // 0x00: the index as "%06x"
    Paper* paper;             // 0x10
    u16 flags;                // 0x18 (nannpc::NFlagOn, NFlagOff, NFlagCheck)
    u8 pad_1a[0x20 - 0x1a];
    math::Vec3 pos;           // 0x20
    math::Vec3 hpos;          // 0x30 (nannpc::SetHPos)
    math::Vec3 prevPos;       // 0x40: set with the position
    math::Vec3 velocity;      // 0x50: the push Separate adds up and applies (provisional name)
    f32 height;               // 0x60 (nannpc::SetSize)
    f32 width;                // 0x64
    // The field clock when a timed move started (nannpc::MovePosition2, JumpPosition).
    s64 startTime;            // 0x68
    // The motion ids the crowd's update steps through (UpdateWithAnime), ended by -1, or null; the
    // number of them it uses; and the motion shown.
    const s16* animeTable;    // 0x70
    s16 animeNum;             // 0x78
    s16 anime;                // 0x7a
    f32 dir;                  // 0x7c
    void (*update)(NanNpc*);  // 0x80: the map's own behaviour of this NPC (muj_00, muj_20, gor_00)
    union {
        struct {
            s32 mode;         // 0x88: its state, set by the map's natives
            s32 subMode;      // 0x8c: a second value of the map's natives (end_00: the motion;
                              // gor_00: the msec to wait)
            s32 frameNum;     // 0x90: gor_00: the frames the run takes
        };
        // nannpc::JumpPosition: the start position in 1/10000 units.
        s32 jumpStart[3];     // 0x88
    };
    s32 slot;                 // 0x94: gor_00: the NPC's index in the crowd
    union {
        // nannpc::JumpPosition: the t^2 and t coefficients of the jump's height.
        f32 jumpA;            // 0x98
        f32 speed;            // gor_00: the run's speed per frame
    };
    union {
        f32 lag;              // 0x9c: a random wait before the motion starts (muj_00 suifu_set_anime_lag)
        f32 jumpB;
        f32 moveDir;          // gor_00: the run's direction
    };
    f32 frame;                // 0xa0: gor_00: the frames run so far
    f32 optionY;              // 0xa4: a height the map's natives add to the position (muj_10 suifu_option_func)
    u8 pad_a8[0xb0 - 0xa8];
    // nannpc::MovePosition2: where the move started.
    math::Vec3 moveStart;     // 0xb0
    // muj_20: where the NPC's leap or leave ends.
    math::Vec3 moveEnd;       // 0xc0
    // The map's own work of this NPC (muj_00's tobikakaru_init points it at a TobiWork).
    void* userWork;           // 0xd0
    s32 work[WORK_COUNT];     // 0xd8
};
static_assert(sizeof(NanNpc) == 0xf0, "NanNpc layout");
static_assert(offsetof(NanNpc, height) == 0x60, "NanNpc layout");
static_assert(offsetof(NanNpc, mode) == 0x88, "NanNpc layout");
static_assert(offsetof(NanNpc, work) == 0xd8, "NanNpc layout");

// One crowd NPC of a map's list (0x18 bytes): its character, motion and motion frame. A null
// character ends the list.
struct Entry {
    const char* chr;    // 0x00
    const char* anime;  // 0x08
    f32 frame;          // 0x10
};
static_assert(sizeof(Entry) == 0x18, "Entry layout");
static_assert(offsetof(Entry, frame) == 0x10, "Entry layout");

// The crowd's set-up (0x710045c600): `count` NPCs from `entries`, with the motion pairs
// `animeIds` (optional) and the large crowd's init and main hooks (null: the defaults,
// InitPoses and Main). It clears g_Work and installs the default main hook.
void Setup(const Entry* entries, const u16* animeIds, void (*init)(), void (*main)(), s32 count);
// The set-up of the large crowd (0x710045d620; the GameCube release's extEntry): `count` poses
// drawn with the models of `entries`; `init` runs once, `main` every frame the game runs and
// `main2` every frame (null for none).
void SetupWithCount(s32 count, const Entry* entries, void (*init)(), void (*main)(), void (*main2)());
// The default hooks Setup gives the large crowd and g_Work (0x710045c3c0-0x710045cb60): each
// NPC's update; the sort of the draw order by depth (main2); the poses' reset (init); and the
// three Work hooks in order (main).
void Update();
void Sort();
void InitPoses();
void Main();
// The comparison of Sort: the deeper SortEntry first (0x710045d3c0).
s32 CompareSort(const void* a, const void* b);
// The large crowd's entry `index`: its animation's frame, the animation put back at frame 0, and
// whether the animation plays (0x710045ee30, 0x710045efc0, 0x710045f170).
f32 GetEntryAnimeFrame(s32 index);
void ResetEntryAnime(s32 index);
void SetEntryAnimePlay(s32 index, bool play);
// Releases what SetupWithCount set up (0x710045e6c0; not decompiled yet): rsh_05's MoamoaExit and
// hei_10's evt_chorobon_wait call it when the crowd is done. It clears the work in use
// (GetMassWork) and frees what the set-up allocated.
void ReleaseWithCount();
// The main hook the maps install after the set-up (0x710045c470; not decompiled yet): each NPC's
// update, then its motion stepped through its motion table.
void UpdateWithAnime();
// A sub hook the maps install (Work::subFunc; 0x710045bb50): it pushes each
// crowd NPC with NanNpc::flags 4 out of the others' width.
void Separate();

// How a crowd NPC is named to AddNpc: by index (formatted "%06x") or by name.
const s32 ID_INDEX = -10000000;
const s32 ID_NAME = -260000000;
const s32 ID_POINTER = -270000000;  // by name too (the btl unit work's UNITWORK_POINTER value)
struct Id {
    s32 kind;  // ID_INDEX, ID_NAME
    union {
        s64 index;
        const char* name;
    };
};
// Fills the first free slot of the table with the NPC `id` (0x710045cbb0; not decompiled yet).
// FAKE: noescape, which link-time optimisation infers in main from the function's body (the
// callers' last calls are tail calls).
void AddNpc(__attribute__((noescape)) const Id& id);
// Gives `npc` one motion of `table` (ids ended by -1): the one at `rate` (0 to 1) through the
// table, the last one for 1, or a random one for a rate outside (0x710045ce60, src/wld/fld/nannpc.cpp;
// not matching yet).
void SetAnimeTable(NanNpc* npc, const s16* table, f32 rate);
// The same for the NPC `id` (0x710045cfb0; not decompiled yet).
// FAKE: with WLD_FLD_NANNPC_ANIME_ID_NOESCAPE defined, noescape, which link-time optimisation
// infers in main for the units that import the body (muj_00's nannpc_mode_setup); elsewhere the
// `Id` escapes.
#ifdef WLD_FLD_NANNPC_ANIME_ID_NOESCAPE
void SetAnimeTable(__attribute__((noescape)) const Id& id, const s16* table, f32 rate);
#else
void SetAnimeTable(const Id& id, const s16* table, f32 rate);
#endif
// Sets (`clear` 0) or clears the NanNpc::flags `flag` of the NPC `id` (0x710045d250; not
// decompiled yet).
// FAKE: noescape: the function doesn't keep the pointer, which clang can't see from here.
void SetNFlag(__attribute__((noescape)) const Id& id, s32 clear, u32 flag);
// Sets NanNpc::height and width of the NPC `id` (0x710045cd20; not decompiled yet).
void SetSize(__attribute__((noescape)) const Id& id, f32 height, f32 width);

// The draw order of a crowd NPC (Work::sortTable): its index and depth.
struct SortEntry {
    s32 index;  // 0x0
    f32 depth;  // 0x4: the NPC's position z
};
static_assert(sizeof(SortEntry) == 0x8, "SortEntry layout");
static_assert(offsetof(SortEntry, depth) == 0x4, "SortEntry layout");

// The crowd's work (0x710255aaf0, 0x38 bytes). The crowd's set-up (0x710045c600) clears it,
// allocates the three tables and installs the hooks; the crowd's update (0x710045cb60) calls
// the three hooks in order.
struct Work {
    NanNpc* table;          // 0x00
    SortEntry* sortTable;   // 0x08: one per NPC
    u16* animeIds;          // 0x10: ten values, copied in pairs up to an 0xffff
    s32 tableSize;          // 0x18 (nannpc::GetMaxNum)
    s32 flags;              // 0x1c (nannpc::WorkFlagOn, WorkFlagOff; NANNPCWORK_FLAG_*)
    void (*preFunc)();      // 0x20
    void (*mainFunc)();     // 0x28: by default runs each NPC's update; the maps' set-ups replace it
    void (*subFunc)();      // 0x30: set by the maps' subfunc natives
};
static_assert(sizeof(Work) == 0x38, "Work layout");
static_assert(offsetof(Work, subFunc) == 0x30, "Work layout");

// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Work g_Work;
// The name buffer the natives format an index into ("%06x", 0x710255ab28). Not part of the
// work: the set-up clears only 0x38 bytes, and the natives address it on its own.
extern __attribute__((visibility("hidden"))) char g_NameBuffer[0x10];

// One NPC of the large crowd of SetupWithCount (0xc0 bytes).
struct MassNpc {
    // The set-up's pose: identity, opaque, at the origin, scale 1.
    MassNpc() {
        flags = 0;
        dir = 0.0f;
        pad_8 = 0.0f;
        mtx = math::Mtx43::Identity();
        texId = 0;
        alpha = 1.0f;
        ry = 0.0f;
        pad_5c = 0;
        reqRy = 0.0f;
        static_cast<nn::util::Vector3f&>(pos) = nn::util::Vector3f::ConstantZero;
        static_cast<nn::util::Vector3f&>(scale) = nn::util::Vector3f::ConstantOne;
        offsetX = 0.0f;
        offsetY = 0.0f;
        rotX = 0.0f;
        rotY = 0.0f;
        pivotX = 0.0f;
        pivotY = 0.0f;
        flagA8 = false;
        flagA9 = false;
        flagAA = false;
        flagAB = false;
        setRotate = false;
        angle = 0.0f;
    }
    u32 flags;  // 0x00: cleared by jin_00's DispOff; 1 visible, 2 turned to the camera (extMain)
    f32 dir;  // 0x04
    f32 pad_8;  // stored as a float: main merges its zero with dir's, not with flags'
    u8 pad_c[0x10 - 0xc];
    math::Mtx43 mtx;  // 0x10
    s32 texId;  // 0x50: the entry drawn
    f32 alpha;  // 0x54: 1 after the set-up
    f32 ry;     // 0x58: cleared with reqRy by rsh_05's and rsh_06's MoamoaRYReset
    u32 pad_5c;
    f32 reqRy;  // 0x60
    u8 pad_64[0x70 - 0x64];
    // FAKE: anonymous unions, so Vec3's default constructor does not zero them first: main has only
    // the constructor's plain copies of the SDK's constants.
    union { math::Vec3 pos; };    // 0x70 (bom_01's bom1000_msg)
    union { math::Vec3 scale; };  // 0x80: 1 after the set-up
    f32 offsetX;       // 0x90
    f32 offsetY;       // 0x94
    f32 rotX;          // 0x98
    // A turn in degrees the battle Smorg's swarm gives two of its passengers (-60, 160;
    // provisional name).
    f32 rotY;          // 0x9c
    f32 pivotX;        // 0xa0
    f32 pivotY;        // 0xa4
    bool flagA8;       // 0xa8
    bool flagA9;       // 0xa9
    bool flagAA;       // 0xaa
    bool flagAB;       // 0xab
    // Set by the moamoa crowds' set-up (rsh_00's initMoamoa); extMain builds the rotation with
    // math::Mtx43::SetRotate when it is set.
    bool setRotate = false;    // 0xac
    u8 pad_ad[0xb0 - 0xad];
    f32 angle = 0.0f;  // 0xb0: -45 once a moamoa has appeared (rsh_00's evt_moamoa_set_one)
    u8 pad_b4[0xc0 - 0xb4];
};
static_assert(sizeof(MassNpc) == 0xc0, "MassNpc layout");
static_assert(offsetof(MassNpc, scale) == 0x80, "MassNpc layout");
static_assert(offsetof(MassNpc, pivotY) == 0xa4, "MassNpc layout");
static_assert(offsetof(MassNpc, angle) == 0xb0, "MassNpc layout");

// The work of the large crowd of SetupWithCount (0x90 bytes; 0x710255ab40). There are two, one
// for the field and one used while pouch::PouchData::gameoverNoCheck is set; the crowd's release
// (0x710045e6c0) clears the one in use. Only what the natives use is mapped.
struct MassWork {
    s32 num = 0;     // 0x00: the number of NPCs
    u8 pad_4[0x8 - 0x4];
    // The work's blocks, freed to heap 0 (main's destructor frees both through the manager).
    struct Deleter {
        template <class T>
        void operator()(T* block) const {
            mem::g_Manager->Free(block);
        }
    };
    std::unique_ptr<MassNpc[], Deleter> table;  // 0x08
    // The set-up's main hook (extMain runs it unless the menu or a pause stops the game).
    std::function<void()> main;  // 0x10
    // The set-up's entries, ended by a null character; each pose's MassNpc::texId indexes them.
    const Entry* entries = nullptr;  // 0x40
    // The model files the set-up opened, one per character.
    std::vector<fs::ResFile*> files;  // 0x48
    // The model of each character, drawn as instances.
    std::map<std::string, gfx::models::ExtObj*> models;  // 0x60
    // The instance set of its model that each entry is drawn with.
    std::unique_ptr<s32[], Deleter> entrySets;  // 0x78
    bool disp = true;  // 0x80: eki_00's SetMoamoaDisp
    u8 pad_81[0x90 - 0x81];
};
static_assert(sizeof(MassWork) == 0x90, "MassWork layout");
static_assert(offsetof(MassWork, disp) == 0x80, "MassWork layout");

extern __attribute__((visibility("hidden"))) MassWork g_MassWork[2];

// The large crowd's work in use.
inline MassWork& GetMassWork() {
    return pouch::g_PouchData->gameoverNoCheck ? g_MassWork[1] : g_MassWork[0];
}
// The same, out of line (no copy left in main: the link inlines it).
// FAKE: OUT_OF_LINE_ACCESSOR: the battle Fuzzy Horde's set-up tests its loop with it, so the loop holds a call
// before the link and is not rotated (and so not peeled) there, as in main.
MassWork& GetMassWorkOutOfLine();

}  // namespace nannpc
}  // namespace fld

namespace base {
// The large crowd's frame (0x710045e910; the GameCube release's extMain, here named by the RTTI
// of its job lambda): the main hook, the poses' matrices on the worker pool, then one instance
// per pose in its character's model.
void extMain();
}  // namespace base
}  // namespace wld
