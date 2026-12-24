// The script namespace `gon_03`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/ext_pose.h"
#include "script/game.h"
#include "wld/fld/manager.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/hammer.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/move_level.h"
#include "wld/fld/player/player.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "math/matrix.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "snd/snd.h"

#include <cmath>

namespace gon_03 {

/** The state of the fight with a thousand Dull Bones ("honenoko", the game's "senkaron"). */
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

/** The crowd's set-up and update. */
void initSenkaron();
void updateSenkaron();

/** One Dull Bones of the crowd (0x18 bytes; one per NPC). */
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

// The Dull Bones' states and the event's.
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its
// own file.
__attribute__((visibility("hidden"))) Karon* g_Karons = nullptr;
__attribute__((visibility("hidden"))) Senkaron* g_Senkaron = nullptr;

}  // namespace gon_03

// The place the update measures from.
// FAKE: `used` makes the update read it again after its stores.
__attribute__((used)) static math::Vec3 s_BasePos(35.0f, 0.0f, 0.0f);

/** A random value from 0 to 1 in 32767ths. */
static inline f32 Rand01() {
    return static_cast<f32>(math::Randi(0x7fff)) / 32767.0f;
}

/** A random value from `min` to `max` in 32767ths of the range. */
static inline f32 RandRange(f32 min, f32 max) {
    return min + (max - min) * Rand01();
}

/** The length of `v` on the XZ plane. */
static inline f32 XZLength(const math::Vec3& v) {
    return std::sqrt(v.get_x() * v.get_x() + v.get_z() * v.get_z());
}

/** Whether the collision object is switched on. */
static inline bool IsRootOn(const collision::object::ObjRoot& root) {
    return root.m_Enabled && root.m_Active;
}

/** Whether the shape is switched on, with its owner. */
static inline bool IsShapeOn(const collision::hit::ShapeObj* shape) {
    return (shape->m_Owner == nullptr || IsRootOn(*shape->m_Owner)) && shape->m_Enabled && shape->m_Active;
}

/** Mario's hammer hits with its impact shape: the shape is out and Mario is swinging. */
static inline bool IsHammerImpact(wld::fld::player::Player* mario) {
    return IsShapeOn(mario->m_HitShape->FindShape("hammer_impact")) &&
           (mario->m_Flags->action & wld::fld::player::ACTION_HAMMER) != 0;
}

/**
 * Sets up the crowd: the state and the Dull Bones, each hidden above the arena at a random place, waiting a
 * random time to drop in.
 */
void gon_03::initSenkaron() {
    wld::fld::nannpc::MassNpc* pose = wld::fld::nannpc::GetMassWork().table.get();
    g_Senkaron = static_cast<Senkaron*>(g_ScriptAllocator.Allocate(sizeof(Senkaron), 0x20));
    g_Karons = static_cast<Karon*>(g_ScriptAllocator.Allocate(1000 * sizeof(Karon), 0x20));
    for (s32 i = wld::fld::nannpc::GetMassWork().num - 1; i >= 0; i--, pose++) {
        pose->flags = EXTPOSE_FLAG_DispOn | EXTPOSE_FLAG_Pera;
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

/**
 * Whether Mario's hammer or his partner (Koops's shell) hits the Dull Bones `pose`; `push` is how the partner
 * sends it sideways. Without a partner the hammer does not hit either.
 */
static inline bool IsHit(const wld::fld::nannpc::MassNpc& pose, f32& push, bool& hitByParty) {
    wld::fld::party::Party* party = wld::fld::g_Manager->m_PartyManager->m_Following;
    if (party == nullptr) {
        return false;
    }
    wld::fld::player::Player* player = wld::fld::g_Manager->m_PlayerManager->find("mario");
    math::Vec3 pos = pose.pos;
    f32 px = pos.get_x();
    f32 pz = pos.get_z();
    if (IsHammerImpact(player) && XZLength(player->m_SystemCtrl->hammerHeadPos - pos) < 8.0f) {
        gon_03::g_Senkaron->m_HammerHitCnt++;
        return true;
    }
    if (party->m_PartyMemberType == pouch::PARTY_NOKOTARO &&
        (player->m_Flags->action & (wld::fld::player::ACTION_KOURA_ATTACK |
                                    wld::fld::player::ACTION_KOURA_ATTACK_RET)) != 0 &&
        math::Vec3Static::Distance(party->m_Position, math::Vec3(px, pose.pos.get_y(), pz)) < 2.4f) {
        snd::se::PlayPos("", "SE_EVT_gon_KRNG_Damage_FlyOff_1", snd::fnd::Vec3(px, pose.pos.get_y(), pz),
                         snd::Fade(0.0f), 0.0f, 1.0f);
        push = px < party->m_Position.get_x() ? 0.1f : -0.1f;
        hitByParty = true;
        return true;
    }
    return false;
}

/**
 * The crowd's frame: the Dull Bones drop in, chase and push Mario, are knocked flying by his hammer (counted,
 * and the first hit sounds) or by Koops's shell, and run off once the event lets them; Mario is pushed
 * towards the base point.
 */
void gon_03::updateSenkaron() {
    wld::fld::nannpc::MassNpc* pose = wld::fld::nannpc::GetMassWork().table.get();
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    f32 width = mario->m_HitWidth;
    g_Senkaron->m_MarioPushed = false;
    // Where the first Dull Bones the hammer sent flying this frame was (y -1000: none).
    snd::fnd::Vec3 hitPos(-1000.0f, -1000.0f, -1000.0f);
    if (IsShapeOn(mario->m_HitShape->FindShape("hammer_impact"))) {
        math::Vec3 head = mario->m_SystemCtrl->hammerHeadPos;
        if ((mario->m_Flags->action & wld::fld::player::ACTION_HAMMER) != 0) {
            g_Senkaron->m_HammerHitX = head.get_x();
            g_Senkaron->m_HammerHitY = head.get_y();
            g_Senkaron->m_HammerHitZ = head.get_z();
            g_Senkaron->m_HammerHit = true;
        }
    }
    if (!g_Senkaron->m_HammerHit) {
        g_Senkaron->m_HammerHitX = mario->m_Position.get_x();
        g_Senkaron->m_HammerHitY = mario->m_Position.get_y();
        g_Senkaron->m_HammerHitZ = mario->m_Position.get_z();
    }
    g_Senkaron->m_IntoBasePoint = 0;
    g_Senkaron->m_HammerHitCnt = 0;
    // How long Mario has been past x 72.
    if (!(mario->m_Position.get_x() >= 72.0f)) {
        g_Senkaron->m_Timer = 0.0f;
    } else {
        g_Senkaron->m_Timer += pouch::g_PouchData->fieldTimeStep;
    }

    for (s32 i = wld::fld::nannpc::GetMassWork().num; i > 0; i--, pose++) {
        u32 index = i - 1;
        switch (g_Karons[index].state) {
        case KARON_STATE_DROP:
            pose->flags &= ~EXTPOSE_FLAG_DispOn;
            pose->texId = index % 12;
            if (g_Senkaron->m_ToEscape) {
                pose->pos.set_y(s_BasePos.get_y() + 20.0f);
                pose->pos.set_z(s_BasePos.get_z() + 100.0f);
                g_Karons[index].wait = 0.0f;
                g_Karons[index].state = KARON_STATE_GONE;
            } else if (g_Karons[index].wait > 0.0f) {
                if (g_Senkaron->m_AttackStart) {
                    g_Karons[index].wait -= pouch::g_PouchData->fieldTimeStep;
                }
            } else {
                pose->flags |= EXTPOSE_FLAG_DispOn;
                for (f32 left = pouch::g_PouchData->fieldTimeStep; left > 0.0f;) {
                    f32 step = std::fmin(left, 1.0f);
                    f32 y = pose->pos.get_y();
                    pose->pos.set_y(y + g_Karons[index].velY);
                    g_Karons[index].velY += step * -0.3f * 0.1f;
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
                    g_Karons[index].state = KARON_STATE_CHASE;
                    g_Karons[index].wait = 0.0f;
                    g_Karons[index].flags &= static_cast<u16>(~KARON_FLAG_BACKWARD);
                }
            }
            break;

        case KARON_STATE_CHASE: {
            // Within 5.4 of the hammer (or Mario).
            if (math::Vec3Static::XZ_DistanceSquared(
                    math::Vec3(g_Senkaron->m_HammerHitX, g_Senkaron->m_HammerHitY, g_Senkaron->m_HammerHitZ),
                    pose->pos) < 5.4f * 5.4f) {
                g_Senkaron->m_IntoBasePoint++;
            }
            pose->texId = index % 12;
            if (g_Senkaron->m_ToEscape) {
                g_Karons[index].velX = 0.0f;
                g_Karons[index].velZ = math::Randf(0.4f, 0.8f);
                pose->dir = math::Randf(1000.0f) < 500.0f ? 90.0f : 270.0f;
                g_Karons[index].state = KARON_STATE_LEAVE;
                g_Karons[index].wait = 300.0f;
                break;
            }
            if (g_Senkaron->m_MesPushing) {
                break;
            }
            // Knocked flying: within 8 of the hammer's impact, or by the partner.
            f32 push = 0.0f;
            bool hitByParty = false;
            if (IsHit(*pose, push, hitByParty)) {
                // Away from Mario, up and a little off.
                math::Vec3 diff = pose->pos - mario->m_Position;
                f32 dist = XZLength(diff);
                g_Karons[index].velX = push + diff.get_x() * 0.3f / dist;
                g_Karons[index].velY = RandRange(0.5f, 1.0f);
                f32 velZ = RandRange(-0.5f, 1.0f);
                g_Karons[index].state = KARON_STATE_FLY;
                g_Karons[index].velZ = velZ;
                if (!hitByParty && hitPos.y <= -1000.0f) {
                    hitPos = snd::fnd::Vec3(pose->pos.get_x(), pose->pos.get_y(), pose->pos.get_z());
                }
                break;
            }

            // Pushing Mario: right in front of him, or around him once he has held out long.
            f32 halfW = width * 0.5f;
            bool pushing;
            if (!(g_Senkaron->m_Timer >= 60.0f)) {
                f32 px = pose->pos.get_x();
                f32 mx = mario->m_Position.get_x();
                pushing = px > halfW + mx - 1.0f && px < halfW * 3.0f + mx &&
                          pose->pos.get_z() > mario->m_Position.get_z() - 2.0f &&
                          pose->pos.get_z() < mario->m_Position.get_z() + 2.0f;
            } else {
                f32 dx = pose->pos.get_x() - mario->m_Position.get_x();
                f32 dz = pose->pos.get_z() - mario->m_Position.get_z();
                pushing = dx > -(halfW + 1.5f) && dx < halfW + 1.5f && dz > -2.0f && dz < 2.0f;
            }
            if (pushing) {
                g_Senkaron->m_MarioPushed = true;
            }
            bool backward = g_Karons[index].flags & KARON_FLAG_BACKWARD;
            pose->dir = pose->pos.get_x() >= mario->m_Position.get_x() ? (backward ? 270.0f : 90.0f)
                                                                       : (backward ? 90.0f : 270.0f);
            // Every 60 frames it heads for Mario again, now and then facing away.
            if (g_Karons[index].wait <= 0.0f) {
                f32 dx = pose->pos.get_x() - mario->m_Position.get_x();
                f32 dz = pose->pos.get_z() - mario->m_Position.get_z();
                f32 len = std::sqrt(dx * dx + dz * dz) * 10.0f;
                s32 turn = static_cast<s32>(RandRange(0.0f, 50.0f));
                g_Karons[index].velX = RandRange(-0.5f, 0.5f) * 0.1f;
                g_Karons[index].velZ = RandRange(-0.5f, 0.5f) * 0.1f;
                if (turn == 1) {
                    g_Karons[index].flags |= KARON_FLAG_BACKWARD;
                } else {
                    g_Karons[index].flags &= static_cast<u16>(~KARON_FLAG_BACKWARD);
                }
                g_Karons[index].wait = 60.0f;
                g_Karons[index].velX -= dx / len * 0.1f;
                g_Karons[index].velZ -= dz / len * 0.1f;
            }
            g_Karons[index].wait -= pouch::g_PouchData->fieldTimeStep;
            pose->pos.set_x(pose->pos.get_x() + g_Karons[index].velX * pouch::g_PouchData->fieldTimeStep);
            pose->pos.set_z(pose->pos.get_z() + g_Karons[index].velZ * pouch::g_PouchData->fieldTimeStep);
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
            pose->flags |= EXTPOSE_FLAG_ShadowOff;
            if (pose->pos.get_y() > s_BasePos.get_y() - 10.0f) {
                for (f32 left = pouch::g_PouchData->fieldTimeStep; left > 0.0f;) {
                    f32 step = std::fmin(left, 1.0f);
                    pose->pos.set_x(pose->pos.get_x() + step * g_Karons[index].velX);
                    pose->pos.set_y(pose->pos.get_y() + step * g_Karons[index].velY);
                    pose->pos.set_z(pose->pos.get_z() + step * g_Karons[index].velZ);
                    if (pose->pos.get_z() <= s_BasePos.get_z() - 12.5f) {
                        pose->pos.set_z(s_BasePos.get_z() - 12.5f);
                    }
                    g_Karons[index].velY += step * -0.3f * 0.1f;
                    left -= step;
                }
                pose->texId = 12;
            } else {
                // Fallen out: back to drop in again.
                f32 x = RandRange(-385.0f, 375.0f);
                pose->pos.set_x(s_BasePos.get_x() + x * 0.1f);
                pose->pos.set_y(s_BasePos.get_y() + 20.0f);
                f32 z = RandRange(-125.0f, 140.0f);
                pose->pos.set_z(s_BasePos.get_z() + z * 0.1f);
                f32 dir = RandRange(0.0f, 360.0f);
                pose->flags &= ~EXTPOSE_FLAG_ShadowOff;
                pose->dir = dir;
                g_Karons[index].state = KARON_STATE_DROP;
                f32 wait = RandRange(1.0f, 1000.0f);
                g_Karons[index].velY = 0.0f;
                g_Karons[index].wait = wait;
            }
            break;

        case KARON_STATE_LEAVE:
            if (g_Karons[index].wait > 0.0f) {
                pose->pos.set_x(pose->pos.get_x() + g_Karons[index].velX * pouch::g_PouchData->fieldTimeStep);
                pose->pos.set_z(pose->pos.get_z() + g_Karons[index].velZ * pouch::g_PouchData->fieldTimeStep);
                g_Karons[index].wait -= pouch::g_PouchData->fieldTimeStep;
            } else {
                g_Karons[index].state = KARON_STATE_GONE;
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
    wld::fld::player::Player* player = wld::fld::player::GetMario();
    if (player == nullptr || player->m_StateManager->m_Current->m_Id != wld::fld::player::STATE_PARTY_ABILITY) {
        wld::fld::player::PlayerStateManager* manager = mario->getStateManager();
        if ((manager->m_Player->m_StopWait->flags & wld::fld::player::STOP_WAIT_AIR) == 0 &&
            manager->m_Player->m_Hammer->m_State == wld::fld::player::HAMMER_STATE_NONE) {
            if (mario->m_Position.get_y() >= 0.01f) {
                speed = RandRange(2.3f, 2.8f);
            } else if (wld::fld::player::GetMoveLevel(manager) == 1) {
                speed = RandRange(2.0f, 2.5f);
            } else if (wld::fld::player::GetMoveLevel(mario->getStateManager()) == 2) {
                speed = RandRange(2.8f, 3.3f);
            } else {
                speed = RandRange(0.7f, 1.2f);
            }
        }
    }
    f32 vx = dx / dist * speed * pouch::g_PouchData->fieldTimeStep;
    f32 vz = dz / dist * speed * pouch::g_PouchData->fieldTimeStep;
    math::Vec3 pos = mario->m_Position;
    pos.set_x(vx * 0.1f + pos.get_x());
    pos.set_z(pos.get_z() + vz * 0.1f);
    mario->m_Position = pos;
}

/** The thousand Dull Bones of the fight. */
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

/** Puts the thousand Dull Bones on the map for a scene. */
static void senkaron_entry_event() {
    wld::fld::nannpc::SetupWithCount(1000, s_Entries, gon_03::initSenkaron, gon_03::updateSenkaron, nullptr);
    as::Context::current()->done();
}

/** Lets the thousand Dull Bones run off. */
static void senkaronToEscape() {
    gon_03::g_Senkaron->m_ToEscape = true;
    as::Context::current()->done();
}

/** Lets the Dull Bones stand still while a message is shown. */
static void senkaronFlagOnMesPushing() {
    gon_03::g_Senkaron->m_MesPushing = true;
    as::Context::current()->done();
}

/** Lets the Dull Bones move again after a message. */
static void senkaronFlagOffMesPushing() {
    gon_03::g_Senkaron->m_MesPushing = false;
    as::Context::current()->done();
}

/** Lets the thousand Dull Bones attack. */
static void senkaronAttackStart() {
    gon_03::g_Senkaron->m_AttackStart = true;
    as::Context::current()->done();
}

/** Whether the Dull Bones have pushed Mario. */
static void senkaronGetMarioPushedFlag(bool& bFlag) {
    bFlag = gon_03::g_Senkaron->m_MarioPushed;
    as::Context::current()->done();
}

/** How many Dull Bones Mario has hit with his hammer, and where he last hit one. */
static s32 senkaronGetHammerHitCnt(math::Vec3& pos) {
    pos = math::Vec3(gon_03::g_Senkaron->m_HammerHitX, gon_03::g_Senkaron->m_HammerHitY, gon_03::g_Senkaron->m_HammerHitZ);
    as::Context::current()->done();
    return gon_03::g_Senkaron->m_HammerHitCnt;
}

/** How many Dull Bones are near the place where Mario last hit one with his hammer. */
static s32 senkaronGetIntoBasePoint() {
    as::Context::current()->done();
    return gon_03::g_Senkaron->m_IntoBasePoint;
}

/** The script API of namespace `gon_03`. */
static as::RegisterGlobalFunction s_senkaron_entry_event("gon_03", asFUNCTION(senkaron_entry_event), "void senkaron_entry_event()");
static as::RegisterGlobalFunction s_senkaronToEscape("gon_03", asFUNCTION(senkaronToEscape), "void senkaronToEscape()");
static as::RegisterGlobalFunction s_senkaronFlagOnMesPushing("gon_03", asFUNCTION(senkaronFlagOnMesPushing), "void senkaronFlagOnMesPushing()");
static as::RegisterGlobalFunction s_senkaronFlagOffMesPushing("gon_03", asFUNCTION(senkaronFlagOffMesPushing), "void senkaronFlagOffMesPushing()");
static as::RegisterGlobalFunction s_senkaronAttackStart("gon_03", asFUNCTION(senkaronAttackStart), "void senkaronAttackStart()");
static as::RegisterGlobalFunction s_senkaronGetMarioPushedFlag("gon_03", asFUNCTION(senkaronGetMarioPushedFlag), "void senkaronGetMarioPushedFlag(bool& bFlag)");
static as::RegisterGlobalFunction s_senkaronGetIntoBasePoint("gon_03", asFUNCTION(senkaronGetIntoBasePoint), "as_s32 senkaronGetIntoBasePoint()");
static as::RegisterGlobalFunction s_senkaronGetHammerHitCnt("gon_03", asFUNCTION(senkaronGetHammerHitCnt), "as_s32 senkaronGetHammerHitCnt(math::Vec3& pos)");
