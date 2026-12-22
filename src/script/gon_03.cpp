// The script namespace `gon_03`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/player/hammer.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "math/matrix.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"

#include <cmath>
#include <random>

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace gon_03 {

// The state of the senkaron (Sir Swoop's hammer bros. fight) the event sets up.
struct Senkaron {
    bool m_AttackStart;   // senkaronAttackStart
    bool m_ToEscape;      // senkaronToEscape
    bool m_MesPushing;    // senkaronFlagOnMesPushing, senkaronFlagOffMesPushing
    bool m_MarioPushed;   // senkaronGetMarioPushedFlag
    f32 m_HammerHitX;     // 0x4: where the hammer last hit (senkaronGetHammerHitCnt)
    f32 m_HammerHitY;     // 0x8
    f32 m_HammerHitZ;     // 0xc
    s32 m_IntoBasePoint;  // 0x10: senkaronGetIntoBasePoint
    s32 m_HammerHitCnt;   // 0x14: senkaronGetHammerHitCnt
    f32 m_Timer;          // 0x18: how long Mario has been past x 72
    bool m_HammerHit;     // 0x1c: the hammer has hit; m_HammerHitX to Z keep where
};

// 0x7102609a58. Hidden: defined here, as in main, so ThinLTO internalises it and stops reloading it
// across unrelated stores.
__attribute__((visibility("hidden"))) Senkaron* g_Senkaron = nullptr;

// The crowd's set-up and update.
void initSenkaron();
void updateSenkaron();

// One bony beetle of the crowd (0x18 bytes; one per NPC, 0x7102609a50).
struct Karon {
    s8 state;    // 0x00: KARON_STATE_*
    f32 wait;    // 0x04: frames before it drops in, or before it turns
    f32 velX;    // 0x08
    f32 velY;    // 0x0c
    f32 velZ;    // 0x10
    u32 flags;   // 0x14: KARON_FLAG_*
};
const s8 KARON_STATE_DROP = 0;     // waiting, then dropping into the arena
const s8 KARON_STATE_CHASE = 1;    // walking after Mario
const s8 KARON_STATE_FLY = 'a';    // knocked flying by the hammer
const s8 KARON_STATE_LEAVE = 'b';  // running off
const s8 KARON_STATE_GONE = 'c';
const u32 KARON_FLAG_BACKWARD = 1;  // faces away from where it walks

// 0x7102609a50. Hidden: defined here, as in main, so ThinLTO internalises it and stops reloading it
// across unrelated stores.
__attribute__((visibility("hidden"))) Karon* g_Karons = nullptr;

}  // namespace gon_03

// A position the natives place things from (the map's base point).
static math::Vec3 s_BasePos(35.0f, 0.0f, 0.0f);

// A random value from 0 to 1 in 32767ths.
static inline f32 Rand01() {
    return static_cast<f32>(std::uniform_int_distribution<s32>(0, 0x7fff)(math::g_RandomEngine)) / 32767.0f;
}

// Mario's hammer hits with its impact shape: the shape is out and Mario is swinging.
static inline bool IsHammerImpact(wld::fld::player::Player* mario) {
    collision::hit::ShapeObj* shape =
        reinterpret_cast<collision::object::ObjRoot*>(mario->m_HitShape)->FindShape("hammer_impact");
    bool ownerOn = true;
    if (collision::object::ObjRoot* owner = shape->m_Owner) {
        bool enabled = owner->m_Enabled;
        bool active = owner->m_Active;
        ownerOn = enabled && active;
    }
    return ownerOn && shape->m_Enabled && shape->m_Active && (mario->m_Flags->action & 2);
}

// Sets up the crowd: the state and the beetles, each hidden above the arena at a random place,
// waiting a random time to drop in.
// 0x7100a32510
void gon_03::initSenkaron() {
    wld::fld::nannpc::MassNpc* pose = wld::fld::nannpc::GetMassWork().table.get();
    g_Senkaron = static_cast<Senkaron*>(g_ScriptAllocator.Allocate(sizeof(Senkaron), 0x20));
    g_Karons = static_cast<Karon*>(g_ScriptAllocator.Allocate(1000 * sizeof(Karon), 0x20));
    for (s32 i = wld::fld::nannpc::GetMassWork().num - 1; i >= 0; i--, pose++) {
        pose->flags = 3;
        pose->dir = Rand01() * 360.0f + 0.0f;
        pose->mtx = math::Mtx43::Identity();
        f32 x = Rand01() * 760.0f - 385.0f;
        pose->pos.set_x(s_BasePos.get_x() + x * 0.1f);
        pose->pos.set_y(s_BasePos.get_y() + 20.0f);
        f32 z = Rand01() * 265.0f - 125.0f;
        f32 baseZ = s_BasePos.get_z();
        pose->dir = 90.0f;
        Karon& karonDrop = g_Karons[i];
        pose->pos.set_z(baseZ + z * 0.1f);
        karonDrop.state = KARON_STATE_DROP;
        f32 wait = Rand01() * 49.0f + 1.0f;
        Karon& karon = g_Karons[i];
        karon.velY = -0.5f;
        karon.wait = wait;
    }
    Senkaron* senkaron = g_Senkaron;
    senkaron->m_AttackStart = false;
    senkaron->m_ToEscape = false;
    senkaron->m_Timer = 0.0f;
    senkaron->m_HammerHit = false;
    senkaron->m_HammerHitX = 0.0f;
    senkaron->m_HammerHitY = -1000.0f;
    senkaron->m_HammerHitZ = 0.0f;
    senkaron->m_IntoBasePoint = 0;
    senkaron->m_HammerHitCnt = 0;
}

// Sends a beetle flying from the hammer: away from Mario plus `push`, up and a little off.
static inline void FlyOff(s32 n, const wld::fld::nannpc::MassNpc& pose,
                          wld::fld::player::Player* mario, f32 push) {
    math::Vec3 diff = pose.pos - mario->m_Position;
    f32 dist = std::sqrt(diff.get_x() * diff.get_x() + diff.get_z() * diff.get_z());
    gon_03::g_Karons[n].velX = push + diff.get_x() * 0.3f / dist;
    gon_03::g_Karons[n].velY = Rand01() * 0.5f + 0.5f;
    f32 velZ = Rand01() * 1.5f - 0.5f;
    gon_03::g_Karons[n].state = gon_03::KARON_STATE_FLY;
    gon_03::g_Karons[n].velZ = velZ;
}

// The crowd's frame: the beetles drop in, chase and push Mario, are knocked flying by his hammer
// (counted, and the first hit sounds) and run off once the event lets them; Mario is pushed
// towards the base point.
// 0x7100a32820
void gon_03::updateSenkaron() {
    wld::fld::nannpc::MassNpc* pose = wld::fld::nannpc::GetMassWork().table.get();
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    f32 width = mario->m_HitWidth;
    g_Senkaron->m_MarioPushed = false;
    // Where the first beetle knocked flying this frame was (y -1000: none).
    snd::fnd::Vec3 hitPos(-1000.0f, -1000.0f, -1000.0f);
    if (IsHammerImpact(mario)) {
        math::Vec3 head = mario->m_SystemCtrl->hammerHeadPos;
        g_Senkaron->m_HammerHitX = head.get_x();
        g_Senkaron->m_HammerHit = true;
        g_Senkaron->m_HammerHitY = head.get_y();
        g_Senkaron->m_HammerHitZ = head.get_z();
    }
    if (!g_Senkaron->m_HammerHit) {
        g_Senkaron->m_HammerHitX = mario->m_Position.get_x();
        g_Senkaron->m_HammerHitY = mario->m_Position.get_y();
        g_Senkaron->m_HammerHitZ = mario->m_Position.get_z();
    }
    g_Senkaron->m_IntoBasePoint = 0;
    g_Senkaron->m_HammerHitCnt = 0;
    // How long Mario has been past x 72.
    if (mario->m_Position.get_x() >= 72.0f) {
        g_Senkaron->m_Timer += pouch::g_PouchData->fieldTimeStep;
    } else {
        g_Senkaron->m_Timer = 0.0f;
    }

    width *= 0.5f;
    for (s32 n = wld::fld::nannpc::GetMassWork().num - 1; n >= 0; n--, pose++) {
        switch (g_Karons[n].state) {
        case KARON_STATE_DROP: {
            Karon& karon = g_Karons[n];
            pose->flags &= ~1;
            pose->texId = n % 12;
            if (g_Senkaron->m_ToEscape) {
                pose->pos.set_y(s_BasePos.get_y() + 20.0f);
                pose->pos.set_z(s_BasePos.get_z() + 100.0f);
                karon.wait = 0.0f;
                karon.state = KARON_STATE_GONE;
            } else if (karon.wait > 0.0f) {
                if (g_Senkaron->m_AttackStart) {
                    karon.wait -= pouch::g_PouchData->fieldTimeStep;
                }
            } else {
                pose->flags |= 1;
                for (f32 left = pouch::g_PouchData->fieldTimeStep; left > 0.0f;) {
                    f32 step = std::fmin(left, 1.0f);
                    f32 y = pose->pos.get_y();
                    pose->pos.set_y(y + g_Karons[n].velY);
                    g_Karons[n].velY += step * -0.3f * 0.1f;
                    f32 floor = s_BasePos.get_y() + 19.0f;
                    if (pose->pos.get_y() <= floor && floor < y) {
                        snd::se::PlayPos("", "SE_EVT_gon_KRNG_Drop",
                                         snd::fnd::Vec3(pose->pos.get_x(), pose->pos.get_y(), pose->pos.get_z()),
                                         snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    left -= step;
                }
                if (pose->pos.get_y() < s_BasePos.get_y() + 0.0f) {
                    pose->pos.set_y(s_BasePos.get_y() + 0.0f);
                    g_Karons[n].state = KARON_STATE_CHASE;
                    g_Karons[n].wait = 0.0f;
                    g_Karons[n].flags &= static_cast<u16>(~KARON_FLAG_BACKWARD);
                }
            }
            break;
        }

        case KARON_STATE_CHASE: {
            // Within 5.4 of the hammer (or Mario).
            f32 distSq =
                (math::Vec3(g_Senkaron->m_HammerHitX, 0.0f, g_Senkaron->m_HammerHitZ) - pose->pos.XZ()).LengthSquared();
            if (std::isnan(distSq)) {
                distSq = 0.0f;
            }
            if (distSq < 5.4f * 5.4f) {
                g_Senkaron->m_IntoBasePoint++;
            }
            pose->texId = n % 12;
            if (g_Senkaron->m_ToEscape) {
                Karon& karon = g_Karons[n];
                karon.velX = 0.0f;
                karon.velZ = std::uniform_real_distribution<f32>(0.4f, 0.8f)(math::g_RandomEngine);
                pose->dir = std::uniform_real_distribution<f32>(0.0f, 1000.0f)(math::g_RandomEngine) < 500.0f
                                ? 90.0f
                                : 270.0f;
                karon.state = KARON_STATE_LEAVE;
                karon.wait = 300.0f;
                break;
            }
            if (g_Senkaron->m_MesPushing) {
                break;
            }
            {
                const u8* mgrPtr = *reinterpret_cast<const u8* const*>(
                    reinterpret_cast<const u8*>(wld::fld::g_Manager) + 0x28);
                const u8* obj = *reinterpret_cast<const u8* const*>(mgrPtr + 0x68);
                if (obj != nullptr) {
                    bool doFly = false;
                    bool hitByObj = false;
                    f32 push = 0.0f;
                    wld::fld::player::Player* mario2 = wld::fld::g_Manager->m_PlayerManager->find("mario");
                    math::Vec3 posePos = pose->pos;
                    if (IsHammerImpact(mario2) &&
                        std::sqrt((mario2->m_SystemCtrl->hammerHeadPos - posePos).get_x() *
                                      (mario2->m_SystemCtrl->hammerHeadPos - posePos).get_x() +
                                  (mario2->m_SystemCtrl->hammerHeadPos - posePos).get_z() *
                                      (mario2->m_SystemCtrl->hammerHeadPos - posePos).get_z()) < 8.0f) {
                        g_Senkaron->m_HammerHitCnt++;
                        doFly = true;
                    } else if (*reinterpret_cast<const s32*>(obj + 0x2610) == 2 &&
                               (mario2->m_Flags->action & 0x2800) != 0) {
                        const math::Vec3& objPos = *reinterpret_cast<const math::Vec3*>(obj + 0x30);
                        f32 len = (objPos - math::Vec3(posePos.get_x(), pose->pos.get_y(), posePos.get_z())).Length();
                        if (std::isnan(len)) {
                            len = 0.0f;
                        }
                        if (len < 2.4f) {
                            snd::se::PlayPos("", "SE_EVT_gon_KRNG_Damage_FlyOff_1",
                                             snd::fnd::Vec3(posePos.get_x(), pose->pos.get_y(), posePos.get_z()),
                                             snd::Fade(0.0f), 0.0f, 1.0f);
                            push = posePos.get_x() < objPos.get_x() ? 0.1f : -0.1f;
                            hitByObj = true;
                            doFly = true;
                        }
                    }
                    if (doFly) {
                        FlyOff(n, *pose, mario, push);
                        if (!hitByObj && hitPos.y <= -1000.0f) {
                            hitPos.z = pose->pos.get_z();
                            hitPos.x = pose->pos.get_x();
                            hitPos.y = pose->pos.get_y();
                        }
                        break;
                    }
                }
            }
            // Pushing Mario: right in front of him, or around him once he has held out long.
            if (g_Senkaron->m_Timer >= 60.0f) {
                math::Vec3 diff = pose->pos - mario->m_Position;
                if (diff.get_x() > -(width + 1.5f) && diff.get_x() < width + 1.5f &&
                    diff.get_z() > -2.0f && diff.get_z() < 2.0f) {
                    g_Senkaron->m_MarioPushed = true;
                }
            } else {
                if (pose->pos.get_x() > width + mario->m_Position.get_x() - 1.0f &&
                    pose->pos.get_x() < width * 3.0f + mario->m_Position.get_x() &&
                    pose->pos.get_z() > mario->m_Position.get_z() - 2.0f &&
                    pose->pos.get_z() < mario->m_Position.get_z() + 2.0f) {
                    g_Senkaron->m_MarioPushed = true;
                }
            }
            f32 mx = mario->m_Position.get_x();
            // FAKE: keeps mario->m_Position.x scalar (ldr s1; fcmp s0, s1; fsub s10, s0, s1) instead of
            // folding into vector ldr q1 + fcmge/mvn/xtn/umov (+0xd5c..+0xd9c) and fmul v0.4s (+0xdd4).
            FAKE_VALUE_FP(mx);
            f32 forward = (g_Karons[n].flags & KARON_FLAG_BACKWARD) ? 270.0f : 90.0f;
            f32 backward = (g_Karons[n].flags & KARON_FLAG_BACKWARD) ? 90.0f : 270.0f;
            if (pose->pos.get_x() >= mx) {
                pose->dir = forward;
            } else {
                pose->dir = backward;
            }
            f32 velX;
            f32 wait = g_Karons[n].wait;
            if (wait <= 0.0f) {
                // A new heading: towards Mario, a little off.
                f32 dx = pose->pos.get_x() - mx;
                math::Vec3 diff = pose->pos - mario->m_Position;
                // FAKE: keeps `fsub v2.4s, v0.4s, v1.4s` for `dz` instead of scalar `ldr s1, [x8, #0x38]`.
                FAKE_KEEP_VECTOR(diff._v);
                f32 dz = diff.get_z();
                f32 dist10 = std::sqrt(dx * dx + dz * dz) * 10.0f;
                s32 turn = static_cast<s32>(Rand01() * 50.0f + 0.0f);
                g_Karons[n].velX = (Rand01() - 0.5f) * 0.1f;
                f32 offZ = Rand01();
                Karon& karon = g_Karons[n];
                if (turn == 1) {
                    karon.flags |= KARON_FLAG_BACKWARD;
                } else {
                    karon.flags &= static_cast<u16>(~KARON_FLAG_BACKWARD);
                }
                wait = 60.0f;
                karon.wait = 60.0f;
                velX = karon.velX - (dx / dist10) * 0.1f;
                karon.velX = velX;
                karon.velZ = (offZ - 0.5f) * 0.1f - (dz / dist10) * 0.1f;
            } else {
                velX = g_Karons[n].velX;
            }
            g_Karons[n].wait = wait - pouch::g_PouchData->fieldTimeStep;
            pose->pos.set_x(pose->pos.get_x() + velX * pouch::g_PouchData->fieldTimeStep);
            pose->pos.set_z(pose->pos.get_z() + g_Karons[n].velZ * pouch::g_PouchData->fieldTimeStep);
            // Kept in the arena.
            if (pose->pos.get_x() > s_BasePos.get_x() + 37.5f) {
                pose->pos.set_x(s_BasePos.get_x() + 37.5f);
            }
            if (pose->pos.get_x() < s_BasePos.get_x() - 38.5f) {
                pose->pos.set_x(s_BasePos.get_x() - 38.5f);
            }
            if (pose->pos.get_z() > s_BasePos.get_z() + 14.0f) {
                pose->pos.set_z(s_BasePos.get_z() + 14.0f);
            }
            if (pose->pos.get_z() < s_BasePos.get_z() - 12.5f) {
                pose->pos.set_z(s_BasePos.get_z() - 12.5f);
            }
            break;
        }

        case KARON_STATE_FLY:
            pose->flags |= 4;
            if (pose->pos.get_y() > s_BasePos.get_y() - 10.0f) {
                Karon& karon = g_Karons[n];
                for (f32 left = pouch::g_PouchData->fieldTimeStep; left > 0.0f;) {
                    f32 step = std::fmin(left, 1.0f);
                    pose->pos.set_x(pose->pos.get_x() + step * karon.velX);
                    pose->pos.set_y(pose->pos.get_y() + step * karon.velY);
                    pose->pos.set_z(pose->pos.get_z() + step * karon.velZ);
                    if (pose->pos.get_z() <= s_BasePos.get_z() - 12.5f) {
                        pose->pos.set_z(s_BasePos.get_z() - 12.5f);
                    }
                    karon.velY += step * -0.3f * 0.1f;
                    left -= step;
                }
                pose->texId = 12;
            } else {
                // Fallen out: back to drop in again.
                f32 x = Rand01() * 760.0f - 385.0f;
                pose->pos.set_x(s_BasePos.get_x() + x * 0.1f);
                pose->pos.set_y(s_BasePos.get_y() + 20.0f);
                f32 z = Rand01() * 265.0f - 125.0f;
                f32 baseZ = s_BasePos.get_z();
                pose->pos.set_z(baseZ + z * 0.1f);
                f32 dir = Rand01() * 360.0f + 0.0f;
                pose->flags &= ~4;
                pose->dir = dir;
                g_Karons[n].state = KARON_STATE_DROP;
                f32 wait = Rand01() * 999.0f + 1.0f;
                g_Karons[n].velY = 0.0f;
                g_Karons[n].wait = wait;
            }
            break;

        case KARON_STATE_LEAVE:
            if (g_Karons[n].wait <= 0.0f) {
                g_Karons[n].state = KARON_STATE_GONE;
            } else {
                pose->pos.set_x(pose->pos.get_x() + g_Karons[n].velX * pouch::g_PouchData->fieldTimeStep);
                pose->pos.set_z(pose->pos.get_z() + g_Karons[n].velZ * pouch::g_PouchData->fieldTimeStep);
                g_Karons[n].wait -= pouch::g_PouchData->fieldTimeStep;
            }
            pose->texId = 0;
            break;
        }
    }

    if (hitPos.y > -1000.0f) {
        snd::se::PlayPos("", "SE_EVT_gon_KRNG_Hammer_Hit", hitPos, snd::Fade(0.0f), 0.0f, 1.0f);
    }

    if (!g_Senkaron->m_MarioPushed) {
        return;
    }

    // Mario is pushed towards the base point (39 left of it), the faster the more he resists.
    f32 dx = (s_BasePos.get_x() / 0.1f - 390.0f) - mario->m_Position.get_x() / 0.1f;
    f32 dz = (s_BasePos.get_z() / 0.1f + 0.0f) - mario->m_Position.get_z() / 0.1f;
    f32 dist = std::sqrt(dx * dx + dz * dz);
    f32 speed = 0.0f;
    wld::fld::player::Player* mario2 = wld::fld::player::GetMario();
    if (mario2 == nullptr ||
        mario2->m_StateManager->m_Current->m_Id != wld::fld::player::STATE_PARTY_ABILITY) {
        wld::fld::player::PlayerStateManager* sm = mario->getStateManager();
        if ((sm->m_Player->m_StopWait->flags & wld::fld::player::STOP_WAIT_AIR) == 0 &&
            sm->m_Player->m_Hammer->m_State == wld::fld::player::HAMMER_STATE_NONE) {
            if (mario->m_Position.get_y() >= 0.01f) {
                speed = Rand01() * 0.5f + 2.3f;
            } else {
                f32 moveSpeed = sm->m_Player->m_MoveSpeed;
                if (!(moveSpeed <= 0.0f) && moveSpeed <= sm->m_Player->getWalkSpeed()) {
                    speed = Rand01() * 0.5f + 2.0f;
                } else {
                    if (!(moveSpeed <= 0.0f) && moveSpeed <= sm->m_Player->getRunSpeed()) {
                    }
                    wld::fld::player::PlayerStateManager* sm2 = mario->getStateManager();
                    f32 moveSpeed2 = sm2->m_Player->m_MoveSpeed;
                    bool isRun = !(moveSpeed2 <= 0.0f) &&
                                 !(moveSpeed2 <= sm2->m_Player->getWalkSpeed()) &&
                                 moveSpeed2 <= sm2->m_Player->getRunSpeed();
                    f32 r = Rand01();
                    if (isRun) {
                        // FAKE: keeps `cbz w19` + shared `fmul; fmov; fadd` tail (0x121c..0x124c) instead of
                        // folding into `fcsel` (matches main's yHigh/run/default tail merge and cold walk tail).
                        FAKE_NEW_BLOCK();
                        speed = r * (3.3f - 2.8f) + 2.8f;
                    } else {
                        speed = r * (1.2f - 0.7f) + 0.7f;
                    }
                }
            }
        }
    }
    f32 step = pouch::g_PouchData->fieldTimeStep;
    mario->m_Position.set_x(mario->m_Position.get_x() + (dx / dist) * speed * step * 0.1f);
    mario->m_Position.set_z(mario->m_Position.get_z() + (dz / dist) * speed * step * 0.1f);
}

// The thousand bony beetles of the senkaron.
static const wld::fld::nannpc::Entry s_Entries[] = {
    {"ホネノコ1000体", "N_RunA1", 0.0f},
    {"ホネノコ1000体", "N_RunA1", 2.0f},
    {"ホネノコ1000体", "N_RunA1", 4.0f},
    {"ホネノコ1000体", "N_RunA1", 6.0f},
    {"ホネノコ1000体", "N_RunA1", 8.0f},
    {"ホネノコ1000体", "N_RunA1", 10.0f},
    {"ホネノコ1000体", "N_RunA1", 12.0f},
    {"ホネノコ1000体", "N_RunA1", 14.0f},
    {"ホネノコ1000体", "N_RunA1", 16.0f},
    {"ホネノコ1000体", "N_RunA1", 18.0f},
    {"ホネノコ1000体", "N_RunA1", 20.0f},
    {"ホネノコ1000体", "N_RunA1", 22.0f},
    {"ホネノコ1000体", "N_DamageA1", 0.0f},
    {nullptr, nullptr, 0.0f},
};

static void senkaron_entry_event() {
    wld::fld::nannpc::SetupWithCount(1000, s_Entries, gon_03::initSenkaron, gon_03::updateSenkaron, nullptr);
    as::Context::current()->done();
}

static void senkaronToEscape() {
    gon_03::g_Senkaron->m_ToEscape = true;
    as::Context::current()->done();
}

static void senkaronFlagOnMesPushing() {
    gon_03::g_Senkaron->m_MesPushing = true;
    as::Context::current()->done();
}

static void senkaronFlagOffMesPushing() {
    gon_03::g_Senkaron->m_MesPushing = false;
    as::Context::current()->done();
}

static void senkaronAttackStart() {
    gon_03::g_Senkaron->m_AttackStart = true;
    as::Context::current()->done();
}

static void senkaronGetMarioPushedFlag(bool& bFlag) {
    bFlag = gon_03::g_Senkaron->m_MarioPushed;
    as::Context::current()->done();
}

static s32 senkaronGetHammerHitCnt(math::Vec3& pos) {
    pos = math::Vec3(gon_03::g_Senkaron->m_HammerHitX, gon_03::g_Senkaron->m_HammerHitY, gon_03::g_Senkaron->m_HammerHitZ);
    as::Context::current()->done();
    return gon_03::g_Senkaron->m_HammerHitCnt;
}

static s32 senkaronGetIntoBasePoint() {
    as::Context::current()->done();
    return gon_03::g_Senkaron->m_IntoBasePoint;
}


// The script API of namespace `gon_03`.
static as::RegisterGlobalFunction s_senkaron_entry_event("gon_03", asFUNCTION(senkaron_entry_event), "void senkaron_entry_event()");
static as::RegisterGlobalFunction s_senkaronToEscape("gon_03", asFUNCTION(senkaronToEscape), "void senkaronToEscape()");
static as::RegisterGlobalFunction s_senkaronFlagOnMesPushing("gon_03", asFUNCTION(senkaronFlagOnMesPushing), "void senkaronFlagOnMesPushing()");
static as::RegisterGlobalFunction s_senkaronFlagOffMesPushing("gon_03", asFUNCTION(senkaronFlagOffMesPushing), "void senkaronFlagOffMesPushing()");
static as::RegisterGlobalFunction s_senkaronAttackStart("gon_03", asFUNCTION(senkaronAttackStart), "void senkaronAttackStart()");
static as::RegisterGlobalFunction s_senkaronGetMarioPushedFlag("gon_03", asFUNCTION(senkaronGetMarioPushedFlag), "void senkaronGetMarioPushedFlag(bool& bFlag)");
static as::RegisterGlobalFunction s_senkaronGetIntoBasePoint("gon_03", asFUNCTION(senkaronGetIntoBasePoint), "as_s32 senkaronGetIntoBasePoint()");
static as::RegisterGlobalFunction s_senkaronGetHammerHitCnt("gon_03", asFUNCTION(senkaronGetHammerHitCnt), "as_s32 senkaronGetHammerHitCnt(math::Vec3& pos)");
