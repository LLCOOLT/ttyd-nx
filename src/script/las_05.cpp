// The script namespace `las_05`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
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

// The Karons' states (0x7102610e40), one for each NPC of the crowd (at most 1000).
extern __attribute__((visibility("hidden"))) Karon* g_Karons;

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
    wld::fld::nannpc::MassNpc* npc = work.table;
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

// The crowd's frame: the Karons drop onto the base, chase Mario (one group a frame marks those
// crowded out by a nearer one of their square), are knocked flying by the hammer, the spin and
// the wind, and run off once the event lets them.
// 0x7100a74970
void las_05::updateSenkaron() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    Senkaron* senkaron = g_Senkaron;
    senkaron->m_PushFlags = 0;
    s_HitSounded = false;
    if (IsChrShape(mario, "hammer_impact") && (mario->m_Flags->action & 2)) {
        const math::Vec3& head = mario->m_SystemCtrl->hammerHeadPos;
        g_HammerHitX = head.get_x();
        g_HammerHitY = head.get_y();
        g_HammerHitZ = head.get_z();
    } else {
        g_HammerHitX = mario->m_Position.get_x();
        g_HammerHitZ = mario->m_Position.get_z();
        g_HammerHitY = 0.0f;
    }
    g_IntoBasePoint = 0;
    g_HammerHitCnt = 0;

    // This frame's group: each Karon's square, then of two chasing Karons of one square the one
    // farther from Mario is crowded out (the first, when they are about as far).
    wld::fld::nannpc::MassWork& work = wld::fld::nannpc::GetMassWork();
    u32 group = senkaron->m_Frame % 20;
    s32 first = group == 0 ? 0 : s_GroupEnds[group - 1] + 1;
    s32 end = s_GroupEnds[group];
    for (s32 i = first; i < end; i++) {
        const math::Vec3& pos = work.table[i].pos;
        g_Karons[i].m_Flags &= ~KARON_FLAG_CROWDED;
        g_Karons[i].m_Cell = static_cast<s32>((pos.get_x() + 3.0f) * 0.25f) +
                             static_cast<s32>((pos.get_z() + 27.0f) * 0.25f) * 29;
    }
    for (s32 i = first; i < end; i++) {
        wld::fld::player::Player* target = wld::fld::g_Manager->m_PlayerManager->find("mario");
        if (g_Karons[i].m_State != KARON_STATE_CHASE) {
            continue;
        }
        const math::Vec3& a = work.table[i].pos;
        for (s32 j = i + 1; j < wld::fld::nannpc::GetMassWork().num; j++) {
            if (g_Karons[j].m_State != KARON_STATE_CHASE || g_Karons[j].m_Cell != g_Karons[i].m_Cell) {
                continue;
            }
            const math::Vec3& b = work.table[j].pos;
            f32 ax = a.get_x() - target->m_Position.get_x();
            f32 az = a.get_z() - target->m_Position.get_z();
            f32 bx = b.get_x() - target->m_Position.get_x();
            f32 bz = b.get_z() - target->m_Position.get_z();
            if (ax * ax + az * az <= bx * bx + bz * bz) {
                g_Karons[j].m_Flags |= KARON_FLAG_CROWDED;
            } else if (std::fabs(std::fabs(a.get_x() - b.get_x()) - std::fabs(a.get_z() - b.get_z())) < 2.0f) {
                g_Karons[i].m_Flags |= KARON_FLAG_CROWDED;
            }
        }
    }
    senkaron->m_Frame++;

    wld::fld::nannpc::MassNpc* table = wld::fld::nannpc::GetMassWork().table;
    for (s32 n = wld::fld::nannpc::GetMassWork().num - 1; n >= 0; n--) {
        Karon& karon = g_Karons[n];
        wld::fld::nannpc::MassNpc* pose = &table[n];
        switch (karon.m_State) {
        case KARON_STATE_DROP:
            pose->texId = n % 12;
            pose->flags &= ~1;
            if (karon.m_Wait <= 0.0f) {
                pose->flags |= 1;
                f32 y = pose->pos.get_y();
                pose->pos.set_y(y + karon.m_Gravity);
                karon.m_Gravity += pouch::g_PouchData->fieldTimeStep * -0.03f;
                if (pose->pos.get_y() <= 22.0f && y > 22.0f) {
                    snd::se::PlayPos("", "SE_EVT_las_KRNG_Drop",
                                     snd::fnd::Vec3(pose->pos.get_x(), pose->pos.get_y(), pose->pos.get_z()),
                                     snd::Fade(0.0f), 0.0f, 1.0f);
                }
                if (pose->pos.get_y() < 0.0f) {
                    karon.m_State = KARON_STATE_CHASE;
                    karon.m_Wait = 0.0f;
                    karon.m_Flags &= ~KARON_FLAG_BACKWARD;
                }
            } else if (senkaron->m_ToEscape) {
                karon.m_State = KARON_STATE_GONE;
            } else if (senkaron->m_AttackStart) {
                karon.m_Wait -= pouch::g_PouchData->fieldTimeStep;
            }
            break;

        case KARON_STATE_CHASE: {
            f32 hx = g_HammerHitX - pose->pos.get_x();
            f32 hz = g_HammerHitZ - pose->pos.get_z();
            // Within 5.4 of the hammer (or Mario).
            if (hz * hz + hx * hx + 0.0f < 29.160002f) {
                g_IntoBasePoint++;
            }
            pose->texId = n % 12;
            if (senkaron->m_ToEscape || senkaron->m_MesPushing) {
                f32 ex = pose->pos.get_x() - mario->m_Position.get_x();
                f32 ez = pose->pos.get_z() - mario->m_Position.get_z();
                f32 len = std::sqrt(ex * ex + ez * ez);
                if (len > 0.0f) {
                    karon.m_VelX = (ex / len) * 0.25f;
                    karon.m_VelZ = (ez / len) * 0.25f;
                } else {
                    karon.m_VelX = 0.25f;
                    karon.m_VelZ = 0.0f;
                }
                pose->dir = karon.m_VelX <= 0.0f ? 270.0f : 90.0f;
                karon.m_State = KARON_STATE_LEAVE;
                karon.m_Wait = 300.0f;
                break;
            }
            // Knocked flying by the hammer's impact or its spin within 8 of it, or blown by the
            // wind of the field object at manager 0x28 -> 0x68 in its state 5 ("wind_hit"; a push
            // of 0.1 away from it and SE_EVT_las_KRNG_Damage_FlyOff_CLDA).
            f32 push = 0.0f;
            bool hit = false;
            f32 dx = pose->pos.get_x() - mario->m_Position.get_x();
            f32 dz = pose->pos.get_z() - mario->m_Position.get_z();
            wld::fld::player::Player* p = wld::fld::g_Manager->m_PlayerManager->find("mario");
            wld::fld::party::Party* party = wld::fld::g_Manager->m_PartyManager->m_Following;
            if (party != nullptr) {
                if (IsChrShape(p, "hammer_impact") && (p->m_Flags->action & 2)) {
                    const math::Vec3& head = p->m_SystemCtrl->hammerHeadPos;
                    f32 ix = head.get_x() - pose->pos.get_x();
                    f32 iz = head.get_z() - pose->pos.get_z();
                    if (std::sqrt(ix * ix + iz * iz) < 8.0f) {
                        g_HammerHitCnt++;
                        hit = true;
                    }
                }
                if (!hit && IsChrShape(p, "hammer_kaiten")) {
                    f32 kx = p->m_Position.get_x() - pose->pos.get_x();
                    f32 kz = p->m_Position.get_z() - pose->pos.get_z();
                    if (std::sqrt(kx * kx + kz * kz) < 8.0f) {
                        g_HammerHitCnt++;
                        hit = true;
                    }
                }
                if (!hit) {
                    if (party->m_PartyMemberType == 5) {
                        if (IsChrShape(party, "wind_hit")) {
                            wld::fld::player::Player* p2 = wld::fld::g_Manager->m_PlayerManager->find("mario");
                            f32 windDist = 0.0f;
                            if (p2 != nullptr && wld::fld::g_Manager->m_PartyManager->isInCloudWind(
                                                     math::Vec3(pose->pos.get_x(), 1.0f, pose->pos.get_z()))) {
                                f32 deg = math::CorrectDeg(
                                    wld::AngleABf(p2->m_Position.get_x(), p2->m_Position.get_z(),
                                                  pose->pos.get_x(), pose->pos.get_z()) -
                                    p2->m_Direction.m_Angle);
                                windDist = std::fabs(wld::CosRad(deg * 3.1415927f / 180.0f)) * 100.0f;
                            }
                            if (std::fabs(pose->pos.get_x() - party->m_Position.get_x()) < windDist &&
                                std::fabs(pose->pos.get_z() - party->m_Position.get_z()) < 3.0f) {
                                f32 dir = party->m_Direction.isLeft() ? 270.0f : 90.0f;
                                if (dir < 180.0f) {
                                    if (pose->pos.get_x() > party->m_Position.get_x()) {
                                        snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_CLDA",
                                                         snd::fnd::Vec3(pose->pos.get_x(), pose->pos.get_y(),
                                                                        pose->pos.get_z()),
                                                         snd::Fade(0.0f), 0.0f, 1.0f);
                                        push = -0.1f;
                                        hit = true;
                                    }
                                } else {
                                    if (pose->pos.get_x() < party->m_Position.get_x()) {
                                        snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_CLDA",
                                                         snd::fnd::Vec3(pose->pos.get_x(), pose->pos.get_y(),
                                                                        pose->pos.get_z()),
                                                         snd::Fade(0.0f), 0.0f, 1.0f);
                                        push = 0.1f;
                                        hit = true;
                                    }
                                }
                            }
                        }
                    } else if (party->m_PartyMemberType == 2) {
                        if ((p->m_Flags->action & 0x2800) != 0) {
                            f32 kx = party->m_Position.get_x() - pose->pos.get_x();
                            f32 kz = party->m_Position.get_z() - pose->pos.get_z();
                            if (std::sqrt(kx * kx + kz * kz) < 2.4f) {
                                snd::se::PlayPos("", "SE_EVT_las_KRNG_Damage_FlyOff_1",
                                                 snd::fnd::Vec3(pose->pos.get_x(), pose->pos.get_y(),
                                                                pose->pos.get_z()),
                                                 snd::Fade(0.0f), 0.0f, 1.0f);
                                push = pose->pos.get_x() < party->m_Position.get_x() ? -0.1f : 0.1f;
                                hit = true;
                            }
                        }
                    } else if (party->m_PartyMemberType == 3) {
                        if (IsChrShape(party, "blast_hit")) {
                            f32 bx = party->m_Position.get_x() - pose->pos.get_x();
                            f32 bz = party->m_Position.get_z() - pose->pos.get_z();
                            if (std::sqrt(bx * bx + bz * bz) < 8.0f) {
                                g_HammerHitCnt++;
                                s_HitSounded = true;
                                push = pose->pos.get_x() > party->m_Position.get_x() ? 0.1f : -0.1f;
                                hit = true;
                            }
                        }
                    }
                }
            }
            if (hit) {
                f32 dist = std::sqrt(dx * dx + dz * dz);
                if (dist > 0.0f) {
                    karon.m_VelX = push + ((dx * 3.0f) / dist) * 0.1f;
                    karon.m_VelZ = ((dz * 3.0f) / dist) * 0.1f;
                } else {
                    karon.m_VelX = push;
                    karon.m_VelZ = 0.0f;
                }
                karon.m_Gravity = math::Randf(0.15f, 0.35f);
                karon.m_State = KARON_STATE_FLY;
                break;
            }
            if (std::fabs(dz) < 2.0f) {
                f32 halfW = mario->m_HitWidth * 0.5f;
                f32 mx = mario->m_Position.get_x();
                f32 px = pose->pos.get_x();
                if (px > 54.0f) {
                    if (px > mx - halfW - 1.0f && px < mx + 3.0f * halfW) {
                        senkaron->m_PushFlags |= 1;
                    }
                } else {
                    if (px > mx - 3.0f * halfW && px < mx + halfW + 1.0f) {
                        senkaron->m_PushFlags |= 2;
                    }
                }
            }
            if (mario->m_StopWait->isStop()) {
                senkaron->m_PushFlags |= 4;
            }
            pose->dir = mario->m_Position.get_x() <= pose->pos.get_x()
                            ? ((karon.m_Flags & KARON_FLAG_BACKWARD) ? 90.0f : 270.0f)
                            : ((karon.m_Flags & KARON_FLAG_BACKWARD) ? 270.0f : 90.0f);
            f32 step = pouch::g_PouchData->fieldTimeStep;
            karon.m_Wait -= step;
            if (karon.m_Wait <= 0.0f) {
                f32 dist = std::sqrt(dx * dx + dz * dz);
                karon.m_Wait = 60.0f;
                if (dist > 0.0f && (karon.m_Flags & KARON_FLAG_CROWDED) == 0) {
                    karon.m_VelX = -(dx / dist) * 0.1f + math::Randf(-0.05f, 0.05f);
                    karon.m_VelZ = -(dz / dist) * 0.1f + math::Randf(-0.05f, 0.05f);
                }
            }
            if ((karon.m_Flags & KARON_FLAG_CROWDED) == 0) {
                f32 x = pose->pos.get_x() + karon.m_VelX * step;
                f32 z = pose->pos.get_z() + karon.m_VelZ * step;
                if (x < -3.0f) {
                    x = -3.0f;
                } else if (x > 113.0f) {
                    x = 113.0f;
                }
                if (z < -27.0f) {
                    z = -27.0f;
                } else if (z > 27.0f) {
                    z = 27.0f;
                }
                pose->pos.set_x(x);
                pose->pos.set_z(z);
            }
            break;
        }

        case KARON_STATE_FLY:
            pose->flags |= 4;
            if (pose->pos.get_y() <= -10.0f) {
                pose->pos.set_x(math::Randf(-3.0f, 113.0f));
                pose->pos.set_y(20.0f);
                pose->pos.set_z(math::Randf(-27.0f, 27.0f));
                pose->flags &= ~4;
                pose->dir = math::Randf(360.0f);
                karon.m_State = KARON_STATE_DROP;
                karon.m_Gravity = 0.0f;
                karon.m_Wait = math::Randf(1.0f, 1000.0f);
            } else {
                for (f32 left = pouch::g_PouchData->fieldTimeStep; left > 0.0f;) {
                    f32 step = std::fmin(left, 1.0f);
                    pose->pos.set_x(pose->pos.get_x() + step * karon.m_VelX);
                    pose->pos.set_y(pose->pos.get_y() + step * karon.m_Gravity);
                    pose->pos.set_z(pose->pos.get_z() + step * karon.m_VelZ);
                    karon.m_Gravity -= step * 0.03f;
                    left -= step;
                }
                pose->texId = 12;
            }
            break;

        case KARON_STATE_LEAVE:
            if (karon.m_Wait <= 0.0f) {
                karon.m_State = KARON_STATE_GONE;
            } else {
                f32 step = pouch::g_PouchData->fieldTimeStep;
                pose->pos.set_x(pose->pos.get_x() + karon.m_VelX * step);
                pose->pos.set_z(pose->pos.get_z() + karon.m_VelZ * step);
                karon.m_Wait -= step;
            }
            pose->texId = 0;
            break;

        case KARON_STATE_GONE:
            pose->flags &= ~1;
            break;

        default:
            break;
        }
    }

    if (g_HammerHitCnt >= 1) {
        if (IsChrShape(mario, "hammer_impact") && (mario->m_Flags->action & 2)) {
            PlayFlyOffSe(mario->m_SystemCtrl->hammerHeadPos);
        }
        if (s_HitSounded) {
            PlayFlyOffSe(wld::fld::g_Manager->m_PartyManager->m_Following->m_Position);
        }
    }

    if (((senkaron->m_PushFlags & 1) && mario->m_Position.get_x() > 54.0f) ||
        ((senkaron->m_PushFlags & 2) && mario->m_Position.get_x() < 54.0f)) {
        f32 dx = 54.0f - mario->m_Position.get_x();
        f32 dz = 0.0f - mario->m_Position.get_z();
        f32 dist = std::sqrt(dx * dx + dz * dz);
        if (std::strcmp(mario->m_Jump.data->name, "mario_jabarajump") == 0) {
            senkaron->m_JabaraJump = true;
        }
        if (mario->m_StatusFlags & 1) {
            senkaron->m_JabaraJump = false;
        }
        wld::fld::player::Player* p =
            static_cast<wld::fld::player::PlayerStateManager*>(mario->m_StateManager.get())->m_Player;
        f32 pushSpeed = 0.0f;
        if (!(p->m_StopWait->flags & wld::fld::player::STOP_WAIT_AIR) && p->m_Hammer->m_State == 0 &&
            !senkaron->m_JabaraJump) {
            f32 base = 0.0f;
            f32 range = 0.0f;
            bool doPush = true;
            if (p->m_MoveSpeed > 0.0f && p->m_MoveSpeed <= p->getWalkSpeed()) {
                base = 3.0f;
                range = 0.5f;
            } else if (p->m_MoveSpeed > 0.0f && p->m_MoveSpeed <= p->getRunSpeed()) {
                base = 3.8f;
                range = 4.3f - 3.8f;
            } else if (mario->m_StatusFlags & 1) {
                base = 1.7f;
                range = 0.5f;
            } else {
                doPush = false;
            }
            if (doPush) {
                pushSpeed = base + RandUnit() * range;
            }
        }
        f32 vx = (dx / dist) * pushSpeed * 0.1f;
        f32 vz = (dz / dist) * pushSpeed * 0.1f;
        f32 rem = std::sqrt((54.0f - mario->m_Position.get_x()) * (54.0f - mario->m_Position.get_x()) +
                            (0.0f - mario->m_Position.get_z()) * (0.0f - mario->m_Position.get_z()));
        if (rem < std::sqrt(vx * vx + vz * vz)) {
            mario->m_MovePower = math::Vec3();
            mario->m_Position = math::Vec3(54.0f, 0.0f, 0.0f);
        } else {
            mario->m_MovePower = math::Vec3(vx, 0.0f, vz);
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
