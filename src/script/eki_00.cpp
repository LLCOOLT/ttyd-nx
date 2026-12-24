// The script namespace `eki_00`.

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/register.h"
#include "as/string.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "collision/shape/shape.h"
#include "math/angle.h"
#include "math/interp.h"
#include "math/math.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/vector.h"
#include "nn/os/os_Tick.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_VectorZeroW.h"
#include "script/ext_pose.h"
#include "script/game.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <cstring>

#include "global/c_model_wii_u.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/angle.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/res/res_script.h"

const s32 MOAMOAWORK_FLAG_Active = 1;
const s32 MOAMOAWORK_FLAG_Offscreen = 2;
const s32 MOAMOAWORK_FLAG_NoHitCheck = 4;
const s32 MOAMOAWORK_FLAG_Fusion = 8;

// The table the field's octant arctangent scales by.
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern "C" __attribute__((visibility("hidden"))) const f32 g_AtanOctantTable[];

/** Rounded half away from zero. */
static inline s32 OctantRoundToInt(f32 value) {
    return value >= 0.0f ? static_cast<s32>(value + 0.5f) : -static_cast<s32>(0.5f - value);
}

/**
 * The angle (0 to 360 degrees) of the direction (x, z), by the octant approximation the field uses where it
 * reads Mario's move.
 */
static inline f32 MoveAngle(f32 x, f32 z) {
    f32 ax = std::fabs(x);
    f32 az = std::fabs(z);
    if (ax > az) {
        f32 angle = (az / ax) * 45.0f;
        angle *= g_AtanOctantTable[OctantRoundToInt(angle + angle)];
        if (x >= 0.0f) {
            if (z >= 0.0f) {
                return 90.0f + angle;
            }
            return 90.0f - angle;
        }
        if (z >= 0.0f) {
            return 270.0f - angle;
        }
        return 270.0f + angle;
    }
    if (z == 0.0f) {
        return 0.0f;
    }
    f32 angle = (ax / az) * 45.0f;
    angle *= g_AtanOctantTable[OctantRoundToInt(angle + angle)];
    if (z >= 0.0f) {
        if (x >= 0.0f) {
            return 180.0f - angle;
        }
        return 180.0f + angle;
    }
    if (x >= 0.0f) {
        return angle;
    }
    return 360.0f - angle;
}

namespace eki_00 {

/** One of the parts of Smorg (the boss), a little Smorg of the crowd (0x80 bytes). */
struct MoamoaPart {
    u16 m_Flags;  // 0x00: PART_FLAG_*; bit 5 once the part has finished (MoamoaEndWait)
    s16 m_State;  // 0x02: PART_STATE_*
    f32 m_StateTimer;  // 0x04: the time of the state
    u8 pad_8[0x10 - 0x8];
    math::Vec3 m_JumpStart;   // 0x10: where the jump started
    math::Vec3 m_JumpTarget;  // 0x20: where it lands
    f32 m_JumpSpeedY;         // 0x30: the first upward speed
    f32 m_JumpFrame;          // 0x34: frames of the jump so far
    f32 m_JumpFrames;         // 0x38: frames the jump takes
    f32 m_JumpSpeed;          // 0x3c: the speed along the ground
    f32 m_JumpGravity;        // 0x40
    u16 m_JumpNextState;      // 0x44: the state after the landing
    u8 pad_46[0x48 - 0x46];
    f32 m_LastX;              // 0x48: where its NPC was at the end of the last frame
    f32 m_LastZ;              // 0x4c
    u8 pad_50[0x60 - 0x50];
    bool m_AnimeChanged;      // 0x60: m_Anime was set this frame
    u8 pad_61;
    s16 m_Anime;              // 0x62: the motion of Moamoa::m_Animes shown
    u8 pad_64[0x68 - 0x64];
    s64 m_AnimeStartTime;     // 0x68: PouchData::fieldTime when m_Anime started
    u8 pad_70[0x74 - 0x70];
    u8 m_Kind;                // 0x74: the motion pair of s_KindAnimes it uses
    u8 pad_75[0x80 - 0x75];
};

// The part flags.
const u16 PART_FLAG_HOP = 0x1;      // hops toward the centre (the first m_WanderNum parts)
const u16 PART_FLAG_JUMP = 0x2;
const u16 PART_FLAG_STOMPED = 0x4;  // Mario jumped on it
const u16 PART_FLAG_DAMAGE = 0xc;
const u16 PART_FLAG_LEAVE = 0x10;   // leaves with the escape
const u16 PART_FLAG_END = 0x20;     // gone for good
const u16 PART_FLAG_BLOWN = 0x84;   // blown away by the gust
// A part with any of these does not push Mario / hop beside him / draw the frame's number / stay
// within the arena.
const u16 PART_FLAG_NO_PUSH = 0x14;
const u16 PART_FLAG_NO_NEAR = 0x155;
const u16 PART_FLAG_NO_DRAW = 0x444;
const u16 PART_FLAG_NO_CLAMP = 0x98;
// A part in any of these states is not hit by the shell.
const u16 PART_FLAG_NO_HIT = 0x154;
// The part uses its kind's motions (m_Kind).
const u16 PART_FLAG_KIND_ANIME = 0x800;
// The states.
const u16 PART_STATE_IDLE = 0;     // hops about
const u16 PART_STATE_NEAR = 1;     // hops beside Mario
const u16 PART_STATE_AWAY = 2;     // hops away from Mario
const u16 PART_STATE_JUMP = 3;
const u16 PART_STATE_LAND = 4;     // landed: goes on to m_JumpNextState
const u16 PART_STATE_SPIN = 0x19;  // spins before the escape
const u16 PART_STATE_WAIT = 0x1a;
const u16 PART_STATE_GO = 0x1b;    // hops out of the arena
const u16 PART_STATE_STOMPED = 0x24;  // three hops away after Mario jumped on it
const u16 PART_STATE_SHRINK = 0x27;
const u16 PART_STATE_DAMAGE = 0x2f;
const u16 PART_STATE_FLY = 0x30;      // carried off by the gust
const u16 PART_STATE_RETURN = 0x31;   // back at the centre, or gone
const u16 PART_STATE_GONE = 0x32;

/** A motion of the crowd's motion table (0x30 bytes). */
struct MoamoaAnime {
    char chr[0x10];    // 0x00
    char anime[0x10];  // 0x10
    u16 loop;          // 0x20: the motion does not start with 'J' (a jump)
    u8 pad_22[0x24 - 0x22];
    f32 frame;         // 0x24: the frame of its last entry in s_Entries
    s32 first;         // 0x28: its first entry in s_Entries
    s32 count;         // 0x2c: its entries
};

struct Moamoa {
    u16 m_Flags;  // 0x00: MOAMOAWORK_FLAG_* (SetMoamoaFlag)
    u8 pad_2[0x4 - 0x2];
    s32 m_PartNum;         // 0x04
    s32 m_WanderNum;       // 0x08: the first parts hop toward the centre (60)
    s32 m_ReturnNum;       // 0x0c: the parts knocked away that may still come back (100)
    MoamoaPart* m_Parts;   // 0x10
    u8 pad_18[0x20 - 0x18];
    math::Vec3 m_Center;   // 0x20: s_Center moved 1 along z
    math::Vec3 m_StampPos;  // 0x30: where the stamp is
    s16 m_DamageCount;      // 0x40: hits on the parts since the last escape
    s16 m_HoldTime;         // 0x42: frames Mario has been in his state 2, up to 1000
    u8 pad_44[0x48 - 0x44];
    as::ContextHandle m_EscapeContext;  // 0x48: "void eki_00::evt_moamoa_escape()"
    u8 pad_60[0x64 - 0x60];
    s32 m_AnimeNum;           // 0x64
    MoamoaAnime m_Animes[32];  // 0x68
    as::ContextHandle m_JumpContext;  // 0x668: "moamoa_jump"
    f32 m_MarioDir;   // 0x680: the direction from Mario to the part the frame is at
    f32 m_MarioDist;  // 0x684: and its distance on the ground
    s32 m_JumpCount;  // 0x688: the parts Mario has jumped on since he was last low
    // The partner's gust (Flurrie's wind, its "wind_hit" shape) this frame.
    f32 m_WindDir;          // 0x68c: 90 or 270; -1 for none
    f32 m_WindPower;        // 0x690: -0.1 for none
    u8 pad_694[0x6a0 - 0x694];
    math::Vec3 m_WindPos;   // 0x6a0: where it blows
    u8 pad_6b0[0x9b0 - 0x6b0];
    bool m_PartnerHit;      // 0x9b0: the spin or the partner's bomb hit a part this frame
    u8 pad_9b1[0x9b4 - 0x9b1];
    s32 m_HitCount;         // 0x9b4: parts the shell hit this frame
};

/** The motion pairs of the part kinds: the character and the damage motion. */
struct KindAnime {
    const char* chr;
    const char* anime;
};
extern __attribute__((visibility("hidden"))) const KindAnime s_KindAnimes[];
// The kind whose damage motion is "N_WaitB1".
const u8 KIND_WAIT_B = 10;

extern __attribute__((visibility("hidden"))) Moamoa* g_Moamoa;

/**
 * The crowd's set-up: Smorg's work, its parts and the motion table, each part waiting at a random place
 * around s_Center.
 */
void initMoamoa();
/** The crowd's update. */
void updateMoamoa();

/** The sound of the little Smorgs the shell sends flying at `pos`, louder the more it hit. */
void PlayFlyOffSe(math::Vec3 pos);

/**
 * Starts the jump of `part` (shown by `npc`) to (x, y, z) at `speed` with `gravity`; with `toGround` the
 * landing is moved onto the map below it. `nextState` follows the landing.
 */
void StartJump(f32 x, f32 y, f32 z, wld::fld::nannpc::MassNpc* npc, MoamoaPart* part, f32 speed, f32 gravity,
               s32 nextState, s32 toGround);

/** The index of the motion `anime` of `chr` in the crowd's motion table, or -1. */
inline s32 FindAnime(const Moamoa* moamoa, const char* chr, const char* anime) {
    for (s32 i = 0; i < moamoa->m_AnimeNum; i++) {
        if (std::strcmp(moamoa->m_Animes[i].chr, chr) == 0 && std::strcmp(moamoa->m_Animes[i].anime, anime) == 0) {
            return i;
        }
    }
    return -1;
}

/** The sound of little Smorgs flying off at `pos`; it changes with the number of hits so far. */
void PlayFlyOffSe(math::Vec3 pos) {
    s32 count = g_Moamoa->m_HitCount;
    if (count < 2) {
        snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_1", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (count == 2) {
        snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_2", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (count < 5) {
        snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_3", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (count < 8) {
        snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_4", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (count < 11) {
        snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_5", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else {
        snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_6", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

/** Lets one little Smorg jump to a point, where the part goes on with state `nextState`. */
void StartJump(f32 x, f32 y, f32 z, wld::fld::nannpc::MassNpc* npc, MoamoaPart* part, f32 speed, f32 gravity,
               s32 nextState, s32 toGround) {
    wld::fld::g_Manager->m_GmapManager->getGmap();
    if (toGround) {
        math::Vec3 up = math::Vec3::Zero() - math::Vec3(0.0f, -1.0f, 0.0f);
        f32 length = math::Vec3Static::Distance(up, math::Vec3(0.0f, 0.0f, 0.0f));
        if (length * length != 0.0f) {
            CollisionSegment segment;
            CollisionResult result;
            math::Vec3 start(x, y + 5.0f, z);
            segment.m_Start._v = nn::util::neon::VectorZeroW(start._v);
            segment.m_End = math::Vec3(nn::util::neon::VectorZeroW((start + math::Vec3(0.0f, -1000000.0f, 0.0f))._v));
            if (g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
                f32 dy = y - result.m_Hit.m_Pos.get_y();
                y = result.m_Hit.m_Pos.get_y();
                if (std::fabs(dy) > 3.0f) {
                    speed -= 0.01f;
                    gravity += 0.01f;
                }
            }
        }
    }
    math::Vec3 jumpStart(npc->pos);
    part->m_JumpSpeed = speed;
    part->m_JumpGravity = gravity;
    part->m_JumpStart = jumpStart;
    part->m_JumpTarget = math::Vec3(x, y, z);

    math::Vec3 pos(npc->pos);
    f32 px = pos.get_x();
    f32 py = pos.get_y();
    f32 pz = pos.get_z();
    f32 dx = x - px;
    f32 dz = z - pz;
    f32 distance = std::sqrt(dx * dx + dz * dz);
    math::Vec3 diff = part->m_JumpTarget - math::Vec3(npc->pos);
    f32 angle = wld::AngleABf(0.0f, 0.0f, diff.get_x(), diff.get_z());

    f32 rise = y - py;
    part->m_JumpFrame = 0;
    part->m_State = PART_STATE_JUMP;
    part->m_JumpFrames = distance / part->m_JumpSpeed;
    f32 fall = part->m_JumpFrames * part->m_JumpGravity;
    part->m_JumpSpeedY = fall * 0.5f + rise / part->m_JumpFrames;
    part->m_JumpNextState = nextState;
    npc->dir = angle + 180.0f;
    part->m_Flags |= PART_FLAG_JUMP;
    npc->flags = (npc->flags & ~EXTPOSE_FLAG_ShadowOff) | EXTPOSE_FLAG_ShadowFix;
}

}  // namespace eki_00

/** The shell of the partner following Mario knocks away the parts within 3 of it (up to five a frame). */
static void MoamoaKouraHitCheck() {
    const math::Vec3& shellPos = wld::fld::party::g_Manager->m_Following->m_Position;
    math::Vec3 shell = shellPos;
    eki_00::Moamoa* moamoa = eki_00::g_Moamoa;
    moamoa->m_HitCount = 0;
    if (moamoa->m_PartNum <= 0) {
        return;
    }
    eki_00::MoamoaPart* part = moamoa->m_Parts;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    for (s32 i = 0; i < moamoa->m_PartNum; i++, npc++, part++) {
        if (moamoa->m_HitCount >= 5) {
            break;
        }
        if ((moamoa->m_Flags & (MOAMOAWORK_FLAG_Active | MOAMOAWORK_FLAG_NoHitCheck)) == MOAMOAWORK_FLAG_Active &&
            (part->m_Flags & eki_00::PART_FLAG_NO_HIT) == 0) {
            f32 distance = math::Vec3Static::Distance(
                shell, math::Vec3(npc->pos.get_x(), npc->pos.get_y(), npc->pos.get_z()));
            if (std::isnan(distance)) {
                distance = 0.0f;
            }
            if (distance < 3.0f) {
                part->m_Flags |= eki_00::PART_FLAG_DAMAGE;
                part->m_State = eki_00::PART_STATE_DAMAGE;
                moamoa->m_DamageCount++;
                moamoa->m_HitCount++;
                const char* chr;
                const char* anime;
                if (!(part->m_Flags & eki_00::PART_FLAG_KIND_ANIME)) {
                    chr = "モアモア";
                    anime = "N_DamageA1";
                } else {
                    u8 kind = part->m_Kind;
                    const char* kindAnime = kind > 1 ? eki_00::s_KindAnimes[kind].anime : "N_DamageA1";
                    chr = eki_00::s_KindAnimes[kind].chr;
                    anime = kind == eki_00::KIND_WAIT_B ? "N_WaitB1" : kindAnime;
                }
                auto* entry = moamoa->m_Animes;
                for (s32 j = 0; j < moamoa->m_AnimeNum; j++, entry++) {
                    if (std::strcmp(entry->chr, chr) == 0 && std::strcmp(entry->anime, anime) == 0) {
                        if (part->m_Anime != j) {
                            part->m_Anime = j;
                            part->m_AnimeChanged = true;
                            part->m_AnimeStartTime = pouch::g_PouchData->fieldTime;
                        }
                        break;
                    }
                }
            }
        }
    }
    if (moamoa->m_HitCount > 0) {
        eki_00::PlayFlyOffSe(shellPos);
    }
}

/** The little Smorgs of the crowd. */
static wld::fld::nannpc::Entry s_Entries[] = {
    {"モアモア", "N_WaitA1", 0.0f},
    {"モアモア", "N_WaitA1", 2.0f},
    {"モアモア", "N_WaitA1", 4.0f},
    {"モアモア", "N_WaitA1", 6.0f},
    {"モアモア", "N_WaitA1", 8.0f},
    {"モアモア", "N_WaitA1", 10.0f},
    {"モアモア", "N_WaitA1", 12.0f},
    {"モアモア", "N_WaitA1", 14.0f},
    {"モアモア", "N_WaitA1", 16.0f},
    {"モアモア", "N_WaitA1", 18.0f},
    {"モアモア", "N_WaitA1", 20.0f},
    {"モアモア", "N_WaitA1", 22.0f},
    {"モアモア", "N_WaitA1", 24.0f},
    {"モアモア", "N_WaitA1", 26.0f},
    {"モアモア", "N_WaitA1", 28.0f},
    {"モアモア", "N_WaitA1", 30.0f},
    {"モアモア", "N_WaitA1", 32.0f},
    {"モアモア", "N_WaitA1", 34.0f},
    {"モアモア", "N_WaitA1", 36.0f},
    {"モアモア", "N_WaitA1", 38.0f},
    {"モアモア", "N_DamageA1", 0.0f},
    {"モアモア", "N_DamageA1", 4.0f},
    {"モアモア", "N_DamageA1", 8.0f},
    {nullptr, nullptr, 0.0f},
};

/** Where the parts knocked away fall to, 10 below. */
static math::Vec3 s_FallPos(0.0f, -128.5f, 0.0f);

/** The middle of the arena the crowd waits around (set by the file's static initializer). */
static math::Vec3 s_Center(17.5f, -128.5f, -4.0f);

/** Gives `part` the motion `anime` of `chr`, restarting it if it changes. */
static inline void SetPartAnime(eki_00::Moamoa* moamoa, eki_00::MoamoaPart* part, const char* chr,
                                const char* anime) {
    const eki_00::MoamoaAnime* entry = moamoa->m_Animes;
    for (s32 i = 0; i < moamoa->m_AnimeNum; i++, entry++) {
        if (std::strcmp(entry->chr, chr) == 0 && std::strcmp(entry->anime, anime) == 0) {
            if (part->m_Anime != i) {
                part->m_Anime = i;
                part->m_AnimeChanged = true;
                part->m_AnimeStartTime = pouch::g_PouchData->fieldTime;
            }
            return;
        }
    }
}

/** Gives `part` of the map's boss the motion `anime` of `chr`, restarting it if it changes. */
static inline void SetPartAnime(eki_00::MoamoaPart* part, const char* chr, const char* anime) {
    SetPartAnime(eki_00::g_Moamoa, part, chr, anime);
}

/** The first floor from (x, y, z) in the direction (dx, dy, dz): its position, if there is one. */
static inline bool HitCheckVec(f32 x, f32 y, f32 z, f32 dx, f32 dy, f32 dz, f32* hitX, f32* hitY,
                               f32* hitZ) {
    math::Vec3 start(x, y, z);
    math::Vec3 dir(dx, dy, dz);
    f32 length = math::Vec3Static::Distance(math::Vec3::Zero(), dir);
    if (length * length == 0.0f) {
        return false;
    }
    CollisionSegment segment;
    CollisionResult result;
    segment.m_Start._v = nn::util::neon::VectorZeroW(start._v);
    segment.m_End = math::Vec3(nn::util::neon::VectorZeroW((start + dir * 1000000.0f)._v));
    if (!g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
        return false;
    }
    *hitX = result.m_Hit.m_Pos.get_x();
    *hitY = result.m_Hit.m_Pos.get_y();
    *hitZ = result.m_Hit.m_Pos.get_z();
    return true;
}

/** Sets up the swarm and its work. */
void eki_00::initMoamoa() {
    wld::fld::g_Manager->m_GmapManager->getGmap();
    Moamoa* moamoa = static_cast<Moamoa*>(g_ScriptAllocator.Allocate(sizeof(Moamoa), 0x20));
    g_Moamoa = moamoa;
    std::memset(moamoa, 0, sizeof(Moamoa));
    moamoa->m_Center = s_Center + math::Vec3(0.0f, 0.0f, 1.0f);
    moamoa->m_PartNum = wld::fld::nannpc::GetMassWork().num;
    moamoa->m_WanderNum = 60;
    moamoa->m_ReturnNum = 100;
    void* parts = g_ScriptAllocator.Allocate(moamoa->m_PartNum * sizeof(MoamoaPart), 0x20);
    Moamoa* moamoa2 = g_Moamoa;
    moamoa2->m_Parts = static_cast<MoamoaPart*>(parts);
    std::memset(moamoa2->m_Parts, 0, moamoa2->m_PartNum * sizeof(MoamoaPart));

    // The motion table: one motion for each run of entries with the same character and motion.
    {
        char chr[0x10];
        chr[0] = '\0';
        char anime[0x10];
        anime[0] = '\0';
        moamoa2->m_AnimeNum = -1;
        s32 first;
        s32 i = 0;
        const wld::fld::nannpc::Entry* entry = s_Entries;
        do {
            if (std::strcmp(entry->chr, chr) != 0) {
                std::strcpy(chr, entry->chr);
                anime[0] = '\0';
            }
            if (std::strcmp(entry->anime, anime) != 0) {
                first = i;
                std::strcpy(anime, entry->anime);
                moamoa2->m_AnimeNum++;
            }
            std::strcpy(moamoa2->m_Animes[moamoa2->m_AnimeNum].chr, chr);
            std::strcpy(moamoa2->m_Animes[moamoa2->m_AnimeNum].anime, anime);
            moamoa2->m_Animes[moamoa2->m_AnimeNum].first = first;
            moamoa2->m_Animes[moamoa2->m_AnimeNum].count = i + 1 - first;
            moamoa2->m_Animes[moamoa2->m_AnimeNum].frame = entry->frame;
            moamoa2->m_Animes[moamoa2->m_AnimeNum].loop = true;
            moamoa2->m_Animes[moamoa2->m_AnimeNum].loop = anime[0] != 'J';
            entry++;
            i++;
        } while (entry->chr != nullptr);
        moamoa2->m_AnimeNum++;
    }

    // Each part waits at a random place within 10 of the centre, on the floor below it.
    if (moamoa2->m_PartNum <= 0) {
        return;
    }
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    MoamoaPart* part = moamoa2->m_Parts;
    s32 i = 0;
    Moamoa* work = moamoa2;
    do {
        part->m_Flags = 0;
        part->m_State = 0;
        part->m_StateTimer = 0.0f;
        part->m_AnimeChanged = true;
        SetPartAnime(work, part, "モアモア", "N_WaitA1");
        npc->flags |= EXTPOSE_FLAG_DispOn | EXTPOSE_FLAG_Pera | EXTPOSE_FLAG_ShadowFix;
        npc->mtx = math::Mtx43::Identity();
        f32 x = s_Center.get_x() + ((math::Randi(0, 0x7fff) / 32767.0f) * 20.0f - 10.0f);
        npc->pos.set_x(x);
        npc->pos.set_y(s_Center.get_y());
        f32 z = s_Center.get_z() + ((math::Randi(0, 0x7fff) / 32767.0f) * 20.0f - 10.0f);
        npc->pos.set_z(z);
        f32 floorX, floorY, floorZ;
        if (HitCheckVec(npc->pos.get_x(), npc->pos.get_y() + 10.0f, npc->pos.get_z(), 0.0f, -1.0f, 0.0f, &floorX,
                        &floorY, &floorZ)) {
            npc->pos.set_y(floorY);
        }
        i++;
        npc++;
        part++;
        work = g_Moamoa;
    } while (i < work->m_PartNum);
}

// Smorg's flag while Vivian's action or its end runs, or Mario hides with her.
const u16 MOAMOAWORK_FLAG_PartyBusy = 0x10;

/** A random number from `min` to `max`. */
static inline f32 RandRange(f32 min, f32 max) {
    std::uniform_int_distribution<s32> dist(0, 0x7fff);
    return min + (max - min) * (dist(math::g_RandomEngine) / 32767.0f);
}

/** `deg` in radians. */
static inline f32 DegToRad(f32 deg) {
    return deg * 6.2831855f / 360.0f;
}

/** Whether the context of `handle` is running. */
static inline bool IsRunning(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

/** Whether the shapes of `root` are switched on. */
static inline bool IsRootOn(const collision::object::ObjRoot& root) {
    return root.m_Enabled && root.m_Active;
}

/** Whether the shape is switched on, with its owner. */
static inline bool IsShapeOn(const collision::hit::ShapeObj* shape) {
    return (shape->m_Owner == nullptr || IsRootOn(*shape->m_Owner)) && shape->m_Enabled && shape->m_Active;
}

/** The character of `part`'s motions, its kind's once PART_FLAG_KIND_ANIME is set. */
static inline const char* GetKindChr(const eki_00::MoamoaPart* part) {
    return part->m_Flags & eki_00::PART_FLAG_KIND_ANIME ? eki_00::s_KindAnimes[part->m_Kind].chr : "モアモア";
}

/** The motion `anime` ("N_WaitA1", "N_DamageA1") of `part`, or its kind's. */
static inline const char* GetKindAnime(const eki_00::MoamoaPart* part, const char* anime) {
    if (part->m_Flags & eki_00::PART_FLAG_KIND_ANIME) {
        const char* kindAnime = part->m_Kind > 1 ? eki_00::s_KindAnimes[part->m_Kind].anime : anime;
        return part->m_Kind == eki_00::KIND_WAIT_B ? "N_WaitB1" : kindAnime;
    }
    return anime;
}

/** Plays `anime` on a part with the character and the motion name of the part's kind. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline void SetPartKindAnime(eki_00::Moamoa* moamoa, eki_00::MoamoaPart* part, const char* anime) {
    SetPartAnime(moamoa, part, GetKindChr(part), GetKindAnime(part, anime));
}

/** Knocks `part` away. */
static inline void KnockAway(eki_00::MoamoaPart* part) {
    part->m_Flags |= eki_00::PART_FLAG_DAMAGE;
    part->m_State = eki_00::PART_STATE_DAMAGE;
}

/** Whether `at` is level with the body of `height` at `pos`. */
static inline bool IsInHeight(const math::Vec3& pos, const math::Vec3& at, f32 height) {
    f32 py = pos.get_y();
    f32 y = at.get_y();
    return !(py > y + 2.0f) && !(y > py + height);
}

namespace {

/** What hit a part (CheckHits). */
enum PartHit {
    PART_HIT_NONE,
    PART_HIT_JUMP,
    PART_HIT_GUST,
    PART_HIT_HAMMER,
    PART_HIT_SPIN_HAMMER,
    PART_HIT_SHELL,
    PART_HIT_BOMB,
};

}  // namespace

/**
 * Mario's and the partner's hits on `part`: which one hits it (PART_HIT_*). The jump starts its context and
 * counts here, the shell and the gust play their sounds; the caller does the rest.
 */
static inline PartHit CheckHits(eki_00::MoamoaPart* part, wld::fld::nannpc::MassNpc* npc) {
    using namespace eki_00;
    Moamoa* moamoa;
    if ((part->m_Flags & PART_FLAG_NO_HIT) == 0) {
        wld::fld::player::Player* player = wld::fld::g_Manager->m_PlayerManager->find("mario");
        wld::fld::party::Party* partner = wld::fld::party::g_Manager->m_Following;
        if (partner != nullptr) {
            math::Vec3 playerPos = player->m_Position;
            if (IsInHeight(playerPos, npc->pos, player->m_HitHeight)) {
                // Mario jumps on it.
                f32 py = playerPos.get_y();
                f32 sx = playerPos.get_x() - npc->pos.get_x();
                f32 sz = playerPos.get_z() - npc->pos.get_z();
                f32 width = player->m_HitWidth;
                if (std::sqrt(sx * sx + sz * sz) < (width + 2.0f) * 0.5f) {
                    math::Vec3 at = npc->pos;
                    if (py > at.get_y() + 1.0f && (player->m_StatusFlags & wld::chr::STATUS_GROUND) == 0 &&
                        player->m_SystemCtrl->riseSpeed <= 0.0f &&
                        !player->isState(wld::fld::player::STATE_HIP_ATTACK) && g_Moamoa->m_JumpCount < 2 &&
                        !IsRunning(g_Moamoa->m_JumpContext)) {
                        moamoa = g_Moamoa;
                        if (player->m_Pera->m_Type != wld::chr::PERA_ROLL && !player->isYoshiRide()) {
                            moamoa->m_StampPos = at;
                            g_Moamoa->m_JumpContext = as::g_Manager->createNamedContext(
                                "moamoa_jump", wld::fld::g_Manager->m_GmapManager->getGmap()->getScript(),
                                "void rsh::moamoa_hit_jump()", 0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
                            moamoa = g_Moamoa;
                        }
                        moamoa->m_JumpCount++;
                        return PART_HIT_JUMP;
                    }
                }
                moamoa = g_Moamoa;
                if (!IsRunning(moamoa->m_JumpContext) &&
                    (player->m_StatusFlags & (wld::chr::STATUS_JUMP | wld::chr::STATUS_FALL)) == 0) {
                    moamoa->m_JumpCount = 0;
                }
                // The hammer's head.
                if (IsShapeOn(player->m_HitShape
                                  ->FindShape("hammer_impact")) &&
                    (player->m_Flags->action & wld::fld::player::ACTION_HAMMER) != 0) {
                    const math::Vec3& head = player->m_SystemCtrl->hammerHeadPos;
                    f32 hx = head.get_x() - npc->pos.get_x();
                    f32 hz = head.get_z() - npc->pos.get_z();
                    if (std::sqrt(hx * hx + hz * hz) < 3.5f) {
                        return PART_HIT_HAMMER;
                    }
                }
                // The spinning hammer.
                if (IsShapeOn(player->m_HitShape
                                  ->FindShape("hammer_kaiten"))) {
                    math::Vec3 at = npc->pos;
                    f32 kx = player->m_Position.get_x() - at.get_x();
                    f32 kz = player->m_Position.get_z() - at.get_z();
                    if (std::sqrt(kx * kx + kz * kz) < 6.5f) {
                        return PART_HIT_SPIN_HAMMER;
                    }
                }
                // The partner's shell.
                if (partner->m_PartyMemberType == pouch::PARTY_NOKOTARO) {
                    collision::object::ObjRoot* partnerRoot =
                        partner->m_HitShape;
                    if (IsShapeOn(partnerRoot->FindShape("koura_hit"))) {
                        math::Vec3 pos(npc->pos.get_x(), npc->pos.get_y(), npc->pos.get_z());
                        f32 distance = (partner->m_Position - pos).Length();
                        if (std::isnan(distance)) {
                            distance = 0.0f;
                        }
                        if (distance < 3.0f) {
                            snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_1",
                                             snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                                             snd::Fade(0.0f), 0.0f, 1.0f);
                            return PART_HIT_SHELL;
                        }
                    }
                }
                // The partner's gust.
                if (g_Moamoa->m_WindDir >= 0.0f) {
                    math::Vec3 pos = npc->pos;
                    f32 distance = (g_Moamoa->m_WindPos - math::Vec3(pos.get_x(), 0.0f, pos.get_z())).Length();
                    if (std::isnan(distance)) {
                        distance = 0.0f;
                    }
                    if (distance < 8.0f) {
                        snd::se::PlayPos("", "SE_MOA_Damage_FlyOff_CLDA",
                                         snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                                         snd::Fade(0.0f), 0.0f, 1.0f);
                        return PART_HIT_GUST;
                    }
                }
                // The partner's bomb.
                if (partner->m_PartyMemberType == pouch::PARTY_BARREL) {
                    collision::object::ObjRoot* partnerRoot =
                        partner->m_HitShape;
                    if (IsShapeOn(partnerRoot->FindShape("blast_hit"))) {
                        math::Vec3 pos(npc->pos.get_x(), npc->pos.get_y(), npc->pos.get_z());
                        f32 distance = (partner->m_Position - pos).Length();
                        if (std::isnan(distance)) {
                            distance = 0.0f;
                        }
                        if (distance < 5.0f) {
                            return PART_HIT_BOMB;
                        }
                    }
                }
            }
        }
    }
    return PART_HIT_NONE;
}

/** Sets where the partner's gust starts along x, on the floor. */
static inline void SetWindX(eki_00::Moamoa* moamoa, f32 x) {
    moamoa->m_WindPos.set_x(x);
    moamoa->m_WindPos.set_y(0.0f);
}

/** Sets where the partner's gust starts along z. */
static inline void SetWindZ(eki_00::Moamoa* moamoa, f32 z) {
    moamoa->m_WindPos.set_z(z);
}

/**
 * One frame of the swarm: the time Mario has stood still, the partner's gust, the escape once the parts have
 * been hit 250 times; then each part: Mario's and the partner's hits, Mario pushed out of it, its step, kept
 * within the arena; the motions, the fly-off sounds and the pad's shake.
 */
void eki_00::updateMoamoa() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    wld::fld::party::Party* party = wld::fld::party::g_Manager->m_Following;
    mario->m_MovePowerForPaperModeGame = false;
    mario->m_MovePower = math::Vec3(0.0f, 0.0f, 0.0f);
    Moamoa* moamoa;
    // The time Mario has stood still, up to 1000.
    if (mario->isState(wld::fld::player::STATE_STAY)) {
        s32 step = static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
        moamoa = g_Moamoa;
        s16 time = moamoa->m_HoldTime + step;
        moamoa->m_HoldTime = time < 1000 ? time : 1000;
    } else {
        moamoa = g_Moamoa;
        moamoa->m_HoldTime = 0;
    }
    if (party != nullptr) {
        if (party->m_PartyMemberType == pouch::PARTY_VIVIAN) {
            // Either of the partner's two contexts is running.
            bool running = IsRunning(party->m_Command);
            as::Context* cancel = party->m_CancelAction.get();
            if (cancel != nullptr && cancel->m_State == as::Context::STATE_RUNNING) {
                running = true;
            }
            bool busy =
                (wld::fld::player::g_Manager->find("mario")->m_Flags->action &
                 (wld::fld::player::ACTION_VIVIAN_HIDE | wld::fld::player::ACTION_KOURA_ATTACK)) != 0 ||
                running;
            s32 flag = busy ? MOAMOAWORK_FLAG_PartyBusy : 0;
            moamoa = g_Moamoa;
            // FAKE: the annotation keeps the flags that stay in front of the one that is added.
            moamoa->m_Flags =
                (moamoa->m_Flags & ~MOAMOAWORK_FLAG_PartyBusy) | __builtin_annotation(flag, "fake");
        }
        moamoa->m_PartnerHit = false;
        moamoa->m_WindDir = -1.0f;
        moamoa->m_WindPower = -0.1f;
        if (party->m_PartyMemberType == pouch::PARTY_CLOUD) {
            if (IsShapeOn(party->m_HitShape->FindShape("wind_hit"))) {
                math::Vec3 pos = party->m_Position;
                collision::hit::ShapeObj* wind =
                    party->m_HitShape->FindShape("wind_hit");
                wind->MarkChanged();
                pos = pos + wind->GetShape<collision::shape::OBB>().GetCenter();
                f32 dir = party->m_Direction.isLeft() ? 270.0f : 90.0f;
                moamoa = g_Moamoa;
                wld::fld::party::Manager* partyManager = wld::fld::party::g_Manager;
                moamoa->m_WindDir = dir;
                f32 power = partyManager->m_CloudWindTime / partyManager->m_CloudWindTimeMax * 0.8f + 0.2f;
                if (power > partyManager->m_CloudWindPowerMax) {
                    power = partyManager->m_CloudWindPowerMax;
                }
                power *= 12.0f;
                moamoa->m_WindPower = power;
                f32 rad = DegToRad(dir);
                SetWindX(moamoa, pos.get_x() + power * nn::util::SinEst(rad));
                SetWindZ(moamoa, pos.get_z() - power * nn::util::CosEst(rad));
                math::MoveDir(moamoa->m_WindPos, -9.0f, dir);
            }
        }
    }

    // Hit 250 times: every part not stomped on leaves, and the map's escape event starts.
    bool canAct = mario->canAct();
    moamoa = g_Moamoa;
    if (canAct && moamoa->m_DamageCount > 249) {
        MoamoaPart* part = moamoa->m_Parts;
        for (s32 i = 0; i < moamoa->m_PartNum; i++, part++) {
            u16 flags = part->m_Flags;
            if (flags & PART_FLAG_STOMPED) {
                continue;
            }
            if (flags & PART_FLAG_LEAVE) {
                break;
            }
            part->m_State = PART_STATE_SPIN;
            part->m_StateTimer = 0.0f;
            part->m_Flags = flags | PART_FLAG_LEAVE;
        }
        if (moamoa->m_EscapeContext.get() == nullptr) {
            as::Manager* manager = as::g_Manager;
            as::ScriptHandle script =
                wld::fld::g_Manager->m_GmapManager->getGmap()->m_ScriptRes.getAs<wld::res::ResScript>()->getScript();
            g_Moamoa->m_EscapeContext =
                manager->createNamedContext("eki_00", script, "void eki_00::evt_moamoa_escape()",
                                            0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
            as::g_Manager->executeContext(g_Moamoa->m_EscapeContext);
            moamoa = g_Moamoa;
            moamoa->m_DamageCount = 0;
        }
    }

    math::Vec3 marioPos = mario->m_Position;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    MoamoaPart* part = moamoa->m_Parts;
    moamoa->m_HitCount = 0;
    // Whether a part pushes Mario this frame.
    s32 i = 0;
    bool touching = false;
    s32 stop = 0;
    for (; i < moamoa->m_PartNum; i++, part++, npc++, moamoa = g_Moamoa) {
        math::Vec3 d = npc->pos - marioPos;
        moamoa->m_MarioDir = wld::AngleABf(0.0f, 0.0f, d.get_x(), d.get_z());
        d = npc->pos - marioPos;
        g_Moamoa->m_MarioDist = std::sqrt(d.get_x() * d.get_x() + d.get_z() * d.get_z());

        // Mario's and the partner's hits, on the parts after the wandering ones, fewer the more
        // were hit (from 100 hits, down to half of them at 250); after some hits the rest of the
        // parts wait a frame.
        moamoa = g_Moamoa;
        s32 num = moamoa->m_WanderNum;
        s32 first = static_cast<s32>(intplGetValue(math::MOVE_TYPE_LINEAR, static_cast<f32>(num),
                                                   static_cast<f32>(num / 2),
                                                   static_cast<f32>(moamoa->m_DamageCount - 100), 150.0f));
        if (i > first && (g_Moamoa->m_Flags & MOAMOAWORK_FLAG_Active) != 0 &&
            (g_Moamoa->m_Flags & MOAMOAWORK_FLAG_NoHitCheck) == 0 && !stop) {
            PartHit hit = CheckHits(part, npc);
            if (hit == PART_HIT_JUMP) {
                moamoa = g_Moamoa;
                part->m_Flags |= PART_FLAG_STOMPED;
                part->m_State = PART_STATE_STOMPED;
                moamoa->m_DamageCount++;
                SetPartKindAnime(moamoa, part, "N_DamageA1");
                stop = true;
            } else if (hit == PART_HIT_HAMMER) {
                KnockAway(part);
                moamoa = g_Moamoa;
                moamoa->m_DamageCount++;
                moamoa->m_HitCount++;
                SetPartKindAnime(moamoa, part, "N_DamageA1");
                stop = moamoa->m_HitCount > 9;
            } else if (hit == PART_HIT_SPIN_HAMMER) {
                moamoa = g_Moamoa;
                moamoa->m_PartnerHit = true;
                KnockAway(part);
                moamoa->m_DamageCount++;
                moamoa->m_HitCount++;
                SetPartKindAnime(moamoa, part, "N_DamageA1");
                stop = false;
            } else if (hit == PART_HIT_SHELL) {
                KnockAway(part);
                moamoa = g_Moamoa;
                moamoa->m_DamageCount++;
                moamoa->m_HitCount++;
                SetPartKindAnime(moamoa, part, "N_DamageA1");
                stop = true;
            } else if (hit == PART_HIT_BOMB) {
                moamoa = g_Moamoa;
                moamoa->m_PartnerHit = true;
                KnockAway(part);
                moamoa->m_DamageCount++;
                moamoa->m_HitCount++;
                SetPartKindAnime(moamoa, part, "N_DamageA1");
                stop = false;
            } else if (hit == PART_HIT_GUST) {
                // The partner's gust blows the part away.
                moamoa = g_Moamoa;
                f32 dir = (moamoa->m_WindDir + moamoa->m_MarioDir) * 0.5f;
                part->m_JumpTarget = math::Vec3(0.0f, 0.0f, 0.0f);
                part->m_Flags |= PART_FLAG_BLOWN;
                part->m_State = PART_STATE_FLY;
                f32 speed = RandRange(0.01f, 0.02f);
                f32 rad = DegToRad(dir);
                part->m_JumpSpeedY = speed * math::SinRad(rad);
                part->m_JumpSpeed = RandRange(0.003f, 0.006f);
                f32 c = -math::CosRad(rad);
                part->m_JumpFrame = 0.0f;
                part->m_JumpFrames = 120.0f;
                moamoa = g_Moamoa;
                part->m_JumpGravity = speed * c;
                moamoa->m_DamageCount++;
                SetPartKindAnime(moamoa, part, "N_DamageA1");
                stop = true;
            } else {
                stop = false;
            }
        }
        // Mario is pushed out of the part, unless something else moves him.
        if ((g_Moamoa->m_Flags & MOAMOAWORK_FLAG_Active) != 0 && (part->m_Flags & PART_FLAG_NO_PUSH) == 0) {
            wld::fld::player::Player* player = wld::fld::g_Manager->m_PlayerManager->find("mario");
            math::Vec3 power = player->m_MovePowerForPaperModeGame && player->m_Pera->m_Type == wld::chr::PERA_SLIT
                                   ? math::Vec3(0.0f, 0.0f, 0.0f)
                                   : player->m_MovePower;
            math::Vec3 pos = player->m_Position;
            f32 width = player->m_HitWidth;
            f32 height = player->m_HitHeight;
            if (!(math::Vec3Static::Distance(math::Vec3::Zero(), power) > 0.0f) &&
                !IsRunning(g_Moamoa->m_JumpContext)) {
                f32 y = npc->pos.get_y();
                if (!(y > pos.get_y() + height) && (g_Moamoa->m_Flags & MOAMOAWORK_FLAG_PartyBusy) == 0) {
                    math::Vec3 from(pos.get_x(), y, pos.get_z());
                    f32 radius = (width + 2.0f) * 0.5f;
                    if (math::Vec3Static::Distance(from, math::Vec3(npc->pos.get_x(), y, npc->pos.get_z())) < radius) {
                        f32 lastX = part->m_LastX;
                        npc->pos.set_x(lastX);
                        f32 lastZ = part->m_LastZ;
                        npc->pos.set_z(lastZ);
                        f32 distance = math::Vec3Static::Distance(from, math::Vec3(lastX, y, lastZ));
                        if (distance < radius) {
                            f32 dir = wld::AngleABf(0.0f, 0.0f, lastX - from.get_x(), lastZ - from.get_z());
                            f32 moveDir = MoveAngle(player->m_MoveVec.get_x(), player->m_MoveVec.get_z());
                            f32 near = moveDir;
                            if (std::fabs(moveDir - dir) >= 180.0f) {
                                if (moveDir < dir) {
                                    near = moveDir + 360.0f;
                                } else {
                                    near = moveDir - 360.0f;
                                }
                            }
                            f32 mx;
                            f32 mz;
                            if (std::fabs(near - dir) < 40.0f) {
                                f32 rad = DegToRad(moveDir);
                                f32 s = -math::SinRad(rad);
                                f32 width = radius - distance;
                                mx = s * width;
                                mz = width * math::CosRad(rad);
                            } else {
                                f32 rad = DegToRad(dir);
                                mx = (lastX - radius * math::SinRad(rad)) - from.get_x();
                                mz = (lastZ + radius * math::CosRad(rad)) - from.get_z();
                            }
                            math::Vec3 push;
                            push.set_x(mx);
                            push.set_z(mz);
                            if (!push.Normalize()) {
                                push = math::Vec3(0.0f, 0.0f, 0.0f);
                            }
                            if (math::Vec3Static::Distance(math::Vec3::Zero(), push) >
                                pouch::g_PouchData->fieldTimeStep * 0.2f) {
                                push = math::Vec3Static::Normalize(push);
                                push = push * 0.2f * pouch::g_PouchData->fieldTimeStep;
                            }
                            if (std::isnan(push.get_x()) || std::isnan(push.get_z())) {
                                player->m_MovePowerForPaperModeGame = false;
                                player->m_MovePower = math::Vec3(0.0f, 0.0f, 0.0f);
                            } else {
                                push.set_y(0.0f);
                                // FAKE: no code; keeps the clearing of the unused fourth component.
                                FAKE_VALUE_FP(push._v);
                                push.set_z(push.get_z());
                                player->m_MovePowerForPaperModeGame = false;
                                player->m_MovePower._v = push._v;
                            }
                        }
                    }
                }
            }
        }
        // The parts hop beside Mario within 5, else about.
        moamoa = g_Moamoa;
        if ((moamoa->m_Flags & MOAMOAWORK_FLAG_Active) != 0 && (part->m_Flags & PART_FLAG_NO_NEAR) == 0) {
            if (moamoa->m_MarioDist < 5.0f) {
                if ((part->m_Flags & PART_FLAG_JUMP) == 0) {
                    part->m_State = PART_STATE_NEAR;
                } else {
                    part->m_JumpNextState = PART_STATE_NEAR;
                }
            } else {
                if ((part->m_Flags & PART_FLAG_JUMP) == 0) {
                    part->m_State = PART_STATE_IDLE;
                } else {
                    part->m_JumpNextState = PART_STATE_IDLE;
                }
            }
        }
        // One part a frame draws a number it does not use.
        if ((moamoa->m_Flags & MOAMOAWORK_FLAG_Active) != 0 && (part->m_Flags & PART_FLAG_NO_DRAW) == 0 &&
            static_cast<u32>(i) == static_cast<u32>(pouch::g_PouchData->vCount) % static_cast<u32>(moamoa->m_PartNum)) {
            std::uniform_int_distribution<s32>(0, 999)(math::g_RandomEngine);
        }

        switch (part->m_State) {
        case PART_STATE_STOMPED:
        case PART_STATE_STOMPED + 1:
        case PART_STATE_STOMPED + 2: {
            f32 fromX = marioPos.get_x();
            f32 fromZ = marioPos.get_z();
            if ((part->m_Flags & PART_FLAG_HOP) != 0) {
                fromX = g_Moamoa->m_Center.get_x();
                fromZ = g_Moamoa->m_Center.get_z();
            }
            f32 dir = wld::AngleABf(fromX, fromZ, npc->pos.get_x(), npc->pos.get_z());
            f32 rad = DegToRad(dir + RandRange(-45.0f, 45.0f));
            math::Vec3 pos = npc->pos;
            f32 x = pos.get_x() + math::SinRad(rad) * 1.5f;
            f32 y = pos.get_y();
            f32 z = pos.get_z() + math::CosRad(rad) * -1.5f;
            StartJump(x, y, z, npc, part, 0.1f, 0.1f, part->m_State + 1, true);
            break;
        }
        case PART_STATE_FLY:
            part->m_JumpFrame += pouch::g_PouchData->fieldTimeStep;
            if (part->m_JumpFrame < part->m_JumpFrames) {
                part->m_JumpTarget.set_x(part->m_JumpSpeedY * pouch::g_PouchData->fieldTimeStep +
                                         part->m_JumpTarget.get_x());
                part->m_JumpTarget.set_y(part->m_JumpTarget.get_y() +
                                         part->m_JumpSpeed * pouch::g_PouchData->fieldTimeStep);
                part->m_JumpTarget.set_z(part->m_JumpTarget.get_z() +
                                         part->m_JumpGravity * pouch::g_PouchData->fieldTimeStep);
                npc->pos.set_x(npc->pos.get_x() + part->m_JumpTarget.get_x());
                npc->pos.set_y(npc->pos.get_y() + part->m_JumpTarget.get_y());
                npc->pos.set_z(npc->pos.get_z() + part->m_JumpTarget.get_z());
                break;
            }
            part->m_State = PART_STATE_RETURN;
            break;
        case PART_STATE_IDLE:
            if (i < g_Moamoa->m_WanderNum) {
                // A hop toward a random point within 5 of the centre.
                f32 rad = RandRange(0.0f, 6.2831855f);
                f32 r = RandRange(0.0f, 5.0f);
                const math::Vec3& center = g_Moamoa->m_Center;
                f32 tx = center.get_x() + r * math::SinRad(rad);
                f32 cz = center.get_z();
                f32 oz = r * math::CosRad(rad);
                math::Vec3 from = npc->pos;
                f32 fz = from.get_z();
                f32 tz = cz - oz;
                f32 dir = wld::AngleABf(0.0f, 0.0f, tx - from.get_x(), tz - fz);
                f32 hop = DegToRad(dir);
                f32 x = from.get_x() + math::SinRad(hop) * 1.5f;
                f32 y = from.get_y();
                f32 z = npc->pos.get_z() + math::CosRad(hop) * -1.5f;
                f32 speed = RandRange(0.15f, 0.3f);
                f32 gravity = RandRange(0.08f, 0.2f);
                if (g_Moamoa->m_MarioDist < std::fabs(nn::util::CosEst(nn::util::DegreeToRadian(dir))) * 2.5f) {
                    touching = true;
                }
                StartJump(x, y, z, npc, part, speed, gravity, part->m_State, true);
                part->m_Flags |= PART_FLAG_HOP;
            } else {
                // A small hop toward the centre, or anywhere once near it.
                const math::Vec3& center = g_Moamoa->m_Center;
                math::Vec3 pos = npc->pos;
                f32 cx = center.get_x() - pos.get_x();
                f32 cz = center.get_z() - pos.get_z();
                f32 distance = std::sqrt(cx * cx + cz * cz);
                pos = npc->pos;
                f32 dir = wld::AngleABf(0.0f, 0.0f, g_Moamoa->m_Center.get_x() - pos.get_x(),
                                        g_Moamoa->m_Center.get_z() - pos.get_z());
                if (distance < intplGetValue(math::MOVE_TYPE_LINEAR, 10.0f, 5.0f,
                                             static_cast<f32>(g_Moamoa->m_DamageCount), 250.0f)) {
                    dir = RandRange(0.0f, 360.0f);
                }
                pos = npc->pos;
                f32 rad = DegToRad(dir);
                f32 x = pos.get_x() + math::SinRad(rad) * 0.5f;
                f32 y = pos.get_y();
                f32 z = pos.get_z() + math::CosRad(rad) * -0.5f;
                f32 speed = RandRange(0.03f, 0.05f);
                f32 gravity = RandRange(0.05f, 0.08f);
                StartJump(x, y, z, npc, part, speed, gravity, part->m_State, true);
                part->m_Flags &= ~PART_FLAG_HOP;
            }
            break;
        case PART_STATE_NEAR: {
            f32 rad = DegToRad(g_Moamoa->m_MarioDir + RandRange(-45.0f, 45.0f));
            math::Vec3 pos = npc->pos;
            f32 x = pos.get_x() + math::SinRad(rad) * 1.5f;
            f32 y = pos.get_y();
            f32 z = pos.get_z() + math::CosRad(rad) * -1.5f;
            if (g_Moamoa->m_MarioDist < 4.0f) {
                touching = true;
            }
            s32 next = g_Moamoa->m_MarioDist < 10.0f ? part->m_State : PART_STATE_IDLE;
            StartJump(x, y, z, npc, part, 0.1f, 0.04f, next,
                      true);
            break;
        }
        case PART_STATE_AWAY: {
            f32 rad = DegToRad(g_Moamoa->m_MarioDir + RandRange(-45.0f, 45.0f) + 180.0f);
            math::Vec3 pos = npc->pos;
            f32 x = pos.get_x() + math::SinRad(rad) * 3.0f;
            s32 next = g_Moamoa->m_MarioDist < 10.0f ? part->m_State : PART_STATE_IDLE;
            StartJump(x, pos.get_y(), pos.get_z(), npc, part, 0.2f, 0.08f, next, false);
            break;
        }
        case PART_STATE_JUMP: {
            f32 frame = part->m_JumpFrame;
            f32 t = frame / part->m_JumpFrames;
            f32 u = 1.0f - t;
            math::Vec3 start = part->m_JumpStart;
            math::Vec3 target = part->m_JumpTarget;
            f32 x = u * start.get_x() + t * target.get_x();
            f32 rise = frame * part->m_JumpSpeedY + frame * (frame * (part->m_JumpGravity * -0.5f));
            f32 y = start.get_y() + rise;
            f32 z = u * start.get_z() + t * target.get_z();
            npc->pos = math::Vec3(nn::util::neon::VectorSetLanes(x, y, z));
            part->m_JumpFrame += pouch::g_PouchData->fieldTimeStep * 0.8f;
            if (part->m_JumpFrames < part->m_JumpFrame) {
                npc->pos.set_x(part->m_JumpTarget.get_x());
                npc->pos.set_y(part->m_JumpTarget.get_y());
                npc->pos.set_z(part->m_JumpTarget.get_z());
                part->m_Flags &= ~PART_FLAG_JUMP;
                npc->flags &= ~EXTPOSE_FLAG_ShadowFix;
                part->m_StateTimer = 0.0f;
                part->m_State++;
            }
            break;
        }
        case PART_STATE_LAND:
            part->m_StateTimer += pouch::g_PouchData->fieldTimeStep;
            if (part->m_StateTimer > 4.0f) {
                part->m_State = part->m_JumpNextState;
            }
            break;
        case PART_STATE_SPIN:
            if (part->m_StateTimer < 30.0f) {
                math::Mtx43 rot;
                rot.SetRotateAxis('y', 12.0f);
                npc->mtx = rot * npc->mtx;
                npc->flags &= ~EXTPOSE_FLAG_Pera;
                part->m_StateTimer += pouch::g_PouchData->fieldTimeStep;
                break;
            } else {
                npc->flags |= EXTPOSE_FLAG_Pera;
                math::Vec3 pos = npc->pos;
                f32 cx = g_Moamoa->m_Center.get_x() - pos.get_x();
                f32 cz = g_Moamoa->m_Center.get_z() - pos.get_z();
                f32 distance = std::sqrt(cx * cx + cz * cz);
                part->m_StateTimer = static_cast<s16>((10.0f - distance) * 0.5f);
                part->m_State++;
                moamoa = g_Moamoa;
                SetPartKindAnime(moamoa, part, "N_WaitA1");
            }
            break;
        case PART_STATE_WAIT:
            part->m_StateTimer -= pouch::g_PouchData->fieldTimeStep;
            if (part->m_StateTimer < 0.0f) {
                part->m_State++;
            }
            break;
        case PART_STATE_GO: {
            math::Vec3 from = npc->pos;
            f32 cx = g_Moamoa->m_Center.get_x() - from.get_x();
            f32 cz = g_Moamoa->m_Center.get_z() - from.get_z();
            if (std::sqrt(cx * cx + cz * cz) < 30.0f) {
                math::Vec3 center = g_Moamoa->m_Center;
                f32 dir = wld::AngleABf(0.0f, 0.0f, npc->pos.get_x() - center.get_x(),
                                        npc->pos.get_z() - center.get_z());
                f32 rad = DegToRad(dir + RandRange(-45.0f, 45.0f));
                math::Vec3 pos = npc->pos;
                f32 x = pos.get_x();
                StartJump(x + math::SinRad(rad) * 1.5f, s_Center.get_y(),
                          pos.get_z() + math::CosRad(rad) * -1.5f, npc, part, 0.3f, 0.1f, part->m_State,
                          x < g_Moamoa->m_Center.get_x());
                break;
            }
            part->m_State = PART_STATE_GONE;
            break;
        }
        case PART_STATE_SHRINK:
            part->m_StateTimer += pouch::g_PouchData->fieldTimeStep;
            if (part->m_StateTimer < 30.0f) {
                npc->scale.set_y(npc->scale.get_y() * 0.9f * 0.9f);
                break;
            }
            npc->scale = math::Vec3(0.0f, 0.0f, 0.0f);
            part->m_State = PART_STATE_RETURN;
            break;
        case PART_STATE_DAMAGE: {
            f32 dir = RandRange(135.0f, 225.0f);
            f32 dist = RandRange(30.0f, 50.0f);
            f32 rad = DegToRad(dir);
            f32 x = npc->pos.get_x() + dist * math::SinRad(rad);
            f32 y = s_FallPos.get_y() - 10.0f;
            f32 z = npc->pos.get_z() - dist * math::CosRad(rad);
            f32 speed = RandRange(0.5f, 0.6f);
            f32 gravity = RandRange(0.02f, 0.03f);
            StartJump(x, y, z, npc, part, speed, gravity, PART_STATE_RETURN, false);
            break;
        }
        case PART_STATE_GONE:
            part->m_Flags |= PART_FLAG_END;
            npc->flags = (npc->flags & ~EXTPOSE_FLAG_DispOn) | EXTPOSE_FLAG_ShadowOff;
            break;
        case PART_STATE_RETURN:
            // Back at the centre while parts are left to come back, until the escape.
            if (g_Moamoa->m_DamageCount >= 250) {
                part->m_State = PART_STATE_GONE;
            } else {
                Moamoa* work = g_Moamoa;
                if (work->m_ReturnNum > 0) {
                    npc->mtx = math::Mtx43::Identity();
                    moamoa = g_Moamoa;
                    npc->pos.set_x(moamoa->m_Center.get_x());
                    npc->pos.set_y(moamoa->m_Center.get_y());
                    npc->pos.set_z(moamoa->m_Center.get_z());
                    npc->scale = math::Vec3(1.0f, 1.0f, 1.0f);
                    part->m_Flags = 0;
                    part->m_State = PART_STATE_IDLE;
                    part->m_StateTimer = 0.0f;
                    moamoa->m_ReturnNum--;
                } else {
                    bool wander = i < work->m_WanderNum;
                    part->m_State = PART_STATE_GONE;
                    if (wander) {
                        work->m_WanderNum++;
                    }
                }
            }
            break;
        default:
            break;
        }

        // Kept within the arena.
        if ((part->m_Flags & PART_FLAG_NO_CLAMP) == 0) {
            f32 x = npc->pos.get_x();
            if (x > s_Center.get_x() + 28.0f) {
                x = s_Center.get_x() + 28.0f;
                npc->pos.set_x(x);
            }
            if (x < s_Center.get_x() - 12.0f) {
                npc->pos.set_x(s_Center.get_x() - 12.0f);
            }
            f32 z = npc->pos.get_z();
            if (z > s_Center.get_z() + 7.0f) {
                z = s_Center.get_z() + 7.0f;
                npc->pos.set_z(z);
            }
            if (z < s_Center.get_z() - 7.0f) {
                npc->pos.set_z(s_Center.get_z() - 7.0f);
            }
        }
        part->m_LastX = npc->pos.get_x();
        part->m_LastZ = npc->pos.get_z();
    }

    // The motions that changed: their first pose, or a random one of the waiting ones.
    if (!(moamoa->m_PartNum <= 0)) {
        wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
        MoamoaPart* part = moamoa->m_Parts;
        for (s32 i = 0; i < moamoa->m_PartNum; i++, part++, npc++) {
            if (!part->m_AnimeChanged) {
                continue;
            }
            part->m_AnimeChanged = false;
            MoamoaAnime& anime = moamoa->m_Animes[part->m_Anime];
            nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - part->m_AnimeStartTime)};
            s32 msec = nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
            f32 t = static_cast<f32>(static_cast<u32>(msec)) * 60.0f / 1000.0f / anime.frame;
            if (t >= 1.0f) {
                t = 1.0f;
                if (anime.loop != 0) {
                    t = 0.0f;
                    part->m_AnimeStartTime = pouch::g_PouchData->fieldTime;
                }
            }
            s32 first = anime.first;
            s32 last = anime.count - 1;
            if (part->m_Anime == 0) {
                npc->texId = std::uniform_int_distribution<s32>(first, last)(math::g_RandomEngine);
            } else {
                npc->texId = first + static_cast<s32>(t * static_cast<f32>(last));
            }
            moamoa = g_Moamoa;
        }
    }

    if (moamoa->m_HitCount > 0) {
        collision::object::ObjRoot* marioRoot = mario->m_HitShape;
        if (IsShapeOn(marioRoot->FindShape("hammer_impact")) &&
            (mario->m_Flags->action & wld::fld::player::ACTION_HAMMER) != 0) {
            const math::Vec3& head = mario->m_SystemCtrl->hammerHeadPos;
            PlayFlyOffSe(math::Vec3(head.get_x(), head.get_y(), head.get_z()));
        }
        if (g_Moamoa->m_PartnerHit) {
            PlayFlyOffSe(wld::fld::party::g_Manager->m_Following->m_Position);
        }
    }
    // The pad shakes while the crowd pushes Mario.
    if (touching && (g_Moamoa->m_Flags & MOAMOAWORK_FLAG_PartyBusy) == 0) {
        snd::se::PlayPos("", "VIB_NPC_tou_Touch", snd::fnd::Vec3(marioPos.get_x(), marioPos.get_y(), marioPos.get_z()), snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

/** Puts the swarm of 200 little Smorgs on the map. */
static void ExtEntry() {
    wld::fld::nannpc::SetupWithCount(200, s_Entries, eki_00::initMoamoa, eki_00::updateMoamoa, nullptr);
    as::Context::current()->done();
}

/** Sets or clears the flags `flag` of the swarm. */
static void SetMoamoaFlag(bool f, u32 flag) {
    if (f) {
        eki_00::g_Moamoa->m_Flags |= flag;
    } else {
        eki_00::g_Moamoa->m_Flags &= ~flag;
    }
    as::Context::current()->done();
}

/** Shows or hides the swarm. */
static void SetMoamoaDisp(bool f) {
    wld::fld::nannpc::GetMassWork().disp = f;
    as::Context::current()->done();
}

/** Takes the swarm off the map. */
static void MoamoaExit() {
    wld::fld::nannpc::ReleaseWithCount();
    as::Context::current()->done();
}

/** Waits until every part has finished. */
static void MoamoaEndWait() {
    eki_00::Moamoa* moamoa = eki_00::g_Moamoa;
    eki_00::MoamoaPart* part = moamoa->m_Parts;
    for (s32 i = 0; i < moamoa->m_PartNum; i++, part++) {
        if (!(part->m_Flags & eki_00::PART_FLAG_END)) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

/** Where the swarm stamps. */
static math::Vec3 MoamoaGetStampPos() {
    as::Context::current()->done();
    return eki_00::g_Moamoa->m_StampPos;
}

/** The script API of namespace `eki_00`. */
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Active("eki_00", "as_s32 MOAMOAWORK_FLAG_Active", &MOAMOAWORK_FLAG_Active);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Offscreen("eki_00", "as_s32 MOAMOAWORK_FLAG_Offscreen", &MOAMOAWORK_FLAG_Offscreen);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_NoHitCheck("eki_00", "as_s32 MOAMOAWORK_FLAG_NoHitCheck", &MOAMOAWORK_FLAG_NoHitCheck);
static as::RegisterGlobalProperty s_MOAMOAWORK_FLAG_Fusion("eki_00", "as_s32 MOAMOAWORK_FLAG_Fusion", &MOAMOAWORK_FLAG_Fusion);
static as::RegisterGlobalFunction s_ExtEntry("eki_00", asFUNCTION(ExtEntry), "void ExtEntry(void)");
static as::RegisterGlobalFunction s_SetMoamoaFlag("eki_00", asFUNCTION(SetMoamoaFlag), "void SetMoamoaFlag(bool f, u32 flag)");
static as::RegisterGlobalFunction s_SetMoamoaDisp("eki_00", asFUNCTION(SetMoamoaDisp), "void SetMoamoaDisp(bool f)");
static as::RegisterGlobalFunction s_MoamoaExit("eki_00", asFUNCTION(MoamoaExit), "void MoamoaExit(void)");
static as::RegisterGlobalFunction s_MoamoaEndWait("eki_00", asFUNCTION(MoamoaEndWait), "void MoamoaEndWait(void)");
static as::RegisterGlobalFunction s_MoamoaKouraHitCheck("eki_00", asFUNCTION(MoamoaKouraHitCheck), "void MoamoaKouraHitCheck(void)");
static as::RegisterGlobalFunction s_MoamoaGetStampPos("eki_00", asFUNCTION(MoamoaGetStampPos), "math::Vec3 MoamoaGetStampPos(void)");
