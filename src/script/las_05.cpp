// The script namespace `las_05`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "fake.h"
#include "math/vector.h"
#include "script/ext_pose.h"
#include "script/game.h"
#include "snd/snd.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "math/angle.h"
#include "math/matrix.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "wld/angle.h"
#include "wld/fld/manager.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/hammer.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/move_level.h"
#include "wld/fld/player/player.h"
#include "wld/system.h"

#include <cmath>
#include <cstring>
#include <string_view>

// Kept (possibly original): hidden visibility. The functions and variables of this file that are not
// static.
#define HIDDEN __attribute__((visibility("hidden")))

namespace las_05 {

/** The state of the fight with the crowd of Dry Bones (the game's "senkaron"). */
struct Senkaron {
    bool m_AttackStart;  // senkaronAttackStart
    bool m_ToEscape;     // senkaronToEscape
    bool m_MesPushing;   // senkaronFlagOnMesPushing, senkaronFlagOffMesPushing
    u8 pad_3[0x4 - 0x3];
    u32 m_Frame;      // 0x04: the crowd's frames (updateSenkaron spreads its work over 20)
    u32 m_PushFlags;  // KARON_PUSH_*, found anew each frame
    bool m_JabaraJump;
    u8 pad_d[0x10 - 0xd];
    u32 reserved_10;     // 0x10: cleared by initSenkaron and never read
};
static_assert(sizeof(Senkaron) == 0x14, "Senkaron layout");

/** The state of one Dry Bones of the crowd (0x1c bytes). */
struct Karon {
    s8 m_State;        // 0x00: KARON_STATE_*
    u8 pad_1[0x4 - 0x1];
    s32 m_Cell;        // 0x04: its 4x4 square of the base (29 a row), for the crowding test
    f32 m_Wait;        // 0x08: frames before it starts, 1 to 200
    f32 m_VelX;        // 0x0c
    f32 m_Gravity;     // 0x10: the fall speed, -0.3 at first
    f32 m_VelZ;        // 0x14
    u32 m_Flags;       // 0x18: KARON_FLAG_*
};
const s8 KARON_STATE_DROP = 0;     // waiting, then dropping onto the base
const s8 KARON_STATE_CHASE = 1;    // walking after Mario
const s8 KARON_STATE_FLY = 'a';    // knocked flying
const s8 KARON_STATE_LEAVE = 'b';  // running off
const s8 KARON_STATE_GONE = 'c';
// Senkaron::m_PushFlags: how the Dry Bones close to Mario stand. x 54 is the middle of the base.
const u32 KARON_PUSH_RIGHT = 1;       // one right of the middle touches Mario
const u32 KARON_PUSH_LEFT = 2;        // one left of the middle touches him
const u32 KARON_PUSH_MARIO_STOP = 4;  // one is near while a script holds Mario still
// Karon::m_Flags
const u32 KARON_FLAG_BACKWARD = 1;  // faces away from where it walks
const u32 KARON_FLAG_CROWDED = 2;   // another Dry Bones of its square is nearer Mario
static_assert(sizeof(Karon) == 0x1c, "Karon layout");

// The Dry Bones' states, one for each NPC of the crowd (at most 1000).
HIDDEN Karon* g_Karons = nullptr;

HIDDEN Senkaron* g_Senkaron = nullptr;

// Where the hammer last hit the crowd, how many have got into the base and how many the hammer hit.
HIDDEN f32 g_HammerHitZ = 0;
HIDDEN f32 g_HammerHitX = 0;
HIDDEN f32 g_HammerHitY = 0;
HIDDEN s32 g_IntoBasePoint = 0;
HIDDEN s32 g_HammerHitCnt = 0;

/** The crowd's set-up and update. */
void initSenkaron();
void updateSenkaron();

/**
 * The sound of a Dry Bones the hammer sends flying at `pos`, louder the more it has hit (called by
 * updateSenkaron).
 */
HIDDEN void PlayFlyOffSe(math::Vec3 pos);

/** Two steps of the update. */
HIDDEN void CheckCrowded(s32 first, s32 end);
HIDDEN void PushMario(wld::fld::player::Player* mario);

}  // namespace las_05

/** The Dry Bones of the fight. */
static const wld::fld::nannpc::Entry s_Entries[] = {
    {"カロン", "N_RunA1", 0.0f},
    {"カロン", "N_RunA1", 2.0f},
    {"カロン", "N_RunA1", 4.0f},
    {"カロン", "N_RunA1", 6.0f},
    {"カロン", "N_RunA1", 8.0f},
    {"カロン", "N_RunA1", 10.0f},
    {"カロン", "N_RunA1", 12.0f},
    {"カロン", "N_RunA1", 14.0f},
    {"カロン", "N_RunA1", 16.0f},
    {"カロン", "N_RunA1", 18.0f},
    {"カロン", "N_RunA1", 20.0f},
    {"カロン", "N_RunA1", 22.0f},
    {"カロン", "N_DamageA1", 0.0f},
    {nullptr, nullptr, 0.0f},
};

/** The sound of the Dry Bones flying off at `pos`; it changes with the number of hammer hits so far. */
void las_05::PlayFlyOffSe(math::Vec3 pos) {
    if (las_05::g_HammerHitCnt < 2) {
        snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_1", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (las_05::g_HammerHitCnt < 3) {
        snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_2", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (las_05::g_HammerHitCnt < 5) {
        snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_3", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (las_05::g_HammerHitCnt < 8) {
        snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_4", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (las_05::g_HammerHitCnt < 11) {
        snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_5", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    } else {
        snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_6", snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()),
                         snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

/** A random number from 0 to 1 in steps of 1/32767. */
static inline f32 RandUnit() {
    return static_cast<f32>(math::Randi(0x7fff)) / 32767.0f;
}

/** Sets up the crowd of Dry Bones and the work of their fight. */
void las_05::initSenkaron() {
    wld::fld::nannpc::MassWork& work = wld::fld::nannpc::GetMassWork();
    wld::fld::nannpc::MassNpc* npc = work.table.get();
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    g_Senkaron = static_cast<Senkaron*>(g_ScriptAllocator.Allocate(sizeof(Senkaron), 0x20));
    g_Karons = static_cast<Karon*>(g_ScriptAllocator.Allocate(sizeof(Karon) * 1000, 0x20));
    for (s32 i = wld::fld::nannpc::GetMassWork().num; i > 0; i--, npc++) {
        u32 index = i - 1;
        npc->flags = EXTPOSE_FLAG_DispOn | EXTPOSE_FLAG_Pera;
        npc->dir = RandUnit() * 360.0f + 0.0f;
        // FAKE: the constant is named directly, so that it is reached the way the game reaches it.
        static const math::Mtx43 s_Identity =
            reinterpret_cast<const math::Mtx43&>(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        npc->mtx = s_Identity;
        // Scattered over the base, facing Mario.
        npc->pos.set_x(RandUnit() * 114.0f - 3.0f);
        npc->pos.set_y(25.0f);
        npc->pos.set_z(RandUnit() * 56.0f - 27.0f);
        npc->dir = npc->pos.get_x() < mario->m_Position.get_x() ? 270.0f : 90.0f;
        g_Karons[index].m_State = KARON_STATE_DROP;
        f32 wait = RandUnit() * 199.0f + 1.0f;
        Karon& karon = g_Karons[index];
        karon.m_Gravity = -0.3f;
        karon.m_Wait = wait;
    }
    Senkaron* senkaron = g_Senkaron;
    senkaron->m_Frame = 0;
    senkaron->m_AttackStart = false;
    senkaron->m_ToEscape = false;
    senkaron->reserved_10 = 0;
}

/** Whether the collision object is switched on. */
static inline bool IsRootOn(const collision::object::ObjRoot& root) {
    return root.m_Enabled && root.m_Active;
}

/** Whether the shape is switched on, with its owner. */
static inline bool IsShapeOn(const collision::hit::ShapeObj* shape) {
    return (shape->m_Owner == nullptr || IsRootOn(*shape->m_Owner)) && shape->m_Enabled && shape->m_Active;
}

/** Whether Mario's or a partner's hit shape `name` is switched on. */
static inline bool IsChrShape(wld::chr::Chr* chr, std::string_view name) {
    return IsShapeOn(chr->m_HitShape->FindShape(name));
}

/**
 * The ends of the groups whose squares are worked out one a frame, indexed by the frame modulo 20. A group
 * starts one after the end before it, so the Dry Bones at each end but the last is in none.
 */
static const s32 s_GroupEnds[20] = {25, 52, 79, 107, 136, 166, 197, 229, 263, 298,
                                    335, 374, 416, 461, 510, 565, 628, 703, 806, 1000};

// Whether the first hammer hit of the frame has sounded.
static bool s_HitSounded;

/** The length of `v` on the XZ plane. */
static inline f32 XZLength(const math::Vec3& v) {
    return std::sqrt(v.get_x() * v.get_x() + v.get_z() * v.get_z());
}

/** A random number from `min` to `max` in steps of 1/32767 of the range. */
static inline f32 RandRange(f32 min, f32 max) {
    return min + (max - min) * RandUnit();
}

/**
 * The Dry Bones `first` to `end`: each one's square, then of two chasing Dry Bones of one square the one
 * farther from Mario is crowded out (the first, when they are about as far).
 */
void las_05::CheckCrowded(s32 first, s32 end) {
    Karon* karon = &g_Karons[first];
    wld::fld::nannpc::MassNpc* npc = &wld::fld::nannpc::GetMassWork().table.get()[first];
    for (s32 i = first; i < end; i++, npc++, karon++) {
        karon->m_Flags &= ~KARON_FLAG_CROWDED;
        f32 x = npc->pos.get_x() + 3.0f;
        f32 z = npc->pos.get_z() + 27.0f;
        x *= 0.25f;
        z *= 0.25f;
        karon->m_Cell = static_cast<s32>(z) * 29 + static_cast<s32>(x);
    }
    if (first >= end) {
        return;
    }
    wld::fld::nannpc::MassNpc* a = &wld::fld::nannpc::GetMassWork().table.get()[first];
    for (s32 i = first; i < end; i++, a++) {
        wld::fld::player::Player* target = wld::fld::g_Manager->m_PlayerManager->find("mario");
        s64 next = i + 1;
        if (g_Karons[i].m_State != KARON_STATE_CHASE) {
            continue;
        }
        wld::fld::nannpc::MassNpc* b = a + 1;
        s32 num = wld::fld::nannpc::GetMassWork().num;
        for (s64 j = next; static_cast<s32>(j) != num; j++, b++) {
            if (g_Karons[j].m_State != KARON_STATE_CHASE || g_Karons[j].m_Cell != g_Karons[i].m_Cell) {
                continue;
            }
            f32 ax = a->pos.get_x() - target->m_Position.get_x();
            f32 az = a->pos.get_z() - target->m_Position.get_z();
            f32 bx = b->pos.get_x() - target->m_Position.get_x();
            f32 bz = b->pos.get_z() - target->m_Position.get_z();
            if (ax * ax + az * az > bx * bx + bz * bz) {
                if (std::fabs(std::fabs(a->pos.get_x() - b->pos.get_x()) -
                              std::fabs(a->pos.get_z() - b->pos.get_z())) < 2.0f) {
                    g_Karons[i].m_Flags |= KARON_FLAG_CROWDED;
                }
            } else {
                g_Karons[j].m_Flags |= KARON_FLAG_CROWDED;
            }
        }
    }
}

/** Whether `pos` is in the gust of Flurrie, at the height of 1. */
static inline bool IsInCloudWind(const math::Vec3& pos) {
    math::Vec3 at = pos.XZ();
    at.set_y(1.0f);
    return wld::fld::party::g_Manager->isInCloudWind(at);
}

/** How far Flurrie's gust reaches at `pos`: the more, the straighter it lies before Mario; 0 outside it. */
static inline f32 GetWindDist(const math::Vec3& pos) {
    f32 dist = 0.0f;
    wld::fld::player::Player* mario = wld::fld::player::GetMario();
    if (mario != nullptr && IsInCloudWind(pos)) {
        f32 deg = math::CorrectDeg(
            wld::AngleABf(mario->m_Position.get_x(), mario->m_Position.get_z(), pos.get_x(), pos.get_z()) -
            mario->m_Direction.m_Angle);
        dist = std::fabs(wld::CosRad(deg * 3.1415927f / 180.0f)) * 100.0f;
    }
    return dist;
}

/**
 * Whether Mario's hammer (its impact or its spin) or his partner (Koops's shell, Flurrie's wind, Bobbery's
 * blast) hits the Dry Bones `npc`; `push` is how the partner sends it sideways. Without a partner the hammer
 * does not hit either.
 */
static inline bool IsHit(const wld::fld::nannpc::MassNpc& npc, f32& push) {
    wld::fld::player::Player* player = wld::fld::g_Manager->m_PlayerManager->find("mario");
    wld::fld::party::Party* party = wld::fld::g_Manager->m_PartyManager->m_Following;
    if (party == nullptr) {
        return false;
    }
    math::Vec3 pos = npc.pos;
    math::Vec3 partyPos = party->m_Position;
    // The direction is asked for and not used.
    party->m_Direction.isLeft();
    bool hit = false;
    if (IsChrShape(player, "hammer_impact") && (player->m_Flags->action & wld::fld::player::ACTION_HAMMER)) {
        hit = XZLength(player->m_SystemCtrl->hammerHeadPos - pos) < 8.0f;
    }
    if (!hit && IsChrShape(player, "hammer_kaiten")) {
        math::Vec3 at = npc.pos;
        hit = XZLength(player->m_Position - at) < 8.0f;
    }
    if (hit) {
        las_05::g_HammerHitCnt++;
        return true;
    }
    f32 px = pos.get_x();
    f32 pz = pos.get_z();
    if (party->m_PartyMemberType == pouch::PARTY_NOKOTARO) {
        if ((player->m_Flags->action & (wld::fld::player::ACTION_KOURA_ATTACK |
                                        wld::fld::player::ACTION_KOURA_ATTACK_RET)) != 0 &&
            math::Vec3Static::Distance(party->m_Position, math::Vec3(px, npc.pos.get_y(), pz)) < 2.4f) {
            snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_1", snd::fnd::Vec3(px, npc.pos.get_y(), pz),
                             snd::Fade(0.0f), 0.0f, 1.0f);
            push = px < party->m_Position.get_x() ? 0.1f : -0.1f;
            return true;
        }
    } else if (party->m_PartyMemberType == pouch::PARTY_CLOUD) {
        if (IsChrShape(party, "wind_hit")) {
            f32 windDist = GetWindDist(pos);
            math::Vec3 rel = pos - partyPos;
            f32 ax = std::fabs(rel.get_x());
            bool left = party->m_Direction.isLeft();
            if (ax < windDist && std::fabs(rel.get_z()) < 3.0f) {
                f32 dir = left ? 270.0f : 90.0f;
                if (dir < 180.0f) {
                    if (pos.get_x() > party->m_Position.get_x()) {
                        snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_CLDA", snd::fnd::Vec3(px, 0.0f, pz),
                                         snd::Fade(0.0f), 0.0f, 1.0f);
                        push = -0.1f;
                        return true;
                    }
                } else if (pos.get_x() < party->m_Position.get_x()) {
                    snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_CLDA", snd::fnd::Vec3(px, 0.0f, pz),
                                     snd::Fade(0.0f), 0.0f, 1.0f);
                    push = 0.1f;
                    return true;
                }
            }
        }
    }
    if (party->m_PartyMemberType == pouch::PARTY_BARREL && IsChrShape(party, "blast_hit") &&
        math::Vec3Static::Distance(party->m_Position,
                                   math::Vec3(npc.pos.get_x(), npc.pos.get_y(), npc.pos.get_z())) < 8.0f) {
        push = party->m_Position.get_x() > pos.get_x() ? 0.1f : -0.1f;
        las_05::g_HammerHitCnt++;
        s_HitSounded = true;
        return true;
    }
    return false;
}

/**
 * The crowd's frame: the Dry Bones drop onto the base, chase Mario (one group a frame marks those crowded out
 * by a nearer one of their square), are knocked flying by the hammer, the spin and the partners, and run off
 * once the event lets them; Mario is pushed back to the middle of the base while they crowd him.
 */
void las_05::updateSenkaron() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    g_Senkaron->m_PushFlags = 0;
    s_HitSounded = false;
    // Where the hammer hits, if it does.
    bool hammerHit = false;
    if (IsChrShape(mario, "hammer_impact")) {
        const math::Vec3& head = mario->m_SystemCtrl->hammerHeadPos;
        g_HammerHitX = head.get_x();
        g_HammerHitY = head.get_y();
        g_HammerHitZ = head.get_z();
        hammerHit = (mario->m_Flags->action & wld::fld::player::ACTION_HAMMER) != 0;
    }
    if (!hammerHit) {
        g_HammerHitX = mario->m_Position.get_x();
        g_HammerHitY = 0.0f;
        g_HammerHitZ = mario->m_Position.get_z();
    }
    g_IntoBasePoint = 0;
    g_HammerHitCnt = 0;

    // This frame's group.
    u32 group = g_Senkaron->m_Frame % 20;
    s32 first = group == 0 ? 0 : s_GroupEnds[group - 1] + 1;
    s32 end = s_GroupEnds[group];
    CheckCrowded(first, end);
    g_Senkaron->m_Frame++;

    s32 i = wld::fld::nannpc::GetMassWork().num;
    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    for (; i > 0; i--, npc++) {
        u32 index = i - 1;
        switch (g_Karons[index].m_State) {
        case KARON_STATE_DROP:
            npc->texId = index % 12;
            npc->flags &= ~EXTPOSE_FLAG_DispOn;
            if (g_Karons[index].m_Wait > 0.0f) {
                if (g_Senkaron->m_ToEscape) {
                    npc->flags &= ~EXTPOSE_FLAG_DispOn;
                    g_Karons[index].m_State = KARON_STATE_GONE;
                } else if (g_Senkaron->m_AttackStart) {
                    g_Karons[index].m_Wait -= pouch::g_PouchData->fieldTimeStep;
                }
            } else {
                npc->flags |= EXTPOSE_FLAG_DispOn;
                f32 y = npc->pos.get_y();
                npc->pos.set_y(y + g_Karons[index].m_Gravity);
                g_Karons[index].m_Gravity += pouch::g_PouchData->fieldTimeStep * -0.03f;
                if (npc->pos.get_y() <= 22.0f && y > 22.0f) {
                    snd::se::PlayPos("", "SE_EVT_las_KRNG_Drop",
                                     snd::fnd::Vec3(npc->pos.get_x(), npc->pos.get_y(), npc->pos.get_z()),
                                     snd::Fade(0.0f), 0.0f, 1.0f);
                }
                if (npc->pos.get_y() < 0.0f) {
                    npc->pos.set_y(0.0f);
                    g_Karons[index].m_State = KARON_STATE_CHASE;
                    g_Karons[index].m_Wait = 0.0f;
                    g_Karons[index].m_Flags &= static_cast<u16>(~KARON_FLAG_BACKWARD);
                }
            }
            break;

        case KARON_STATE_CHASE: {
            // Near the hammer (or Mario).
            if (math::Vec3Static::XZ_DistanceSquared(math::Vec3(g_HammerHitX, g_HammerHitY, g_HammerHitZ),
                                                     npc->pos) < 5.4f * 5.4f) {
                g_IntoBasePoint++;
            }
            npc->texId = index % 12;
            if (g_Senkaron->m_ToEscape) {
                g_Karons[index].m_VelX = 0.0f;
                g_Karons[index].m_VelZ = math::Randf(0.4f, 0.8f);
                g_Karons[index].m_State = KARON_STATE_LEAVE;
                g_Karons[index].m_Wait = 300.0f;
                npc->dir = math::Randf(1000.0f) < 500.0f ? 90.0f : 270.0f;
                break;
            }
            if (g_Senkaron->m_MesPushing) {
                break;
            }
            // Knocked flying: within 8 of the hammer's impact or spin, or by the partner.
            math::Vec3 d = npc->pos - mario->m_Position;
            f32 dz = d.get_z();
            f32 push = 0.0f;
            if (IsHit(*npc, push)) {
                f32 dist = std::sqrt(d.get_x() * d.get_x() + dz * dz);
                g_Karons[index].m_VelX = push + d.get_x() * 3.0f / dist * 0.1f;
                g_Karons[index].m_Gravity = RandUnit() * 0.5f + 0.5f;
                g_Karons[index].m_VelZ = RandUnit() * 1.5f - 0.5f;
                g_Karons[index].m_State = KARON_STATE_FLY;
                break;
            }

            // Crowding Mario from either side, and whether he stands still.
            if (std::fabs(dz) < 4.0f) {
                f32 px = npc->pos.get_x();
                f32 mx = mario->m_Position.get_x();
                f32 halfW = mario->m_HitWidth * 0.5f;
                if (px > 54.0f) {
                    if (mx - halfW - 1.0f < px && px < mx + halfW * 3.0f) {
                        g_Senkaron->m_PushFlags |= KARON_PUSH_RIGHT;
                    }
                } else if (px > mx - halfW * 3.0f && px < mx + halfW + 1.0f) {
                    g_Senkaron->m_PushFlags |= KARON_PUSH_LEFT;
                }
                if (mario->m_StopWait->isStop()) {
                    g_Senkaron->m_PushFlags |= KARON_PUSH_MARIO_STOP;
                }
            }
            bool backward = g_Karons[index].m_Flags & KARON_FLAG_BACKWARD;
            npc->dir = npc->pos.get_x() >= mario->m_Position.get_x() ? (backward ? 270.0f : 90.0f)
                                                                     : (backward ? 90.0f : 270.0f);
            // Every 60 frames it heads for Mario again, now and then facing away.
            if (g_Karons[index].m_Wait <= 0.0f) {
                math::Vec3 to = npc->pos - mario->m_Position;
                f32 len = XZLength(to) * 10.0f;
                s32 turn = math::Randi(50);
                g_Karons[index].m_VelX = RandUnit() * 0.1f - 0.05f;
                g_Karons[index].m_VelZ = RandUnit() * 0.1f - 0.05f;
                g_Karons[index].m_VelX -= to.get_x() / len * 0.1f;
                g_Karons[index].m_VelZ -= to.get_z() / len * 0.1f;
                if (turn == 1) {
                    g_Karons[index].m_Flags |= KARON_FLAG_BACKWARD;
                } else {
                    g_Karons[index].m_Flags &= static_cast<u16>(~KARON_FLAG_BACKWARD);
                }
                g_Karons[index].m_Wait = 60.0f;
            }
            g_Karons[index].m_Wait -= pouch::g_PouchData->fieldTimeStep;
            u32 pushFlags = g_Senkaron->m_PushFlags;
            if (((pushFlags & KARON_PUSH_RIGHT) && mario->m_Position.get_x() > 54.0f) ||
                ((pushFlags & KARON_PUSH_LEFT) && mario->m_Position.get_x() < 54.0f) ||
                (pushFlags & KARON_PUSH_MARIO_STOP)) {
                // Pushed with Mario: a crowded-out one gives way.
                f32 x = npc->pos.get_x();
                f32 moveX = g_Karons[index].m_VelX * pouch::g_PouchData->fieldTimeStep;
                f32 z = npc->pos.get_z();
                if (g_Karons[index].m_Flags & KARON_FLAG_CROWDED) {
                    npc->pos.set_x(x - moveX);
                    npc->pos.set_z(z - g_Karons[index].m_VelZ * pouch::g_PouchData->fieldTimeStep);
                } else {
                    npc->pos.set_x(x + moveX);
                    npc->pos.set_z(z + g_Karons[index].m_VelZ * pouch::g_PouchData->fieldTimeStep);
                }
            } else {
                npc->pos.set_x(npc->pos.get_x() + g_Karons[index].m_VelX * pouch::g_PouchData->fieldTimeStep);
                npc->pos.set_z(npc->pos.get_z() + g_Karons[index].m_VelZ * pouch::g_PouchData->fieldTimeStep);
            }
            // Kept on the base.
            math::Vec3 clampedPos = npc->pos;
            if (clampedPos.get_x() > 111.0f) {
                clampedPos.set_x(111.0f);
            }
            if (clampedPos.get_x() < -3.0f) {
                clampedPos.set_x(-3.0f);
            }
            if (clampedPos.get_z() > 29.0f) {
                clampedPos.set_z(29.0f);
            }
            npc->pos._v = clampedPos._v;
            if (npc->pos.get_z() < -27.0f) {
                npc->pos.set_z(-27.0f);
            }
            break;
        }

        case KARON_STATE_FLY:
            npc->flags |= EXTPOSE_FLAG_ShadowOff;
            if (npc->pos.get_y() > -10.0f) {
                f32 step = pouch::g_PouchData->fieldTimeStep;
                wld::fld::nannpc::GetMassWork().disp = true;
                npc->pos.set_x(npc->pos.get_x() + step * g_Karons[index].m_VelX);
                npc->pos.set_y(npc->pos.get_y() + step * g_Karons[index].m_Gravity);
                npc->pos.set_z(npc->pos.get_z() + step * g_Karons[index].m_VelZ);
                if (npc->pos.get_z() <= -27.0f) {
                    npc->pos.set_z(-27.0f);
                }
                g_Karons[index].m_Gravity += pouch::g_PouchData->fieldTimeStep * -0.03f;
                npc->texId = 12;
            } else {
                // Fallen off: back to the sky over the base.
                npc->pos.set_x(RandUnit() * 114.0f - 3.0f);
                npc->pos.set_y(25.0f);
                npc->pos.set_z(RandUnit() * 56.0f - 27.0f);
                npc->dir = RandUnit() * 360.0f + 0.0f;
                npc->flags &= ~EXTPOSE_FLAG_ShadowOff;
                g_Karons[index].m_State = KARON_STATE_DROP;
                f32 wait = RandUnit() * 999.0f + 1.0f;
                g_Karons[index].m_Gravity = 0.0f;
                g_Karons[index].m_Wait = wait;
            }
            break;

        case KARON_STATE_LEAVE:
            if (g_Karons[index].m_Wait > 0.0f) {
                npc->pos.set_x(npc->pos.get_x() + g_Karons[index].m_VelX * pouch::g_PouchData->fieldTimeStep);
                npc->pos.set_z(npc->pos.get_z() + g_Karons[index].m_VelZ * pouch::g_PouchData->fieldTimeStep);
                g_Karons[index].m_Wait -= pouch::g_PouchData->fieldTimeStep;
            } else {
                g_Karons[index].m_State = KARON_STATE_GONE;
            }
            npc->texId = index % 12;
            break;
        }
    }

    if (g_HammerHitCnt > 0) {
        if (IsChrShape(mario, "hammer_impact") && (mario->m_Flags->action & wld::fld::player::ACTION_HAMMER)) {
            const math::Vec3& head = mario->m_SystemCtrl->hammerHeadPos;
            PlayFlyOffSe(math::Vec3(head.get_x(), head.get_y(), head.get_z()));
        }
        if (s_HitSounded) {
            PlayFlyOffSe(wld::fld::party::g_Manager->m_Following->m_Position);
        }
    }

    PushMario(mario);
}

/** Moves Mario by `power` this frame, in the paper mode's games too. */
static inline void SetMovePower(wld::fld::player::Player* mario, const math::Vec3& power) {
    mario->m_MovePower._v = power._v;
    mario->m_MovePowerForPaperModeGame = false;
}

/** Crowded from one side, Mario is pushed back to the middle of the base. */
void las_05::PushMario(wld::fld::player::Player* mario) {
    u32 pushFlags = g_Senkaron->m_PushFlags;
    if (((pushFlags & KARON_PUSH_RIGHT) && mario->m_Position.get_x() > 54.0f) ||
        ((pushFlags & KARON_PUSH_LEFT) && mario->m_Position.get_x() < 54.0f)) {
        f32 dx = 54.0f - mario->m_Position.get_x();
        f32 dz = 0.0f - mario->m_Position.get_z();
        f32 dist = std::sqrt(dx * dx + dz * dz);
        u32 status = mario->m_StatusFlags;
        if (mario->isJabaraJumpData()) {
            g_Senkaron->m_JabaraJump = true;
        }
        if (status & 1) {
            g_Senkaron->m_JabaraJump = false;
        }
        wld::fld::player::PlayerStateManager* manager = mario->getStateManager();
        f32 speed = 0.0f;
        if (!(manager->m_Player->m_StopWait->flags & wld::fld::player::STOP_WAIT_AIR) &&
            manager->m_Player->m_Hammer->m_State == wld::fld::player::HAMMER_STATE_NONE && !g_Senkaron->m_JabaraJump) {
            if (wld::fld::player::GetMoveLevel(manager) == 1) {
                speed = RandRange(3.0f, 3.5f);
            } else if (wld::fld::player::GetMoveLevel(mario->getStateManager()) == 2) {
                speed = RandRange(3.8f, 4.3f);
            } else if (status & 1) {
                speed = RandRange(1.7f, 2.2f);
            }
        }
        f32 vx = dx / dist * speed;
        vx *= 0.1f;
        f32 vz = dz / dist * speed;
        vz *= 0.1f;
        f32 x = mario->m_Position.get_x();
        f32 z = mario->m_Position.get_z();
        f32 restX = 54.0f - x;
        f32 restZ = 0.0f - z;
        if (std::sqrt(restX * restX + restZ * restZ) < std::sqrt(vx * vx + vz * vz)) {
            SetMovePower(mario, math::Vec3());
            mario->m_Position = math::Vec3(54.0f, 0.0f, 0.0f);
        } else {
            math::Vec3 power(vx, 0.0f, vz);
            // FAKE: no code; keeps the clearing of y and the setting of z apart (as in SetMovePower).
            FAKE_VALUE_FP(power._v);
            power.set_y(0.0f);
            FAKE_VALUE_FP(power._v);
            power.set_z(vz);
            SetMovePower(mario, power);
        }
    } else {
        SetMovePower(mario, math::Vec3());
    }
}

/** Puts the crowd of 1000 Dry Bones on the map. */
static void senkaron_entry_event() {
    las_05::g_HammerHitZ = 0.0f;
    las_05::g_HammerHitX = 0.0f;
    las_05::g_HammerHitY = -1000.0f;
    las_05::g_IntoBasePoint = 0;
    las_05::g_HammerHitCnt = 0;
    wld::fld::nannpc::SetupWithCount(1000, s_Entries, las_05::initSenkaron, las_05::updateSenkaron, nullptr);
    as::Context::current()->done();
}

/** Lets the crowd of Dry Bones run off. */
static void senkaronToEscape() {
    las_05::g_Senkaron->m_ToEscape = true;
    as::Context::current()->done();
}

/** Lets the Dry Bones stand still while a message is shown. */
static void senkaronFlagOnMesPushing() {
    las_05::g_Senkaron->m_MesPushing = true;
    as::Context::current()->done();
}

/** Lets the Dry Bones move again after a message. */
static void senkaronFlagOffMesPushing() {
    las_05::g_Senkaron->m_MesPushing = false;
    as::Context::current()->done();
}

/** Lets the crowd of Dry Bones attack. */
static void senkaronAttackStart() {
    las_05::g_Senkaron->m_AttackStart = true;
    as::Context::current()->done();
}

/** Whether the Dry Bones have pushed Mario. */
static void senkaronGetMarioPushedFlag(bool& bFlag) {
    bFlag = (las_05::g_Senkaron->m_PushFlags & ~las_05::KARON_PUSH_MARIO_STOP) != 0;
    as::Context::current()->done();
}

/** How many Dry Bones are near the place where Mario last hit one with his hammer. */
static s32 senkaronGetIntoBasePoint() {
    as::Context::current()->done();
    return las_05::g_IntoBasePoint;
}

/** How many Dry Bones Mario has hit with his hammer, and where he last hit one. */
static s32 senkaronGetHammerHitCnt(math::Vec3& pos) {
    pos = math::Vec3(las_05::g_HammerHitX, las_05::g_HammerHitY, las_05::g_HammerHitZ);
    as::Context::current()->done();
    return las_05::g_HammerHitCnt;
}

// Nothing reads this position. Guess: the map's base point.
// FAKE: `used` keeps its store in the static initialiser.
__attribute__((used)) static math::Vec3 s_BasePos(54.0f, 0.0f, 0.0f);

/** The script API of namespace `las_05`. */
static as::RegisterGlobalFunction s_senkaron_entry_event("las_05", asFUNCTION(senkaron_entry_event), "void senkaron_entry_event()");
static as::RegisterGlobalFunction s_senkaronToEscape("las_05", asFUNCTION(senkaronToEscape), "void senkaronToEscape()");
static as::RegisterGlobalFunction s_senkaronFlagOnMesPushing("las_05", asFUNCTION(senkaronFlagOnMesPushing), "void senkaronFlagOnMesPushing()");
static as::RegisterGlobalFunction s_senkaronFlagOffMesPushing("las_05", asFUNCTION(senkaronFlagOffMesPushing), "void senkaronFlagOffMesPushing()");
static as::RegisterGlobalFunction s_senkaronAttackStart("las_05", asFUNCTION(senkaronAttackStart), "void senkaronAttackStart()");
static as::RegisterGlobalFunction s_senkaronGetMarioPushedFlag("las_05", asFUNCTION(senkaronGetMarioPushedFlag), "void senkaronGetMarioPushedFlag(bool& bFlag)");
static as::RegisterGlobalFunction s_senkaronGetIntoBasePoint("las_05", asFUNCTION(senkaronGetIntoBasePoint), "as_s32 senkaronGetIntoBasePoint()");
static as::RegisterGlobalFunction s_senkaronGetHammerHitCnt("las_05", asFUNCTION(senkaronGetHammerHitCnt), "as_s32 senkaronGetHammerHitCnt(math::Vec3& pos)");
