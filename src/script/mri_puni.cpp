// The script namespace `mri_puni`: the Puni system of the Great Tree (the Punies, the Jabbies and the
// other characters it moves, the maze, the pipes and the save of the stray Punies).

#include <cmath>
#include <cstdio>
#include <cstring>
#include <list>
#include <string>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "fake.h"
#include "math/angle.h"
#include "math/vector.h"
#include "nn/util/util_VectorZeroW.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/chr/chr.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/player/manager.h"

using mri::Puni;

namespace mri {

/** The next random number. */
// FAKE: defined outside the class, so that it is inlined only at the link; written in the callers, their test
// of the sign is simplified away first.
s32 PuniSystem::Next() {
    m_RandA += m_RandB + 0x1733af91;
    s32 next = m_RandB + m_RandA;
    m_RandB = next + 0x21273f9c;
    return m_RandB;
}

/** The mazes SetMaze gives the maps: mri_06's, mri_09's with and without its wall, mri_16's and mri_17's. */
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) const u16 g_PuniMaze06[];
extern __attribute__((visibility("hidden"))) const u16 g_PuniMaze09Wall[];
extern __attribute__((visibility("hidden"))) const u16 g_PuniMaze09[];
extern __attribute__((visibility("hidden"))) const u16 g_PuniMaze16[];
extern __attribute__((visibility("hidden"))) const u16 g_PuniMaze17[];

}  // namespace mri

/** The number of pictures of a motion and the marker that closes it. */
static inline void CountMotion(const u32* frames, s32* countOut, u32* endOut) {
    u64 count = 0;
    u32 end;
again:
    end = frames[count];
    if (end < mri::PuniSystem::MOTION_END_HOLD) {
        count++;
        // FAKE: the game's loop keeps its test at the top.
        FAKE_GOTO(again);
    }
    *endOut = end;
    *countOut = static_cast<s32>(count);
}

/**
 * Gives the system the motions, starts it and creates the characters of the Puni group. The first call only
 * resets the script work and waits a frame.
 */
static void Init() {
    const mri::PuniMotionFrame* frames = mri::g_PuniMotionFrames;
    if (as::Context::running()->isFirstCall()) {
        mri::PuniScriptWork& work = mri::g_PuniScriptWork;
        work.m_EntryCount = 0;
        work.m_Entries = nullptr;
        work.m_FadeDisabled = 1;
        as::Context::running()->wait();
        return;
    }
    mri::PuniSystem* system = mri::g_PuniSystem;
    for (s32 i = 0; i < mri::PuniSystem::MOTION_COUNT; i++) {
        const u32* motion = mri::g_PuniMotions[i];
        system->m_Motions[0].m_Frames[i] = motion;
        CountMotion(motion, &system->m_Motions[0].m_Counts[i], &system->m_Motions[0].m_Ends[i]);
        motion = mri::g_TogeMotions[i];
        system->m_Motions[1].m_Frames[i] = motion;
        CountMotion(motion, &system->m_Motions[1].m_Counts[i], &system->m_Motions[1].m_Ends[i]);
    }
    mri::InitPuniSystem();
    mri::CreatePunis(mri::PUNI_MAX, reinterpret_cast<const char*>(frames), mri::InitPuniCallback, mri::UpdatePuniCallback,
                     mri::DrawPuniCallback);
    as::Context::current()->done();
}

namespace {

/** Gives the maze its heights, size and map, and a copy of the map to search. */
void SetPuniMaze(f32 maxY, f32 minY, s32 width, s32 height, s32 size, const u16* source) {
    // Written through the global each time (the stores may change it).
    mri::g_PuniMaze->m_MaxY = maxY;
    mri::g_PuniMaze->m_MinY = minY;
    mri::g_PuniMaze->m_Active = 0;
    mri::g_PuniMaze->m_Width = width;
    mri::g_PuniMaze->m_Height = height;
    mri::g_PuniMaze->m_Source = const_cast<u16*>(source);
    mri::g_PuniMaze->m_Size = size;
    mri::g_PuniMaze->m_Enabled = 1;
    mri::g_PuniMaze->m_Cells = static_cast<u16*>(g_ScriptAllocator.Allocate(static_cast<size_t>(size), 0x20));
    // BUG: this copies the map onto m_Source itself (the same pointer), not into m_Cells.
    std::memcpy(mri::g_PuniMaze->m_Source, source, static_cast<u32>(mri::g_PuniMaze->m_Size));
}

}  // namespace

/** Gives the map of the system's maze mode its maze (mri_16's only once its water is down). */
static void SetMaze() {
    switch (mri::g_PuniSystem->m_MazeMode) {
    case mri::PUNI_MAZEMODE_MRI_06: {
        mri::PuniMaze* maze = mri::g_PuniMaze;
        if (maze != nullptr) {
            f32 y = mri::s_Position4.get_y();
            SetPuniMaze(y + 5.0f, y + -0.1f, 13, 5, 0x208, mri::g_PuniMaze06);
        }
        break;
    }
    case mri::PUNI_MAZEMODE_MRI_09: {
        bool wall = pouch::g_Switch->getGswf("GSWF_MRI_09_WALL");
        f32 y = mri::s_Position5.get_y();
        f32 top = y + 15.0f;
        f32 bottom = y + -0.1f;
        mri::PuniMaze* maze = mri::g_PuniMaze;
        if (wall) {
            if (maze != nullptr) {
                SetPuniMaze(top, bottom, 7, 6, 0x150, mri::g_PuniMaze09Wall);
            }
        } else if (maze != nullptr) {
            SetPuniMaze(top, bottom, 7, 6, 0x150, mri::g_PuniMaze09);
        }
        break;
    }
    case mri::PUNI_MAZEMODE_MRI_16:
        if (pouch::g_Switch->getGswf("GSWF_MRI_16_WATER")) {
            mri::PuniMaze* maze = mri::g_PuniMaze;
            if (maze != nullptr) {
                f32 y = mri::s_Position8.get_y();
                SetPuniMaze(y + -26.9f, y + -32.0f, 11, 9, 0x318, mri::g_PuniMaze16);
            }
        }
        break;
    case mri::PUNI_MAZEMODE_MRI_17: {
        mri::PuniMaze* maze = mri::g_PuniMaze;
        if (maze != nullptr) {
            f32 y = mri::s_Position9.get_y();
            SetPuniMaze(y + 15.0f, y + -0.1f, 5, 5, 200, mri::g_PuniMaze17);
        }
        break;
    }
    }
    as::Context::current()->done();
}

/** Moves Puni `num` to `pos` (its height kept) at `speed` units a second. */
static void MovePosition2(s32 num, math::Vec3 pos, f32 speed) {
    Puni& puni = mri::g_Punis[num];
    if (as::Context::running()->isFirstCall()) {
        puni.m_StartTime = pouch::g_PouchData->fieldTime;
        puni.m_MoveStart = puni.m_Pos;
        puni.m_MoveEnd.set_x(pos.get_x());
        puni.m_MoveEnd.set_y(puni.m_Pos.get_y());
        puni.m_MoveEnd.set_z(pos.get_z());
    }
    f32 step = speed / 60.0f;
    f32 distance = math::Vec3Static::Distance(puni.m_MoveStart, puni.m_MoveEnd);
    if (std::isnan(distance)) {
        distance = 0.0f;
    }
    f32 frames = static_cast<f32>(mri::FieldMsecSince(puni.m_StartTime)) * 60.0f / 1000.0f;
    math::Vec3 end = puni.m_MoveEnd;
    math::Vec3 start = puni.m_MoveStart;
    if (frames < distance / step) {
        // Along the unit direction from the start to the end.
        math::Vec3 dir;
        dir = end - start;
        dir = math::Vec3Static::Normalize(dir);
        math::Vec3 offset;
        offset = dir * (step * frames);
        puni.m_Pos = start + offset;
        as::Context::running()->wait();
        return;
    }
    puni.m_Pos = end;
    puni.m_PrevPos = end;
    as::Context::current()->done();
}

/**
 * Updates the HUD's Puni counter: the Punies following the player against those the player has (the special
 * characters and GSW_MRI_PUNI_MAX). The counter blinks while Punies are missing, but in mri_08 before its
 * fight is won and in mri_11 until its fight is won.
 */
static void DispInfoSub() {
    Puni* puni = &mri::g_Punis[1];
    u32 count = 0;
    for (s64 num = 0; num < mri::MIKATA_KAZU; num++, puni++) {
        const u32 mask = mri::PUNI_FLAG_Event | mri::PUNI_FLAG_Dead | mri::PUNI_FLAG_Active | mri::PUNI_FLAG_ChibiToge;
        if ((puni->m_Flags & mask) == mri::PUNI_FLAG_Active) {
            bool stray = (puni->m_Mode & ~1) == mri::PUNI_MODE_PREHAGURE || (puni->m_Flags & mri::PUNI_FLAG_Hagure) != 0;
            count += stray ? 0 : 1;
        }
    }
    u32 max = static_cast<u32>(pouch::g_Switch->getGswf("GSWF_MRI_GUIDE")) +
              static_cast<u32>(pouch::g_Switch->getGswf("GSWF_MRI_GUIDESIS")) +
              static_cast<u32>(pouch::g_Switch->getGswf("GSWF_MRI_RIVAL")) +
              pouch::g_Switch->getGsw("GSW_MRI_PUNI_MAX");
    // The counter stays away until the fights in mri_08 and mri_11 are won. An area code is the number of the
    // map plus one, so mri_08 is 9 and mri_11 is 12.
    // FAKE: the hint puts the test for mri_11 before the one for mri_08, and FAKE_VALUE keeps `hide` a whole
    // number on the way to the next case.
    bool hide = false;
    s32 hide_val = 0;
    switch (__builtin_expect_with_probability(static_cast<u32>(mri::g_PuniSystem->m_AreaCode), 12, 0.35)) {
    case 9:
        hide = !pouch::g_Switch->getGswf("GSWF_MRI_08_WIN");
        if (mri::g_PuniSystem->m_AreaCode != 12) {
            break;
        }
        hide_val = hide;
        hide = false;
        [[fallthrough]];
    case 12:
        // FAKE: no code; from here on the compiler may not use what it knew about `hide_val`.
        FAKE_VALUE(hide_val);
        if (!pouch::g_Switch->getGswf("GSWF_MRI_11_WIN") || hide_val != 0) {
            hide = true;
        }
        break;
    }
    mri::PuniSystem* system = mri::g_PuniSystem;
    if (hide) {
        system->m_PuniNumMode = 0;
    } else if (count != max) {
        system->m_PuniNumMode = 1;
    } else {
        system->m_PuniNumMode = 0;
    }
    // Until the Punies are set up (PUNI_SYSTEMMODE_SETEND and BEROEND are the modes with bit 1).
    if (((system->m_SystemMode >> 1) & 1) == 0 || mri::g_PuniDispInfoFreeze) {
        // The counter shows the saved numbers.
        count = pouch::g_Switch->getGsw("GSW_MRI_PUNI_NUM_NOW");
        max = pouch::g_Switch->getGsw("GSW_MRI_PUNI_MAX_NOW");
        system = mri::g_PuniSystem;
        system->m_PuniNumMode = 0;
    } else {
        pouch::g_Switch->setGsw("GSW_MRI_PUNI_NUM_NOW", count & 0xff);
        pouch::g_Switch->setGsw("GSW_MRI_PUNI_MAX_NOW", max & 0xff);
    }
    if (mri::g_PuniSystem->m_PuniNumDisp != 0 && static_cast<s32>(max) > 4) {
        // The packed numbers go out as an int.
        mri::DispPuniNum(8, static_cast<s32>(max | count << 16));
    }
    as::Context::current()->done();
}

/** The NPCs of `manager` that are there. */
// FAKE: a copy of npc::Manager::getNpcList, because the game has it built into its caller here and the compiler
// would call the shared one.
static std::list<wld::fld::npc::Npc*> GetNpcList(wld::fld::npc::Manager* manager) {
    std::list<wld::fld::npc::Npc*> list;
    for (wld::chr::Chr& chr : manager->m_ChrList) {
        bool active = chr.m_ExistState != wld::chr::EXIST_STATE_REMOVED && chr.m_StateReady;
        if (active) {
            const wld::chr::ChrType* type = static_cast<const wld::chr::ChrType*>(chr.getChrType());
            wld::fld::npc::Npc* npc = nullptr;
            if (type->isKindOf(wld::fld::npc::Npc::GetStaticType())) {
                npc = static_cast<wld::fld::npc::Npc*>(&chr);
            }
            list.push_back(npc);
        }
    }
    return list;
}

/** Whether the npc exists and is ready. */
static bool IsReady(const wld::fld::npc::Npc& npc) {
    return npc.m_ExistState != wld::chr::EXIST_STATE_REMOVED && npc.m_StateReady;
}

/** Moves `pos` onto floor `floor` if that is within 5 of its height. */
static bool SnapToFloor(const mri::PuniSystem* system, s32 floor, math::Vec3& pos) {
    if (std::fabs(pos.get_y() - system->m_FloorY[floor]) <= 5.0f) {
        pos.set_y(system->m_FloorY[floor]);
        return true;
    }
    return false;
}

/** Puts `pos` on the floor within 5 of its height (the later floors first); false if there is none. */
static bool SnapToFloors(const mri::PuniSystem* system, const math::Vec3& from, math::Vec3& pos) {
    pos = from;
    bool onFloor = false;
    if (SnapToFloor(system, 0, pos))
        onFloor = true;
    if (SnapToFloor(system, 1, pos))
        onFloor = true;
    if (SnapToFloor(system, 2, pos))
        onFloor = true;
    if (SnapToFloor(system, 3, pos))
        onFloor = true;
    return onFloor;
}

/**
 * Makes the Pider enemies on the map targets the Punies run from: targets PUNI_TAR_HATE_STA on are cleared,
 * then each living Pider standing on one of the floors gets the next one, at its place on that floor.
 */
static void PidersCheck() {
    mri::PuniSystem* system = mri::g_PuniSystem;
    for (s32 i = mri::PUNI_TAR_HATE_STA; i < mri::PUNI_TAR_NUM; i++) {
        system->m_Targets[i].m_Flags &= ~(mri::PUNI_TARFLAG_Active | mri::PUNI_TARFLAG_Hate);
    }
    std::list<wld::fld::npc::Npc*> npcs = GetNpcList(wld::fld::g_Manager->m_NpcManager);
    s32 target = mri::PUNI_TAR_HATE_STA;
    for (wld::fld::npc::Npc* npc : npcs) {
        if (npc == nullptr || !IsReady(*npc) ||
            !npc->m_IsEnemy || npc->m_Dispos.isDefeated()) {
            continue;
        }
        if (std::strcmp(npc->getId(), "パイダース") != 0 && std::strcmp(npc->getId(), "パイダースOBB") != 0) {
            continue;
        }
        system = mri::g_PuniSystem;
        math::Vec3 pos;
        if (SnapToFloors(system, npc->m_Position, pos)) {
            system->m_Targets[target].m_Pos = pos;
            system->m_Targets[target].m_Flags |= mri::PUNI_TARFLAG_Active | mri::PUNI_TARFLAG_Hate;
        }
        target++;
    }
    as::Context::current()->done();
}

/**
 * Writes `pos` into the data in tenths, a byte at a time (the data is not aligned), and gives the data back
 * for SetLswData.
 */
static const mri::LswData* PackLswData(mri::LswData* data, const math::Vec3& pos) {
    u8* bytes = data->m_Bytes;
    s16 x = pos.get_x() / 0.1f;
    s16 y = pos.get_y() / 0.1f;
    bytes[1] = x;
    bytes[2] = x >> 8;
    bytes[3] = y;
    bytes[4] = y >> 8;
    s16 z = pos.get_z() / 0.1f;
    bytes[5] = z;
    bytes[6] = z >> 8;
    return data;
}

/** The height of the area's floor nearest to `y`. */
// FAKE: PuniSystem::nearestFloor written out step by step: Exit reads the second floor before the first
// difference, and the last floor before the third one is taken as the nearest.
static inline f32 NearestFloor(const mri::PuniSystem* system, f32 y) {
    f32 floor = system->m_FloorY[0];
    f32 f = system->m_FloorY[1];
    f32 distance = std::fabs(y - floor);
    f32 d = std::fabs(y - f);
    if (distance > d) {
        distance = d;
        floor = f;
    }
    f = system->m_FloorY[2];
    d = std::fabs(y - f);
    bool closer = distance > d;
    if (closer)
        distance = d;
    f32 last = system->m_FloorY[3];
    if (closer)
        floor = f;
    d = std::fabs(y - last);
    return distance > d ? last : floor;
}

/** Clears the flag data. */
// FAKE: the seven bytes are cleared as two words that overlap, the last one first, as in the game.
static inline const mri::LswData* ZeroLswData(mri::LswData* data) {
    const u32 zero = 0;
    std::memcpy(data->m_Bytes + 3, &zero, sizeof(zero));
    std::memcpy(data, &zero, sizeof(zero));
    return data;
}

/**
 * The Punies leave the map by the link the player left by: the system learns the kind of the link (a pipe up,
 * down or to a side, and whether it leads back into this map) and where the Punies walk to; the Punies
 * following the player take the exit mode, and the stray Punies keep their place in their
 * LSW_MRI_GUIDE_HAGURE words (or stay, when the link leads back into the map). Leaving for mri_00 forgets
 * every stray Puni. `kind`, `kind2` and `dir` are not read.
 */
static void Exit(s32 kind, const as::string& kind2, s32 dir, const as::string& areaname) {
    (void)kind;
    (void)kind2;
    (void)dir;
    mri::LswData data;
    f32 x;
    f32 y = 0.0f;
    f32 z = 0.0f;
    x = 0.0f;
    mri::g_PuniSystem->m_Attack = mri::PUNI_MODEALL_EXIT;
    wld::fld::maplink::Manager* links = wld::fld::g_Manager->m_MaplinkManager;
    const char* mapId = wld::fld::g_Manager->m_MapData->m_MapId;
    // The map the player goes to.
    const char* nextMap = nullptr;
    switch (links->m_ArriveSide) {
    case wld::fld::maplink::Manager::ARRIVE_LINK:
    case wld::fld::maplink::Manager::ARRIVE_SAVE:
    case wld::fld::maplink::Manager::ARRIVE_NONE:
        if (links->m_EnterName.c_str_or_null() != nullptr) {
            nextMap = links->m_EnterName.c_str_or_null();
            break;
        }
        // fallthrough
    case wld::fld::maplink::Manager::SIDE_FRONT:
    case wld::fld::maplink::Manager::SIDE_BACK:
        nextMap = links->m_ExitLink.nextMapOrNull();
        break;
    }
    bool sameMap = std::strcmp(mapId, nextMap) == 0;
    mri::g_PuniSystem->m_MapFlags &= ~mri::PUNIGP_FLAG_PIPE;
    wld::fld::maplink::LinkNode* link = links->find(links->m_LastExitNode.c_str());
    if (link != nullptr) {
        if (std::strcmp(link->m_Kind.c_str(), "土管：上") == 0) {
            mri::g_PuniSystem->m_MapFlags |= mri::PUNIGP_FLAG_PIPE_UP;
        }
        if (std::strcmp(link->m_Kind.c_str(), "土管：下") == 0) {
            mri::g_PuniSystem->m_MapFlags |= mri::PUNIGP_FLAG_PIPE_DOWN;
        }
        if (std::strcmp(link->m_Kind.c_str(), "土管：横") == 0) {
            if (std::strcmp(link->m_Dir.c_str(), "右") == 0) {
                mri::g_PuniSystem->m_MapFlags |= mri::PUNIGP_FLAG_PIPE_RIGHT;
            } else if (std::strcmp(link->m_Dir.c_str(), "左") == 0) {
                mri::g_PuniSystem->m_MapFlags |= mri::PUNIGP_FLAG_PIPE_LEFT;
            }
        }
    }
    mri::PuniSystem* system = mri::g_PuniSystem;
    system->m_MapFlags = (system->m_MapFlags & ~(mri::PUNIGP_FLAG_PIPE | mri::PUNIGP_FLAG_NOMAPCHANGE)) |
                         (system->m_MapFlags & mri::PUNIGP_FLAG_PIPE) | (sameMap ? mri::PUNIGP_FLAG_NOMAPCHANGE : 0);
    links->getPos(links->findIndex(links->m_LastExitNode.c_str()), x, y, z, true);
    f32 startX = x;
    f32 startZ = z;
    f32 endX = x;
    f32 endZ = z;
    system = mri::g_PuniSystem;
    y = NearestFloor(system, y);
    f32 endY = y;
    if ((system->m_MapFlags & mri::PUNIGP_FLAG_PIPE) != 0) {
        // Through a pipe the Punies start a little in front of it.
        // FAKE: four empty statements that make no code; `areaname` is used longer, which decides where two
        // constants of the loop below are kept.
        FAKE_BARRIER();
        FAKE_BARRIER();
        FAKE_BARRIER();
        FAKE_BARRIER();
        f32 angle = link->getDirection();
        if (std::strcmp(link->m_Kind.c_str(), "土管：横") == 0) {
            angle += 180.0f;
        }
        math::MoveDir(startX, startZ, 3.0f, angle);
        system = mri::g_PuniSystem;
    }
    system->m_WinState = 2;  // nothing reads it
    system->m_WinStartReachSq = (system->m_MapFlags & mri::PUNIGP_FLAG_PIPE) != 0 ? 0.1f : 100.0f;
    system->m_WinEndReachSq = 0.1f;
    math::Vec3 start;
    start.set_x(startX);
    start.set_y(endY);
    start.set_z(startZ);
    math::Vec3 end;
    end.set_x(endX);
    end.set_y(endY);
    end.set_z(endZ);
    system->m_WinStart = start;
    system->m_WinEnd = end;

    Puni* punis = mri::g_Punis;
    Puni* next = &punis[1];
    for (s32 num = mri::MIKATA_NUM; num <= mri::MIKATA_END; num++, next++) {
        Puni& puni = *next;
        if ((puni.m_Flags & (mri::PUNI_FLAG_Event | mri::PUNI_FLAG_Active)) != mri::PUNI_FLAG_Active) {
            continue;
        }
        if ((puni.m_Flags & mri::PUNI_FLAG_Hagure) == 0) {
            data = {};
            mri::SetLswData("LSW_MRI_GUIDE_HAGURE", puni.m_Number - 1, &data);
            mri::ResetPuni(&puni);
            bool toEntrance = std::strcmp(areaname.c_str(), "mri_00") == 0;
            puni.m_Mode = toEntrance ? mri::PUNI_MODE_STOP : mri::PUNI_MODE_EXIT;
            puni.m_SubMode = 0;
            puni.m_Anim = toEntrance ? 0 : mri::POSE_RUN_NUM;
        } else if (sameMap) {
            puni.m_Flags |= mri::PUNI_FLAG_NoExit;
        } else {
            math::Vec3 pos = puni.m_Pos;
            data.m_Area = mri::g_PuniSystem->m_AreaCode;
            mri::SetLswData("LSW_MRI_GUIDE_HAGURE", puni.m_Number - 1, PackLswData(&data, pos));
        }
    }
    if (!sameMap && std::strcmp(areaname.c_str(), "mri_00") == 0) {
        for (s32 i = 0; i < mri::MIKATA_KAZU; i++) {
            mri::SetLswData("LSW_MRI_GUIDE_HAGURE", i, ZeroLswData(&data));
        }
    }
    as::Context::current()->done();
}

/** The NPC of `handle`. */
static inline wld::fld::npc::Npc* ObjectOf(const wld::fld::npc::NpcHandle& handle) {
    return static_cast<wld::fld::npc::Npc*>(util::GetHandleObject(handle));
}

// FAKE: wld::fld::maplink::Manager::getPos declared again with a promise that it does not keep the address of
// `z`. In the game z is not read back from memory after the calls, as x and y are.
bool GetLinkPos(wld::fld::maplink::Manager& links, s32 index, f32& x, f32& y, __attribute__((noescape)) f32& z,
                bool checkGround) __asm__("_ZN3wld3fld7maplink7Manager6getPosEiRfS3_S3_b");

/** Puts the dummy characters at the map's downward pipes. */
static void SetupDokans() {
    wld::fld::maplink::Manager* links = wld::fld::g_Manager->m_MaplinkManager;
    s32 linkCount = mri::CountMapLinks();
    s32 dokanIndex = 0;
    for (s32 i = 0; i < linkCount; i++) {
        wld::fld::maplink::LinkNode* node = links->get(i);
        if (std::strcmp(node->m_Kind.c_str(), "土管：下") == 0) {
            Puni& dokan = mri::g_Punis[mri::DUMMY_NUM + dokanIndex];
            u32 flags = dokan.m_Flags;
            dokan.m_LinkIndex = i;
            dokan.m_Mode = mri::PUNI_MODE_DOKAN;
            dokan.m_PrevMode = mri::PUNI_MODE_DOKAN;
            dokan.m_Radius = mri::DOKAN_HANKEI;
            dokan.m_Flags = flags | mri::PUNI_FLAG_Active | mri::PUNI_FLAG_Option;
            f32 x = dokan.m_Pos.get_x();
            f32 y = dokan.m_Pos.get_y();
            f32 z = dokan.m_Pos.get_z();
            GetLinkPos(*links, i, x, y, z, true);
            dokan.m_Pos.Set(x, y, z);
            dokan.m_Pos.set_y(mri::g_PuniSystem->nearestFloor(y));
            dokanIndex++;
        }
    }
}

/** Puts `pos` on the floor within 10 below `from`; false if there is none. */
static bool DropToFloor(const math::Vec3& from, math::Vec3& pos) {
    math::Vec3 down(0.0f, -1.0f, 0.0f);
    f32 length = math::Vec3Static::Distance(math::Vec3::Zero(), down);
    if (!(length * length == 0.0f)) {
        math::Vec3 start(from.get_x(), from.get_y(), from.get_z());
        math::Vec3 end = start + math::Vec3(0.0f, -10.0f, 0.0f);
        CollisionSegment segment(math::Vec3(nn::util::neon::VectorZeroW(start._v)),
                                 math::Vec3(nn::util::neon::VectorZeroW(end._v)));
        // FAKE: the game clears w of the end point twice.
        segment.m_End.set_z(segment.m_End.get_z());
        CollisionResult result;
        if (g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
            pos.set_y(result.m_Hit.m_Pos.get_y());
            return true;
        }
    }
    return false;
}

/** The place on the floor under Mario, tried from a little below him first. */
static math::Vec3 MarioFloorPos(const wld::fld::player::Player* mario) {
    math::Vec3 pos = mario->m_Position + math::Vec3(0.0f, -2.5f, 0.0f);
    if (DropToFloor(pos, pos)) {
        return pos;
    }
    math::Vec3 at = mario->m_Position;
    math::Vec3 base;
    base = at;
    DropToFloor(at, base);
    return base;
}

/** Whether the trap of Puni `num` has gone off (GSW_MRI_TRAP_0 onward, eight to a word). */
static bool IsTrapUsed(s32 num) {
    char name[0x20];
    std::sprintf(name, "GSW_MRI_TRAP_%d", num >> 3);
    return (pouch::g_Switch->getGsw(name) >> (num & 7)) & 1;
}

/** The place where Puni `index` was left behind (in tenths) and its area, 0 for none. */
static s32 GetHagureData(s32 index, s32& outX, s32& outY, s32& outZ) {
    std::string group("LSW_MRI_GUIDE_HAGURE");
    mri::LswData data;
    mri::GetLswData(group, index, &data);
    const u8* bytes = data.m_Bytes;
    s32 area = data.m_Area;
    s32 x = bytes[1] | (bytes[2] << 8);
    if (bytes[2] & 0x80)
        x |= 0xffff0000;
    s32 y = bytes[3] | (bytes[4] << 8);
    if (bytes[4] & 0x80)
        y |= 0xffff0000;
    s32 z = bytes[5] | (bytes[6] << 8);
    if (bytes[6] & 0x80)
        z |= 0xffff0000;
    outX = x;
    outY = y;
    outZ = z;
    return area;
}

/** Places the Punies as the player enters the map (`kind`, `kind2` and `dir` are not read). */
static void Setup(s32 kind, s32 kind2, s32 dir) {
    (void)kind;
    (void)kind2;
    (void)dir;
    f32 x, y, z;
    x = y = z = 0.0f;
    f32 startX = 0.0f;
    f32 startZ = 0.0f;
    mri::PuniSystem* system = mri::g_PuniSystem;
    system->m_Attack = mri::PUNI_MODEALL_NORMAL;
    wld::fld::maplink::Manager* links = wld::fld::g_Manager->m_MaplinkManager;
    system->m_MapFlags &= ~mri::PUNIGP_FLAG_PIPE;
    wld::fld::maplink::LinkNode* link = links->find(links->m_EntryBeroName.c_str_or_null());
    if (link != nullptr) {
        if (std::strcmp(link->m_Kind.c_str(), "土管：上") == 0) {
            mri::g_PuniSystem->m_MapFlags |= mri::PUNIGP_FLAG_PIPE_UP;
        }
        if (std::strcmp(link->m_Kind.c_str(), "土管：下") == 0) {
            mri::g_PuniSystem->m_MapFlags |= mri::PUNIGP_FLAG_PIPE_DOWN;
        }
        if (std::strcmp(link->m_Kind.c_str(), "土管：横") == 0) {
            if (std::strcmp(link->m_Dir.c_str(), "右") == 0) {
                mri::g_PuniSystem->m_MapFlags |= mri::PUNIGP_FLAG_PIPE_RIGHT;
            } else if (std::strcmp(link->m_Dir.c_str(), "左") == 0) {
                mri::g_PuniSystem->m_MapFlags |= mri::PUNIGP_FLAG_PIPE_LEFT;
            }
        }
    }
    system = mri::g_PuniSystem;
    // The Punies fight in mri_11 and mri_08.
    if (system->m_AreaCode == 12 || system->m_AreaCode == 9) {
        system->m_MapFlags |= mri::PUNIGP_FLAG_BATTLEAREA;
    }
    if (pouch::g_Switch->getGsw("GSW_MRI_AREA_CODE") != 1) {
        Puni* puni = mri::g_Punis;
        s32 num;
        for (num = mri::MIKATA_NUM; num < mri::TEKI_NUM; num++) {
            puni++;
            if (puni->m_Flags & mri::PUNI_FLAG_NoExit) {
                puni->m_Flags &= ~mri::PUNI_FLAG_NoExit;
                continue;
            }
            if (num >= mri::DUMMY_NUM) {
                puni->m_Flags2 |= mri::PUNI_FLAG2_Dokan;
                continue;
            }
            s32 lswX;
            s32 lswY;
            s32 lswZ;
            s32 area = GetHagureData(num - 1, lswX, lswY, lswZ);
            bool stray = area != 0;
            if (stray && mri::g_PuniSystem->m_AreaCode != area)
                continue;
            if (IsTrapUsed(num))
                continue;
            u32 kindFlag;
            wld::fld::npc::Npc* npc;
            switch (num - 1) {
            case mri::GUIDE_NUM - 1:
                if (!pouch::g_Switch->getGswf("GSWF_MRI_GUIDE"))
                    continue;
                mri::g_PuniSystem->m_Guide = puni;
                npc = ObjectOf(wld::fld::npc::GetHandle(mri::GUIDESTRING.c_str(), wld::fld::npc::NpcHandle()));
                npc->show();
                kindFlag = mri::PUNI_FLAG_Guide;
                break;
            case mri::GUIDESIS_NUM - 1:
                if (!pouch::g_Switch->getGswf("GSWF_MRI_GUIDESIS"))
                    continue;
                mri::g_PuniSystem->m_GuideSis = puni;
                npc = ObjectOf(wld::fld::npc::GetHandle(mri::GUIDESISSTRING.c_str(), wld::fld::npc::NpcHandle()));
                npc->show();
                kindFlag = mri::PUNI_FLAG_GuideSis;
                break;
            case mri::RIVAL_NUM - 1:
                if (!pouch::g_Switch->getGswf("GSWF_MRI_RIVAL"))
                    continue;
                mri::g_PuniSystem->m_Rival = puni;
                npc = ObjectOf(wld::fld::npc::GetHandle(mri::RIVALSTRING.c_str(), wld::fld::npc::NpcHandle()));
                npc->show();
                kindFlag = mri::PUNI_FLAG_Rival;
                break;
            case mri::CHIBITOGE_NUM - 1:
                if (!pouch::g_Switch->getGswf("GSWF_MRI_CHIBITOGE"))
                    continue;
                mri::g_PuniSystem->m_ChibiToge = puni;
                npc = ObjectOf(wld::fld::npc::GetHandle(mri::CHIBITOGESTRING.c_str(), wld::fld::npc::NpcHandle()));
                npc->show();
                kindFlag = mri::PUNI_FLAG_ChibiToge;
                break;
            default:
                if (pouch::g_Switch->getGsw("GSW_MRI_PUNI_MAX") + mri::PUNI_NUM <= num)
                    continue;
                kindFlag = mri::PUNI_FLAG_Puni;
                break;
            }
            puni->m_Flags |= kindFlag;
            if (stray) {
                x = lswX * 0.1f;
                y = lswY * 0.1f;
                z = lswZ * 0.1f;
                puni->m_Mode = mri::PUNI_MODE_PREHAGURE;
                puni->m_Flags |= mri::PUNI_FLAG_Hagure;
            } else {
                if (std::strcmp(links->m_EntryBeroName.c_str_or_null(), "__save") != 0) {
                    GetLinkPos(*links, links->findIndex(links->m_EntryBeroName.c_str_or_null()), x, y, z, true);
                    f32 linkY = mri::g_PuniSystem->nearestFloor(y);
                    y = linkY;
                    startX = x;
                    startZ = z;
                    f32 angle = link->getDirection();
                    if (std::strcmp(link->m_Kind.c_str(), "土管：横") == 0) {
                        angle += 180.0f;
                        puni->m_ExitShrink = true;
                    } else if (std::strcmp(link->m_Kind.c_str(), "土管：下") == 0) {
                        puni->m_ExitShrink = true;
                    }
                    if (std::strcmp(link->m_Kind.c_str(), "ドア") == 0) {
                        math::MoveDir(startX, startZ, 2.0f, angle);
                    }
                    math::MoveDir(startX, startZ, 4.0f, angle);
                    f32 floorY = mri::g_PuniSystem->nearestFloor(linkY);
                    std::uniform_real_distribution<f32> distX(-1.0f, 1.0f);
                    puni->m_MoveStart.set_x(startX + distX(math::g_RandomEngine));
                    puni->m_MoveStart.set_y(floorY);
                    std::uniform_real_distribution<f32> distZ(-1.0f, 1.0f);
                    f32 moveZ = startZ + 2.5f + distZ(math::g_RandomEngine);
                    puni->m_Mode = mri::PUNI_MODE_ENTER;
                    puni->m_Flags &= ~mri::PUNI_FLAG_Atari;
                    puni->m_MoveStart.set_z(moveZ);
                } else {
                    wld::fld::player::Player* mario = wld::fld::player::GetMario();
                    wld::fld::g_Manager->m_GmapManager->getGmap();
                    math::Vec3 pos = MarioFloorPos(mario);
                    std::uniform_real_distribution<f32> distX(-0.1f, 0.1f);
                    x = pos.get_x() + distX(math::g_RandomEngine);
                    puni->m_MoveStart.set_x(x);
                    puni->m_MoveStart.set_y(pos.get_y());
                    std::uniform_real_distribution<f32> distZ(-0.1f, 0.1f);
                    z = pos.get_z() + distZ(math::g_RandomEngine);
                    puni->m_MoveStart.set_z(z);
                    y = pos.get_y();
                    puni->m_Mode = mri::PUNI_MODE_ENTER;
                }
            }
            // FAKE: no code; a second use of `stray` keeps the test above a test for zero, which decides the
            // order of the constants before the loop.
            __builtin_assume(stray || mri::g_PuniSystem != nullptr);
            puni->m_Anim = mri::POSE_NOM_NUM;
            puni->m_PrevAnim = mri::POSE_XXX_NUM;
            puni->m_SubMode = 0;
            puni->m_Pos = math::Vec3(x, y, z);
            puni->m_PrevPos = math::Vec3(x, y, z);
            puni->m_Radius = 0.6f;
            puni->m_Territory = 0.2f;
            puni->m_ParentTerritory = 0.3f;
            puni->m_Hp = mri::PUNI_PARA_HP;
            puni->m_MaxHp = mri::PUNI_PARA_HP;
            puni->m_HpAdd = mri::PUNI_PARA_HPADD;
            puni->m_HpTimer = 60.0f;
            puni->m_HpCount = mri::PUNI_PARA_HPCNT;
            puni->m_Str = mri::PUNI_PARA_STR;
            puni->m_Def = mri::PUNI_PARA_DEF;
            puni->m_Agi = mri::PUNI_PARA_AGI;
            puni->m_Damage = 0;
            puni->m_DamageCount = 0;
            puni->m_Hit = mri::PUNI_PARA_HIT;
            puni->m_EscapeHit = mri::PUNI_PARA_ESCAPEHIT;
            puni->m_HitCount = 0;
            puni->m_Leader = nullptr;
            puni->m_Follower = nullptr;
            puni->m_Target = nullptr;
            mri::ResetPuni(puni);
            puni->m_Flags |= mri::PUNI_FLAG_Mikata | mri::PUNI_FLAG_Active | mri::PUNI_FLAG_Atari;
        }
        SetupDokans();
    }
    as::Context::current()->done();
}

/**
 * Places the Jabbies around (sx, sy, sz): all of them (TEKI_KAZU) when `flag` is 1, the first few
 * (TEKI_KAZU_SMALL) when it is 2, none for any other.
 */
static void TogeSetup(s32 flag, f32 sx, f32 sy, f32 sz) {
    s32 end;
    if (flag == 1) {
        end = mri::TEKI_NUM + mri::TEKI_KAZU;
    } else if (flag == 2) {
        end = mri::TEKI_NUM + mri::TEKI_KAZU_SMALL;
    } else {
        goto done;
    }
    for (s32 num = mri::TEKI_NUM; num < end; num++) {
        Puni& puni = mri::g_Punis[num];
        // FAKE: mri::RandRange(-5, 5) written out in two steps, so that its last sums are the same as in
        // the game; the names of the two offsets matter too.
        f32 xMin = sx + -5.0f;
        f32 xMax = sx + 5.0f;
        f32 zMin = sz + -12.0f;
        f32 zMax = sz + 12.0f;
        f32 xRange = xMax - xMin;
        f32 xOffset = xRange * mri::RandRange(-0.0f, 1.0f);
        f32 x = xMin + xOffset;
        f32 zRange = zMax - zMin;
        f32 zOffset = zRange * mri::RandRange(-0.0f, 1.0f);
        f32 z = zMin + zOffset;
        u32 flags = puni.m_Flags;
        puni.m_Mode = mri::PUNI_MODE_NORMAL;
        puni.m_Number = num;
        puni.m_Anim = mri::POSE_NOM_NUM;
        puni.m_PrevAnim = mri::POSE_XXX_NUM;
        puni.m_SubMode = 0;
        puni.m_Pos = math::Vec3(x, sy, z);
        puni.m_PrevPos = math::Vec3(x, sy, z);
        puni.m_Radius = 0.6f;
        puni.m_Territory = 0.2f;
        puni.m_ParentTerritory = 0.3f;
        puni.m_Hp = mri::TOGE_PARA_HP;
        puni.m_MaxHp = mri::TOGE_PARA_HP;
        puni.m_HpAdd = mri::TOGE_PARA_HPADD;
        puni.m_HpTimer = 60.0f;
        puni.m_HpCount = mri::TOGE_PARA_HPCNT;
        puni.m_Str = mri::TOGE_PARA_STR;
        puni.m_Def = mri::TOGE_PARA_DEF;
        puni.m_Agi = mri::TOGE_PARA_AGI;
        puni.m_Damage = 0;
        puni.m_DamageCount = 0;
        puni.m_Hit = mri::TOGE_PARA_HIT;
        puni.m_EscapeHit = mri::TOGE_PARA_ESCAPEHIT;
        puni.m_HitCount = 0;
        puni.m_Flags = flags | mri::PUNI_FLAG_Teki | mri::PUNI_FLAG_Toge | mri::PUNI_FLAG_Active |
                       mri::PUNI_FLAG_Atari | mri::PUNI_FLAG_Option;
    }
done:
    as::Context::current()->done();
}

/** Clears the Punies' memory. */
static void MemInit() {
    mri::InitPuniMemory();
    as::Context::current()->done();
}

/** Runs the Punies every frame, as long as the map is open. */
static void Main() {
    mri::UpdatePuniSystem();
    as::Context::running()->wait();
}

/** Sets the heights of the area's four floors, how heights are found and the kind of maze. */
static void SetYuka(s32 ac, f32 g0, f32 g1, f32 g2, f32 g3, s32 ypostype, s32 mazetype) {
    mri::PuniSystem* system = mri::g_PuniSystem;
    system->m_AreaCode = ac + 1;
    system->m_FloorY[0] = g0;
    system->m_FloorY[1] = g1;
    system->m_FloorY[2] = g2;
    system->m_FloorY[3] = g3;
    system->m_YMode = ypostype;
    system->m_MazeMode = mazetype;
    pouch::g_Switch->setGsw("GSW_MRI_AREA_CODE", ac + 1);
    as::Context::current()->done();
}

/** Sets the place where Punies get stuck and the heights of its two layers. */
static void SetHamari(f32 x, f32 y, f32 z, f32 layer00up, f32 layer00down, f32 layer01up, f32 layer01down) {
    mri::PuniSystem* system = mri::g_PuniSystem;
    system->m_Layer00Up = layer00up;
    system->m_Layer00Down = layer00down;
    system->m_Layer01Up = layer01up;
    system->m_Layer01Down = layer01down;
    system->m_HamariPos = math::Vec3(x, y, z);
    as::Context::current()->done();
}

/** Places the enemy `num`. */
static void InitTeki(s32 num, s32 mode, f32 x, f32 y, f32 z) {
    // FAKE: no code; `num`, the mode and the flags are kept in this order across the stores.
    FAKE_VALUE(num);
    FAKE_VALUE_FP(z);
    Puni& puni = mri::g_Punis[num];
    math::Vec3 pos(x, y, z);
    puni.m_Anim = mri::POSE_NOM_NUM;
    puni.m_PrevAnim = mri::POSE_XXX_NUM;
    puni.m_SubMode = 0;
    puni.m_Damage = 0;
    puni.m_DamageCount = 0;
    puni.m_HitCount = 0;
    puni.m_Radius = 0.6f;
    puni.m_Territory = 0.2f;
    u32 flags = puni.m_Flags;
    u32 m = static_cast<u16>(mode);
    // FAKE: no code; from here on the compiler may not use what it knew about `m`.
    FAKE_VALUE(m);
    puni.m_Mode = m;
    puni.m_ParentTerritory = 0.3f;
    puni.m_Hp = mri::TOGE_PARA_HP;
    puni.m_MaxHp = mri::TOGE_PARA_HP;
    puni.m_HpAdd = mri::TOGE_PARA_HPADD;
    puni.m_HpTimer = 60.0f;
    puni.m_HpCount = mri::TOGE_PARA_HPCNT;
    puni.m_Str = mri::TOGE_PARA_STR;
    puni.m_Def = mri::TOGE_PARA_DEF;
    puni.m_Agi = mri::TOGE_PARA_AGI;
    puni.m_Hit = mri::TOGE_PARA_HIT;
    puni.m_EscapeHit = mri::TOGE_PARA_ESCAPEHIT;
    puni.m_Flags = flags | mri::PUNI_FLAG_Teki | mri::PUNI_FLAG_Toge | mri::PUNI_FLAG_Active |
                   mri::PUNI_FLAG_Atari | mri::PUNI_FLAG_Option;
    puni.m_Pos = pos;
    puni.m_PrevPos = pos;
    as::Context::current()->done();
}

/**
 * Places character `num` of the Punies (a Puni, or one of the special characters, whose NPC is shown) at (x,
 * y, z) in mode `mode`. With `check`, a special character is placed only once its GSWF is set, and a Puni
 * only if it is within GSW_MRI_PUNI_MAX.
 */
static void InitPuniSub(s32 num, u16 mode, s32 check, f32 x, f32 y, f32 z) {
    Puni* punis = mri::g_Punis;
    Puni* puni = &punis[num];
    s32 kind;
    switch (num) {
    case mri::GUIDE_NUM:
        if (check && !pouch::g_Switch->getGswf("GSWF_MRI_GUIDE")) {
            return;
        }
        wld::fld::npc::GetHandle(mri::GUIDESTRING.c_str(), wld::fld::npc::NpcHandle())->show();
        mri::g_PuniSystem->m_Guide = puni;
        kind = mri::PUNI_FLAG_Guide;
        break;
    default:
        if (check && num >= pouch::g_Switch->getGsw("GSW_MRI_PUNI_MAX") + mri::PUNI_NUM) {
            return;
        }
        kind = mri::PUNI_FLAG_Puni;
        break;
    case mri::GUIDESIS_NUM:
        if (check && !pouch::g_Switch->getGswf("GSWF_MRI_GUIDESIS")) {
            return;
        }
        wld::fld::npc::GetHandle(mri::GUIDESISSTRING.c_str(), wld::fld::npc::NpcHandle())->show();
        mri::g_PuniSystem->m_GuideSis = puni;
        kind = mri::PUNI_FLAG_GuideSis;
        break;
    case mri::RIVAL_NUM:
        if (check && !pouch::g_Switch->getGswf("GSWF_MRI_RIVAL")) {
            return;
        }
        wld::fld::npc::GetHandle(mri::RIVALSTRING.c_str(), wld::fld::npc::NpcHandle())->show();
        mri::g_PuniSystem->m_Rival = puni;
        kind = mri::PUNI_FLAG_Rival;
        break;
    case mri::CHIBITOGE_NUM:
        if (check && !pouch::g_Switch->getGswf("GSWF_MRI_CHIBITOGE")) {
            return;
        }
        wld::fld::npc::GetHandle(mri::CHIBITOGESTRING.c_str(), wld::fld::npc::NpcHandle())->show();
        mri::g_PuniSystem->m_ChibiToge = puni;
        kind = mri::PUNI_FLAG_ChibiToge;
        break;
    }
    // FAKE: the character is addressed again by a byte offset from the same base.
    Puni& p = *reinterpret_cast<Puni*>(reinterpret_cast<u8*>(punis) + num * sizeof(Puni));
    p.m_PrevAnim = mri::POSE_XXX_NUM;
    p.m_Mode = mode;
    p.m_Anim = mri::POSE_NOM_NUM;
    p.m_Radius = 0.6f;
    p.m_Territory = 0.2f;
    p.m_SubMode = 0;
    p.m_ParentTerritory = 0.3f;
    p.m_Hp = mri::PUNI_PARA_HP;
    p.m_MaxHp = mri::PUNI_PARA_HP;
    p.m_HpAdd = mri::PUNI_PARA_HPADD;
    p.m_HpTimer = 60.0f;
    p.m_HpCount = mri::PUNI_PARA_HPCNT;
    p.m_Str = mri::PUNI_PARA_STR;
    p.m_Def = mri::PUNI_PARA_DEF;
    p.m_Agi = mri::PUNI_PARA_AGI;
    p.m_Damage = 0;
    p.m_DamageCount = 0;
    p.m_Hit = mri::PUNI_PARA_HIT;
    p.m_EscapeHit = mri::PUNI_PARA_ESCAPEHIT;
    p.m_HitCount = 0;
    p.m_Follower = nullptr;
    p.m_Target = nullptr;
    p.m_Flags |= kind;
    p.m_Leader = nullptr;
    p.m_Pos = math::Vec3(x, y, z);
    p.m_PrevPos = math::Vec3(x, y, z);
    mri::ResetPuni(puni);
    p.m_Flags |= mri::PUNI_FLAG_Mikata | mri::PUNI_FLAG_Active | mri::PUNI_FLAG_Atari;
}

/** Places Puni `num`. */
static void InitPuni(s32 num, s32 mode, f32 x, f32 y, f32 z) {
    InitPuniSub(num, mode, 0, x, y, z);
    as::Context::current()->done();
}

/** Places Puni `num`, unless its flag says that it is not here. */
static void InitPuniFlag(s32 num, s32 mode, f32 x, f32 y, f32 z) {
    InitPuniSub(num, mode, 1, x, y, z);
    as::Context::current()->done();
}

/** Where Puni `num` is. */
static math::Vec3 GetPosition(s32 num) {
    math::Vec3 pos;
    pos = mri::g_Punis[num].m_Pos;
    as::Context::current()->done();
    return pos;
}

/** Moves Puni `num`. */
static void SetPosition(s32 num, f32 x, f32 y, f32 z) {
    Puni& puni = mri::g_Punis[num];
    puni.m_Pos = math::Vec3(x, y, z);
    puni.m_PrevPos = math::Vec3(x, y, z);
    as::Context::current()->done();
}

/** The direction Puni `num` faces. */
static f32 GetDir(s32 num) {
    Puni* punis = mri::g_Punis;
    as::Context::current()->done();
    return punis[num].m_Dir;
}

/** Turns Puni `num`. */
static void SetDir(s32 num, f32 dir) {
    mri::g_Punis[num].m_Dir = dir;
    as::Context::current()->done();
}

/** The motion of Puni `num`. */
static u16 GetAnim(s32 num) {
    Puni* punis = mri::g_Punis;
    as::Context::current()->done();
    return punis[num].m_Anim;
}

/** Changes the motion of Puni `num`. */
static void SetAnim(s32 num, u16 pose) {
    Puni& puni = mri::g_Punis[num];
    puni.m_Anim = pose;
    puni.m_PrevAnim = mri::POSE_XXX_NUM;
    as::Context::current()->done();
}

/**
 * Rolls Puni `num` by `setturn` a frame while it shows the rolling pose; otherwise sets its roll to
 * `setend`.
 */
static void Korokoro(s32 num, f32 setturn, f32 setend) {
    Puni* punis = mri::g_Punis;
    if (punis[num].m_Anim == mri::POSE_ROL_NUM) {
        if (as::Context::running()->isFirstCall()) {
            if (!(punis[num].m_Flags & mri::PUNI_FLAG_Puni)) {
                punis[num].m_OffsetY = 0.8f;
            } else {
                punis[num].m_RollPivotY = 0.8f;
            }
        }
        punis[num].m_Roll += setturn;
        as::Context::running()->wait();
        return;
    }
    if (!(punis[num].m_Flags & mri::PUNI_FLAG_Puni)) {
        punis[num].m_OffsetY = 0.0f;
    } else {
        punis[num].m_RollPivotY = 0.0f;
    }
    punis[num].m_Roll = setend;
    as::Context::current()->done();
}

/** Moves Puni `num` to `pos` in `msec` milliseconds. */
static void MovePosition(s32 num, math::Vec3 pos, s32 msec) {
    Puni& puni = mri::g_Punis[num];
    bool first = as::Context::running()->isFirstCall();
    pouch::PouchData* pouchData = pouch::g_PouchData;
    if (first) {
        puni.m_StartTime = pouchData->fieldTime;
        puni.m_MoveStart = puni.m_Pos;
        puni.m_MoveEnd.set_x(pos.get_x());
        puni.m_MoveEnd.set_y(puni.m_Pos.get_y());
        puni.m_MoveEnd.set_z(pos.get_z());
    }
    s32 elapsed = static_cast<s32>(
        nn::os::ConvertToTimeSpan(nn::os::Tick(pouchData->fieldTime - puni.m_StartTime)).GetMilliSeconds());
    if (elapsed < msec) {
        puni.m_Pos.set_x(IntplValue(puni.m_MoveStart.get_x(), puni.m_MoveEnd.get_x(), 0, elapsed, msec, false));
        puni.m_Pos.set_z(IntplValue(puni.m_MoveStart.get_z(), puni.m_MoveEnd.get_z(), 0, elapsed, msec, false));
        puni.m_PrevPos = puni.m_Pos;
        as::Context::running()->wait();
        return;
    }
    puni.m_Pos = puni.m_MoveEnd;
    puni.m_PrevPos = puni.m_MoveEnd;
    as::Context::current()->done();
}

/** Jumps Puni `num` to `pos` with a jump `height` high, in `msec` milliseconds. */
static void JumpPosition(s32 num, math::Vec3 pos, f32 height, s32 msec) {
    Puni* punis = mri::g_Punis;
    f32& baseY = punis[num].m_JumpBaseY;
    f32& jumpA = punis[num].m_JumpA;
    Puni& jumper = punis[num];
    bool first = as::Context::running()->isFirstCall();
    pouch::PouchData* pouchData = pouch::g_PouchData;
    if (first) {
        jumper.m_StartTime = pouchData->fieldTime;
        jumper.m_MoveStart = jumper.m_Pos;
        baseY = height * -4.0f;
        f32 y = jumper.m_Pos.get_y();
        jumpA = (pos.get_y() - y) - height * -4.0f;
    }
    s32 elapsed = static_cast<s32>(
        nn::os::ConvertToTimeSpan(nn::os::Tick(pouchData->fieldTime - jumper.m_StartTime)).GetMilliSeconds());
    if (elapsed < msec) {
        f32 t = static_cast<f32>(elapsed) / static_cast<f32>(msec);
        f32 x = IntplValue(jumper.m_MoveStart.get_x(), pos.get_x(), 0, elapsed, msec, false);
        jumper.m_Pos.set_x(x);
        f32 z = IntplValue(jumper.m_MoveStart.get_z(), pos.get_z(), 0, elapsed, msec, false);
        jumper.m_Pos.set_z(z);
        jumper.m_Pos.set_y(t * (t * baseY + jumpA) + jumper.m_MoveStart.get_y());
        as::Context::running()->wait();
        return;
    }
    jumper.m_Pos.set_x(pos.get_x());
    jumper.m_Pos.set_y(pos.get_y());
    jumper.m_Pos.set_z(pos.get_z());
    as::Context::current()->done();
}

/** What Puni `num` is doing. */
static u16 GetMode(s32 num) {
    Puni* punis = mri::g_Punis;
    as::Context::current()->done();
    return punis[num].m_Mode;
}

/** Lets Puni `num` start on something else. */
static void SetMode(s32 num, u16 mode) {
    Puni& puni = mri::g_Punis[num];
    puni.m_Mode = mode;
    puni.m_PrevMode = mode;
    puni.m_SubMode = 0;
    puni.m_PrevAnim = mri::POSE_XXX_NUM;
    mri::ResetPuni(&puni);
    mri::StartPuniMode(&puni);
    as::Context::current()->done();
}

/** The step of what Puni `num` is doing. */
static u16 GetSubMode(s32 num) {
    Puni* punis = mri::g_Punis;
    as::Context::current()->done();
    return punis[num].m_SubMode;
}

/** Restarts the mode of Puni `num` if it is out. */
static void Setsudan(s32 num) {
    Puni& puni = mri::g_Punis[num];
    if (puni.m_Flags & mri::PUNI_FLAG_Active) {
        mri::ResetPuni(&puni);
        mri::StartPuniMode(&puni);
    }
    as::Context::current()->done();
}

/** The flags of Puni `num`. */
static s32 GetFlag(s32 num) {
    Puni* punis = mri::g_Punis;
    as::Context::current()->done();
    return punis[num].m_Flags;
}

/** Whether Puni `num` has one of the flags `flag`. */
static bool CheckFlag(s32 num, s32 flag) {
    Puni* punis = mri::g_Punis;
    as::Context::current()->done();
    return (punis[num].m_Flags & flag) != 0;
}

/** Sets the flags `flag` of Puni `num`. */
static void SetFlagOn(s32 num, s32 flag) {
    mri::g_Punis[num].m_Flags |= flag;
    as::Context::current()->done();
}

/** Clears the flags `flag` of Puni `num`. */
static void SetFlagOff(s32 num, s32 flag) {
    mri::g_Punis[num].m_Flags &= ~flag;
    as::Context::current()->done();
}

/** The index of the field's map link called `name`, or -1. */
static s32 FindMapLink(wld::fld::maplink::Manager* links, const char* name) {
    for (size_t i = 0; i < links->m_Count; i++) {
        if (strcmp(name, links->m_Links[i]->nameOrNull()) == 0) {
            return i;
        }
    }
    return -1;
}

/** Opens the pipe of the map link `name` to the Punies. */
static void SetDokanOn(const as::string& name) {
    wld::fld::maplink::Manager* links = wld::fld::g_Manager->m_MaplinkManager;
    s32 index = FindMapLink(links, name.c_str());
    if (index != -1) {
        // The dummies are indexed from DUMMY_NUM twice over (from DUMMY_NUM * 2).
        for (s32 i = mri::DUMMY_NUM; i <= mri::DUMMY_END; i++) {
            if (mri::PuniNo(mri::DUMMY_NUM + i).m_LinkIndex == index) {
                mri::PuniNo(mri::DUMMY_NUM + i).m_Flags |= mri::PUNI_FLAG_Option;
                break;
            }
        }
        mri::g_Punis[0].m_DokanEnabled = true;
    }
    as::Context::current()->done();
}

/** Closes the pipe of the map link `name`. */
static void SetDokanOff(const as::string& name) {
    wld::fld::maplink::Manager* links = wld::fld::g_Manager->m_MaplinkManager;
    s32 index = FindMapLink(links, name.c_str());
    if (index != -1) {
        // The dummies are indexed from DUMMY_NUM twice over (from DUMMY_NUM * 2).
        for (s32 i = mri::DUMMY_NUM; i <= mri::DUMMY_END; i++) {
            if (mri::PuniNo(mri::DUMMY_NUM + i).m_LinkIndex == index) {
                mri::PuniNo(mri::DUMMY_NUM + i).m_Flags &= ~mri::PUNI_FLAG_Option;
                break;
            }
        }
        mri::g_Punis[0].m_DokanEnabled = false;
    }
    as::Context::current()->done();
}

/** A place for a Puni near `pos`, on the nearest floor. */
static math::Vec3 PuniRandPos(math::Vec3 pos) {
    f32 x = mri::RandRange(pos.get_x() - 1.0f, pos.get_x() + 1.0f);
    f32 y = mri::g_PuniSystem->nearestFloor(pos.get_y());
    f32 z = mri::RandRange(pos.get_z() - 1.0f, pos.get_z() + 1.0f);
    math::Vec3 result(x, y, z);
    as::Context::current()->done();
    return result;
}

/** A place for a Jabbi near `pos`, on the nearest floor. */
static math::Vec3 TogeRandPos(math::Vec3 pos) {
    math::Vec3 result(mri::RandRange(pos.get_x() - 5.0f, pos.get_x() + 5.0f),
                      mri::g_PuniSystem->nearestFloor(pos.get_y()),
                      mri::RandRange(pos.get_z() - 5.0f, pos.get_z() + 5.0f));
    as::Context::current()->done();
    return result;
}

/** The mode of the Puni system. */
static s32 GetSystemMode() {
    as::Context::current()->done();
    return mri::g_PuniSystem->m_SystemMode;
}

/** Sets the mode of the Puni system. */
static void SetSystemMode(s32 mode) {
    mri::g_PuniSystem->m_SystemMode = mode;
    as::Context::current()->done();
}

/** Waits until the system is in `mode`. */
static void WaitSystemMode(s32 mode) {
    s32 current = mri::g_PuniSystem->m_SystemMode;
    as::Context* context = as::Context::current();
    if (current == mode) {
        context->done();
    } else {
        context->wait();
    }
}

/**
 * The data is read byte by byte, each 16-bit coordinate sign-extended from its high byte, and the group name
 * is freed before the context is done.
 */
static void GetLSWIndex(const as::string& base, s32 index, s32& area, math::Vec3& pos) {
    {
        std::string group(base.c_str());
        mri::LswData data;
        mri::GetLswData(group, index, &data);
        const u8* bytes = data.m_Bytes;
        s32 x = bytes[1] | (bytes[2] << 8);
        if (bytes[2] & 0x80)
            x |= 0xffff0000;
        s32 y = bytes[3] | (bytes[4] << 8);
        if (bytes[4] & 0x80)
            y |= 0xffff0000;
        s32 z = bytes[5] | (bytes[6] << 8);
        if (bytes[6] & 0x80)
            z |= 0xffff0000;
        area = data.m_Area;
        pos = math::Vec3(x * 0.1f, y * 0.1f, z * 0.1f);
    }
    as::Context::current()->done();
}

/**
 * The coordinates are read as floats and stored byte by byte, low byte first; the area is stored between z's
 * two bytes.
 */
// FAKE: the area is stored between z's two bytes; otherwise the compiler joins z's bytes into one store,
// where the game keeps two.
static void SetLSWIndex(const as::string& base, s32 index, s32 area, math::Vec3 pos) {
    {
        std::string group(base.c_str());
        mri::LswData data;
        u8* bytes = data.m_Bytes;
        const f32* xyz = reinterpret_cast<const f32*>(&pos);
        s16 x = xyz[0] / 0.1f;
        s16 y = xyz[1] / 0.1f;
        bytes[1] = x;
        bytes[2] = x >> 8;
        bytes[3] = y;
        bytes[4] = y >> 8;
        s16 z = xyz[2] / 0.1f;
        bytes[5] = z;
        data.m_Area = area;
        bytes[6] = z >> 8;
        mri::SetLswData(group, index, &data);
    }
    as::Context::current()->done();
}

/** Whether trap `index` of the map has gone off (GSW_MRI_TRAP_0 onward, eight to a word). */
static s32 GetTrapIndex(s32 index) {
    s32 on;
    if (index > mri::MIKATA_KAZU) {
        on = 0;
    } else {
        char name[64];
        sprintf(name, "GSW_MRI_TRAP_%d", index / 8);
        on = (pouch::g_Switch->getGsw(name) >> (index & 7)) & 1;
    }
    as::Context::current()->done();
    return on;
}

/** Sets or clears the saved flag of trap `index`. */
static void SetTrapIndex(s32 index, s32 flag) {
    if (index <= mri::MIKATA_KAZU) {
        char name[64];
        s32 bit = index % 8;
        sprintf(name, "GSW_MRI_TRAP_%d", index / 8);
        s32 bits = pouch::g_Switch->getGsw(name);
        bits &= ~(1 << bit);
        bits |= flag << bit;
        pouch::g_Switch->setGsw(name, static_cast<u8>(bits));
    }
    as::Context::current()->done();
}

/** Sets how the Punies find their height. */
static void SetYMode(s32 ypostype) {
    mri::g_PuniSystem->m_YMode = ypostype;
    as::Context::current()->done();
}

/** Every Puni out that has no floor under it starts to fall. */
static void AllFallCheck() {
    Puni* punis = mri::g_Punis;
    math::Vec3 down(0.0f, -0.2f, 0.0f);
    s32 i = mri::MIKATA_NUM;
    Puni* next = &punis[mri::MIKATA_NUM];
    for (; i <= mri::MIKATA_END; i++, next++) {
        Puni& puni = *next;
        if (!(puni.m_Flags & mri::PUNI_FLAG_Active)) {
            continue;
        }
        CollisionSegment segment;
        math::Vec3 start;
        start = puni.m_Pos;
        start.set_y(start.get_y() + 0.1f);
        segment.m_End = start + down;
        segment.m_Start = start;
        // FAKE: no code; m_End is made after m_Start, so that set_z clears the fourth component again.
        FAKE_VALUE_FP_DEP(segment.m_End._v, segment.m_Start._v);
        segment.m_End.set_z(segment.m_End.get_z());
        CollisionResult result;
        if (!g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
            mri::ResetPuni(&puni);
            puni.m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
            puni.m_Mode = mri::PUNI_MODE_FALL;
            puni.m_SubMode = 0;
            mri::StartPuniMode(&puni);
        }
    }
    as::Context::current()->done();
}

/** Lets every Puni move again. */
static void AllMove() {
    s64 i = 0;
    size_t offset = sizeof(Puni) * mri::MIKATA_NUM;
    while (i < mri::MIKATA_KAZU) {
        if (mri::PuniAt(offset).m_Flags & mri::PUNI_FLAG_Active) {
            mri::PuniAt(offset).m_Flags &= ~mri::PUNI_FLAG_NoMove;
        }
        i++;
        offset += sizeof(Puni);
    }
    as::Context::current()->done();
}

/** Stops every Puni. */
static void AllStop() {
    s64 i = 0;
    size_t offset = sizeof(Puni) * mri::MIKATA_NUM;
    while (i < mri::MIKATA_KAZU) {
        if (mri::PuniAt(offset).m_Flags & mri::PUNI_FLAG_Active) {
            mri::PuniAt(offset).m_Flags |= mri::PUNI_FLAG_NoMove;
        }
        i++;
        offset += sizeof(Puni);
    }
    as::Context::current()->done();
}

/** The Punies out and with the player. */
static s32 Count() {
    s32 count = 0;
    s64 i = 0;
    size_t offset = sizeof(Puni) * mri::MIKATA_NUM;
    while (i < mri::MIKATA_KAZU) {
        u32 flags = mri::PuniAt(offset).m_Flags;
        if (flags & mri::PUNI_FLAG_Active) {
            count += !(flags & mri::PUNI_FLAG_Hagure);
        }
        i++;
        offset += sizeof(Puni);
    }
    as::Context::current()->done();
    return count;
}

/** The Punies within `size` of `center` (on the XZ plane, at about its height), not stray. */
static s32 CountArea(math::Vec3 center, f32 size) {
    s32 count = 0;
    s64 i = 0;
    size_t offset = sizeof(Puni) * mri::MIKATA_NUM;
    while (i < mri::MIKATA_KAZU) {
        Puni& puni = mri::PuniAt(offset);
        if ((puni.m_Flags & mri::PUNI_FLAG_Active) && puni.m_Number != mri::CHIBITOGE_NUM &&
            puni.m_Mode != mri::PUNI_MODE_HAGURE) {
            math::Vec3 d = center - puni.m_Pos;
            if (!(std::fabs(d.get_y()) > 1.0f) && !(std::fabs(d.get_x()) > size) &&
                !(std::fabs(d.get_z()) > size)) {
                count++;
            }
        }
        i++;
        offset += sizeof(Puni);
    }
    as::Context::current()->done();
    return count;
}

/** Every Puni out takes the damage pose. */
static void AllDamagePose() {
    Puni* puni = &mri::g_Punis[mri::MIKATA_NUM];
    for (s32 i = 0; i < mri::MIKATA_KAZU; i++, puni++) {
        if (puni->m_Flags & mri::PUNI_FLAG_Active) {
            puni->m_Mode = mri::PUNI_MODE_DAMAGE_POSE;
            puni->m_SubMode = 0;
            puni->m_Rolling = false;
            puni->m_Roll = 0.0f;
            puni->m_RollPivotY = 0.0f;
            puni->m_OffsetY = 0.0f;
        }
    }
    as::Context::current()->done();
}

/** The Punies within `size` of `center`, whatever they do. */
static s32 CountAreaRaw(math::Vec3 center, f32 size) {
    s32 count = 0;
    s64 i = 0;
    size_t offset = sizeof(Puni) * mri::MIKATA_NUM;
    while (i < mri::MIKATA_KAZU) {
        Puni& puni = *reinterpret_cast<Puni*>(reinterpret_cast<u8*>(mri::g_Punis) + offset);
        if (puni.m_Flags & mri::PUNI_FLAG_Active) {
            math::Vec3 diff = center - mri::g_Punis[i + mri::MIKATA_NUM].m_Pos;
            if (std::fabs(diff.get_y()) > 1.0f || std::fabs(diff.get_x()) > size ||
                std::fabs(diff.get_z()) > size) {
                i++;
                offset += sizeof(Puni);
                continue;
            }
            count++;
        }
        i++;
        offset += sizeof(Puni);
    }
    as::Context::current()->done();
    return count;
}

/** True when no Puni is left standing. */
static bool MikataZenmetsuCheck() {
    as::Context::current()->done();
    s32 count = 0;
    s64 i = 0;
    size_t offset = sizeof(Puni) * mri::MIKATA_NUM;
    while (i < mri::MIKATA_KAZU) {
        u32 flags = mri::PuniAt(offset).m_Flags;
        if (flags & mri::PUNI_FLAG_Active) {
            count += !(flags & mri::PUNI_FLAG_Dead);
        }
        i++;
        offset += sizeof(Puni);
    }
    return count == 0;
}

/** True when no Jabbi is left standing. */
static bool TekiZenmetsuCheck() {
    as::Context::current()->done();
    s32 count = 0;
    s64 i = 0;
    size_t offset = sizeof(Puni) * mri::TEKI_NUM;
    while (i < mri::TEKI_KAZU) {
        u32 flags = mri::PuniAt(offset).m_Flags;
        if (flags & mri::PUNI_FLAG_Active) {
            count += !(flags & mri::PUNI_FLAG_Dead);
        }
        i++;
        offset += sizeof(Puni);
    }
    return count == 0;
}

/** True when no Puni is above `land`. */
static bool MikataLandonCheck(f32 land) {
    as::Context::current()->done();
    Puni* punis = mri::g_Punis;
    s32 count = 0;
    for (s32 i = mri::MIKATA_NUM; i <= mri::MIKATA_END; i++) {
        if (punis[i].m_Flags & mri::PUNI_FLAG_Active) {
            count += land < punis[i].m_Pos.get_y();
        }
    }
    return count == 0;
}

/** True when no Jabbi is above `land`. */
static bool TekiLandonCheck(f32 land) {
    as::Context::current()->done();
    Puni* punis = mri::g_Punis;
    s32 count = 0;
    for (s32 i = mri::TEKI_NUM; i <= mri::TEKI_END; i++) {
        if (punis[i].m_Flags & mri::PUNI_FLAG_Active) {
            count += land < punis[i].m_Pos.get_y();
        }
    }
    return count == 0;
}

/** Makes Puni `num` flat as paper. */
static void PeraOn(s32 num) {
    mri::g_Punis[num].m_Model->m_Flags |= mri::PUNI_MODEL_FLAG_PERA;
    as::Context::current()->done();
}

/** Ends PeraOn. */
static void PeraOff(s32 num) {
    mri::g_Punis[num].m_Model->m_Flags &= ~mri::PUNI_MODEL_FLAG_PERA;
    as::Context::current()->done();
}

/** Lets the Punies fade again. */
static void FadeOn() {
    mri::g_PuniScriptWork.m_FadeDisabled = 0;
    as::Context::current()->done();
}

/** Keeps the Punies from fading. */
static void FadeOff() {
    mri::g_PuniScriptWork.m_FadeDisabled = 1;
    as::Context::current()->done();
}

/** Tells the Punies to attack. */
static void AttackOn() {
    mri::g_PuniSystem->m_Attack = mri::PUNI_MODEALL_ATTACK;
    as::Context::current()->done();
}

/** Ends AttackOn. */
static void AttackOff() {
    mri::g_PuniSystem->m_Attack = mri::PUNI_MODEALL_NORMAL;
    as::Context::current()->done();
}

/** Shows the Puni counter. */
static void PuniNumOn() {
    mri::g_PuniSystem->m_PuniNumDisp = 1;
    as::Context::current()->done();
}

/** Hides the Puni counter. */
static void PuniNumOff() {
    mri::g_PuniSystem->m_PuniNumDisp = 0;
    as::Context::current()->done();
}

/** Sets how solid the Puni counter is. */
static void PuiNumAlpha(f32 alpha) {
    mri::g_PuniSystem->m_PuniNumAlpha = alpha;
    as::Context::current()->done();
}

/** Shows the wind. */
static void WindDispOn() {
    mri::g_PuniSystem->m_WindDisp = 1;
    as::Context::current()->done();
}

/** Hides the wind. */
static void WindDispOff() {
    mri::g_PuniSystem->m_WindDisp = 0;
    as::Context::current()->done();
}

/** Sets the wind on every Puni. */
static void DummySetKaze(f32 kaze) {
    Puni* puni = &mri::g_Punis[mri::MIKATA_NUM];
    for (s32 i = 0; i < mri::MIKATA_KAZU; i++, puni++) {
        puni->m_Wind = kaze;
    }
    as::Context::current()->done();
}

/** Stops the Punies' following and pipe sounds. */
static void ForceSeOff() {
    if (mri::g_PuniSystem->m_FollowSe.isValid()) {
        snd::se::Stop(mri::g_PuniSystem->m_FollowSe, snd::Fade(0.0f));
        mri::g_PuniSystem->m_FollowSe.Invalidate();
    }
    if (mri::g_PuniSystem->m_DokanSe.isValid()) {
        snd::se::Stop(mri::g_PuniSystem->m_DokanSe, snd::Fade(0.0f));
        mri::g_PuniSystem->m_DokanSe.Invalidate();
    }
    as::Context::current()->done();
}

/** Saves where each Puni out is: the area and position of a stray one, nothing for the others. */
static void AllSave() {
    Puni* punis = mri::g_Punis;
    Puni* next = &punis[mri::MIKATA_NUM];
    for (s32 i = mri::MIKATA_NUM; i <= mri::MIKATA_END; i++, next++) {
        Puni& puni = *next;
        if ((puni.m_Flags & (mri::PUNI_FLAG_Active | mri::PUNI_FLAG_Event)) != mri::PUNI_FLAG_Active) {
            continue;
        }
        if (puni.m_Flags & mri::PUNI_FLAG_Hagure) {
            math::Vec3 pos = puni.m_Pos;
            mri::LswData data;
            data.m_Area = mri::g_PuniSystem->m_AreaCode;
            mri::SetLswData("LSW_MRI_GUIDE_HAGURE", puni.m_Number - 1, PackLswData(&data, pos));
        } else {
            mri::LswData data = {};
            mri::SetLswData("LSW_MRI_GUIDE_HAGURE", puni.m_Number - 1, &data);
        }
    }
    as::Context::current()->done();
}

/** Sets the flags `flag` of target `num`. */
static void TargetFlagOn(s32 num, s32 flag) {
    mri::g_PuniSystem->m_Targets[num].m_Flags |= flag;
    as::Context::current()->done();
}

/** Clears the flags `flag` of target `num`. */
static void TargetFlagOff(s32 num, s32 flag) {
    mri::g_PuniSystem->m_Targets[num].m_Flags &= ~flag;
    as::Context::current()->done();
}

/** Moves target `num`. */
static void SetTargetPosition(s32 num, math::Vec3 pos) {
    mri::g_PuniSystem->m_Targets[num].m_Pos = pos;
    as::Context::current()->done();
}

/** Lets the Puni counter follow the Punies. */
static void InitDispInfo() {
    mri::g_PuniDispInfoFreeze = false;
    as::Context::current()->done();
}

/** Sets whether the Puni counter follows the Punies or keeps its numbers. */
static void SetDispInfoUpdate(bool v) {
    mri::g_PuniDispInfoFreeze = !v;
    as::Context::current()->done();
}

/** Makes the texture the Punies are drawn to. */
static void MakeTexBuf() {
    mri::MakePuniTexBuf();
    as::Context::current()->done();
}

/** The pattern of the Punies' talk. */
static bool GetTalkPattern() {
    as::Context::current()->done();
    return mri::g_PuniSystem->m_TalkPattern;
}

/** The first Puni of the talk. */
static s32 GetTalk1Id() {
    as::Context::current()->done();
    return mri::g_PuniSystem->m_Talk1Id;
}

/** The second Puni of the talk. */
static s32 GetTalk2Id() {
    as::Context::current()->done();
    return mri::g_PuniSystem->m_Talk2Id;
}

/** The Punies within 3 of `cpos` hop on the turning floor. */
static void KururinFloorHop(const math::Vec3& cpos) {
    if (mri::g_PuniScriptWork.m_Entries != nullptr) {
        Puni* puni = &mri::g_Punis[mri::MIKATA_NUM];
        for (s32 i = 0; i < mri::MIKATA_KAZU; i++) {
            if ((puni->m_Flags & (mri::PUNI_FLAG_Event | mri::PUNI_FLAG_Active)) == mri::PUNI_FLAG_Active &&
                !(std::fabs(puni->m_Pos.get_x() - cpos.get_x()) > 3.0f) &&
                !(std::fabs(puni->m_Pos.get_z() - cpos.get_z()) > 3.0f)) {
                puni->m_PrevMode = puni->m_Mode;
                mri::ResetPuni(puni);
                puni->m_Opponent = mri::g_PuniSystem->m_Mario;
                puni->m_Mode = mri::PUNI_MODE_JUMP;
                puni->m_SubMode = 0;
                puni->m_Anim = mri::POSE_WON_NUM;
            }
            puni++;
        }
    }
    as::Context::current()->done();
}

/** The Punies within 3 of `cpos` jump on the turning floor. */
static void KururinFloorJump(const math::Vec3& cpos) {
    if (mri::g_PuniScriptWork.m_Entries != nullptr) {
        Puni* puni = &mri::g_Punis[mri::MIKATA_NUM];
        for (s32 i = 0; i < mri::MIKATA_KAZU; i++) {
            if ((puni->m_Flags & (mri::PUNI_FLAG_Event | mri::PUNI_FLAG_Active)) == mri::PUNI_FLAG_Active &&
                !(std::fabs(puni->m_Pos.get_x() - cpos.get_x()) > 3.0f) &&
                !(std::fabs(puni->m_Pos.get_z() - cpos.get_z()) > 3.0f)) {
                puni->m_PrevMode = puni->m_Mode;
                mri::ResetPuni(puni);
                puni->m_Opponent = mri::g_PuniSystem->m_Mario;
                puni->m_Mode = mri::PUNI_MODE_HIGH_JUMP;
                puni->m_SubMode = 0;
                puni->m_Anim = mri::POSE_WON_NUM;
            }
            puni++;
        }
    }
    as::Context::current()->done();
}

/** True when a Puni is within 3 of `cpos` on the turning floor. */
static bool KururinFloorCheckOnPuni(const math::Vec3& cpos) {
    bool on = false;
    if (mri::g_PuniScriptWork.m_Entries != nullptr) {
        Puni* punis = &mri::g_Punis[mri::MIKATA_NUM];
        for (s32 i = mri::MIKATA_NUM; i <= mri::MIKATA_END; i++, punis++) {
            Puni& puni = *punis;
            if ((puni.m_Flags & (mri::PUNI_FLAG_Event | mri::PUNI_FLAG_Active)) == mri::PUNI_FLAG_Active &&
                !(std::fabs(puni.m_Pos.get_x() - cpos.get_x()) > 3.0f) &&
                !(std::fabs(puni.m_Pos.get_z() - cpos.get_z()) > 3.0f)) {
                on = true;
                break;
            }
        }
    }
    as::Context::current()->done();
    return on;
}

/** The script API of namespace `mri_puni`. */
static as::RegisterGlobalProperty s_PUNI_MODE_NORMAL("mri_puni", "const as_s32 PUNI_MODE_NORMAL", &mri::PUNI_MODE_NORMAL);
static as::RegisterGlobalProperty s_PUNI_MODE_PARENT("mri_puni", "const as_s32 PUNI_MODE_PARENT", &mri::PUNI_MODE_PARENT);
static as::RegisterGlobalProperty s_PUNI_MODE_PARENT_MAIN("mri_puni", "const as_s32 PUNI_MODE_PARENT_MAIN", &mri::PUNI_MODE_PARENT_MAIN);
static as::RegisterGlobalProperty s_PUNI_MODE_SEARCH("mri_puni", "const as_s32 PUNI_MODE_SEARCH", &mri::PUNI_MODE_SEARCH);
static as::RegisterGlobalProperty s_PUNI_MODE_MASS("mri_puni", "const as_s32 PUNI_MODE_MASS", &mri::PUNI_MODE_MASS);
static as::RegisterGlobalProperty s_PUNI_MODE_AWAY_JUMP("mri_puni", "const as_s32 PUNI_MODE_AWAY_JUMP", &mri::PUNI_MODE_AWAY_JUMP);
static as::RegisterGlobalProperty s_PUNI_MODE_AWAY("mri_puni", "const as_s32 PUNI_MODE_AWAY", &mri::PUNI_MODE_AWAY);
static as::RegisterGlobalProperty s_PUNI_MODE_ATTACK("mri_puni", "const as_s32 PUNI_MODE_ATTACK", &mri::PUNI_MODE_ATTACK);
static as::RegisterGlobalProperty s_PUNI_MODE_ESCAPE("mri_puni", "const as_s32 PUNI_MODE_ESCAPE", &mri::PUNI_MODE_ESCAPE);
static as::RegisterGlobalProperty s_PUNI_MODE_DAMAGE("mri_puni", "const as_s32 PUNI_MODE_DAMAGE", &mri::PUNI_MODE_DAMAGE);
static as::RegisterGlobalProperty s_PUNI_MODE_DAMAGE_POSE("mri_puni", "const as_s32 PUNI_MODE_DAMAGE_POSE", &mri::PUNI_MODE_DAMAGE_POSE);
static as::RegisterGlobalProperty s_PUNI_MODE_PIYORI("mri_puni", "const as_s32 PUNI_MODE_PIYORI", &mri::PUNI_MODE_PIYORI);
static as::RegisterGlobalProperty s_PUNI_MODE_RECOVER("mri_puni", "const as_s32 PUNI_MODE_RECOVER", &mri::PUNI_MODE_RECOVER);
static as::RegisterGlobalProperty s_PUNI_MODE_DEAD("mri_puni", "const as_s32 PUNI_MODE_DEAD", &mri::PUNI_MODE_DEAD);
static as::RegisterGlobalProperty s_PUNI_MODE_WIND("mri_puni", "const as_s32 PUNI_MODE_WIND", &mri::PUNI_MODE_WIND);
static as::RegisterGlobalProperty s_PUNI_MODE_STOP("mri_puni", "const as_s32 PUNI_MODE_STOP", &mri::PUNI_MODE_STOP);
static as::RegisterGlobalProperty s_PUNI_MODE_PREHAGURE("mri_puni", "const as_s32 PUNI_MODE_PREHAGURE", &mri::PUNI_MODE_PREHAGURE);
static as::RegisterGlobalProperty s_PUNI_MODE_HAGURE("mri_puni", "const as_s32 PUNI_MODE_HAGURE", &mri::PUNI_MODE_HAGURE);
static as::RegisterGlobalProperty s_PUNI_MODE_FALL("mri_puni", "const as_s32 PUNI_MODE_FALL", &mri::PUNI_MODE_FALL);
static as::RegisterGlobalProperty s_PUNI_MODE_AWAY_FALL("mri_puni", "const as_s32 PUNI_MODE_AWAY_FALL", &mri::PUNI_MODE_AWAY_FALL);
static as::RegisterGlobalProperty s_PUNI_MODE_PREUPDRAFT("mri_puni", "const as_s32 PUNI_MODE_PREUPDRAFT", &mri::PUNI_MODE_PREUPDRAFT);
static as::RegisterGlobalProperty s_PUNI_MODE_UPDRAFT("mri_puni", "const as_s32 PUNI_MODE_UPDRAFT", &mri::PUNI_MODE_UPDRAFT);
static as::RegisterGlobalProperty s_PUNI_MODE_WONDER("mri_puni", "const as_s32 PUNI_MODE_WONDER", &mri::PUNI_MODE_WONDER);
static as::RegisterGlobalProperty s_PUNI_MODE_FUNBARI("mri_puni", "const as_s32 PUNI_MODE_FUNBARI", &mri::PUNI_MODE_FUNBARI);
static as::RegisterGlobalProperty s_PUNI_MODE_WATER("mri_puni", "const as_s32 PUNI_MODE_WATER", &mri::PUNI_MODE_WATER);
static as::RegisterGlobalProperty s_PUNI_MODE_TRAP("mri_puni", "const as_s32 PUNI_MODE_TRAP", &mri::PUNI_MODE_TRAP);
static as::RegisterGlobalProperty s_PUNI_MODE_ENTER("mri_puni", "const as_s32 PUNI_MODE_ENTER", &mri::PUNI_MODE_ENTER);
static as::RegisterGlobalProperty s_PUNI_MODE_EXIT("mri_puni", "const as_s32 PUNI_MODE_EXIT", &mri::PUNI_MODE_EXIT);
static as::RegisterGlobalProperty s_PUNI_MODE_POINT("mri_puni", "const as_s32 PUNI_MODE_POINT", &mri::PUNI_MODE_POINT);
static as::RegisterGlobalProperty s_PUNI_MODE_DOKAN("mri_puni", "const as_s32 PUNI_MODE_DOKAN", &mri::PUNI_MODE_DOKAN);
static as::RegisterGlobalProperty s_PUNI_MODE_CUSTOM("mri_puni", "const as_s32 PUNI_MODE_CUSTOM", &mri::PUNI_MODE_CUSTOM);
static as::RegisterGlobalProperty s_PUNI_MODE_FREE("mri_puni", "const as_s32 PUNI_MODE_FREE", &mri::PUNI_MODE_FREE);
static as::RegisterGlobalProperty s_PUNI_MODE_MAX("mri_puni", "const as_s32 PUNI_MODE_MAX", &mri::PUNI_MODE_MAX);
static as::RegisterGlobalProperty s_PUNI_MODEALL_NORMAL("mri_puni", "const as_s32 PUNI_MODEALL_NORMAL", &mri::PUNI_MODEALL_NORMAL);
static as::RegisterGlobalProperty s_PUNI_MODEALL_MASS("mri_puni", "const as_s32 PUNI_MODEALL_MASS", &mri::PUNI_MODEALL_MASS);
static as::RegisterGlobalProperty s_PUNI_MODEALL_AWAY("mri_puni", "const as_s32 PUNI_MODEALL_AWAY", &mri::PUNI_MODEALL_AWAY);
static as::RegisterGlobalProperty s_PUNI_MODEALL_ATTACK("mri_puni", "const as_s32 PUNI_MODEALL_ATTACK", &mri::PUNI_MODEALL_ATTACK);
static as::RegisterGlobalProperty s_PUNI_MODEALL_FALL("mri_puni", "const as_s32 PUNI_MODEALL_FALL", &mri::PUNI_MODEALL_FALL);
static as::RegisterGlobalProperty s_PUNI_MODEALL_EXIT("mri_puni", "const as_s32 PUNI_MODEALL_EXIT", &mri::PUNI_MODEALL_EXIT);
static as::RegisterGlobalProperty s_POSE_NOM_NUM("mri_puni", "const as_s32 POSE_NOM_NUM", &mri::POSE_NOM_NUM);
static as::RegisterGlobalProperty s_POSE_NOM2_NUM("mri_puni", "const as_s32 POSE_NOM2_NUM", &mri::POSE_NOM2_NUM);
static as::RegisterGlobalProperty s_POSE_WLK_NUM("mri_puni", "const as_s32 POSE_WLK_NUM", &mri::POSE_WLK_NUM);
static as::RegisterGlobalProperty s_POSE_WLK2_NUM("mri_puni", "const as_s32 POSE_WLK2_NUM", &mri::POSE_WLK2_NUM);
static as::RegisterGlobalProperty s_POSE_RUN_NUM("mri_puni", "const as_s32 POSE_RUN_NUM", &mri::POSE_RUN_NUM);
static as::RegisterGlobalProperty s_POSE_RUN2_NUM("mri_puni", "const as_s32 POSE_RUN2_NUM", &mri::POSE_RUN2_NUM);
static as::RegisterGlobalProperty s_POSE_DMG_NUM("mri_puni", "const as_s32 POSE_DMG_NUM", &mri::POSE_DMG_NUM);
static as::RegisterGlobalProperty s_POSE_DWN_NUM("mri_puni", "const as_s32 POSE_DWN_NUM", &mri::POSE_DWN_NUM);
static as::RegisterGlobalProperty s_POSE_ROL_NUM("mri_puni", "const as_s32 POSE_ROL_NUM", &mri::POSE_ROL_NUM);
static as::RegisterGlobalProperty s_POSE_HAG_NUM("mri_puni", "const as_s32 POSE_HAG_NUM", &mri::POSE_HAG_NUM);
static as::RegisterGlobalProperty s_POSE_JPU_NUM("mri_puni", "const as_s32 POSE_JPU_NUM", &mri::POSE_JPU_NUM);
static as::RegisterGlobalProperty s_POSE_JPD_NUM("mri_puni", "const as_s32 POSE_JPD_NUM", &mri::POSE_JPD_NUM);
static as::RegisterGlobalProperty s_POSE_WON_NUM("mri_puni", "const as_s32 POSE_WON_NUM", &mri::POSE_WON_NUM);
static as::RegisterGlobalProperty s_POSE_MAX_NUM("mri_puni", "const as_s32 POSE_MAX_NUM", &mri::POSE_MAX_NUM);
static as::RegisterGlobalProperty s_POSE_XXX_NUM("mri_puni", "const as_s32 POSE_XXX_NUM", &mri::POSE_XXX_NUM);
static as::RegisterGlobalProperty s_PUNI_YMODE_NORMAL("mri_puni", "const as_s32 PUNI_YMODE_NORMAL", &mri::PUNI_YMODE_NORMAL);
static as::RegisterGlobalProperty s_PUNI_YMODE_MRI_02("mri_puni", "const as_s32 PUNI_YMODE_MRI_02", &mri::PUNI_YMODE_MRI_02);
static as::RegisterGlobalProperty s_PUNI_YMODE_MRI_09("mri_puni", "const as_s32 PUNI_YMODE_MRI_09", &mri::PUNI_YMODE_MRI_09);
static as::RegisterGlobalProperty s_PUNI_YMODE_MRI_12("mri_puni", "const as_s32 PUNI_YMODE_MRI_12", &mri::PUNI_YMODE_MRI_12);
static as::RegisterGlobalProperty s_PUNI_YMODE_MRI_14("mri_puni", "const as_s32 PUNI_YMODE_MRI_14", &mri::PUNI_YMODE_MRI_14);
static as::RegisterGlobalProperty s_PUNI_YMODE_MRI_16_00("mri_puni", "const as_s32 PUNI_YMODE_MRI_16_00", &mri::PUNI_YMODE_MRI_16_00);
static as::RegisterGlobalProperty s_PUNI_YMODE_MRI_16_01("mri_puni", "const as_s32 PUNI_YMODE_MRI_16_01", &mri::PUNI_YMODE_MRI_16_01);
static as::RegisterGlobalProperty s_PUNI_YMODE_MRI_17("mri_puni", "const as_s32 PUNI_YMODE_MRI_17", &mri::PUNI_YMODE_MRI_17);
static as::RegisterGlobalProperty s_PUNI_MAZEMODE_NORMAL("mri_puni", "const as_s32 PUNI_MAZEMODE_NORMAL", &mri::PUNI_MAZEMODE_NORMAL);
static as::RegisterGlobalProperty s_PUNI_MAZEMODE_MRI_06("mri_puni", "const as_s32 PUNI_MAZEMODE_MRI_06", &mri::PUNI_MAZEMODE_MRI_06);
static as::RegisterGlobalProperty s_PUNI_MAZEMODE_MRI_09("mri_puni", "const as_s32 PUNI_MAZEMODE_MRI_09", &mri::PUNI_MAZEMODE_MRI_09);
static as::RegisterGlobalProperty s_PUNI_MAZEMODE_MRI_16("mri_puni", "const as_s32 PUNI_MAZEMODE_MRI_16", &mri::PUNI_MAZEMODE_MRI_16);
static as::RegisterGlobalProperty s_PUNI_MAZEMODE_MRI_17("mri_puni", "const as_s32 PUNI_MAZEMODE_MRI_17", &mri::PUNI_MAZEMODE_MRI_17);
static as::RegisterGlobalProperty s_PUNI_SYSTEMMODE_INIT("mri_puni", "const as_s32 PUNI_SYSTEMMODE_INIT", &mri::PUNI_SYSTEMMODE_INIT);
static as::RegisterGlobalProperty s_PUNI_SYSTEMMODE_SETSTART("mri_puni", "const as_s32 PUNI_SYSTEMMODE_SETSTART", &mri::PUNI_SYSTEMMODE_SETSTART);
static as::RegisterGlobalProperty s_PUNI_SYSTEMMODE_SETEND("mri_puni", "const as_s32 PUNI_SYSTEMMODE_SETEND", &mri::PUNI_SYSTEMMODE_SETEND);
static as::RegisterGlobalProperty s_PUNI_SYSTEMMODE_BEROEND("mri_puni", "const as_s32 PUNI_SYSTEMMODE_BEROEND", &mri::PUNI_SYSTEMMODE_BEROEND);
static as::RegisterGlobalProperty s_MIKATA_KAZU("mri_puni", "as_s32 MIKATA_KAZU", &mri::MIKATA_KAZU);
static as::RegisterGlobalProperty s_DUMMY_KAZU("mri_puni", "as_s32 DUMMY_KAZU", &mri::DUMMY_KAZU);
static as::RegisterGlobalProperty s_TEKI_KAZU("mri_puni", "as_s32 TEKI_KAZU", &mri::TEKI_KAZU);
static as::RegisterGlobalProperty s_TEKI_KAZU_SMALL("mri_puni", "as_s32 TEKI_KAZU_SMALL", &mri::TEKI_KAZU_SMALL);
static as::RegisterGlobalProperty s_PUNI_KAZU("mri_puni", "as_s32 PUNI_KAZU", &mri::PUNI_KAZU);
static as::RegisterGlobalProperty s_TOGE_KAZU("mri_puni", "as_s32 TOGE_KAZU", &mri::TOGE_KAZU);
static as::RegisterGlobalProperty s_PUNI_MAX("mri_puni", "as_s32 PUNI_MAX", &mri::PUNI_MAX);
static as::RegisterGlobalProperty s_MARIO_NUM("mri_puni", "as_s32 MARIO_NUM", &mri::MARIO_NUM);
static as::RegisterGlobalProperty s_GUIDE_NUM("mri_puni", "as_s32 GUIDE_NUM", &mri::GUIDE_NUM);
static as::RegisterGlobalProperty s_GUIDESIS_NUM("mri_puni", "as_s32 GUIDESIS_NUM", &mri::GUIDESIS_NUM);
static as::RegisterGlobalProperty s_CHIBITOGE_NUM("mri_puni", "as_s32 CHIBITOGE_NUM", &mri::CHIBITOGE_NUM);
static as::RegisterGlobalProperty s_RIVAL_NUM("mri_puni", "as_s32 RIVAL_NUM", &mri::RIVAL_NUM);
static as::RegisterGlobalProperty s_PUNI_NUM("mri_puni", "as_s32 PUNI_NUM", &mri::PUNI_NUM);
static as::RegisterGlobalProperty s_TOGE_NUM("mri_puni", "as_s32 TOGE_NUM", &mri::TOGE_NUM);
static as::RegisterGlobalProperty s_MIKATA_NUM("mri_puni", "as_s32 MIKATA_NUM", &mri::MIKATA_NUM);
static as::RegisterGlobalProperty s_DUMMY_NUM("mri_puni", "as_s32 DUMMY_NUM", &mri::DUMMY_NUM);
static as::RegisterGlobalProperty s_TEKI_NUM("mri_puni", "as_s32 TEKI_NUM", &mri::TEKI_NUM);
static as::RegisterGlobalProperty s_MIKATA_END("mri_puni", "as_s32 MIKATA_END", &mri::MIKATA_END);
static as::RegisterGlobalProperty s_DUMMY_END("mri_puni", "as_s32 DUMMY_END", &mri::DUMMY_END);
static as::RegisterGlobalProperty s_TEKI_END("mri_puni", "as_s32 TEKI_END", &mri::TEKI_END);
static as::RegisterGlobalProperty s_PUNI_FLAG_Mikata("mri_puni", "as_s32 PUNI_FLAG_Mikata", &mri::PUNI_FLAG_Mikata);
static as::RegisterGlobalProperty s_PUNI_FLAG_Teki("mri_puni", "as_s32 PUNI_FLAG_Teki", &mri::PUNI_FLAG_Teki);
static as::RegisterGlobalProperty s_PUNI_FLAG_Mario("mri_puni", "as_s32 PUNI_FLAG_Mario", &mri::PUNI_FLAG_Mario);
static as::RegisterGlobalProperty s_PUNI_FLAG_Puni("mri_puni", "as_s32 PUNI_FLAG_Puni", &mri::PUNI_FLAG_Puni);
static as::RegisterGlobalProperty s_PUNI_FLAG_Toge("mri_puni", "as_s32 PUNI_FLAG_Toge", &mri::PUNI_FLAG_Toge);
static as::RegisterGlobalProperty s_PUNI_FLAG_Guide("mri_puni", "as_s32 PUNI_FLAG_Guide", &mri::PUNI_FLAG_Guide);
static as::RegisterGlobalProperty s_PUNI_FLAG_GuideSis("mri_puni", "as_s32 PUNI_FLAG_GuideSis", &mri::PUNI_FLAG_GuideSis);
static as::RegisterGlobalProperty s_PUNI_FLAG_ChibiToge("mri_puni", "as_s32 PUNI_FLAG_ChibiToge", &mri::PUNI_FLAG_ChibiToge);
static as::RegisterGlobalProperty s_PUNI_FLAG_Rival("mri_puni", "as_s32 PUNI_FLAG_Rival", &mri::PUNI_FLAG_Rival);
static as::RegisterGlobalProperty s_PUNI_FLAG_Punidrv("mri_puni", "as_s32 PUNI_FLAG_Punidrv", &mri::PUNI_FLAG_Punidrv);
static as::RegisterGlobalProperty s_PUNI_FLAG_Animdrv("mri_puni", "as_s32 PUNI_FLAG_Animdrv", &mri::PUNI_FLAG_Animdrv);
static as::RegisterGlobalProperty s_PUNI_FLAG_NoMove("mri_puni", "as_s32 PUNI_FLAG_NoMove", &mri::PUNI_FLAG_NoMove);
static as::RegisterGlobalProperty s_PUNI_FLAG_Active("mri_puni", "as_s32 PUNI_FLAG_Active", &mri::PUNI_FLAG_Active);
static as::RegisterGlobalProperty s_PUNI_FLAG_NoDisp("mri_puni", "as_s32 PUNI_FLAG_NoDisp", &mri::PUNI_FLAG_NoDisp);
static as::RegisterGlobalProperty s_PUNI_FLAG_Atari("mri_puni", "as_s32 PUNI_FLAG_Atari", &mri::PUNI_FLAG_Atari);
static as::RegisterGlobalProperty s_PUNI_FLAG_Damage("mri_puni", "as_s32 PUNI_FLAG_Damage", &mri::PUNI_FLAG_Damage);
static as::RegisterGlobalProperty s_PUNI_FLAG_Dead("mri_puni", "as_s32 PUNI_FLAG_Dead", &mri::PUNI_FLAG_Dead);
static as::RegisterGlobalProperty s_PUNI_FLAG_Hagure("mri_puni", "as_s32 PUNI_FLAG_Hagure", &mri::PUNI_FLAG_Hagure);
static as::RegisterGlobalProperty s_PUNI_FLAG_HagureAnim("mri_puni", "as_s32 PUNI_FLAG_HagureAnim", &mri::PUNI_FLAG_HagureAnim);
static as::RegisterGlobalProperty s_PUNI_FLAG_AnimOff("mri_puni", "as_s32 PUNI_FLAG_AnimOff", &mri::PUNI_FLAG_AnimOff);
static as::RegisterGlobalProperty s_PUNI_FLAG_DispcntOff("mri_puni", "as_s32 PUNI_FLAG_DispcntOff", &mri::PUNI_FLAG_DispcntOff);
static as::RegisterGlobalProperty s_PUNI_FLAG_Parent("mri_puni", "as_s32 PUNI_FLAG_Parent", &mri::PUNI_FLAG_Parent);
static as::RegisterGlobalProperty s_PUNI_FLAG_Option("mri_puni", "as_s32 PUNI_FLAG_Option", &mri::PUNI_FLAG_Option);
static as::RegisterGlobalProperty s_PUNI_FLAG_Trap("mri_puni", "as_s32 PUNI_FLAG_Trap", &mri::PUNI_FLAG_Trap);
static as::RegisterGlobalProperty s_PUNI_FLAG_Collision("mri_puni", "as_s32 PUNI_FLAG_Collision", &mri::PUNI_FLAG_Collision);
static as::RegisterGlobalProperty s_PUNI_FLAG_Event("mri_puni", "as_s32 PUNI_FLAG_Event", &mri::PUNI_FLAG_Event);
static as::RegisterGlobalProperty s_PUNI_FLAG_PoseCount("mri_puni", "as_s32 PUNI_FLAG_PoseCount", &mri::PUNI_FLAG_PoseCount);
static as::RegisterGlobalProperty s_PUNI_FLAG_SyoriEnd("mri_puni", "as_s32 PUNI_FLAG_SyoriEnd", &mri::PUNI_FLAG_SyoriEnd);
static as::RegisterGlobalProperty s_PUNI_FLAG_SyoriReEntry("mri_puni", "as_s32 PUNI_FLAG_SyoriReEntry", &mri::PUNI_FLAG_SyoriReEntry);
static as::RegisterGlobalProperty s_PUNI_FLAG_Piyori("mri_puni", "as_s32 PUNI_FLAG_Piyori", &mri::PUNI_FLAG_Piyori);
static as::RegisterGlobalProperty s_PUNI_FLAG_OptHanare("mri_puni", "as_s32 PUNI_FLAG_OptHanare", &mri::PUNI_FLAG_OptHanare);
static as::RegisterGlobalProperty s_PUNI_FLAG_OptHanareOff("mri_puni", "as_s32 PUNI_FLAG_OptHanareOff", &mri::PUNI_FLAG_OptHanareOff);
static as::RegisterGlobalProperty s_PUNI_FLAG_NoExit("mri_puni", "as_s32 PUNI_FLAG_NoExit", &mri::PUNI_FLAG_NoExit);
static as::RegisterGlobalProperty s_PUNI_FLAG_NoEventControl("mri_puni", "as_s32 PUNI_FLAG_NoEventControl", &mri::PUNI_FLAG_NoEventControl);
static as::RegisterGlobalProperty s_PUNI_FLAG2_HPUP("mri_puni", "as_s32 PUNI_FLAG2_HPUP", &mri::PUNI_FLAG2_HPUP);
static as::RegisterGlobalProperty s_PUNI_FLAG2_PIYOPIYO("mri_puni", "as_s32 PUNI_FLAG2_PIYOPIYO", &mri::PUNI_FLAG2_PIYOPIYO);
static as::RegisterGlobalProperty s_PUNI_FLAG2_ENEMY_HIT("mri_puni", "as_s32 PUNI_FLAG2_ENEMY_HIT", &mri::PUNI_FLAG2_ENEMY_HIT);
static as::RegisterGlobalProperty s_PUNI_FLAG2_KAIDANHOSEI("mri_puni", "as_s32 PUNI_FLAG2_KAIDANHOSEI", &mri::PUNI_FLAG2_KAIDANHOSEI);
static as::RegisterGlobalProperty s_PUNI_FLAG2_DeadTrg("mri_puni", "as_s32 PUNI_FLAG2_DeadTrg", &mri::PUNI_FLAG2_DeadTrg);
static as::RegisterGlobalProperty s_PUNI_FLAG2_Dokan("mri_puni", "as_s32 PUNI_FLAG2_Dokan", &mri::PUNI_FLAG2_Dokan);
static as::RegisterGlobalProperty s_PUNI_TAR_NUM("mri_puni", "as_s32 PUNI_TAR_NUM", &mri::PUNI_TAR_NUM);
static as::RegisterGlobalProperty s_PUNI_TAR_HATE_STA("mri_puni", "as_s32 PUNI_TAR_HATE_STA", &mri::PUNI_TAR_HATE_STA);
static as::RegisterGlobalProperty s_PUNI_TARFLAG_Active("mri_puni", "as_s32 PUNI_TARFLAG_Active", &mri::PUNI_TARFLAG_Active);
static as::RegisterGlobalProperty s_PUNI_TARFLAG_Favarite("mri_puni", "as_s32 PUNI_TARFLAG_Favarite", &mri::PUNI_TARFLAG_Favarite);
static as::RegisterGlobalProperty s_PUNI_TARFLAG_Hate("mri_puni", "as_s32 PUNI_TARFLAG_Hate", &mri::PUNI_TARFLAG_Hate);
static as::RegisterGlobalProperty s_PUNI_TARFLAG_Dodai("mri_puni", "as_s32 PUNI_TARFLAG_Dodai", &mri::PUNI_TARFLAG_Dodai);
static as::RegisterGlobalProperty s_PUNIGP_FLAG_PIPE("mri_puni", "as_s32 PUNIGP_FLAG_PIPE", &mri::PUNIGP_FLAG_PIPE);
static as::RegisterGlobalProperty s_PUNIGP_FLAG_PIPE_YOKO("mri_puni", "as_s32 PUNIGP_FLAG_PIPE_YOKO", &mri::PUNIGP_FLAG_PIPE_YOKO);
static as::RegisterGlobalProperty s_PUNIGP_FLAG_PIPE_LEFT("mri_puni", "as_s32 PUNIGP_FLAG_PIPE_LEFT", &mri::PUNIGP_FLAG_PIPE_LEFT);
static as::RegisterGlobalProperty s_PUNIGP_FLAG_PIPE_RIGHT("mri_puni", "as_s32 PUNIGP_FLAG_PIPE_RIGHT", &mri::PUNIGP_FLAG_PIPE_RIGHT);
static as::RegisterGlobalProperty s_PUNIGP_FLAG_PIPE_UP("mri_puni", "as_s32 PUNIGP_FLAG_PIPE_UP", &mri::PUNIGP_FLAG_PIPE_UP);
static as::RegisterGlobalProperty s_PUNIGP_FLAG_PIPE_DOWN("mri_puni", "as_s32 PUNIGP_FLAG_PIPE_DOWN", &mri::PUNIGP_FLAG_PIPE_DOWN);
static as::RegisterGlobalProperty s_PUNIGP_FLAG_NOMAPCHANGE("mri_puni", "as_s32 PUNIGP_FLAG_NOMAPCHANGE", &mri::PUNIGP_FLAG_NOMAPCHANGE);
static as::RegisterGlobalProperty s_PUNIGP_FLAG_BATTLEAREA("mri_puni", "as_s32 PUNIGP_FLAG_BATTLEAREA", &mri::PUNIGP_FLAG_BATTLEAREA);
static as::RegisterGlobalProperty s_PUNI_EXIT_MAX("mri_puni", "as_s32 PUNI_EXIT_MAX", &mri::PUNI_EXIT_MAX);
static as::RegisterGlobalProperty s_PUNI_DEBUG_INFO("mri_puni", "as_s32 PUNI_DEBUG_INFO", &mri::PUNI_DEBUG_INFO);
static as::RegisterGlobalProperty s_PUNI_WALK_SPEED("mri_puni", "as_f32 PUNI_WALK_SPEED", &mri::PUNI_WALK_SPEED);
static as::RegisterGlobalProperty s_PUNI_WALK_MAX_SPEED("mri_puni", "as_f32 PUNI_WALK_MAX_SPEED", &mri::PUNI_WALK_MAX_SPEED);
static as::RegisterGlobalProperty s_PUNI_RUN_SPEED("mri_puni", "as_f32 PUNI_RUN_SPEED", &mri::PUNI_RUN_SPEED);
static as::RegisterGlobalProperty s_PUNI_RUN_MAX_SPEED("mri_puni", "as_f32 PUNI_RUN_MAX_SPEED", &mri::PUNI_RUN_MAX_SPEED);
static as::RegisterGlobalProperty s_PUNI_AWAY_SPEED("mri_puni", "as_f32 PUNI_AWAY_SPEED", &mri::PUNI_AWAY_SPEED);
static as::RegisterGlobalProperty s_PUNI_AWAY_MAX_SPEED("mri_puni", "as_f32 PUNI_AWAY_MAX_SPEED", &mri::PUNI_AWAY_MAX_SPEED);
static as::RegisterGlobalProperty s_PUNI_SAME_HIGH("mri_puni", "as_f32 PUNI_SAME_HIGH", &mri::PUNI_SAME_HIGH);
static as::RegisterGlobalProperty s_PUNI_FUKKI_SAME_HIGH("mri_puni", "as_f32 PUNI_FUKKI_SAME_HIGH", &mri::PUNI_FUKKI_SAME_HIGH);
static as::RegisterGlobalProperty s_PUNI_NONE_PARAM("mri_puni", "as_f32 PUNI_NONE_PARAM", &mri::PUNI_NONE_PARAM);
static as::RegisterGlobalProperty s_PUNI_ANIME_KANKAKU("mri_puni", "as_f32 PUNI_ANIME_KANKAKU", &mri::PUNI_ANIME_KANKAKU);
static as::RegisterGlobalProperty s_PUNI_FUKKI_DIST("mri_puni", "as_f32 PUNI_FUKKI_DIST", &mri::PUNI_FUKKI_DIST);
static as::RegisterGlobalProperty s_PUNI_FUKKI_RENSA_DIST("mri_puni", "as_f32 PUNI_FUKKI_RENSA_DIST", &mri::PUNI_FUKKI_RENSA_DIST);
static as::RegisterGlobalProperty s_PUNI_RATE_OF_DECREASE("mri_puni", "as_f32 PUNI_RATE_OF_DECREASE", &mri::PUNI_RATE_OF_DECREASE);
static as::RegisterGlobalProperty s_PUNI_YURE_ASOBI("mri_puni", "as_f32 PUNI_YURE_ASOBI", &mri::PUNI_YURE_ASOBI);
static as::RegisterGlobalProperty s_PUNI_SEARCH_END("mri_puni", "as_f32 PUNI_SEARCH_END", &mri::PUNI_SEARCH_END);
static as::RegisterGlobalProperty s_PUNI_PARENT_HAGURE_DIST("mri_puni", "as_f32 PUNI_PARENT_HAGURE_DIST", &mri::PUNI_PARENT_HAGURE_DIST);
static as::RegisterGlobalProperty s_PUNI_PARENT_HAGURE_TIME("mri_puni", "as_f32 PUNI_PARENT_HAGURE_TIME", &mri::PUNI_PARENT_HAGURE_TIME);
static as::RegisterGlobalProperty s_PUNI_DANGER_DIST("mri_puni", "as_f32 PUNI_DANGER_DIST", &mri::PUNI_DANGER_DIST);
static as::RegisterGlobalProperty s_PUNI_MASS_DIST("mri_puni", "as_f32 PUNI_MASS_DIST", &mri::PUNI_MASS_DIST);
static as::RegisterGlobalProperty s_PUNI_MASS_SPEED("mri_puni", "as_f32 PUNI_MASS_SPEED", &mri::PUNI_MASS_SPEED);
static as::RegisterGlobalProperty s_PUNI_MASS_DIST_REV("mri_puni", "as_f32 PUNI_MASS_DIST_REV", &mri::PUNI_MASS_DIST_REV);
static as::RegisterGlobalProperty s_PUNI_MASS_SPEED_REV("mri_puni", "as_f32 PUNI_MASS_SPEED_REV", &mri::PUNI_MASS_SPEED_REV);
static as::RegisterGlobalProperty s_PUNI_MASS_MOGAKI_HANDAN("mri_puni", "as_f32 PUNI_MASS_MOGAKI_HANDAN", &mri::PUNI_MASS_MOGAKI_HANDAN);
static as::RegisterGlobalProperty s_PUNI_MASS_MOGAKI_TIME("mri_puni", "as_f32 PUNI_MASS_MOGAKI_TIME", &mri::PUNI_MASS_MOGAKI_TIME);
static as::RegisterGlobalProperty s_PUNI_AWAY_JUMP_HIGH("mri_puni", "as_f32 PUNI_AWAY_JUMP_HIGH", &mri::PUNI_AWAY_JUMP_HIGH);
static as::RegisterGlobalProperty s_PUNI_AWAY_JUMP_TIME("mri_puni", "as_f32 PUNI_AWAY_JUMP_TIME", &mri::PUNI_AWAY_JUMP_TIME);
static as::RegisterGlobalProperty s_PUNI_AWAY_DIST("mri_puni", "as_f32 PUNI_AWAY_DIST", &mri::PUNI_AWAY_DIST);
static as::RegisterGlobalProperty s_PUNI_BATTLE_SEARCH_MAX("mri_puni", "as_f32 PUNI_BATTLE_SEARCH_MAX", &mri::PUNI_BATTLE_SEARCH_MAX);
static as::RegisterGlobalProperty s_PUNI_BATTLE_SEARCH_DIST("mri_puni", "as_f32 PUNI_BATTLE_SEARCH_DIST", &mri::PUNI_BATTLE_SEARCH_DIST);
static as::RegisterGlobalProperty s_PUNI_ATTACK_END_DIST("mri_puni", "as_f32 PUNI_ATTACK_END_DIST", &mri::PUNI_ATTACK_END_DIST);
static as::RegisterGlobalProperty s_PUNI_ATTACK_END_WAIT("mri_puni", "as_f32 PUNI_ATTACK_END_WAIT", &mri::PUNI_ATTACK_END_WAIT);
static as::RegisterGlobalProperty s_PUNI_DAMAGE_XZSPEED("mri_puni", "as_f32 PUNI_DAMAGE_XZSPEED", &mri::PUNI_DAMAGE_XZSPEED);
static as::RegisterGlobalProperty s_PUNI_DAMAGE_YSPEED("mri_puni", "as_f32 PUNI_DAMAGE_YSPEED", &mri::PUNI_DAMAGE_YSPEED);
static as::RegisterGlobalProperty s_PUNI_DAMAGE_ADD_YSPEED("mri_puni", "as_f32 PUNI_DAMAGE_ADD_YSPEED", &mri::PUNI_DAMAGE_ADD_YSPEED);
static as::RegisterGlobalProperty s_PUNI_PIYORI_TIME("mri_puni", "as_f32 PUNI_PIYORI_TIME", &mri::PUNI_PIYORI_TIME);
static as::RegisterGlobalProperty s_PUNI_RECOVER_DANGER_DIST("mri_puni", "as_f32 PUNI_RECOVER_DANGER_DIST", &mri::PUNI_RECOVER_DANGER_DIST);
static as::RegisterGlobalProperty s_PUNI_ESCAPE_END_DIST("mri_puni", "as_f32 PUNI_ESCAPE_END_DIST", &mri::PUNI_ESCAPE_END_DIST);
static as::RegisterGlobalProperty s_PUNI_WIND_INC_XZSPEED("mri_puni", "as_f32 PUNI_WIND_INC_XZSPEED", &mri::PUNI_WIND_INC_XZSPEED);
static as::RegisterGlobalProperty s_TOGE_WIND_INC_XZSPEED("mri_puni", "as_f32 TOGE_WIND_INC_XZSPEED", &mri::TOGE_WIND_INC_XZSPEED);
static as::RegisterGlobalProperty s_PUNI_WIND_DEC_XZSPEED("mri_puni", "as_f32 PUNI_WIND_DEC_XZSPEED", &mri::PUNI_WIND_DEC_XZSPEED);
static as::RegisterGlobalProperty s_TOGE_WIND_DEC_XZSPEED("mri_puni", "as_f32 TOGE_WIND_DEC_XZSPEED", &mri::TOGE_WIND_DEC_XZSPEED);
static as::RegisterGlobalProperty s_PUNI_WIND_END_WAIT("mri_puni", "as_f32 PUNI_WIND_END_WAIT", &mri::PUNI_WIND_END_WAIT);
static as::RegisterGlobalProperty s_PUNI_WIND_HOSEI_X("mri_puni", "as_f32 PUNI_WIND_HOSEI_X", &mri::PUNI_WIND_HOSEI_X);
static as::RegisterGlobalProperty s_PUNI_WIND_HOSEI_Z("mri_puni", "as_f32 PUNI_WIND_HOSEI_Z", &mri::PUNI_WIND_HOSEI_Z);
static as::RegisterGlobalProperty s_PUNI_ENTER_BASEWAIT("mri_puni", "as_f32 PUNI_ENTER_BASEWAIT", &mri::PUNI_ENTER_BASEWAIT);
static as::RegisterGlobalProperty s_PUNI_ENTER_TATEWAIT("mri_puni", "as_f32 PUNI_ENTER_TATEWAIT", &mri::PUNI_ENTER_TATEWAIT);
static as::RegisterGlobalProperty s_PUNI_ENTER_DIST("mri_puni", "as_f32 PUNI_ENTER_DIST", &mri::PUNI_ENTER_DIST);
static as::RegisterGlobalProperty s_PUNI_ENTER_SPEED("mri_puni", "as_f32 PUNI_ENTER_SPEED", &mri::PUNI_ENTER_SPEED);
static as::RegisterGlobalProperty s_PUNI_EXIT_DIST("mri_puni", "as_f32 PUNI_EXIT_DIST", &mri::PUNI_EXIT_DIST);
static as::RegisterGlobalProperty s_PUNI_EXIT_SPEED("mri_puni", "as_f32 PUNI_EXIT_SPEED", &mri::PUNI_EXIT_SPEED);
static as::RegisterGlobalProperty s_PUNI_EXIT_DIST2("mri_puni", "as_f32 PUNI_EXIT_DIST2", &mri::PUNI_EXIT_DIST2);
static as::RegisterGlobalProperty s_PUNI_EXIT_SPEED2("mri_puni", "as_f32 PUNI_EXIT_SPEED2", &mri::PUNI_EXIT_SPEED2);
static as::RegisterGlobalProperty s_PUNI_FALL_YSPEED("mri_puni", "as_f32 PUNI_FALL_YSPEED", &mri::PUNI_FALL_YSPEED);
static as::RegisterGlobalProperty s_PUNI_FALL_ADD_YSPEED("mri_puni", "as_f32 PUNI_FALL_ADD_YSPEED", &mri::PUNI_FALL_ADD_YSPEED);
static as::RegisterGlobalProperty s_PUNI_UPDRAFT_YSPEED("mri_puni", "as_f32 PUNI_UPDRAFT_YSPEED", &mri::PUNI_UPDRAFT_YSPEED);
static as::RegisterGlobalProperty s_PUNI_UPDRAFT_YSPEED2("mri_puni", "as_f32 PUNI_UPDRAFT_YSPEED2", &mri::PUNI_UPDRAFT_YSPEED2);
static as::RegisterGlobalProperty s_PUNI_UPDRAFT_XSPEED("mri_puni", "as_f32 PUNI_UPDRAFT_XSPEED", &mri::PUNI_UPDRAFT_XSPEED);
static as::RegisterGlobalProperty s_PUNI_YURE_SYUKI("mri_puni", "as_s32 PUNI_YURE_SYUKI", &mri::PUNI_YURE_SYUKI);
static as::RegisterGlobalProperty s_PUNI_YURE_SCALE("mri_puni", "as_f32 PUNI_YURE_SCALE", &mri::PUNI_YURE_SCALE);
static as::RegisterGlobalProperty s_PUNI_FUNBARI_SPEED("mri_puni", "as_f32 PUNI_FUNBARI_SPEED", &mri::PUNI_FUNBARI_SPEED);
static as::RegisterGlobalProperty s_PUNI_FUNBARI_TIME("mri_puni", "as_f32 PUNI_FUNBARI_TIME", &mri::PUNI_FUNBARI_TIME);
static as::RegisterGlobalProperty s_PUNI_DODAI_END_DIST("mri_puni", "as_f32 PUNI_DODAI_END_DIST", &mri::PUNI_DODAI_END_DIST);
static as::RegisterGlobalProperty s_PUNI_DODAI_SPOT("mri_puni", "as_f32 PUNI_DODAI_SPOT", &mri::PUNI_DODAI_SPOT);
static as::RegisterGlobalProperty s_PUNI_WATER_TAME("mri_puni", "as_f32 PUNI_WATER_TAME", &mri::PUNI_WATER_TAME);
static as::RegisterGlobalProperty s_PUNI_WATER_HIGH("mri_puni", "as_f32 PUNI_WATER_HIGH", &mri::PUNI_WATER_HIGH);
static as::RegisterGlobalProperty s_PUNI_WATER_TIME("mri_puni", "as_f32 PUNI_WATER_TIME", &mri::PUNI_WATER_TIME);
static as::RegisterGlobalProperty s_PUNI_OPTION_STAY_WALK_SEP("mri_puni", "as_f32 PUNI_OPTION_STAY_WALK_SEP", &mri::PUNI_OPTION_STAY_WALK_SEP);
static as::RegisterGlobalProperty s_PUNI_OPTION_STAY_WALK_ERR("mri_puni", "as_f32 PUNI_OPTION_STAY_WALK_ERR", &mri::PUNI_OPTION_STAY_WALK_ERR);
static as::RegisterGlobalProperty s_MARIO_HANKEI("mri_puni", "as_f32 MARIO_HANKEI", &mri::MARIO_HANKEI);
static as::RegisterGlobalProperty s_PUNI_HANKEI("mri_puni", "as_f32 PUNI_HANKEI", &mri::PUNI_HANKEI);
static as::RegisterGlobalProperty s_DOKAN_HANKEI("mri_puni", "as_f32 DOKAN_HANKEI", &mri::DOKAN_HANKEI);
static as::RegisterGlobalProperty s_PUNI_TERRITORY("mri_puni", "as_f32 PUNI_TERRITORY", &mri::PUNI_TERRITORY);
static as::RegisterGlobalProperty s_PUNI_TERRITORY_PARENT("mri_puni", "as_f32 PUNI_TERRITORY_PARENT", &mri::PUNI_TERRITORY_PARENT);
static as::RegisterGlobalProperty s_PUNI_HANARE_SPEED("mri_puni", "as_f32 PUNI_HANARE_SPEED", &mri::PUNI_HANARE_SPEED);
static as::RegisterGlobalProperty s_PUNI_HANARE_SPEEDDOWN_RATE("mri_puni", "as_f32 PUNI_HANARE_SPEEDDOWN_RATE", &mri::PUNI_HANARE_SPEEDDOWN_RATE);
static as::RegisterGlobalProperty s_PUNI_MAXMAX_SPEED("mri_puni", "as_f32 PUNI_MAXMAX_SPEED", &mri::PUNI_MAXMAX_SPEED);
static as::RegisterGlobalProperty s_PUNI_PARA_HP("mri_puni", "as_s32 PUNI_PARA_HP", &mri::PUNI_PARA_HP);
static as::RegisterGlobalProperty s_PUNI_PARA_HPADD("mri_puni", "as_s32 PUNI_PARA_HPADD", &mri::PUNI_PARA_HPADD);
static as::RegisterGlobalProperty s_PUNI_PARA_HPCNT("mri_puni", "as_s32 PUNI_PARA_HPCNT", &mri::PUNI_PARA_HPCNT);
static as::RegisterGlobalProperty s_PUNI_PARA_STR("mri_puni", "as_s32 PUNI_PARA_STR", &mri::PUNI_PARA_STR);
static as::RegisterGlobalProperty s_PUNI_PARA_DEF("mri_puni", "as_s32 PUNI_PARA_DEF", &mri::PUNI_PARA_DEF);
static as::RegisterGlobalProperty s_PUNI_PARA_AGI("mri_puni", "as_s32 PUNI_PARA_AGI", &mri::PUNI_PARA_AGI);
static as::RegisterGlobalProperty s_PUNI_PARA_HIT("mri_puni", "as_s32 PUNI_PARA_HIT", &mri::PUNI_PARA_HIT);
static as::RegisterGlobalProperty s_PUNI_PARA_ESCAPEHIT("mri_puni", "as_s32 PUNI_PARA_ESCAPEHIT", &mri::PUNI_PARA_ESCAPEHIT);
static as::RegisterGlobalProperty s_TOGE_PARA_HP("mri_puni", "as_s32 TOGE_PARA_HP", &mri::TOGE_PARA_HP);
static as::RegisterGlobalProperty s_TOGE_PARA_HPADD("mri_puni", "as_s32 TOGE_PARA_HPADD", &mri::TOGE_PARA_HPADD);
static as::RegisterGlobalProperty s_TOGE_PARA_HPCNT("mri_puni", "as_s32 TOGE_PARA_HPCNT", &mri::TOGE_PARA_HPCNT);
static as::RegisterGlobalProperty s_TOGE_PARA_STR("mri_puni", "as_s32 TOGE_PARA_STR", &mri::TOGE_PARA_STR);
static as::RegisterGlobalProperty s_TOGE_PARA_DEF("mri_puni", "as_s32 TOGE_PARA_DEF", &mri::TOGE_PARA_DEF);
static as::RegisterGlobalProperty s_TOGE_PARA_AGI("mri_puni", "as_s32 TOGE_PARA_AGI", &mri::TOGE_PARA_AGI);
static as::RegisterGlobalProperty s_TOGE_PARA_HIT("mri_puni", "as_s32 TOGE_PARA_HIT", &mri::TOGE_PARA_HIT);
static as::RegisterGlobalProperty s_TOGE_PARA_ESCAPEHIT("mri_puni", "as_s32 TOGE_PARA_ESCAPEHIT", &mri::TOGE_PARA_ESCAPEHIT);
static as::RegisterGlobalProperty s_PUNI_DANGER_RATE("mri_puni", "as_s32 PUNI_DANGER_RATE", &mri::PUNI_DANGER_RATE);
static as::RegisterGlobalProperty s_PUNI_SAFE_RATE("mri_puni", "as_s32 PUNI_SAFE_RATE", &mri::PUNI_SAFE_RATE);
static as::RegisterGlobalProperty s_PUNISTRING("mri_puni", "string PUNISTRING", &mri::PUNISTRING);
static as::RegisterGlobalProperty s_PUNIGROUP("mri_puni", "string PUNIGROUP", &mri::PUNIGROUP);
static as::RegisterGlobalProperty s_PUNIANIM_NOM("mri_puni", "string PUNIANIM_NOM", &mri::PUNIANIM_NOM);
static as::RegisterGlobalProperty s_PUNIANIM_WLK("mri_puni", "string PUNIANIM_WLK", &mri::PUNIANIM_WLK);
static as::RegisterGlobalProperty s_PUNIANIM_RUN("mri_puni", "string PUNIANIM_RUN", &mri::PUNIANIM_RUN);
static as::RegisterGlobalProperty s_PUNIANIM_DMG("mri_puni", "string PUNIANIM_DMG", &mri::PUNIANIM_DMG);
static as::RegisterGlobalProperty s_PUNIANIM_DWN("mri_puni", "string PUNIANIM_DWN", &mri::PUNIANIM_DWN);
static as::RegisterGlobalProperty s_PUNIANIM_ROL("mri_puni", "string PUNIANIM_ROL", &mri::PUNIANIM_ROL);
static as::RegisterGlobalProperty s_PUNIANIM_HAG("mri_puni", "string PUNIANIM_HAG", &mri::PUNIANIM_HAG);
static as::RegisterGlobalProperty s_PUNIANIM_JPU("mri_puni", "string PUNIANIM_JPU", &mri::PUNIANIM_JPU);
static as::RegisterGlobalProperty s_PUNIANIM_JPD("mri_puni", "string PUNIANIM_JPD", &mri::PUNIANIM_JPD);
static as::RegisterGlobalProperty s_PUNIANIM_WON("mri_puni", "string PUNIANIM_WON", &mri::PUNIANIM_WON);
static as::RegisterGlobalProperty s_TOGESTRING("mri_puni", "string TOGESTRING", &mri::TOGESTRING);
static as::RegisterGlobalProperty s_TOGEGROUP("mri_puni", "string TOGEGROUP", &mri::TOGEGROUP);
static as::RegisterGlobalProperty s_TOGEANIM_NOM("mri_puni", "string TOGEANIM_NOM", &mri::TOGEANIM_NOM);
static as::RegisterGlobalProperty s_TOGEANIM_WLK("mri_puni", "string TOGEANIM_WLK", &mri::TOGEANIM_WLK);
static as::RegisterGlobalProperty s_TOGEANIM_RUN("mri_puni", "string TOGEANIM_RUN", &mri::TOGEANIM_RUN);
static as::RegisterGlobalProperty s_TOGEANIM_DMG("mri_puni", "string TOGEANIM_DMG", &mri::TOGEANIM_DMG);
static as::RegisterGlobalProperty s_TOGEANIM_DWN("mri_puni", "string TOGEANIM_DWN", &mri::TOGEANIM_DWN);
static as::RegisterGlobalProperty s_TOGEANIM_ROL("mri_puni", "string TOGEANIM_ROL", &mri::TOGEANIM_ROL);
static as::RegisterGlobalProperty s_TOGEANIM_HAG("mri_puni", "string TOGEANIM_HAG", &mri::TOGEANIM_HAG);
static as::RegisterGlobalProperty s_GUIDESTRING("mri_puni", "string GUIDESTRING", &mri::GUIDESTRING);
static as::RegisterGlobalProperty s_GUIDEGROUP("mri_puni", "string GUIDEGROUP", &mri::GUIDEGROUP);
static as::RegisterGlobalProperty s_GUIDEANIM_NOM("mri_puni", "string GUIDEANIM_NOM", &mri::GUIDEANIM_NOM);
static as::RegisterGlobalProperty s_GUIDEANIM_WLK("mri_puni", "string GUIDEANIM_WLK", &mri::GUIDEANIM_WLK);
static as::RegisterGlobalProperty s_GUIDEANIM_RUN("mri_puni", "string GUIDEANIM_RUN", &mri::GUIDEANIM_RUN);
static as::RegisterGlobalProperty s_GUIDEANIM_DMG("mri_puni", "string GUIDEANIM_DMG", &mri::GUIDEANIM_DMG);
static as::RegisterGlobalProperty s_GUIDEANIM_DWN("mri_puni", "string GUIDEANIM_DWN", &mri::GUIDEANIM_DWN);
static as::RegisterGlobalProperty s_GUIDEANIM_ROL("mri_puni", "string GUIDEANIM_ROL", &mri::GUIDEANIM_ROL);
static as::RegisterGlobalProperty s_GUIDEANIM_HAG("mri_puni", "string GUIDEANIM_HAG", &mri::GUIDEANIM_HAG);
static as::RegisterGlobalProperty s_GUIDEANIM_JPU("mri_puni", "string GUIDEANIM_JPU", &mri::GUIDEANIM_JPU);
static as::RegisterGlobalProperty s_GUIDEANIM_JPD("mri_puni", "string GUIDEANIM_JPD", &mri::GUIDEANIM_JPD);
static as::RegisterGlobalProperty s_GUIDEANIM_WON("mri_puni", "string GUIDEANIM_WON", &mri::GUIDEANIM_WON);
static as::RegisterGlobalProperty s_GUIDESISSTRING("mri_puni", "string GUIDESISSTRING", &mri::GUIDESISSTRING);
static as::RegisterGlobalProperty s_GUIDESISGROUP("mri_puni", "string GUIDESISGROUP", &mri::GUIDESISGROUP);
static as::RegisterGlobalProperty s_GUIDESISANIM_NOM("mri_puni", "string GUIDESISANIM_NOM", &mri::GUIDESISANIM_NOM);
static as::RegisterGlobalProperty s_GUIDESISANIM_WLK("mri_puni", "string GUIDESISANIM_WLK", &mri::GUIDESISANIM_WLK);
static as::RegisterGlobalProperty s_GUIDESISANIM_RUN("mri_puni", "string GUIDESISANIM_RUN", &mri::GUIDESISANIM_RUN);
static as::RegisterGlobalProperty s_GUIDESISANIM_DMG("mri_puni", "string GUIDESISANIM_DMG", &mri::GUIDESISANIM_DMG);
static as::RegisterGlobalProperty s_GUIDESISANIM_DWN("mri_puni", "string GUIDESISANIM_DWN", &mri::GUIDESISANIM_DWN);
static as::RegisterGlobalProperty s_GUIDESISANIM_ROL("mri_puni", "string GUIDESISANIM_ROL", &mri::GUIDESISANIM_ROL);
static as::RegisterGlobalProperty s_GUIDESISANIM_HAG("mri_puni", "string GUIDESISANIM_HAG", &mri::GUIDESISANIM_HAG);
static as::RegisterGlobalProperty s_GUIDESISANIM_JPU("mri_puni", "string GUIDESISANIM_JPU", &mri::GUIDESISANIM_JPU);
static as::RegisterGlobalProperty s_GUIDESISANIM_JPD("mri_puni", "string GUIDESISANIM_JPD", &mri::GUIDESISANIM_JPD);
static as::RegisterGlobalProperty s_GUIDESISANIM_WON("mri_puni", "string GUIDESISANIM_WON", &mri::GUIDESISANIM_WON);
static as::RegisterGlobalProperty s_CHIBITOGESTRING("mri_puni", "string CHIBITOGESTRING", &mri::CHIBITOGESTRING);
static as::RegisterGlobalProperty s_CHIBITOGEGROUP("mri_puni", "string CHIBITOGEGROUP", &mri::CHIBITOGEGROUP);
static as::RegisterGlobalProperty s_CHIBITOGEANIM_NOM("mri_puni", "string CHIBITOGEANIM_NOM", &mri::CHIBITOGEANIM_NOM);
static as::RegisterGlobalProperty s_CHIBITOGEANIM_WLK("mri_puni", "string CHIBITOGEANIM_WLK", &mri::CHIBITOGEANIM_WLK);
static as::RegisterGlobalProperty s_CHIBITOGEANIM_RUN("mri_puni", "string CHIBITOGEANIM_RUN", &mri::CHIBITOGEANIM_RUN);
static as::RegisterGlobalProperty s_CHIBITOGEANIM_DMG("mri_puni", "string CHIBITOGEANIM_DMG", &mri::CHIBITOGEANIM_DMG);
static as::RegisterGlobalProperty s_CHIBITOGEANIM_DWN("mri_puni", "string CHIBITOGEANIM_DWN", &mri::CHIBITOGEANIM_DWN);
static as::RegisterGlobalProperty s_CHIBITOGEANIM_ROL("mri_puni", "string CHIBITOGEANIM_ROL", &mri::CHIBITOGEANIM_ROL);
static as::RegisterGlobalProperty s_CHIBITOGEANIM_HAG("mri_puni", "string CHIBITOGEANIM_HAG", &mri::CHIBITOGEANIM_HAG);
static as::RegisterGlobalProperty s_CHIBITOGEANIM_JPU("mri_puni", "string CHIBITOGEANIM_JPU", &mri::CHIBITOGEANIM_JPU);
static as::RegisterGlobalProperty s_CHIBITOGEANIM_JPD("mri_puni", "string CHIBITOGEANIM_JPD", &mri::CHIBITOGEANIM_JPD);
static as::RegisterGlobalProperty s_CHIBITOGEANIM_WON("mri_puni", "string CHIBITOGEANIM_WON", &mri::CHIBITOGEANIM_WON);
static as::RegisterGlobalProperty s_RIVALSTRING("mri_puni", "string RIVALSTRING", &mri::RIVALSTRING);
static as::RegisterGlobalProperty s_RIVALGROUP("mri_puni", "string RIVALGROUP", &mri::RIVALGROUP);
static as::RegisterGlobalProperty s_RIVALANIM_NOM("mri_puni", "string RIVALANIM_NOM", &mri::RIVALANIM_NOM);
static as::RegisterGlobalProperty s_RIVALANIM_WLK("mri_puni", "string RIVALANIM_WLK", &mri::RIVALANIM_WLK);
static as::RegisterGlobalProperty s_RIVALANIM_RUN("mri_puni", "string RIVALANIM_RUN", &mri::RIVALANIM_RUN);
static as::RegisterGlobalProperty s_RIVALANIM_DMG("mri_puni", "string RIVALANIM_DMG", &mri::RIVALANIM_DMG);
static as::RegisterGlobalProperty s_RIVALANIM_DWN("mri_puni", "string RIVALANIM_DWN", &mri::RIVALANIM_DWN);
static as::RegisterGlobalProperty s_RIVALANIM_ROL("mri_puni", "string RIVALANIM_ROL", &mri::RIVALANIM_ROL);
static as::RegisterGlobalProperty s_RIVALANIM_HAG("mri_puni", "string RIVALANIM_HAG", &mri::RIVALANIM_HAG);
static as::RegisterGlobalProperty s_RIVALANIM_JPU("mri_puni", "string RIVALANIM_JPU", &mri::RIVALANIM_JPU);
static as::RegisterGlobalProperty s_RIVALANIM_JPD("mri_puni", "string RIVALANIM_JPD", &mri::RIVALANIM_JPD);
static as::RegisterGlobalProperty s_RIVALANIM_WON("mri_puni", "string RIVALANIM_WON", &mri::RIVALANIM_WON);
static as::RegisterGlobalProperty s_DAI3STRING("mri_puni", "string DAI3STRING", &mri::DAI3STRING);
static as::RegisterGlobalProperty s_DAI3GROUP("mri_puni", "string DAI3GROUP", &mri::DAI3GROUP);
static as::RegisterGlobalProperty s_DAI3ANIM_NOM("mri_puni", "string DAI3ANIM_NOM", &mri::DAI3ANIM_NOM);
static as::RegisterGlobalFunction s_MemInit("mri_puni", asFUNCTION(MemInit), "void MemInit()");
static as::RegisterGlobalFunction s_Main("mri_puni", asFUNCTION(Main), "void Main(void)");
static as::RegisterGlobalFunction s_Init("mri_puni", asFUNCTION(Init), "void Init(void)");
static as::RegisterGlobalFunction s_SetYuka("mri_puni", asFUNCTION(SetYuka), "void SetYuka(int ac, f32 g0, f32 g1, f32 g2, f32 g3, int ypostype, int mazetype)");
static as::RegisterGlobalFunction s_SetHamari("mri_puni", asFUNCTION(SetHamari), "void SetHamari(f32 x, f32 y, f32 z, f32 layer00up, f32 layer00down, f32 layer01up, f32 layer01down)");
static as::RegisterGlobalFunction s_SetMaze("mri_puni", asFUNCTION(SetMaze), "void SetMaze()");
static as::RegisterGlobalFunction s_InitPuni("mri_puni", asFUNCTION(InitPuni), "void InitPuni(int num, int mode, f32 x, f32 y, f32 z)");
static as::RegisterGlobalFunction s_InitPuniFlag("mri_puni", asFUNCTION(InitPuniFlag), "void InitPuniFlag(int num, int mode, f32 x, f32 y, f32 z)");
static as::RegisterGlobalFunction s_InitTeki("mri_puni", asFUNCTION(InitTeki), "void InitTeki(int num, int mode, f32 x, f32 y, f32 z)");
static as::RegisterGlobalFunction s_GetPosition("mri_puni", asFUNCTION(GetPosition), "math::Vec3 GetPosition(int num)");
static as::RegisterGlobalFunction s_SetPosition("mri_puni", asFUNCTION(SetPosition), "void SetPosition(int num, f32 x, f32 y, f32 z)");
static as::RegisterGlobalFunction s_GetDir("mri_puni", asFUNCTION(GetDir), "f32 GetDir(int num)");
static as::RegisterGlobalFunction s_SetDir("mri_puni", asFUNCTION(SetDir), "void SetDir(int num, f32 dir)");
static as::RegisterGlobalFunction s_GetAnim("mri_puni", asFUNCTION(GetAnim), "u16 GetAnim(int num)");
static as::RegisterGlobalFunction s_SetAnim("mri_puni", asFUNCTION(SetAnim), "void SetAnim(int num, u16 pose)");
static as::RegisterGlobalFunction s_Korokoro("mri_puni", asFUNCTION(Korokoro), "void Korokoro(int num, f32 setturn, f32 setend)");
static as::RegisterGlobalFunction s_MovePosition("mri_puni", asFUNCTION(MovePosition), "void MovePosition(int num, math::Vec3 pos, int msec)");
static as::RegisterGlobalFunction s_MovePosition2("mri_puni", asFUNCTION(MovePosition2), "void MovePosition2(int num, math::Vec3 pos, f32 speed)");
static as::RegisterGlobalFunction s_JumpPosition("mri_puni", asFUNCTION(JumpPosition), "void JumpPosition(int num, math::Vec3 pos, f32 height, int msec)");
static as::RegisterGlobalFunction s_GetMode("mri_puni", asFUNCTION(GetMode), "u16 GetMode(int num)");
static as::RegisterGlobalFunction s_SetMode("mri_puni", asFUNCTION(SetMode), "void SetMode(int num, u16 mode)");
static as::RegisterGlobalFunction s_GetSubMode("mri_puni", asFUNCTION(GetSubMode), "u16 GetSubMode(int num)");
static as::RegisterGlobalFunction s_Setsudan("mri_puni", asFUNCTION(Setsudan), "void Setsudan(int num)");
static as::RegisterGlobalFunction s_GetFlag("mri_puni", asFUNCTION(GetFlag), "int GetFlag(int num)");
static as::RegisterGlobalFunction s_CheckFlag("mri_puni", asFUNCTION(CheckFlag), "bool CheckFlag(int num, int flag)");
static as::RegisterGlobalFunction s_SetFlagOn("mri_puni", asFUNCTION(SetFlagOn), "void SetFlagOn(int num, int flag)");
static as::RegisterGlobalFunction s_SetFlagOff("mri_puni", asFUNCTION(SetFlagOff), "void SetFlagOff(int num, int flag)");
static as::RegisterGlobalFunction s_SetDokanOn("mri_puni", asFUNCTION(SetDokanOn), "void SetDokanOn(const string& name)");
static as::RegisterGlobalFunction s_SetDokanOff("mri_puni", asFUNCTION(SetDokanOff), "void SetDokanOff(const string& name)");
static as::RegisterGlobalFunction s_PuniRandPos("mri_puni", asFUNCTION(PuniRandPos), "math::Vec3 PuniRandPos(math::Vec3 pos)");
static as::RegisterGlobalFunction s_TogeRandPos("mri_puni", asFUNCTION(TogeRandPos), "math::Vec3 TogeRandPos(math::Vec3 pos)");
static as::RegisterGlobalFunction s_GetSystemMode("mri_puni", asFUNCTION(GetSystemMode), "int GetSystemMode(void)");
static as::RegisterGlobalFunction s_SetSystemMode("mri_puni", asFUNCTION(SetSystemMode), "void SetSystemMode(int mode)");
static as::RegisterGlobalFunction s_WaitSystemMode("mri_puni", asFUNCTION(WaitSystemMode), "void WaitSystemMode(int mode)");
static as::RegisterGlobalFunction s_GetLSWIndex("mri_puni", asFUNCTION(GetLSWIndex), "void GetLSWIndex(const string& base, int index, int& area, math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetLSWIndex("mri_puni", asFUNCTION(SetLSWIndex), "void SetLSWIndex(const string& base, int index, int area, math::Vec3 pos)");
static as::RegisterGlobalFunction s_GetTrapIndex("mri_puni", asFUNCTION(GetTrapIndex), "int GetTrapIndex(int index)");
static as::RegisterGlobalFunction s_SetTrapIndex("mri_puni", asFUNCTION(SetTrapIndex), "void SetTrapIndex(int index, int flag)");
static as::RegisterGlobalFunction s_SetYMode("mri_puni", asFUNCTION(SetYMode), "void SetYMode(int ypostype)");
static as::RegisterGlobalFunction s_AllFallCheck("mri_puni", asFUNCTION(AllFallCheck), "void AllFallCheck(void)");
static as::RegisterGlobalFunction s_AllMove("mri_puni", asFUNCTION(AllMove), "void AllMove(void)");
static as::RegisterGlobalFunction s_AllStop("mri_puni", asFUNCTION(AllStop), "void AllStop(void)");
static as::RegisterGlobalFunction s_Count("mri_puni", asFUNCTION(Count), "int Count(void)");
static as::RegisterGlobalFunction s_CountArea("mri_puni", asFUNCTION(CountArea), "int CountArea(math::Vec3 center, f32 size)");
static as::RegisterGlobalFunction s_AllDamagePose("mri_puni", asFUNCTION(AllDamagePose), "void AllDamagePose(void)");
static as::RegisterGlobalFunction s_CountAreaRaw("mri_puni", asFUNCTION(CountAreaRaw), "int CountAreaRaw(math::Vec3 center, f32 size)");
static as::RegisterGlobalFunction s_MikataZenmetsuCheck("mri_puni", asFUNCTION(MikataZenmetsuCheck), "bool MikataZenmetsuCheck(void)");
static as::RegisterGlobalFunction s_TekiZenmetsuCheck("mri_puni", asFUNCTION(TekiZenmetsuCheck), "bool TekiZenmetsuCheck(void)");
static as::RegisterGlobalFunction s_MikataLandonCheck("mri_puni", asFUNCTION(MikataLandonCheck), "bool MikataLandonCheck(f32 land)");
static as::RegisterGlobalFunction s_TekiLandonCheck("mri_puni", asFUNCTION(TekiLandonCheck), "bool TekiLandonCheck(f32 land)");
static as::RegisterGlobalFunction s_PeraOn("mri_puni", asFUNCTION(PeraOn), "void PeraOn(int num)");
static as::RegisterGlobalFunction s_PeraOff("mri_puni", asFUNCTION(PeraOff), "void PeraOff(int num)");
static as::RegisterGlobalFunction s_FadeOn("mri_puni", asFUNCTION(FadeOn), "void FadeOn(void)");
static as::RegisterGlobalFunction s_FadeOff("mri_puni", asFUNCTION(FadeOff), "void FadeOff(void)");
static as::RegisterGlobalFunction s_AttackOn("mri_puni", asFUNCTION(AttackOn), "void AttackOn(void)");
static as::RegisterGlobalFunction s_AttackOff("mri_puni", asFUNCTION(AttackOff), "void AttackOff(void)");
static as::RegisterGlobalFunction s_PuniNumOn("mri_puni", asFUNCTION(PuniNumOn), "void PuniNumOn(void)");
static as::RegisterGlobalFunction s_PuniNumOff("mri_puni", asFUNCTION(PuniNumOff), "void PuniNumOff(void)");
static as::RegisterGlobalFunction s_PuiNumAlpha("mri_puni", asFUNCTION(PuiNumAlpha), "void PuiNumAlpha(f32 alpha)");
static as::RegisterGlobalFunction s_WindDispOn("mri_puni", asFUNCTION(WindDispOn), "void WindDispOn(void)");
static as::RegisterGlobalFunction s_WindDispOff("mri_puni", asFUNCTION(WindDispOff), "void WindDispOff(void)");
static as::RegisterGlobalFunction s_DummySetKaze("mri_puni", asFUNCTION(DummySetKaze), "void DummySetKaze(f32 kaze)");
static as::RegisterGlobalFunction s_ForceSeOff("mri_puni", asFUNCTION(ForceSeOff), "void ForceSeOff(void)");
static as::RegisterGlobalFunction s_AllSave("mri_puni", asFUNCTION(AllSave), "void AllSave(void)");
static as::RegisterGlobalFunction s_TargetFlagOn("mri_puni", asFUNCTION(TargetFlagOn), "void TargetFlagOn(int num, int flag)");
static as::RegisterGlobalFunction s_TargetFlagOff("mri_puni", asFUNCTION(TargetFlagOff), "void TargetFlagOff(int num, int flag)");
static as::RegisterGlobalFunction s_SetTargetPosition("mri_puni", asFUNCTION(SetTargetPosition), "void SetTargetPosition(int num, math::Vec3 pos)");
static as::RegisterGlobalFunction s_Setup("mri_puni", asFUNCTION(Setup), "void Setup(int kind, int kind2, int dir)");
static as::RegisterGlobalFunction s_TogeSetup("mri_puni", asFUNCTION(TogeSetup), "void TogeSetup(int flag, f32 sx, f32 sy, f32 sz)");
static as::RegisterGlobalFunction s_Exit("mri_puni", asFUNCTION(Exit), "void Exit(int kind, const string& kind2, int dir, const string& areaname)");
static as::RegisterGlobalFunction s_InitDispInfo("mri_puni", asFUNCTION(InitDispInfo), "void InitDispInfo(void)");
static as::RegisterGlobalFunction s_SetDispInfoUpdate("mri_puni", asFUNCTION(SetDispInfoUpdate), "void SetDispInfoUpdate(bool v)");
static as::RegisterGlobalFunction s_DispInfoSub("mri_puni", asFUNCTION(DispInfoSub), "void DispInfoSub(void)");
static as::RegisterGlobalFunction s_MakeTexBuf("mri_puni", asFUNCTION(MakeTexBuf), "void MakeTexBuf(void)");
static as::RegisterGlobalFunction s_PidersCheck("mri_puni", asFUNCTION(PidersCheck), "void PidersCheck(void)");
static as::RegisterGlobalFunction s_GetTalkPattern("mri_puni", asFUNCTION(GetTalkPattern), "bool GetTalkPattern(void)");
static as::RegisterGlobalFunction s_GetTalk1Id("mri_puni", asFUNCTION(GetTalk1Id), "int GetTalk1Id(void)");
static as::RegisterGlobalFunction s_GetTalk2Id("mri_puni", asFUNCTION(GetTalk2Id), "int GetTalk2Id(void)");
static as::RegisterGlobalFunction s_KururinFloorHop("mri_puni", asFUNCTION(KururinFloorHop), "void KururinFloorHop(const math::Vec3& cpos)");
static as::RegisterGlobalFunction s_KururinFloorJump("mri_puni", asFUNCTION(KururinFloorJump), "void KururinFloorJump(const math::Vec3& cpos)");
static as::RegisterGlobalFunction s_KururinFloorCheckOnPuni("mri_puni", asFUNCTION(KururinFloorCheckOnPuni), "bool KururinFloorCheckOnPuni(const math::Vec3& cpos)");
