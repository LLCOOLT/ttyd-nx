// The script namespace `las_05`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "fake.h"
#include "math/vector.h"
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
#include "wld/fld/player/player.h"
#include "wld/system.h"

#include <cmath>
#include <cstring>
#include <string_view>

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace las_05 {

// The state of the senkaron fight the event sets up.
struct Senkaron {
    bool m_AttackStart;  // senkaronAttackStart
    bool m_ToEscape;     // senkaronToEscape
    bool m_MesPushing;   // senkaronFlagOnMesPushing, senkaronFlagOffMesPushing
    u8 pad_3[0x4 - 0x3];
    u32 m_Frame;      // 0x04: the crowd's frames (updateSenkaron spreads its work over 20)
    u32 m_PushFlags;  // senkaronGetMarioPushedFlag: any but bit 2
    bool m_JabaraJump;
    u8 pad_d[0x10 - 0xd];
    u32 m_Word10;     // 0x10: cleared by initSenkaron (not traced further)
};
static_assert(sizeof(Senkaron) == 0x14, "Senkaron layout");

// The state of one Karon of the crowd (0x1c bytes).
struct Karon {
    // FIXME: one member under two names (initSenkaron clears it as a bool).
    union {
        bool m_Active;  // 0x00
        u8 m_State;     // 0x00: KARON_STATE_*
    };
    u8 pad_1[0x4 - 0x1];
    s32 m_Cell;        // 0x04: its 4x4 square of the base (29 a row), for the crowding test
    f32 m_Wait;        // 0x08: frames before it starts, 1 to 200
    f32 m_VelX;        // 0x0c
    f32 m_Gravity;     // 0x10: the fall speed, -0.3 at first
    f32 m_VelZ;        // 0x14
    u32 m_Flags;       // 0x18: KARON_FLAG_*
};
const u8 KARON_STATE_DROP = 0;     // waiting, then dropping onto the base
const u8 KARON_STATE_CHASE = 1;    // walking after Mario
const u8 KARON_STATE_FLY = 'a';    // knocked flying
const u8 KARON_STATE_LEAVE = 'b';  // running off
const u8 KARON_STATE_GONE = 'c';
const u32 KARON_FLAG_BACKWARD = 1;  // faces away from where it walks
const u32 KARON_FLAG_CROWDED = 2;   // another Karon of its square is nearer Mario
static_assert(sizeof(Karon) == 0x1c, "Karon layout");

// The Karons' states, one for each NPC of the crowd (at most 1000). Defined here, as in main, so the
// link internalises it and the update's loops keep it in a register across their stores.
__attribute__((visibility("hidden"))) Karon* g_Karons = nullptr;  // 0x7102610e40

// 0x7102610e38. Hidden: the event that allocates it, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) Senkaron* g_Senkaron;

// Where the hammer last hit the crowd, how many it hit and how far it got into the base
// (0x7102610e20 to 0x7102610e30). Hidden: the crowd's update, not decompiled yet, writes them.
extern HIDDEN f32 g_HammerHitZ;
extern HIDDEN f32 g_HammerHitX;
extern HIDDEN f32 g_HammerHitY;
extern HIDDEN s32 g_IntoBasePoint;
extern HIDDEN s32 g_HammerHitCnt;

// The crowd's set-up (0x7100a74670) and update (0x7100a74970; partly drafted, 6.5 KB).
void initSenkaron();
void updateSenkaron();

// The sound of a Karon the hammer sends flying at `pos`, louder the more it has hit
// (0x7100a76300; called by updateSenkaron).
HIDDEN void PlayFlyOffSe(const math::Vec3& pos);

}  // namespace las_05

// The skeletal Karons of the senkaron.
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

void las_05::PlayFlyOffSe(const math::Vec3& pos) {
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

// A random number from 0 to 1 in steps of 1/32767.
static inline f32 RandUnit() { return static_cast<f32>(math::Randi(0x7fff)) / 32767.0f; }

// 0x7100a74670
void las_05::initSenkaron() {
    wld::fld::nannpc::MassWork& work = wld::fld::nannpc::GetMassWork();
    wld::fld::nannpc::MassNpc* npc = work.table.get();
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    g_Senkaron = static_cast<Senkaron*>(g_ScriptAllocator.Allocate(sizeof(Senkaron), 0x20));
    g_Karons = static_cast<Karon*>(g_ScriptAllocator.Allocate(sizeof(Karon) * 1000, 0x20));
    for (s32 i = wld::fld::nannpc::GetMassWork().num; i > 0; i--, npc++) {
        u32 index = i - 1;
        npc->flags = 3;
        npc->dir = RandUnit() * 360.0f + 0.0f;
        // FAKE: reference `ConstantIdentity` of MatrixRowMajor4x3f directly to match the original
        // GOT import.
        static const math::Mtx43 s_Identity =
            reinterpret_cast<const math::Mtx43&>(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        npc->mtx = s_Identity;
        // Scattered over the base, facing Mario.
        npc->pos.set_x(RandUnit() * 114.0f - 3.0f);
        npc->pos.set_y(25.0f);
        npc->pos.set_z(RandUnit() * 56.0f - 27.0f);
        npc->dir = npc->pos.get_x() < mario->m_Position.get_x() ? 270.0f : 90.0f;
        g_Karons[index].m_Active = false;
        f32 wait = RandUnit() * 199.0f + 1.0f;
        Karon& karon = g_Karons[index];
        karon.m_Gravity = -0.3f;
        karon.m_Wait = wait;
    }
    Senkaron* senkaron = g_Senkaron;
    senkaron->m_Frame = 0;
    senkaron->m_AttackStart = false;
    senkaron->m_ToEscape = false;
    senkaron->m_Word10 = 0;
}

// Mario's or a partner's hit shape `name`: the shape (and its owner, if any) is active.
static inline bool IsChrShape(wld::chr::Chr* chr, std::string_view name) {
    collision::hit::ShapeObj* shape = reinterpret_cast<collision::object::ObjRoot*>(chr->m_HitShape)->FindShape(name);
    if (shape->m_Owner != nullptr && (!shape->m_Owner->m_Enabled || !shape->m_Owner->m_Active)) {
        return false;
    }
    return shape->m_Enabled && shape->m_Active;
}

// The last Karon of each of the groups whose squares are worked out one a frame
// (0x7100d50760; FIXME: indexed by the frame modulo 20, only the first 12 were read).
static const s32 s_GroupEnds[20] = {25, 52, 79, 107, 136, 166, 197, 229, 263, 298, 335, 374};

// Whether the first hammer hit of the frame has sounded (0x7102610e48).
static bool s_HitSounded;

// The length of `v` in the XZ plane.
static inline f32 XZLength(const math::Vec3& v) { return std::sqrt(v.get_x() * v.get_x() + v.get_z() * v.get_z()); }

// A random number from `min` to `max` in steps of 1/32767 of the range.
static inline f32 RandRange(f32 min, f32 max) { return min + (max - min) * RandUnit(); }

// How fast the player of `manager` moves, as PlayerStateManager::updateMoveLevel works it out:
// 0 standing, 1 walking, 2 running, 3 faster.
static inline s32 MoveLevel(wld::fld::player::PlayerStateManager* manager) {
    f32 speed = manager->m_Player->m_MoveSpeed;
    if (speed <= 0.0f) {
        return 0;
    }
    if (speed <= manager->m_Player->getWalkSpeed()) {
        return 1;
    }
    return speed <= manager->m_Player->getRunSpeed() ? 2 : 3;
}

// The crowd's frame: the Karons drop onto the base, chase Mario (one group a frame marks those
// crowded out by a nearer one of their square), are knocked flying by the hammer, the spin and
// the partners, and run off once the event lets them; Mario is pushed back to the middle of the
// base while they crowd him.
// 0x7100a74970
void las_05::updateSenkaron() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    g_Senkaron->m_PushFlags = 0;
    s_HitSounded = false;
    // Where the hammer hits, if it does (IsChrShape, with both of the owner's flags read first:
    // main tests them with one compare chain here).
    bool hammerHit = false;
    collision::hit::ShapeObj* impact =
        reinterpret_cast<collision::object::ObjRoot*>(mario->m_HitShape)->FindShape("hammer_impact");
    bool ownerOn = true;
    if (collision::object::ObjRoot* owner = impact->m_Owner) {
        bool enabled = owner->m_Enabled;
        bool active = owner->m_Active;
        ownerOn = enabled && active;
    }
    if (ownerOn && impact->m_Enabled && impact->m_Active) {
        const math::Vec3& head = mario->m_SystemCtrl->hammerHeadPos;
        g_HammerHitX = head.get_x();
        g_HammerHitY = head.get_y();
        g_HammerHitZ = head.get_z();
        hammerHit = (mario->m_Flags->action & 2) != 0;
    }
    if (!hammerHit) {
        g_HammerHitX = mario->m_Position.get_x();
        g_HammerHitY = 0.0f;
        g_HammerHitZ = mario->m_Position.get_z();
    }
    g_IntoBasePoint = 0;
    g_HammerHitCnt = 0;

    // This frame's group: each Karon's square, then of two chasing Karons of one square the one
    // farther from Mario is crowded out (the first, when they are about as far).
    u32 group = g_Senkaron->m_Frame % 20;
    s32 first = group == 0 ? 0 : s_GroupEnds[group - 1] + 1;
    s32 end = s_GroupEnds[group];
    if (first < end) {
        wld::fld::nannpc::MassNpc* groupTable = wld::fld::nannpc::GetMassWork().table.get();
        for (s32 i = first; i < end; i++) {
            g_Karons[i].m_Flags &= ~KARON_FLAG_CROWDED;
            const math::Vec3& pos = groupTable[i].pos;
            g_Karons[i].m_Cell = static_cast<s32>((pos.get_x() + 3.0f) * 0.25f) +
                                 static_cast<s32>((pos.get_z() + 27.0f) * 0.25f) * 29;
        }
        wld::fld::nannpc::MassNpc* table = wld::fld::nannpc::GetMassWork().table.get();
        for (s32 i = first; i < end; i++) {
            wld::fld::player::Player* target = wld::fld::g_Manager->m_PlayerManager->find("mario");
            if (g_Karons[i].m_State != KARON_STATE_CHASE) {
                continue;
            }
            s32 num = wld::fld::nannpc::GetMassWork().num;
            for (s32 j = i + 1; j != num; j++) {
                if (g_Karons[j].m_State != KARON_STATE_CHASE || g_Karons[j].m_Cell != g_Karons[i].m_Cell) {
                    continue;
                }
                const math::Vec3& a = table[i].pos;
                const math::Vec3& b = table[j].pos;
                f32 ax = a.get_x() - target->m_Position.get_x();
                f32 az = a.get_z() - target->m_Position.get_z();
                f32 bx = b.get_x() - target->m_Position.get_x();
                f32 bz = b.get_z() - target->m_Position.get_z();
                if (ax * ax + az * az > bx * bx + bz * bz) {
                    if (std::fabs(std::fabs(a.get_x() - b.get_x()) - std::fabs(a.get_z() - b.get_z())) < 2.0f) {
                        g_Karons[i].m_Flags |= KARON_FLAG_CROWDED;
                    }
                } else {
                    g_Karons[j].m_Flags |= KARON_FLAG_CROWDED;
                }
            }
        }
    }
    g_Senkaron->m_Frame++;

    wld::fld::nannpc::MassNpc* npc = wld::fld::nannpc::GetMassWork().table.get();
    for (s32 i = wld::fld::nannpc::GetMassWork().num; i > 0; i--, npc++) {
        u32 index = i - 1;
        s32 texId = index % 12;
        switch (static_cast<s8>(g_Karons[index].m_State)) {
        case KARON_STATE_DROP:
            npc->texId = texId;
            npc->flags &= ~1;
            if (g_Karons[index].m_Wait > 0.0f) {
                if (g_Senkaron->m_ToEscape) {
                    npc->flags &= ~1;
                    g_Karons[index].m_State = KARON_STATE_GONE;
                } else if (g_Senkaron->m_AttackStart) {
                    g_Karons[index].m_Wait -= pouch::g_PouchData->fieldTimeStep;
                }
            } else {
                npc->flags |= 1;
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
            npc->texId = texId;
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
            // Knocked flying by the hammer's impact or its spin within 8 of it, Flurrie's wind,
            // Yoshi's dash or Bobbery's blast.
            math::Vec3 d = npc->pos - mario->m_Position;
            f32 dz = d.get_z();
            wld::fld::player::Player* p = wld::fld::g_Manager->m_PlayerManager->find("mario");
            wld::fld::party::Party* party = wld::fld::g_Manager->m_PartyManager->m_Following;
            bool hit = false;
            f32 push = 0.0f;
            if (party != nullptr) {
                math::Vec3 pos = npc->pos;
                math::Vec3 partyPos = party->m_Position;
                // FIXME: the direction is asked for and not used.
                party->m_Direction.isLeft();
                if (IsChrShape(p, "hammer_impact") && (p->m_Flags->action & 2) &&
                    XZLength(p->m_SystemCtrl->hammerHeadPos - pos) < 8.0f) {
                    g_HammerHitCnt++;
                    hit = true;
                } else if (IsChrShape(p, "hammer_kaiten") && XZLength(p->m_Position - npc->pos) < 8.0f) {
                    g_HammerHitCnt++;
                    hit = true;
                } else {
                    f32 pz = pos.get_z();
                    if (party->m_PartyMemberType == 2) {
                        if ((p->m_Flags->action & 0x2800) != 0 &&
                            math::Vec3Static::Distance(party->m_Position,
                                                       math::Vec3(pos.get_x(), npc->pos.get_y(), pz)) < 2.4f) {
                            snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_1",
                                             snd::fnd::Vec3(pos.get_x(), npc->pos.get_y(), pz),
                                             snd::Fade(0.0f), 0.0f, 1.0f);
                            push = pos.get_x() < party->m_Position.get_x() ? 0.1f : -0.1f;
                            hit = true;
                        }
                    } else if (party->m_PartyMemberType == 5) {
                        if (IsChrShape(party, "wind_hit")) {
                            wld::fld::player::Player* p2 = wld::fld::player::g_Manager->find("mario");
                            f32 windDist = 0.0f;
                            if (p2 != nullptr && wld::fld::party::g_Manager->isInCloudWind(
                                                     math::Vec3(pos.get_x(), 1.0f, pz))) {
                                f32 deg = math::CorrectDeg(wld::AngleABf(p2->m_Position.get_x(), p2->m_Position.get_z(),
                                                                         pos.get_x(), pz) -
                                                           p2->m_Direction.m_Angle);
                                windDist = std::fabs(wld::CosRad(deg * 3.1415927f / 180.0f)) * 100.0f;
                            }
                            math::Vec3 rel = pos - partyPos;
                            f32 ax = std::fabs(rel.get_x());
                            bool left = party->m_Direction.isLeft();
                            if (ax < windDist && std::fabs(rel.get_z()) < 3.0f) {
                                f32 dir = left ? 270.0f : 90.0f;
                                if (dir < 180.0f) {
                                    if (pos.get_x() > party->m_Position.get_x()) {
                                        snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_CLDA",
                                                         snd::fnd::Vec3(pos.get_x(), 0.0f, pz), snd::Fade(0.0f),
                                                         0.0f, 1.0f);
                                        push = -0.1f;
                                        hit = true;
                                    }
                                } else if (pos.get_x() < party->m_Position.get_x()) {
                                    snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_CLDA",
                                                     snd::fnd::Vec3(pos.get_x(), 0.0f, pz), snd::Fade(0.0f),
                                                     0.0f, 1.0f);
                                    push = 0.1f;
                                    hit = true;
                                }
                            }
                        }
                    }
                }
                if (!hit && party->m_PartyMemberType == 3 && IsChrShape(party, "blast_hit") &&
                    math::Vec3Static::Distance(party->m_Position, math::Vec3(npc->pos.get_x(), npc->pos.get_y(), npc->pos.get_z())) < 8.0f) {
                    g_HammerHitCnt++;
                    s_HitSounded = true;
                    push = party->m_Position.get_x() > npc->pos.get_x() ? 0.1f : -0.1f;
                    hit = true;
                }
            }
            if (hit) {
                f32 dist = std::sqrt(d.get_x() * d.get_x() + dz * dz);
                g_Karons[index].m_VelX = push + d.get_x() * 3.0f / dist * 0.1f;
                g_Karons[index].m_Gravity = RandUnit() * 0.5f + 0.5f;
                g_Karons[index].m_VelZ = RandUnit() * 1.5f - 0.5f;
                g_Karons[index].m_State = KARON_STATE_FLY;
                break;
            }

            // Crowding Mario from either side, and whether he stands still.
            if (std::fabs(dz) < 4.0f) {
                f32 halfW = mario->m_HitWidth * 0.5f;
                f32 mx = mario->m_Position.get_x();
                f32 px = npc->pos.get_x();
                if (px > 54.0f) {
                    if (mx - halfW - 1.0f < px && px < mx + halfW * 3.0f) {
                        g_Senkaron->m_PushFlags |= 1;
                    }
                } else if (px > mx - halfW * 3.0f && px < mx + halfW + 1.0f) {
                    g_Senkaron->m_PushFlags |= 2;
                }
                if (mario->m_StopWait->isStop()) {
                    g_Senkaron->m_PushFlags |= 4;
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
                if (turn == 1) {
                    g_Karons[index].m_Flags |= KARON_FLAG_BACKWARD;
                } else {
                    g_Karons[index].m_Flags &= static_cast<u16>(~KARON_FLAG_BACKWARD);
                }
                g_Karons[index].m_Wait = 60.0f;
                g_Karons[index].m_VelX -= to.get_x() / len * 0.1f;
                g_Karons[index].m_VelZ -= to.get_z() / len * 0.1f;
            }
            g_Karons[index].m_Wait -= pouch::g_PouchData->fieldTimeStep;
            u32 pushFlags = g_Senkaron->m_PushFlags;
            if (((pushFlags & 1) && mario->m_Position.get_x() > 54.0f) ||
                ((pushFlags & 2) && mario->m_Position.get_x() < 54.0f) || (pushFlags & 4)) {
                // Pushed with Mario: a crowded-out one gives way.
                if (g_Karons[index].m_Flags & KARON_FLAG_CROWDED) {
                    npc->pos.set_x(npc->pos.get_x() - g_Karons[index].m_VelX * pouch::g_PouchData->fieldTimeStep);
                    npc->pos.set_z(npc->pos.get_z() - g_Karons[index].m_VelZ * pouch::g_PouchData->fieldTimeStep);
                } else {
                    npc->pos.set_x(npc->pos.get_x() + g_Karons[index].m_VelX * pouch::g_PouchData->fieldTimeStep);
                    npc->pos.set_z(npc->pos.get_z() + g_Karons[index].m_VelZ * pouch::g_PouchData->fieldTimeStep);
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
            npc->flags |= 4;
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
                npc->flags &= ~4;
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
            npc->texId = texId;
            break;
        }
    }

    if (g_HammerHitCnt >= 1) {
        if (IsChrShape(mario, "hammer_impact") && (mario->m_Flags->action & 2)) {
            const math::Vec3& head = mario->m_SystemCtrl->hammerHeadPos;
            PlayFlyOffSe(math::Vec3(head.get_x(), head.get_y(), head.get_z()));
        }
        if (s_HitSounded) {
            math::Vec3 pos = wld::fld::party::g_Manager->m_Following->m_Position;
            PlayFlyOffSe(pos);
        }
    }

    // Crowded from one side, Mario is pushed back to the middle of the base.
    u32 pushFlags = g_Senkaron->m_PushFlags;
    if (((pushFlags & 1) && mario->m_Position.get_x() > 54.0f) ||
        ((pushFlags & 2) && mario->m_Position.get_x() < 54.0f)) {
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
        wld::fld::player::Player* p =
            static_cast<wld::fld::player::PlayerStateManager*>(mario->m_StateManager.get())->m_Player;
        f32 speed = 0.0f;
        if (!(p->m_StopWait->flags & wld::fld::player::STOP_WAIT_AIR) && p->m_Hammer->m_State == 0 &&
            !g_Senkaron->m_JabaraJump) {
            if (MoveLevel(static_cast<wld::fld::player::PlayerStateManager*>(mario->m_StateManager.get())) == 1) {
                speed = RandRange(3.0f, 3.5f);
            } else if (MoveLevel(static_cast<wld::fld::player::PlayerStateManager*>(
                           mario->m_StateManager.get())) == 2) {
                speed = RandRange(3.8f, 4.3f);
            } else if (status & 1) {
                speed = RandRange(1.7f, 2.2f);
            }
        }
        f32 vx = dx / dist * speed * 0.1f;
        f32 vz = dz / dist * speed * 0.1f;
        f32 restX = 54.0f - mario->m_Position.get_x();
        f32 restZ = 0.0f - mario->m_Position.get_z();
        if (std::sqrt(restX * restX + restZ * restZ) < std::sqrt(vx * vx + vz * vz)) {
            mario->m_MovePower = math::Vec3();
            mario->m_Position = math::Vec3(54.0f, 0.0f, 0.0f);
        } else {
            math::Vec3 movePower(vx, 0.0f, vz);
            // FAKE: keeps the redundant y=0 and z=vz lane inserts matching main.elf (SetMovePower twin).
            FAKE_VALUE_FP(movePower._v);
            movePower.set_y(0.0f);
            // FAKE: keeps the redundant y=0 and z=vz lane inserts matching main.elf (SetMovePower twin).
            FAKE_VALUE_FP(movePower._v);
            movePower.set_z(vz);
            mario->m_MovePower._v = movePower._v;
        }
    } else {
        mario->m_MovePower = math::Vec3();
    }
    mario->m_MovePowerForPaperModeGame = false;
}

static void senkaron_entry_event() {
    las_05::g_HammerHitZ = 0.0f;
    las_05::g_HammerHitX = 0.0f;
    las_05::g_HammerHitY = -1000.0f;
    las_05::g_IntoBasePoint = 0;
    las_05::g_HammerHitCnt = 0;
    wld::fld::nannpc::SetupWithCount(1000, s_Entries, las_05::initSenkaron, las_05::updateSenkaron, nullptr);
    as::Context::current()->done();
}

static void senkaronToEscape() {
    las_05::g_Senkaron->m_ToEscape = true;
    as::Context::current()->done();
}

static void senkaronFlagOnMesPushing() {
    las_05::g_Senkaron->m_MesPushing = true;
    as::Context::current()->done();
}

static void senkaronFlagOffMesPushing() {
    las_05::g_Senkaron->m_MesPushing = false;
    as::Context::current()->done();
}

static void senkaronAttackStart() {
    las_05::g_Senkaron->m_AttackStart = true;
    as::Context::current()->done();
}

static void senkaronGetMarioPushedFlag(bool& bFlag) {
    bFlag = (las_05::g_Senkaron->m_PushFlags & ~4u) != 0;
    as::Context::current()->done();
}

static s32 senkaronGetIntoBasePoint() {
    as::Context::current()->done();
    return las_05::g_IntoBasePoint;
}

static s32 senkaronGetHammerHitCnt(math::Vec3& pos) {
    pos = math::Vec3(las_05::g_HammerHitX, las_05::g_HammerHitY, las_05::g_HammerHitZ);
    as::Context::current()->done();
    return las_05::g_HammerHitCnt;
}


// A position the natives place things from (the map's base point).
// FAKE: `used` keeps the store in the initialiser while the natives that read it are not written.
__attribute__((used)) static math::Vec3 s_BasePos(54.0f, 0.0f, 0.0f);

// The script API of namespace `las_05`.
static as::RegisterGlobalFunction s_senkaron_entry_event("las_05", asFUNCTION(senkaron_entry_event), "void senkaron_entry_event()");
static as::RegisterGlobalFunction s_senkaronToEscape("las_05", asFUNCTION(senkaronToEscape), "void senkaronToEscape()");
static as::RegisterGlobalFunction s_senkaronFlagOnMesPushing("las_05", asFUNCTION(senkaronFlagOnMesPushing), "void senkaronFlagOnMesPushing()");
static as::RegisterGlobalFunction s_senkaronFlagOffMesPushing("las_05", asFUNCTION(senkaronFlagOffMesPushing), "void senkaronFlagOffMesPushing()");
static as::RegisterGlobalFunction s_senkaronAttackStart("las_05", asFUNCTION(senkaronAttackStart), "void senkaronAttackStart()");
static as::RegisterGlobalFunction s_senkaronGetMarioPushedFlag("las_05", asFUNCTION(senkaronGetMarioPushedFlag), "void senkaronGetMarioPushedFlag(bool& bFlag)");
static as::RegisterGlobalFunction s_senkaronGetIntoBasePoint("las_05", asFUNCTION(senkaronGetIntoBasePoint), "as_s32 senkaronGetIntoBasePoint()");
static as::RegisterGlobalFunction s_senkaronGetHammerHitCnt("las_05", asFUNCTION(senkaronGetHammerHitCnt), "as_s32 senkaronGetHammerHitCnt(math::Vec3& pos)");
