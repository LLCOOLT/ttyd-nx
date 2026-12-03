// The script namespace `eki_00`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/angle.h"
#include "math/matrix.h"
#include "math/random.h"
#include "math/vector.h"
#include "script/game.h"
#include <cmath>
#include <cstring>

#include "global/c_model_wii_u.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

const s32 MOAMOAWORK_FLAG_Active = 1;  // 0x7100d50750
const s32 MOAMOAWORK_FLAG_Offscreen = 2;  // 0x7100d50754
const s32 MOAMOAWORK_FLAG_NoHitCheck = 4;  // 0x7100d50758
const s32 MOAMOAWORK_FLAG_Fusion = 8;  // 0x7100d5075c

namespace eki_00 {

// Moamoa (the boss). Only what the natives use is mapped.
// One of Moamoa's parts, a little Moamoa of the crowd (0x80 bytes).
struct MoamoaPart {
    u16 m_Flags;  // 0x00: PART_FLAG_*; bit 5 once the part has finished (MoamoaEndWait)
    u16 m_State;  // 0x02: PART_STATE_*
    u8 pad_4[0x10 - 0x4];
    math::Vec3 m_JumpStart;   // 0x10: where the jump started
    math::Vec3 m_JumpTarget;  // 0x20: where it lands
    f32 m_JumpSpeedY;         // 0x30: the first upward speed
    s32 m_JumpFrame;          // 0x34: frames of the jump so far
    f32 m_JumpFrames;         // 0x38: frames the jump takes
    f32 m_JumpSpeed;          // 0x3c: the speed along the ground
    f32 m_JumpGravity;        // 0x40
    u16 m_JumpNextState;      // 0x44: the state after the landing
    u8 pad_46[0x60 - 0x46];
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
const u16 PART_FLAG_JUMP = 0x2;
const u16 PART_FLAG_DAMAGE = 0xc;
// A part in any of these states is not hit by the shell.
const u16 PART_FLAG_NO_HIT = 0x154;
// The part uses its kind's motions (m_Kind).
const u16 PART_FLAG_KIND_ANIME = 0x800;
// The states.
const u16 PART_STATE_JUMP = 3;
const u16 PART_STATE_DAMAGE = 0x2f;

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
    // FIXME: set to 60 and 100 by initMoamoa; their use is not traced (names invented).
    s32 m_Interval;        // 0x08
    s32 m_Duration;        // 0x0c
    MoamoaPart* m_Parts;   // 0x10
    u8 pad_18[0x20 - 0x18];
    math::Vec3 m_Center;   // 0x20: s_Center moved 1 along z
    math::Vec3 m_StampPos;  // 0x30: where the stamp is
    u16 m_DamageCount;      // 0x40: parts the shell has hit in all
    s16 m_HoldTime;         // 0x42: frames Mario has been in his state 2, up to 1000
    u8 pad_44[0x64 - 0x44];
    s32 m_AnimeNum;           // 0x64
    // FIXME: mapped as 48 before; updateMoamoa uses the words from 0x668 on, so at most 32.
    MoamoaAnime m_Animes[32];  // 0x68
    u8 pad_668[0x68c - 0x668];
    // The partner's gust (Flurrie's wind, its "wind_hit" shape) this frame.
    f32 m_WindDir;          // 0x68c: 90 or 270; -1 for none
    f32 m_WindPower;        // 0x690: -0.1 for none
    u8 pad_694[0x6a0 - 0x694];
    math::Vec3 m_WindPos;   // 0x6a0: where it blows
    u8 pad_6b0[0x9b0 - 0x6b0];
    bool m_WindHit;         // 0x9b0
    u8 pad_9b1[0x9b4 - 0x9b1];
    s32 m_HitCount;         // 0x9b4: parts the shell hit this frame
};

// The motion pairs of the part kinds (0x7100f02be8): the character and the damage motion.
struct KindAnime {
    const char* chr;
    const char* anime;
};
extern const KindAnime s_KindAnimes[];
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
void PlayFlyOffSe(const math::Vec3& pos);

// Starts the jump of `part` (shown by `npc`) to (x, y, z) at `speed` with `gravity`; with
// `toGround` the landing is moved onto the map below it. `nextState` follows the landing
// (0x7100a73770).
void StartJump(f32 x, f32 y, f32 z, f32 speed, f32 gravity, wld::fld::nannpc::MassNpc* npc, MoamoaPart* part,
               u16 nextState, bool toGround);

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
void PlayFlyOffSe(const math::Vec3& pos) {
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
void StartJump(f32 x, f32 y, f32 z, f32 speed, f32 gravity, wld::fld::nannpc::MassNpc* npc, MoamoaPart* part,
               u16 nextState, bool toGround) {
    wld::fld::g_Manager->m_GmapManager->getGmap();
    if (toGround) {
        math::Vec3 up = math::Vec3::Zero() + math::Vec3(0.0f, 1.0f, 0.0f);
        f32 length = up.Length();
        if (length * length != 0.0f) {
            CollisionResult result;
            CollisionSegment segment(math::Vec3(x, y + 5.0f, z), math::Vec3(x + 0.0f, y + 5.0f - 1000000.0f, z + 0.0f));
            if (g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
                f32 dy = y - result.m_Pos.get_y();
                y = result.m_Pos.get_y();
                if (std::fabs(dy) > 3.0f) {
                    gravity += 0.01f;
                    speed -= 0.01f;
                }
            }
        }
    }
    part->m_JumpSpeed = speed;
    part->m_JumpGravity = gravity;
    part->m_JumpStart = npc->pos;
    part->m_JumpTarget = math::Vec3(x, y, z);

    f32 dx = x - npc->pos.get_x();
    f32 dz = z - npc->pos.get_z();
    f32 distance = std::sqrt(dx * dx + dz * dz);
    f32 angle = math::AngleABf(npc->pos.get_x(), npc->pos.get_z(), part->m_JumpTarget.get_x(),
                               part->m_JumpTarget.get_z());

    part->m_State = PART_STATE_JUMP;
    part->m_JumpFrame = 0;
    part->m_JumpNextState = nextState;
    part->m_JumpFrames = distance / part->m_JumpSpeed;
    part->m_JumpSpeedY = (y - npc->pos.get_y()) / part->m_JumpFrames +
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
    eki_00::Moamoa* moamoa = eki_00::g_Moamoa;
    math::Vec3 shell = wld::fld::party::g_Manager->m_Following->m_Position;
    moamoa->m_HitCount = 0;
    if (moamoa->m_PartNum <= 0) {
        return;
    }
    eki_00::MoamoaPart* part = moamoa->m_Parts;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table;
    for (s32 i = 0;; i++, part++, npc++) {
        if ((moamoa->m_Flags & (MOAMOAWORK_FLAG_Active | MOAMOAWORK_FLAG_NoHitCheck)) == MOAMOAWORK_FLAG_Active &&
            (part->m_Flags & eki_00::PART_FLAG_NO_HIT) == 0) {
            math::Vec3 d = shell - npc->pos;
            f32 distance = d.Length();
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
                    chr = eki_00::s_KindAnimes[kind].chr;
                    anime = kind == eki_00::KIND_WAIT_B ? "N_WaitB1"
                                                         : (kind > 1 ? eki_00::s_KindAnimes[kind].anime : "N_DamageA1");
                }
                s32 index = eki_00::FindAnime(moamoa, chr, anime);
                if (index != -1 && part->m_Anime != index) {
                    part->m_Anime = index;
                    part->m_AnimeChanged = true;
                    part->m_AnimeStartTime = pouch::g_PouchData->fieldTime;
                }
            }
        }
        if (i + 1 >= moamoa->m_PartNum) {
            if (moamoa->m_HitCount < 1) {
                return;
            }
            break;
        }
        if (moamoa->m_HitCount >= 5) {
            break;
        }
    }
    eki_00::PlayFlyOffSe(shell);
}

// The little Moamoas of the crowd.
static const wld::fld::nannpc::Entry s_Entries[] = {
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

// The middle of the arena the crowd waits around (0x71026109b0; set by the file's static
// initializer).
static math::Vec3 s_Center(17.5f, -128.5f, -4.0f);

// 0x7100a6f010
void eki_00::initMoamoa() {
    wld::fld::g_Manager->m_GmapManager->getGmap();
    Moamoa* moamoa = static_cast<Moamoa*>(g_ScriptAllocator.Allocate(sizeof(Moamoa), 0x20));
    g_Moamoa = moamoa;
    std::memset(moamoa, 0, sizeof(Moamoa));
    moamoa->m_Center = s_Center + math::Vec3(0.0f, 0.0f, 1.0f);
    moamoa->m_PartNum = wld::fld::nannpc::GetMassWork().num;
    moamoa->m_Interval = 60;
    moamoa->m_Duration = 100;
    void* parts = g_ScriptAllocator.Allocate(moamoa->m_PartNum * sizeof(MoamoaPart), 0x20);
    Moamoa* moamoa2 = g_Moamoa;
    moamoa2->m_Parts = static_cast<MoamoaPart*>(parts);
    std::memset(moamoa2->m_Parts, 0, moamoa2->m_PartNum * sizeof(MoamoaPart));

    // The motion table: one motion for each run of entries with the same character and motion.
    moamoa2->m_AnimeNum = -1;
    char chr[0x10];
    chr[0] = '\0';
    char anime[0x10];
    anime[0] = '\0';
    s32 first = 0;
    s32 i = 0;
    for (const wld::fld::nannpc::Entry* entry = s_Entries; entry->chr != nullptr; entry++, i++) {
        if (std::strcmp(entry->chr, chr) != 0) {
            std::strcpy(chr, entry->chr);
            anime[0] = '\0';
        }
        if (std::strcmp(entry->anime, anime) != 0) {
            first = i;
            std::strcpy(anime, entry->anime);
            moamoa2->m_AnimeNum++;
        }
        MoamoaAnime& motion = moamoa2->m_Animes[moamoa2->m_AnimeNum];
        std::strcpy(motion.chr, chr);
        std::strcpy(motion.anime, anime);
        motion.first = first;
        motion.count = i + 1 - first;
        motion.frame = entry->frame;
        motion.loop = true;
        motion.loop = anime[0] != 'J';
    }
    moamoa2->m_AnimeNum++;

    // Each part waits at a random place within 10 of the centre, on the floor below it.
    if (moamoa2->m_PartNum <= 0) {
        return;
    }
    MoamoaPart* part = moamoa2->m_Parts;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table;
    i = 0;
    do {
        part->m_Flags = 0;
        part->m_State = 0;
        part->m_AnimeChanged = true;
        s32 index = FindAnime(moamoa2, "モアモア", "N_WaitA1");
        if (index != -1 && part->m_Anime != index) {
            part->m_Anime = index;
            part->m_AnimeChanged = true;
            part->m_AnimeStartTime = pouch::g_PouchData->fieldTime;
        }
        npc->flags |= 0x13;
        static const math::Mtx43 s_Identity = math::Mtx43::Identity();
        npc->mtx = s_Identity;
        f32 x = s_Center.get_x() + ((math::Randi(0, 0x7fff) / 32767.0f) * 20.0f - 10.0f);
        npc->pos.set_x(x);
        npc->pos.set_y(s_Center.get_y());
        f32 z = s_Center.get_z() + ((math::Randi(0, 0x7fff) / 32767.0f) * 20.0f - 10.0f);
        npc->pos.set_z(z);
        static const math::Vec3 s_Origin = math::Vec3::Zero();
        math::Vec3 up = s_Origin + math::Vec3(0.0f, 1.0f, 0.0f);
        f32 length = up.Length();
        if (std::isnan(length)) {
            length = 0.0f;
        }
        if (length * length != 0.0f) {
            CollisionResult result;
            math::Vec3 pos = npc->pos;
            math::Vec3 start(pos.get_x(), pos.get_y() + 10.0f, pos.get_z());
            CollisionSegment segment(start, start + math::Vec3(0.0f, -1000000.0f, 0.0f));
            if (g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
                npc->pos.set_y(result.m_Pos.get_y());
            }
        }
        i++;
        part++;
        npc++;
    } while (i < g_Moamoa->m_PartNum);
}

// Moamoa's flag while the partner's call or cancel action runs, or Mario's action flags 0xa00
// are set (with the partner of type 6).
const u16 MOAMOAWORK_FLAG_PartyBusy = 0x10;

// Whether `handle`'s context exists and is in its state 1.
static inline bool IsContextState1(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_State == 1;
}

// 0x7100a6f5a0
void eki_00::updateMoamoa() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    wld::fld::party::Party* party = wld::fld::party::g_Manager->m_Following;
    mario->m_MovePowerForPaperModeGame = false;
    // How long Mario has been in his state 2.
    wld::base::State<wld::fld::player::Player>* state = mario->m_StateManager->m_Current;
    if (state == nullptr || state->m_Id != 2) {
        g_Moamoa->m_HoldTime = 0;
    } else {
        s16 time = g_Moamoa->m_HoldTime + static_cast<s16>(pouch::g_PouchData->fieldTimeStep);
        g_Moamoa->m_HoldTime = time > 999 ? 1000 : time;
    }
    if (party != nullptr) {
        if (party->m_PartyMemberType == 6) {
            bool busy = IsContextState1(party->m_Command) || IsContextState1(party->m_CancelAction);
            wld::fld::player::Player* player = wld::fld::g_Manager->m_PlayerManager->find("mario");
            busy = busy || (player->m_Flags->action & 0xa00) != 0;
            g_Moamoa->m_Flags = (g_Moamoa->m_Flags & ~MOAMOAWORK_FLAG_PartyBusy) | (busy ? MOAMOAWORK_FLAG_PartyBusy : 0);
        }
        g_Moamoa->m_WindHit = false;
        g_Moamoa->m_WindDir = -1.0f;
        g_Moamoa->m_WindPower = -0.1f;
        // TODO: 0x7100a6f6f4-0x7100a6f9ac: the partner of type 5 with its "wind_hit" shape out
        // blows: m_WindDir is 270 or 90 by the partner's facing, m_WindPower 0.2 to 1 by the
        // gust's charge (its 0x78 over 0x74, up to its 0x80), and m_WindPos the shape's position
        // moved by the power along the direction; 0x7100286dd0 then turns it by -9 degrees.
    }
    // TODO: the rest of 0x7100a6f5a0 (16.8 KB from 0x7100a6f9ac): when Mario can act and has
    // been in state 2 for 250 frames the parts gather; then each part's state machine (the
    // waits, the jumps of StartJump, the fusion into the big Moamoa, the damage and the flights
    // off from the shell and the wind), its motion from m_Animes and its pose in the mass table.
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
