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
#include "math/matrix.h"
#include "math/random.h"
#include "math/vector.h"
#include "nn/os/os_Tick.h"
#include "nn/util/util_MathEst.h"
#include "script/game.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <cstring>

#include "global/c_model_wii_u.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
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

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

const s32 MOAMOAWORK_FLAG_Active = 1;  // 0x7100d50750
const s32 MOAMOAWORK_FLAG_Offscreen = 2;  // 0x7100d50754
const s32 MOAMOAWORK_FLAG_NoHitCheck = 4;  // 0x7100d50758
const s32 MOAMOAWORK_FLAG_Fusion = 8;  // 0x7100d5075c

// The table the field's octant arctangent scales by (0x7100d18094).
extern "C" __attribute__((visibility("hidden"))) const f32 g_AtanOctantTable[];

// Rounded half away from zero (through a double).
static inline s32 OctantRoundToInt(f32 value) {
    return value >= 0.0f ? static_cast<s32>(value + 0.5) : -static_cast<s32>(0.5 - value);
}

// The angle (0 to 360 degrees) of the direction (x, z), by the octant approximation (the crowd's
// directions and Mario's move).
static inline f32 OctantAngle(f32 x, f32 z) {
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

// Moamoa (the boss). Only what the natives use is mapped.
// One of Moamoa's parts, a little Moamoa of the crowd (0x80 bytes).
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

// A motion of the crowd's motion table (0x30 bytes).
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

// The motion pairs of the part kinds (0x7100f02be8): the character and the damage motion. Hidden: main
// reaches it directly, so it is defined in this file.
struct KindAnime {
    const char* chr;
    const char* anime;
};
extern __attribute__((visibility("hidden"))) const KindAnime s_KindAnimes[];
// The kind whose damage motion is "N_WaitB1".
const u8 KIND_WAIT_B = 10;

// 0x7102610c00. Hidden: the boss's code, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Moamoa* g_Moamoa;

// The crowd's set-up (0x7100a6f010): Moamoa's work, its parts and the motion table, each part
// waiting at a random place around s_Center.
void initMoamoa();
// The crowd's update (0x7100a6f5a0; partly drafted, 16.8 KB).
void updateMoamoa();

// The sound of the little Moamoas the shell sends flying at `pos`, louder the more it hit
// (0x7100a73b50).
void PlayFlyOffSe(math::Vec3 pos);

// Starts the jump of `part` (shown by `npc`) to (x, y, z) at `speed` with `gravity`; with
// `toGround` (an int flag: main tests it with cbz, not a bool's tbz) the landing is moved onto
// the map below it. `nextState` follows the landing (0x7100a73770).
void StartJump(f32 x, f32 y, f32 z, f32 speed, f32 gravity, wld::fld::nannpc::MassNpc* npc, MoamoaPart* part,
               s32 nextState, s32 toGround);

// The index of the motion `anime` of `chr` in the crowd's motion table, or -1.
inline s32 FindAnime(const Moamoa* moamoa, const char* chr, const char* anime) {
    for (s32 i = 0; i < moamoa->m_AnimeNum; i++) {
        if (std::strcmp(moamoa->m_Animes[i].chr, chr) == 0 && std::strcmp(moamoa->m_Animes[i].anime, anime) == 0) {
            return i;
        }
    }
    return -1;
}

// 0x7100a73b50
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

// 0x7100a73770
inline void StartJump(f32 x, f32 y, f32 z, f32 speed, f32 gravity, wld::fld::nannpc::MassNpc* npc, MoamoaPart* part,
               s32 nextState, s32 toGround) {
    wld::fld::g_Manager->m_GmapManager->getGmap();
    if (toGround) {
        math::Vec3 up = math::Vec3::Zero() + math::Vec3(0.0f, 1.0f, 0.0f);
        f32 length = math::Vec3Static::Distance(up, math::Vec3(0.0f, 0.0f, 0.0f));
        if (length * length != 0.0f) {
            CollisionSegment segment;
            CollisionResult result;
            math::Vec3 start(x, y + 5.0f, z);
            segment.m_Start = start;
            segment.m_End = start + math::Vec3(0.0f, -1000000.0f, 0.0f);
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
    part->m_JumpSpeed = speed;
    part->m_JumpGravity = gravity;
    part->m_JumpStart = math::Vec3(npc->pos);
    part->m_JumpTarget = math::Vec3(x, y, z);

    math::Vec3 pos(npc->pos);
    f32 dx = x - pos.get_x();
    f32 dz = z - pos.get_z();
    f32 distance = std::sqrt(dz * dz + dx * dx);
    math::Vec3 diff = part->m_JumpTarget - math::Vec3(npc->pos);
    f32 angle = OctantAngle(diff.get_x(), diff.get_z());

    part->m_State = PART_STATE_JUMP;
    part->m_JumpFrame = 0;
    part->m_JumpNextState = nextState;
    part->m_JumpFrames = distance / part->m_JumpSpeed;
    part->m_JumpSpeedY = (y - pos.get_y()) / part->m_JumpFrames +
                         part->m_JumpFrames * part->m_JumpGravity * 0.5f;
    npc->dir = angle + 180.0f;
    part->m_Flags |= PART_FLAG_JUMP;
    npc->flags = (npc->flags & ~4u) | 0x10;
}

}  // namespace eki_00

// The shell of the partner following Mario knocks away the parts within 3 of it (up to five a
// frame).
// 0x7100a6ece0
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

// The little Moamoas of the crowd.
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

// Where the parts knocked away fall to, 10 below (0x71026109a0).
static math::Vec3 s_FallPos(0.0f, -128.5f, 0.0f);

// The middle of the arena the crowd waits around (0x71026109b0; set by the file's static
// initializer).
static math::Vec3 s_Center(17.5f, -128.5f, -4.0f);

// Gives `part` the motion `anime` of `chr`, restarting it if it changes.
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

// The same, in the crowd's work.
static inline void SetPartAnime(eki_00::MoamoaPart* part, const char* chr, const char* anime) {
    SetPartAnime(eki_00::g_Moamoa, part, chr, anime);
}

// 0x7100a6f010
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
        npc->flags |= 0x13;
        npc->mtx = math::Mtx43::Identity();
        f32 x = s_Center.get_x() + ((math::Randi(0, 0x7fff) / 32767.0f) * 20.0f - 10.0f);
        npc->pos.set_x(x);
        npc->pos.set_y(s_Center.get_y());
        f32 z = s_Center.get_z() + ((math::Randi(0, 0x7fff) / 32767.0f) * 20.0f - 10.0f);
        npc->pos.set_z(z);
        math::Vec3 pos = npc->pos;
        math::Vec3 up = math::Vec3::Zero() + math::Vec3(0.0f, 1.0f, 0.0f);
        f32 length = up.Length();
        if (std::isnan(length)) {
            length = 0.0f;
        }
        if (length * length != 0.0f) {
            math::Vec3 start(pos.get_x(), pos.get_y() + 10.0f, pos.get_z());
            CollisionSegment segment(start, start + math::Vec3(0.0f, -1000000.0f, 0.0f));
            CollisionResult result;
            if (g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
                npc->pos.set_y(result.m_Hit.m_Pos.get_y());
            }
        }
        i++;
        npc++;
        part++;
        work = g_Moamoa;
    } while (i < work->m_PartNum);
}

// Moamoa's flag while the partner's call or cancel action runs, or Mario's action flags 0xa00
// are set (with the partner of type 6).
const u16 MOAMOAWORK_FLAG_PartyBusy = 0x10;

// A random number from `min` to `max`.
static inline f32 RandRange(f32 min, f32 max) {
    std::uniform_int_distribution<s32> dist(0, 0x7fff);
    return min + (max - min) * (dist(math::g_RandomEngine) / 32767.0f);
}

// `deg` in radians.
static inline f32 DegToRad(f32 deg) { return deg * 6.2831855f / 360.0f; }

// Whether the context of `handle` is running.
static inline bool IsRunning(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_State == 1;
}

// Whether the shape is switched on, with its owner.
static inline bool IsRootOn(const collision::object::ObjRoot& root) {
    return root.m_Enabled && root.m_Active;
}

// Whether the shape is switched on, with its owner.
static inline bool IsShapeOn(const collision::hit::ShapeObj* shape) {
    return (shape->m_Owner == nullptr || IsRootOn(*shape->m_Owner)) && shape->m_Enabled && shape->m_Active;
}

// The motion `anime` ("N_WaitA1", "N_DamageA1"), as its kind's once PART_FLAG_KIND_ANIME is set.
__attribute__((always_inline)) static inline void SetPartKindAnime(eki_00::MoamoaPart* part, const char* anime) {
    const char* chr = "モアモア";
    if (part->m_Flags & eki_00::PART_FLAG_KIND_ANIME) {
        const char* kindAnime = part->m_Kind > 1 ? eki_00::s_KindAnimes[part->m_Kind].anime : anime;
        chr = eki_00::s_KindAnimes[part->m_Kind].chr;
        anime = part->m_Kind == eki_00::KIND_WAIT_B ? "N_WaitB1" : kindAnime;
    }
    SetPartAnime(part, chr, anime);
}

// Knocks `part` away.
static inline void KnockAway(eki_00::MoamoaPart* part) {
    part->m_Flags |= eki_00::PART_FLAG_DAMAGE;
    part->m_State = eki_00::PART_STATE_DAMAGE;
}

// Mario's and the partner's hits on `part`: Mario's jump, the hammer's head, the spinning hammer,
// the partner's shell, gust and bomb. `stop` tells whether the rest of the parts wait a frame. The
// gust's hit only plays its sound here and returns true; the caller blows the part away.
static inline bool CheckHits(eki_00::MoamoaPart* part, wld::fld::nannpc::MassNpc* npc, bool& stop) {
    using namespace eki_00;
    Moamoa* moamoa;
    if ((part->m_Flags & PART_FLAG_NO_HIT) == 0) {
        wld::fld::player::Player* player = wld::fld::g_Manager->m_PlayerManager->find("mario");
        wld::fld::party::Party* partner = wld::fld::party::g_Manager->m_Following;
        if (partner != nullptr) {
            f32 y = npc->pos.get_y();
            f32 py = player->m_Position.get_y();
            if (py <= y + 2.0f && !(py + player->m_HitHeight < y)) {
                // Mario jumps on it.
                f32 sx = player->m_Position.get_x() - npc->pos.get_x();
                f32 sz = player->m_Position.get_z() - npc->pos.get_z();
                if (std::sqrt(sx * sx + sz * sz) < (player->m_HitWidth + 2.0f) * 0.5f) {
                    math::Vec3 at = npc->pos;
                    if (py > y + 1.0f && (player->m_StatusFlags & 1) == 0 &&
                        player->m_SystemCtrl->riseSpeed <= 0.0f &&
                        !player->isState(wld::fld::player::STATE_HIP_ATTACK) && g_Moamoa->m_JumpCount < 2 &&
                        !IsRunning(g_Moamoa->m_JumpContext)) {
                        moamoa = g_Moamoa;
                        if (player->m_Pera->m_Type != wld::chr::PERA_ROLL && !player->isYoshiRide()) {
                            moamoa->m_StampPos = at;
                            as::ScriptHandle script = wld::fld::g_Manager->m_GmapManager->getGmap()->getScript();
                            moamoa->m_JumpContext = as::g_Manager->createNamedContext(
                                "moamoa_jump", script, "void rsh::moamoa_hit_jump()", 0, 0x8000, 2);
                            moamoa = g_Moamoa;
                        }
                        moamoa->m_JumpCount++;
                        part->m_Flags |= PART_FLAG_STOMPED;
                        part->m_State = PART_STATE_STOMPED;
                        moamoa->m_DamageCount++;
                        SetPartKindAnime(part, "N_DamageA1");
                        stop = true;
                        return false;
                    }
                }
                moamoa = g_Moamoa;
                if (!IsRunning(moamoa->m_JumpContext) && (player->m_StatusFlags & 6) == 0) {
                    moamoa->m_JumpCount = 0;
                }
                collision::object::ObjRoot* marioRoot =
                    reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape);
                // The hammer's head.
                if (IsShapeOn(marioRoot->FindShape("hammer_impact")) && (player->m_Flags->action & 2) != 0) {
                    const math::Vec3& head = player->m_SystemCtrl->hammerHeadPos;
                    f32 hx = head.get_x() - npc->pos.get_x();
                    f32 hz = head.get_z() - npc->pos.get_z();
                    if (std::sqrt(hx * hx + hz * hz) < 3.5f) {
                        KnockAway(part);
                        moamoa = g_Moamoa;
                        moamoa->m_DamageCount++;
                        moamoa->m_HitCount++;
                        SetPartKindAnime(part, "N_DamageA1");
                        stop = moamoa->m_HitCount > 9;
                        return false;
                    }
                }
                // The spinning hammer.
                if (IsShapeOn(marioRoot->FindShape("hammer_kaiten"))) {
                    f32 kx = player->m_Position.get_x() - npc->pos.get_x();
                    f32 kz = player->m_Position.get_z() - npc->pos.get_z();
                    if (std::sqrt(kx * kx + kz * kz) < 6.5f) {
                        moamoa = g_Moamoa;
                        moamoa->m_PartnerHit = true;
                        KnockAway(part);
                        moamoa->m_DamageCount++;
                        moamoa->m_HitCount++;
                        SetPartKindAnime(part, "N_DamageA1");
                        stop = false;
                        return false;
                    }
                }
                // The partner's shell.
                if (partner->m_PartyMemberType == 2) {
                    collision::object::ObjRoot* partnerRoot =
                        reinterpret_cast<collision::object::ObjRoot*>(partner->m_HitShape);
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
                            KnockAway(part);
                            moamoa = g_Moamoa;
                            moamoa->m_DamageCount++;
                            moamoa->m_HitCount++;
                            SetPartKindAnime(part, "N_DamageA1");
                            stop = true;
                            return false;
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
                        return true;
                    }
                }
                // The partner's bomb.
                if (partner->m_PartyMemberType == 3) {
                    collision::object::ObjRoot* partnerRoot =
                        reinterpret_cast<collision::object::ObjRoot*>(partner->m_HitShape);
                    if (IsShapeOn(partnerRoot->FindShape("blast_hit"))) {
                        math::Vec3 pos(npc->pos.get_x(), npc->pos.get_y(), npc->pos.get_z());
                        f32 distance = (partner->m_Position - pos).Length();
                        if (std::isnan(distance)) {
                            distance = 0.0f;
                        }
                        if (distance < 5.0f) {
                            moamoa = g_Moamoa;
                            moamoa->m_PartnerHit = true;
                            KnockAway(part);
                            moamoa->m_DamageCount++;
                            moamoa->m_HitCount++;
                            SetPartKindAnime(part, "N_DamageA1");
                            stop = false;
                            return false;
                        }
                    }
                }
            }
        }
    }
    stop = false;
    return false;
}

// The crowd's frame: the time Mario has stood still, the partner's gust, the escape once the
// parts have been hit 250 times; then each part: Mario's and the partner's hits, Mario pushed out
// of it, its step, kept within the arena; the motions, the fly-off sounds and the pad's shake.
// 0x7100a6f5a0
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
        if (party->m_PartyMemberType == 6) {
            // Either of the partner's two contexts is running.
            bool running = IsRunning(party->m_Command);
            as::Context* cancel = party->m_CancelAction.get();
            if (cancel != nullptr && cancel->m_State == 1) {
                running = true;
            }
            bool busy = (wld::fld::player::g_Manager->find("mario")->m_Flags->action & 0xa00) != 0 || running;
            moamoa = g_Moamoa;
            if (busy) {
                moamoa->m_Flags |= MOAMOAWORK_FLAG_PartyBusy;
            } else {
                moamoa->m_Flags &= ~MOAMOAWORK_FLAG_PartyBusy;
            }
        }
        moamoa->m_PartnerHit = false;
        moamoa->m_WindDir = -1.0f;
        moamoa->m_WindPower = -0.1f;
        if (party->m_PartyMemberType == 5) {
            if (IsShapeOn(reinterpret_cast<collision::object::ObjRoot*>(party->m_HitShape)->FindShape("wind_hit"))) {
                math::Vec3 pos = party->m_Position;
                collision::hit::ShapeObj* wind =
                    reinterpret_cast<collision::object::ObjRoot*>(party->m_HitShape)->FindShape("wind_hit");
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
                moamoa->m_WindPos.set_x(pos.get_x() + power * nn::util::SinEst(rad));
                moamoa->m_WindPos.set_y(0.0f);
                moamoa->m_WindPos.set_z(pos.get_z() - power * nn::util::CosEst(rad));
                math::MoveDir(moamoa->m_WindPos, -9.0f, dir);
            }
        }
    }

    // Hit 250 times: every part not stomped on leaves, and the map's escape event starts.
    moamoa = g_Moamoa;
    if (mario->canAct() && moamoa->m_DamageCount > 249) {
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
                manager->createNamedContext("eki_00", script, "void eki_00::evt_moamoa_escape()", 0, 0x8000, 2);
            as::g_Manager->executeContext(g_Moamoa->m_EscapeContext);
            moamoa = g_Moamoa;
            moamoa->m_DamageCount = 0;
        }
    }

    math::Vec3 marioPos = mario->m_Position;
    MoamoaPart* part = moamoa->m_Parts;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    moamoa->m_HitCount = 0;
    // Whether a part pushes Mario this frame.
    bool touching = false;
    if (moamoa->m_PartNum > 0) {
        bool stop = false;
        for (s32 i = 0;;) {
            moamoa = g_Moamoa;
            math::Vec3 d = npc->pos - marioPos;
            moamoa->m_MarioDir = OctantAngle(d.get_x(), d.get_z());
            d = npc->pos - marioPos;
            moamoa->m_MarioDist = std::sqrt(d.get_x() * d.get_x() + d.get_z() * d.get_z());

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
                if (CheckHits(part, npc, stop)) {
                    // The partner's gust blows the part away.
                    moamoa = g_Moamoa;
                    f32 dir = (moamoa->m_WindDir + moamoa->m_MarioDir) * 0.5f;
                    part->m_JumpTarget = math::Vec3(0.0f, 0.0f, 0.0f);
                    part->m_Flags |= PART_FLAG_BLOWN;
                    part->m_State = PART_STATE_FLY;
                    f32 speed = RandRange(0.01f, 0.02f);
                    f32 rad = DegToRad(dir);
                    part->m_JumpSpeedY = speed * nn::util::SinEst(rad);
                    part->m_JumpSpeed = RandRange(0.003f, 0.006f);
                    moamoa = g_Moamoa;
                    part->m_JumpFrame = 0.0f;
                    part->m_JumpFrames = 120.0f;
                    part->m_JumpGravity = speed * -nn::util::CosEst(rad);
                    moamoa->m_DamageCount++;
                    SetPartKindAnime(part, "N_DamageA1");
                    stop = true;
                }
            }
            // Mario is pushed out of the part, unless something else moves him.
            if ((g_Moamoa->m_Flags & MOAMOAWORK_FLAG_Active) != 0 && (part->m_Flags & PART_FLAG_NO_PUSH) == 0) {
                wld::fld::player::Player* player = wld::fld::g_Manager->m_PlayerManager->find("mario");
                math::Vec3 power = player->m_MovePowerForPaperModeGame && player->m_Pera->m_Type == wld::chr::PERA_SLIT
                                       ? math::Vec3(0.0f, 0.0f, 0.0f)
                                       : player->m_MovePower;
                math::Vec3 pos = player->m_Position;
                f32 px = pos.get_x();
                f32 py = pos.get_y();
                f32 pz = pos.get_z();
                f32 width = player->m_HitWidth;
                f32 height = player->m_HitHeight;
                if (!(math::Vec3Static::Distance(math::Vec3::Zero(), power) > 0.0f) &&
                    !IsRunning(g_Moamoa->m_JumpContext)) {
                    f32 y = npc->pos.get_y();
                    if (!(y > py + height) && (g_Moamoa->m_Flags & MOAMOAWORK_FLAG_PartyBusy) == 0) {
                        math::Vec3 from(px, y, pz);
                        f32 radius = (width + 2.0f) * 0.5f;
                        if (math::Vec3Static::Distance(from, math::Vec3(npc->pos.get_x(), y, npc->pos.get_z())) < radius) {
                            f32 lastX = part->m_LastX;
                            npc->pos.set_x(lastX);
                            f32 lastZ = part->m_LastZ;
                            npc->pos.set_z(lastZ);
                            f32 distance = math::Vec3Static::Distance(from, math::Vec3(lastX, y, lastZ));
                            if (distance < radius) {
                                f32 dir = OctantAngle(lastX - px, lastZ - pz);
                                f32 moveDir = OctantAngle(player->m_MoveVec.get_x(), player->m_MoveVec.get_z());
                                f32 near = moveDir;
                                if (std::fabs(moveDir - dir) >= 180.0f) {
                                    near = moveDir + (dir <= moveDir ? -360.0f : 360.0f);
                                }
                                f32 mx;
                                f32 mz;
                                if (std::fabs(near - dir) >= 40.0f) {
                                    f32 rad = DegToRad(dir);
                                    mx = (lastX - radius * nn::util::SinEst(rad)) - px;
                                    mz = (lastZ + radius * nn::util::CosEst(rad)) - pz;
                                } else {
                                    f32 moveSin, moveCos;
                                    nn::util::SinCosEst(&moveSin, &moveCos, DegToRad(moveDir));
                                    mx = (radius - distance) * moveSin * -1.0f;
                                    mz = (radius - distance) * moveCos;
                                }
                                math::Vec3 push = math::Vec3Static::Normalize(math::Vec3(mx, 0.0f, mz));
                                f32 step = pouch::g_PouchData->fieldTimeStep;
                                if (math::Vec3Static::Distance(math::Vec3::Zero(), push) > step * 0.2f) {
                                    push = math::Vec3Static::Normalize(push) * 0.2f * step;
                                }
                                f32 x = push.get_x();
                                f32 z = push.get_z();
                                if (std::isnan(x) || std::isnan(z)) {
                                    x = 0.0f;
                                    z = 0.0f;
                                }
                                player->m_MovePowerForPaperModeGame = false;
                                player->m_MovePower = math::Vec3(x, 0.0f, z);
                            }
                        }
                    }
                }
            }
            // The parts hop beside Mario within 5, else about.
            if ((g_Moamoa->m_Flags & MOAMOAWORK_FLAG_Active) != 0 && (part->m_Flags & PART_FLAG_NO_NEAR) == 0) {
                u16 state = g_Moamoa->m_MarioDist >= 5.0f ? PART_STATE_IDLE : PART_STATE_NEAR;
                if ((part->m_Flags & PART_FLAG_JUMP) == 0) {
                    part->m_State = state;
                } else {
                    part->m_JumpNextState = state;
                }
            }
            // One part a frame draws a number it does not use.
            if ((g_Moamoa->m_Flags & MOAMOAWORK_FLAG_Active) != 0 && (part->m_Flags & PART_FLAG_NO_DRAW) == 0 &&
                static_cast<u32>(i) == static_cast<u32>(pouch::g_PouchData->vCount) % static_cast<u32>(g_Moamoa->m_PartNum)) {
                std::uniform_int_distribution<s32>(0, 999)(math::g_RandomEngine);
            }

            switch (part->m_State) {
            case PART_STATE_IDLE:
                if (i < g_Moamoa->m_WanderNum) {
                    // A hop toward a random point within 5 of the centre.
                    f32 rad = RandRange(0.0f, 6.2831855f);
                    f32 r = RandRange(0.0f, 5.0f);
                    const math::Vec3& center = g_Moamoa->m_Center;
                    f32 tx = center.get_x() + r * nn::util::SinEst(rad);
                    f32 tz = center.get_z() - r * nn::util::CosEst(rad);
                    math::Vec3 from = npc->pos;
                    f32 dir = OctantAngle(tx - from.get_x(), tz - npc->pos.get_z());
                    f32 hop = DegToRad(dir);
                    f32 hopSin, hopCos;
                    nn::util::SinCosEst(&hopSin, &hopCos, hop);
                    f32 x = from.get_x() + hopSin * 1.5f;
                    f32 z = npc->pos.get_z() + hopCos * -1.5f;
                    f32 speed = RandRange(0.15f, 0.3f);
                    f32 gravity = RandRange(0.08f, 0.2f);
                    touching |= g_Moamoa->m_MarioDist < std::fabs(nn::util::CosEst(nn::util::DegreeToRadian(dir))) * 2.5f;
                    StartJump(x, from.get_y(), z, speed, gravity, npc, part, part->m_State, true);
                    part->m_Flags |= PART_FLAG_HOP;
                } else {
                    // A small hop toward the centre, or anywhere once near it.
                    const math::Vec3& center = g_Moamoa->m_Center;
                    f32 cx = center.get_x() - npc->pos.get_x();
                    f32 cz = center.get_z() - npc->pos.get_z();
                    f32 distance = std::sqrt(cx * cx + cz * cz);
                    f32 dir = OctantAngle(g_Moamoa->m_Center.get_x() - npc->pos.get_x(),
                                            g_Moamoa->m_Center.get_z() - npc->pos.get_z());
                    if (distance < intplGetValue(math::MOVE_TYPE_LINEAR, 10.0f, 5.0f,
                                                 static_cast<f32>(g_Moamoa->m_DamageCount), 250.0f)) {
                        dir = RandRange(0.0f, 360.0f);
                    }
                    f32 rad = DegToRad(dir);
                    f32 y = npc->pos.get_y();
                    f32 x = npc->pos.get_x() + nn::util::SinEst(rad) * 0.5f;
                    f32 z = npc->pos.get_z() + nn::util::CosEst(rad) * -0.5f;
                    f32 speed = RandRange(0.03f, 0.05f);
                    f32 gravity = RandRange(0.05f, 0.08f);
                    StartJump(x, y, z, speed, gravity, npc, part, part->m_State, true);
                    part->m_Flags &= ~PART_FLAG_HOP;
                }
                break;
            case PART_STATE_NEAR: {
                f32 rad = DegToRad(g_Moamoa->m_MarioDir + RandRange(-45.0f, 45.0f));
                f32 y = npc->pos.get_y();
                s32 next = g_Moamoa->m_MarioDist >= 10.0f ? PART_STATE_IDLE : part->m_State;
                touching |= g_Moamoa->m_MarioDist < 4.0f;
                f32 x = npc->pos.get_x() + nn::util::SinEst(rad) * 1.5f;
                f32 z = npc->pos.get_z() + nn::util::CosEst(rad) * -1.5f;
                StartJump(x, y, z, 0.1f, 0.04f, npc, part, next, true);
                break;
            }
            case PART_STATE_AWAY: {
                f32 rad = DegToRad(g_Moamoa->m_MarioDir + RandRange(-45.0f, 45.0f) + 180.0f);
                f32 y = npc->pos.get_y();
                f32 z = npc->pos.get_z();
                s32 next = g_Moamoa->m_MarioDist >= 10.0f ? PART_STATE_IDLE : part->m_State;
                f32 x = npc->pos.get_x() + nn::util::SinEst(rad) * 3.0f;
                StartJump(x, y, z, 0.2f, 0.08f, npc, part, next, false);
                break;
            }
            case PART_STATE_JUMP: {
                f32 frame = part->m_JumpFrame;
                f32 t = frame / part->m_JumpFrames;
                npc->pos.set_z((1.0f - t) * part->m_JumpStart.get_z() + t * part->m_JumpTarget.get_z());
                npc->pos.set_x((1.0f - t) * part->m_JumpStart.get_x() + t * part->m_JumpTarget.get_x());
                npc->pos.set_y(part->m_JumpStart.get_y() + frame * part->m_JumpSpeedY +
                               frame * frame * part->m_JumpGravity * -0.5f);
                part->m_JumpFrame += pouch::g_PouchData->fieldTimeStep * 0.8f;
                if (part->m_JumpFrames < part->m_JumpFrame) {
                    npc->pos = part->m_JumpTarget;
                    part->m_Flags &= ~PART_FLAG_JUMP;
                    npc->flags &= ~0x10u;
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
                    npc->flags &= ~2u;
                    npc->mtx = rot * npc->mtx;
                    part->m_StateTimer += pouch::g_PouchData->fieldTimeStep;
                    break;
                } else {
                    npc->flags |= 2;
                    const math::Vec3& center = g_Moamoa->m_Center;
                    f32 cx = center.get_x() - npc->pos.get_x();
                    f32 cz = center.get_z() - npc->pos.get_z();
                    f32 distance = std::sqrt(cx * cx + cz * cz);
                    part->m_State++;
                    part->m_StateTimer = static_cast<s32>((10.0f - distance) * 0.5f);
                    SetPartKindAnime(part, "N_WaitA1");
                }
                break;
            case PART_STATE_WAIT:
                part->m_StateTimer -= pouch::g_PouchData->fieldTimeStep;
                if (part->m_StateTimer < 0.0f) {
                    part->m_State++;
                }
                break;
            case PART_STATE_GO: {
                const math::Vec3& center = g_Moamoa->m_Center;
                f32 cx = center.get_x() - npc->pos.get_x();
                f32 cz = center.get_z() - npc->pos.get_z();
                if (std::sqrt(cx * cx + cz * cz) < 30.0f) {
                    f32 dir = OctantAngle(npc->pos.get_x() - g_Moamoa->m_Center.get_x(),
                                            npc->pos.get_z() - g_Moamoa->m_Center.get_z());
                    f32 rad = DegToRad(dir + RandRange(-45.0f, 45.0f));
                    f32 x = npc->pos.get_x();
                    StartJump(x + nn::util::SinEst(rad) * 1.5f, s_Center.get_y(),
                              npc->pos.get_z() + nn::util::CosEst(rad) * -1.5f, 0.3f, 0.1f, npc, part, part->m_State,
                              x < g_Moamoa->m_Center.get_x());
                    break;
                }
                part->m_State = PART_STATE_GONE;
                break;
            }
            case PART_STATE_STOMPED:
            case PART_STATE_STOMPED + 1:
            case PART_STATE_STOMPED + 2: {
                math::Vec3 from = marioPos;
                if ((part->m_Flags & PART_FLAG_HOP) != 0) {
                    from = g_Moamoa->m_Center;
                }
                f32 dir = OctantAngle(npc->pos.get_x() - from.get_x(), npc->pos.get_z() - from.get_z());
                f32 rad = DegToRad(dir + RandRange(-45.0f, 45.0f));
                f32 y = npc->pos.get_y();
                s32 next = part->m_State + 1;
                f32 x = npc->pos.get_x() + nn::util::SinEst(rad) * 1.5f;
                f32 z = npc->pos.get_z() + nn::util::CosEst(rad) * -1.5f;
                StartJump(x, y, z, 0.1f, 0.1f, npc, part, next, true);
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
                f32 rad = DegToRad(RandRange(135.0f, 225.0f));
                f32 dist = RandRange(30.0f, 50.0f);
                f32 x = npc->pos.get_x() + dist * nn::util::SinEst(rad);
                f32 z = npc->pos.get_z() - dist * nn::util::CosEst(rad);
                f32 speed = RandRange(0.5f, 0.6f);
                f32 gravity = RandRange(0.02f, 0.03f);
                StartJump(x, s_FallPos.get_y() - 10.0f, z, speed, gravity, npc, part, PART_STATE_RETURN, false);
                break;
            }
            case PART_STATE_FLY:
                part->m_JumpFrame += pouch::g_PouchData->fieldTimeStep;
                if (part->m_JumpFrame < part->m_JumpFrames) {
                    part->m_JumpTarget.set_x(part->m_JumpTarget.get_x() +
                                             part->m_JumpSpeedY * pouch::g_PouchData->fieldTimeStep);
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
            case PART_STATE_RETURN:
                // Back at the centre while parts are left to come back, until the escape.
                if (g_Moamoa->m_DamageCount < 250) {
                    Moamoa* work = g_Moamoa;
                    if (work->m_ReturnNum < 1) {
                        part->m_State = PART_STATE_GONE;
                        if (i < work->m_WanderNum) {
                            work->m_WanderNum++;
                        }
                    } else {
                        npc->mtx = math::Mtx43::Identity();
                        npc->pos = g_Moamoa->m_Center;
                        npc->scale = math::Vec3(1.0f, 1.0f, 1.0f);
                        part->m_Flags = 0;
                        part->m_State = PART_STATE_IDLE;
                        part->m_StateTimer = 0.0f;
                        g_Moamoa->m_ReturnNum--;
                    }
                    break;
                }
                part->m_State = PART_STATE_GONE;
                break;
            case PART_STATE_GONE:
                part->m_Flags |= PART_FLAG_END;
                npc->flags = (npc->flags & ~1u) | 4;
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
            i++;
            part++;
            npc++;
            if (i >= g_Moamoa->m_PartNum) {
                break;
            }
        }

        // The motions that changed: their first pose, or a random one of the waiting ones.
        moamoa = g_Moamoa;
        if (moamoa->m_PartNum > 0) {
            MoamoaPart* part = moamoa->m_Parts;
            wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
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
                if (part->m_Anime == 0) {
                    npc->texId = std::uniform_int_distribution<s32>(anime.first, anime.first + anime.count - 1)(
                        math::g_RandomEngine);
                } else {
                    npc->texId = anime.first + static_cast<s32>(t * static_cast<f32>(anime.count - 1));
                }
                moamoa = g_Moamoa;
            }
        }
    }

    if (moamoa->m_HitCount > 0) {
        collision::object::ObjRoot* marioRoot = reinterpret_cast<collision::object::ObjRoot*>(mario->m_HitShape);
        if (IsShapeOn(marioRoot->FindShape("hammer_impact")) && (mario->m_Flags->action & 2) != 0) {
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

static void ExtEntry() {
    wld::fld::nannpc::SetupWithCount(200, s_Entries, eki_00::initMoamoa, eki_00::updateMoamoa, nullptr);
    as::Context::current()->done();
}

static void SetMoamoaFlag(bool f, u32 flag) {
    if (f) {
        eki_00::g_Moamoa->m_Flags |= flag;
    } else {
        eki_00::g_Moamoa->m_Flags &= ~flag;
    }
    as::Context::current()->done();
}

static void SetMoamoaDisp(bool f) {
    wld::fld::nannpc::GetMassWork().disp = f;
    as::Context::current()->done();
}

static void MoamoaExit() {
    wld::fld::nannpc::ReleaseWithCount();
    as::Context::current()->done();
}

// Waits until every part has finished.
static void MoamoaEndWait() {
    eki_00::Moamoa* moamoa = eki_00::g_Moamoa;
    eki_00::MoamoaPart* part = moamoa->m_Parts;
    for (s32 i = 0; i < moamoa->m_PartNum; i++, part++) {
        if (!(part->m_Flags & 0x20)) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

static math::Vec3 MoamoaGetStampPos() {
    as::Context::current()->done();
    return eki_00::g_Moamoa->m_StampPos;
}


// The script API of namespace `eki_00`.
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
