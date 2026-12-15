// The falling modes of the punis: the fall onto what is below (PUNI_MODE_FALL, PUNI_MODE_AWAY_FALL),
// the wait in a bubble over an updraft (PUNI_MODE_PREUPDRAFT) and the rise in it, swaying, which
// the wind can push (PUNI_MODE_UPDRAFT).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>

#include "eft/manager.h"
#include "gfx/camera.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "wld/chr/chr.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/sentai/puni/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "script/game.h"

namespace mri {

// A fallen puni that landed on a floor, or on what is neither an updraft nor water.
// FAKE: always_inline, so the landing written in both arms is tail-merged into one block as in main.
static __attribute__((always_inline)) inline void LandOnFloor(Puni* puni, math::Vec3& pos) {
        puni->m_NextMode = PUNI_MODE_PREHAGURE;
        // In the area 18 a puni fallen below the trap floor is caught in its trap.
        if (g_PuniSystem->m_AreaCode == 18 && pos.get_y() < s_Position9.get_y() - 30.0f) {
            s32 no = puni->m_Random;
            pos.set_y(s_Position9.get_y() - 31.0f + 0.1f);
            if (no < DUMMY_NUM) {
                char name[64];
                sprintf(name, "GSW_MRI_TRAP_%d", no / 8);
                // FAKE: `no` passed through an empty asm after the sprintf, so Reassociate ranks the
                // cleared bit's mask above getGsw's result and keeps it first in the `and` (docs/FAKES.md).
                FAKE_VALUE(no);
                u8 bits = pouch::g_Switch->getGsw(name);
                // The trap's bit is cleared.
                bits &= ~(1 << (no & 7));
                pouch::g_Switch->setGsw(name, bits);
            }
            puni->m_Flags &= ~PUNI_FLAG_Event;
        }
        puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
}

// 0x7100862450
void puniModeFall(Puni* puni) {
    switch (puni->m_SubMode) {
    case 0:
        puni->m_Flags &= ~PUNI_FLAG_Option;
        puni->m_Velocity = math::Vec3(0.0f, -PUNI_FALL_YSPEED, 0.0f);
        puni->m_SubMode = 1;
        return;
    case 1: {
        puni->m_Velocity.set_y(puni->m_Velocity.get_y() - PUNI_FALL_ADD_YSPEED);
        f32 speed = math::Vec3Static::Distance(math::Vec3Static::Zero(), puni->m_Velocity);
        wld::fld::sentai::puni::Manager* manager = wld::fld::g_Manager->m_PuniManager;
        math::Vec3 from;
        math::Vec3& pos = puni->m_Pos;
        from = pos;
        manager->fall(puni, from, math::Vec3(0.0f, -1.0f, 0.0f), speed);
        if (puni->m_HitKind[0] == PUNI_HIT_NONE && puni->m_HitKind[1] == PUNI_HIT_NONE) {
            // Still falling; out of the map it strays from where it can stand.
            if (!(puni->m_Pos.get_y() <= -PUNI_NONE_PARAM)) {
                return;
            }
            puniReturnHamari(puni);
            puni->m_NextMode = PUNI_MODE_HAGURE;
            puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
        } else if (!(puni->m_HitKind[0] == PUNI_HIT_FLOOR || puni->m_HitKind[1] == PUNI_HIT_FLOOR) &&
                   (puni->m_HitKind[0] == PUNI_HIT_UPDRAFT || puni->m_HitKind[1] == PUNI_HIT_UPDRAFT)) {
            // A floor hit lands below, with every other hit (one LandOnFloor site; see the FAKE above).
            puni->m_Anim = POSE_NOM_NUM;
            puni->m_NextMode = PUNI_MODE_PREUPDRAFT;
        } else if (!(puni->m_HitKind[0] == PUNI_HIT_FLOOR || puni->m_HitKind[1] == PUNI_HIT_FLOOR) &&
                   (puni->m_HitKind[0] == PUNI_HIT_WATER || puni->m_HitKind[1] == PUNI_HIT_WATER)) {
            eft::g_Manager->entryByMap("Eff_CMN_FLD_Water_Drop", puni->m_Pos, math::Vec3::Zero(), 0.4f, true);
            puni->m_NextMode = PUNI_MODE_WATER;
            puni->m_Anim = POSE_DMG_NUM;
        } else {
            LandOnFloor(puni, pos);
        }
        puni->m_SubMode = 2;
        return;
    }
    case 2:
        puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
        puni->m_SubMode = 0;
        puni->m_Rolling = false;
        puni->m_Roll = 0.0f;
        puni->m_RollScale = 0.0f;
        puni->m_RollSpeed = 0.0f;
        puni->m_Mode = puni->m_NextMode;
        return;
    default:
        return;
    }
}

// Keeps `puni` 1.5 units off the walls on either side.
static inline void KeepOffWalls(Puni* puni) {
    math::Vec3 start(puni->m_Pos.get_x(), puni->m_Pos.get_y() + 0.1f, puni->m_Pos.get_z());
    CollisionSegment left(start, start + math::Vec3(-1.5f, 0.0f, 0.0f));
    CollisionResult result;
    if (g_CollisionScene->checkSegment(&result, left, nullptr, COLLISION_MASK_FLOOR)) {
        puni->m_Pos.set_x(result.m_Hit.m_Pos.get_x() + 1.5f);
    }
    start = math::Vec3(puni->m_Pos.get_x(), puni->m_Pos.get_y() + 0.1f, puni->m_Pos.get_z());
    CollisionSegment right(start, start + math::Vec3(1.5f, 0.0f, 0.0f));
    CollisionResult result2;
    if (g_CollisionScene->checkSegment(&result2, right, nullptr, COLLISION_MASK_FLOOR)) {
        puni->m_Pos.set_x(result2.m_Hit.m_Pos.get_x() - 1.5f);
    }
}

// 0x7100862750
void puniModePreupdraft(Puni* puni) {
    if (puni->m_SubMode != 1) {
        if (puni->m_SubMode != 0) {
            return;
        }
        // The bubble shows round it.
        wld::chr::Chr* bubble = puni->m_Chr.get();
        if (bubble != nullptr) {
            bubble->show();
            if (!(puni->m_Flags & PUNI_FLAG_ChibiToge)) {
                puni->m_BalloonSe = snd::se::PlayPos("balloon", "SE_EVT_mri_Bubble_Move1", puni->m_Pos.get_x(),
                                                     puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                                                     0.0f, 1.0f);
            }
        }
        std::uniform_int_distribution<s32> wait(0, 0x7fff);
        s32 r = wait(math::g_RandomEngine);
        puni->m_Anim = 14;  // FIXME: the bubble motion has no POSE_*_NUM name
        puni->m_SubMode = 1;
        puni->m_ModeWait = static_cast<f32>(r % 201 + 30);
    }
    f32 step = std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);
    math::Vec3 pos = puni->m_Pos;
    pos.set_x(pos.get_x() + step * puni->m_Sway);
    const gfx::cam::View* view = ::g_Wld->m_GfxObj->getCamera3d()->m_View;
    math::Vec3 dir = math::Vec3(view->m_Eye) - pos;
    dir.Normalize();
    math::Vec3 moved = pos + dir * 0.5f * step;
    puni->m_Chr->m_Position = math::Vec3(moved.get_x(), moved.get_y() - 0.5f, moved.get_z());
    if (puni->m_BalloonSe.isValid()) {
        puni->m_BalloonSe.Get<snd::Voice>()->SetPos(moved.get_x(), moved.get_y(), moved.get_z());
    }
    KeepOffWalls(puni);
    puni->m_ModeWait -= step;
    if (puni->m_ModeWait <= 0.0f) {
        puni->m_Model->m_Flags |= PUNI_MODEL_FLAG_HIDE;
        puni->m_SubMode = 0;
        puni->m_Mode = PUNI_MODE_UPDRAFT;
    }
}

// 0x7100862b50
void puniModeUpdraft(Puni* puni) {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    s32 sub = puni->m_SubMode;
    math::Vec3 rise(0.0f, sub == 0 ? PUNI_UPDRAFT_YSPEED : PUNI_UPDRAFT_YSPEED2, 0.0f);
    puni->m_Velocity = rise;
    // Each character sways on its own phase of the frame count.
    s32 phase = (puni->m_Random * 360 / 101 + static_cast<s32>(g_PuniRetraceCount)) % 360;
    puni->m_Sway = nn::util::SinEst(nn::util::DegreeToRadian(static_cast<f32>(phase))) * PUNI_YURE_SCALE;
    f32 step = std::min(pouch::g_PouchData->fieldTimeStep, 2.0f);

    // A wind blows the bubble sideways: the push grows to m_JumpB, then dies down.
    if (sub == 2) {
        f32 push = puni->m_ModeTimer;
        puni->m_ModeTimer = push - step * puni->m_ModeTimer2;
        puni->m_Velocity = rise + puni->m_MoveStart * push;
        puni->m_ModeTimer2 = step * PUNI_WIND_DEC_XZSPEED + puni->m_ModeTimer2;
        if (puni->m_ModeTimer < 0.0f) {
            puni->m_SubMode = 0;
        }
    } else if (sub == 1) {
        f32 push = puni->m_ModeTimer;
        f32 next = push + step * puni->m_ModeTimer2;
        puni->m_Velocity = rise + puni->m_MoveStart * push;
        puni->m_ModeTimer2 = step * PUNI_WIND_INC_XZSPEED + puni->m_ModeTimer2;
        puni->m_ModeTimer = next;
        if (puni->m_JumpB <= next) {
            puni->m_ModeTimer = puni->m_JumpB;
            puni->m_SubMode = 2;
        }
    } else if (sub == 0 && puni->m_Wind > 10.0f) {
        puni->m_Floor = g_PuniSystem->m_KururinFloor;
        math::Vec3 away = puni->m_Pos - mario->m_Position;
        if ((math::Vec3::Zero() - away).Length() != 0.0f) {
            away.Normalize();
        } else {
            away = math::Vec3(0.0f, 0.0f, 0.0f);
        }
        puni->m_MoveStart = math::Vec3(away.get_x(), 0.0f, away.get_z());
        puni->m_ModeTimer = 0.0f;
        puni->m_ModeTimer2 = 0.0f;
        puni->m_JumpB = puni->m_Wind / 100.0f * 0.1f + PUNI_UPDRAFT_XSPEED;
        if (!(puni->m_Flags & PUNI_FLAG_ChibiToge)) {
            puni->m_WindSe = snd::se::PlayPos("", "SE_EVT_mri_Bubble_Voice2", puni->m_Pos.get_x(),
                                              puni->m_Pos.get_y(), puni->m_Pos.get_z(), snd::Fade(0.0f),
                                              0.0f, 1.0f);
        }
        puni->m_SubMode = 1;
    }

    math::Vec3 velocity = puni->m_Velocity;
    math::Vec3 pos = puni->m_Pos;
    wld::fld::g_Manager->m_PuniManager->move(puni, 0);
    math::Vec3 bubblePos = puni->m_Pos;
    bubblePos.set_x(bubblePos.get_x() + step * puni->m_Sway);
    const gfx::cam::View* view = ::g_Wld->m_GfxObj->getCamera3d()->m_View;
    math::Vec3 dir = math::Vec3(view->m_Eye) - bubblePos;
    dir.Normalize();
    math::Vec3 moved = bubblePos + dir * step;
    puni->m_Chr->m_Position = math::Vec3(moved.get_x(), moved.get_y() - 1.0f, moved.get_z());
    if (puni->m_BalloonSe.isValid()) {
        puni->m_BalloonSe.Get<snd::Voice>()->SetPos(moved.get_x(), moved.get_y(), moved.get_z());
    }
    s32 hit0 = puni->m_HitKind[0];
    s32 hit1 = puni->m_HitKind[1];
    if (hit0 == PUNI_HIT_FLOOR || hit1 == PUNI_HIT_FLOOR) {
        // Through floors it rises on regardless.
        puni->m_Velocity = velocity;
        puni->m_Pos = pos + velocity;
    } else if (hit0 != PUNI_HIT_NONE || hit1 != PUNI_HIT_NONE) {
        puni->m_SubMode = 0;
        puni->m_Sway = 0.0f;
        puni->m_Mode = PUNI_MODE_WONDER;
    }
    // At the top of the tree it is out.
    if (puni->m_Pos.get_y() >= s_Position3.get_y() + 0.0f) {
        puni->m_SubMode = 0;
        puni->m_Sway = 0.0f;
        puni->m_Mode = PUNI_MODE_WONDER;
    }
}

}  // namespace mri
