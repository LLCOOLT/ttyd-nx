// The Genki special moves, Sweet Treat ("GenkiGenki") and Sweet Feast ("SuperGenki"): the GameCube release's
// sac_genki.c. Mario throws stars at the falling hearts and flowers to fill the recovery totals.

#include <math.h>
#include <random>
#include <stdlib.h>

#include "fake.h"
#include "gfx/camera.h"
#include "math/interp.h"
#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/effect.h"
#include "wld/btl/sac/constants.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/sac/steps.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_genki.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/unit/parts.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {

namespace chr {
// FAKE: always false, seen only at link time (src/wld/chr/script_func.cpp).
bool IsAlbedoPrelinkGuard();
}  // namespace chr

namespace btl {
namespace ui {

template <>
UIGenki* Manager::getUI<UIGenki>() {
    return DynamicCast<UIGenki>(m_UIs[UI_INDEX_GENKI].get());
}

}  // namespace ui

namespace sac {

namespace {

// How many items the shuffled table of Sweet Treat and of Sweet Feast holds (MainGenki sums the parameters).
s32 s_GenkiTableNum = 25;
s32 s_SuperGenkiTableNum = 50;

/** A random number from 0 to `max` - 1. */
inline s32 GenkiRandi(s32 max) {
    if (max == 0) {
        return 0;
    }
    return std::uniform_int_distribution<s32>(0, abs(max) - 1)(math::g_RandomEngine);
}

/** The sine of `radian` by a polynomial. */
// FAKE: nn::util::SinEst with the polynomial as one expression, and always_inline so that it is inlined at every use.
__attribute__((always_inline)) inline f32 GenkiSinEst(f32 radian) {
    f32 sign;
    f32 x = nn::util::detail::ReduceRadian(&sign, radian);
    f32 x2 = x * x;
    const f32* c = nn::util::detail::SinCoefficients;
    f32 y = x2 * (x2 * (x2 * (x2 * (-c[0] * x2 + c[1]) - c[2]) + c[3]) - c[4]) + 1.0f;
    return x * y;
}

/** The cosine of `radian` by a polynomial. */
// FAKE: nn::util::CosEst, written like GenkiSinEst.
__attribute__((always_inline)) inline f32 GenkiCosEst(f32 radian) {
    f32 sign;
    f32 x = nn::util::detail::ReduceRadian(&sign, radian);
    f32 x2 = x * x;
    const f32* c = nn::util::detail::CosCoefficients;
    f32 y = x2 * (x2 * (x2 * (x2 * (-c[0] * x2 + c[1]) - c[2]) + c[3]) - c[4]) + 1.0f;
    return sign * y;
}

/** Steps a shown total one toward its score, lighting its blink while it moves. */
inline void StepDisp(f32& disp, s32 score, f32& blink) {
    if (disp > static_cast<f32>(score)) {
        blink = 60.0f;
        disp -= 1.0f;
    }
    if (disp < static_cast<f32>(score)) {
        blink = 60.0f;
        disp += 1.0f;
    }
}

/** Counts down the frames a total still blinks after it changed. */
inline void DecayBlink(f32& blink) {
    if (blink > 0.0f) {
        blink -= pouch::g_PouchData->fieldTimeStep;
        if (blink < 0.0f) {
            blink = 0.0f;
        }
    }
}

}  // namespace

/** Sets the part's pose `pose` with its motion from the start (unit::ChangePose). */
// FAKE: the pose's name is reached from the member before it, which changes how the compiler copies it.
static inline void ChangePoseAfterTable(unit::UNITPARTS* p, const char* pose, f32 blend, u32 flags) {
    strcpy(reinterpret_cast<char*>(&p->m_PoseTable + 1), pose);
    p->m_Unit->m_AnimeAutoBlend = false;
    p->m_Unit->m_AnimeAutoBlendCount = 0;
    p->m_PoseBlend = blend;
    p->m_PoseSpeedRate = 1.0f;
    p->m_PoseFrameRate = 1.0f;
    p->m_MotionSpeed = 1.0f;
    p->m_MotionFrame = 0.0f;
    p->m_AnimeFlags = (p->m_AnimeFlags & ~unit::ANIME_FLAGS_POSE_MASK) | flags;
}

/** Where a world position is on the screen, in the UI's pixels. */
inline math::Vec3 GenkiScreenPos(const math::Vec3& pos) {
    math::Vec3 screen(0.0f, 0.0f, 0.0f);
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, pos)) {
        return math::Vec3((screen.get_x() * 1920.0f) * 0.5f, (screen.get_y() * 1080.0f) * 0.5f, 0.0f);
    }
    return math::Vec3(0.0f, 0.0f, 0.0f);
}

/**
 * One frame of the star `i` Mario throws along the arrow: it leaves his hand after a delay, flies in an arc and hits
 * the nearest item if that is close enough; the item fills a total, and a poison mushroom stops Mario for a while.
 */
// FAKE: not static, here and for the three step functions below, which delays their inlining to the link.
void weapon_step(s32 i) {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    SacGenkiWeapon& weapon = ac->m_GenkiWeapons[i];
    f32 angle = ac->m_GenkiArrowAngle;
    weapon.m_TrailPos[2] = weapon.m_TrailPos[1];
    weapon.m_TrailPos[1] = weapon.m_TrailPos[0];
    weapon.m_TrailPos[0] = weapon.m_Pos;

    switch (weapon.m_State) {
    case SAC_GENKI_WEAPON_FREE:
        weapon.m_Pos = math::Vec3(0.0f, -1000.0f, 0.0f);
        break;
    case SAC_GENKI_WEAPON_THROW:
        weapon.m_Timer -= pouch::g_PouchData->fieldTimeStep;
        if (!(weapon.m_Timer < 0.0f)) {
            break;
        }
        weapon.m_State = SAC_GENKI_WEAPON_FLY;
        {
            f32 rad = (angle * 2.0f) * 3.141592f / 360.0f;
            weapon.m_Pos.set_x(mario->m_Position.get_x());
            weapon.m_Pos.set_y(mario->m_Position.get_y());
            weapon.m_Pos.set_z(mario->m_Position.get_z());
            f32 dx = mario->m_StatusMg * 20.0f;
            weapon.m_Pos.set_x(weapon.m_Pos.get_x() + dx);
            f32 dy = mario->m_StatusMg * 10.0f;
            weapon.m_Pos.set_y(weapon.m_Pos.get_y() + dy);
            weapon.m_Vel = math::Vec3(GenkiCosEst(rad) * 10.0f, GenkiSinEst(rad) * 10.0f, 0.0f);
            for (s32 j = 0; j < SAC_GENKI_WEAPON_MAX; j++) {
                if (ac->m_GenkiMarks[j].m_Timer <= 0) {
                    ac->m_GenkiMarks[j].m_Timer = 30;
                    ac->m_GenkiMarks[j].m_Pos = ac->m_GenkiCursorPos;
                    ac->m_GenkiMarks[j].m_Angle = ac->m_GenkiCursorRot * 2.0f;
                    break;
                }
            }
            f32 scale = ui::g_DispScale;
            weapon.m_Se = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Star_Shot", weapon.m_Pos.get_x() * scale, weapon.m_Pos.get_y() * scale, weapon.m_Pos.get_z() * scale, snd::Fade(0.0f), 0.0f, 1.0f);
        }
        // fall through
    case SAC_GENKI_WEAPON_FLY:
        for (f32 dt = pouch::g_PouchData->fieldTimeStep; dt > 0.0f;) {
            f32 step = fminf(dt, 1.0f);
            f32 vx = weapon.m_Vel.get_x() * step;
            weapon.m_Pos.set_x(weapon.m_Pos.get_x() + vx);
            f32 vy = weapon.m_Vel.get_y() * step;
            weapon.m_Pos.set_y(weapon.m_Pos.get_y() + vy);
            weapon.m_Vel.set_y(weapon.m_Vel.get_y() - 0.15f * step);
            dt -= step;
        }
        if (weapon.m_Pos.get_x() >= 250.0f) {
            weapon.m_State = SAC_GENKI_WEAPON_GONE;
        } else if (f32 marioY = mario->m_Position.get_y();
                   weapon.m_Pos.get_y() >= 180.0f || weapon.m_Pos.get_y() <= marioY) {
            weapon.m_State = SAC_GENKI_WEAPON_GONE;
        } else {
            f32 minDistSq = 10000000.0f;
            s32 hitIdx = -1;
            math::Vec3 pos = weapon.m_Pos;
            for (s32 j = 0; j < SAC_GENKI_OBJECT_MAX; j++) {
                s32 state = ac->m_GenkiObjects[j].m_State;
                if (state == 2) {
                    f32 dx = pos.get_x() - ac->m_GenkiObjects[j].m_Pos.get_x();
                    f32 dy = pos.get_y() - ac->m_GenkiObjects[j].m_Pos.get_y();
                    f32 distSq = dx * dx + dy * dy;
                    if (distSq < minDistSq) {
                        minDistSq = distSq;
                        hitIdx = j;
                    }
                    state = j;
                }
                // FAKE: an empty asm that reads `state` for the last items keeps some constants inside the loop.
                if (j == 7 || j == 8) {
                    FAKE_USE_VOLATILE(state);
                }
            }
            if (hitIdx != -1) {
                SacGenkiObject& obj = ac->m_GenkiObjects[hitIdx];
                f32 hitDistSq;
                switch (obj.m_Type) {
                case SAC_GENKI_KIND_MARIO_HEART:
                case SAC_GENKI_KIND_PARTY_HEART:
                case SAC_GENKI_KIND_FLOWER:
                    hitDistSq = 576.0f;
                    break;
                case SAC_GENKI_KIND_MARIO_HEART_LARGE:
                case SAC_GENKI_KIND_PARTY_HEART_LARGE:
                case SAC_GENKI_KIND_FLOWER_LARGE:
                    hitDistSq = 1296.0f;
                    break;
                case SAC_GENKI_KIND_POISON:
                    hitDistSq = 344.0f;
                    break;
                default:
                    hitDistSq = 1296.0f;
                    break;
                }
                f32 scale = ui::g_DispScale;
                math::Vec3 screenPos = GenkiScreenPos(obj.m_Pos * scale);
                f32 maxScreenY;
                switch (obj.m_Type) {
                case SAC_GENKI_KIND_MARIO_HEART_LARGE:
                case SAC_GENKI_KIND_PARTY_HEART_LARGE:
                case SAC_GENKI_KIND_FLOWER_LARGE:
                    maxScreenY = 375.0f;
                    break;
                default:
                    maxScreenY = 325.0f;
                    break;
                }
                if (minDistSq <= hitDistSq && screenPos.get_y() < maxScreenY) {
                    weapon.m_State = SAC_GENKI_WEAPON_GONE;
                    obj.m_State = SAC_GENKI_OBJECT_GONE;
                    effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_MAR_BTL_Kirakira",
                                  obj.m_Pos * ui::g_DispScale, 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
                    effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Hanyou",
                                  obj.m_Pos * ui::g_DispScale, 1.0f,
                                  math::Vec3(0.0f, 0.0f, 0.0f));
                    math::Vec3 sePos = weapon.m_Pos * ui::g_DispScale;
                    switch (obj.m_Type) {
                    case SAC_GENKI_KIND_MARIO_HEART:
                        snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Get_HP", sePos.get_x(), sePos.get_y(), sePos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                        ac->m_GenkiHp++;
                        if (ac->m_GenkiHp >= 99) {
                            ac->m_GenkiHp = 99;
                        }
                        ac->m_GenkiHitCount++;
                        break;
                    case SAC_GENKI_KIND_MARIO_HEART_LARGE:
                        snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Get_HP", sePos.get_x(), sePos.get_y(), sePos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                        ac->m_GenkiHp += 3;
                        if (ac->m_GenkiHp >= 99) {
                            ac->m_GenkiHp = 99;
                        }
                        ac->m_GenkiHitCount++;
                        break;
                    case SAC_GENKI_KIND_PARTY_HEART:
                        snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Get_HP", sePos.get_x(), sePos.get_y(), sePos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                        ac->m_GenkiPhp++;
                        if (ac->m_GenkiPhp >= 99) {
                            ac->m_GenkiPhp = 99;
                        }
                        ac->m_GenkiHitCount++;
                        break;
                    case SAC_GENKI_KIND_PARTY_HEART_LARGE:
                        snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Get_HP", sePos.get_x(), sePos.get_y(), sePos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                        ac->m_GenkiPhp += 3;
                        if (ac->m_GenkiPhp >= 99) {
                            ac->m_GenkiPhp = 99;
                        }
                        ac->m_GenkiHitCount++;
                        break;
                    case SAC_GENKI_KIND_FLOWER:
                        snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Get_FP", sePos.get_x(), sePos.get_y(), sePos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                        ac->m_GenkiFp++;
                        if (ac->m_GenkiFp >= 99) {
                            ac->m_GenkiFp = 99;
                        }
                        ac->m_GenkiHitCount++;
                        break;
                    case SAC_GENKI_KIND_FLOWER_LARGE:
                        snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Get_FP", sePos.get_x(), sePos.get_y(), sePos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                        ac->m_GenkiFp += 3;
                        if (ac->m_GenkiFp >= 99) {
                            ac->m_GenkiFp = 99;
                        }
                        ac->m_GenkiHitCount++;
                        break;
                    case SAC_GENKI_KIND_POISON:
                        snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Get_Poison", sePos.get_x(), sePos.get_y(), sePos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                        scale = ui::g_DispScale;
                        effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Genki_Poison",
                                      obj.m_Pos * scale, 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
                        ac->m_GenkiMarioState = SAC_GENKI_MARIO_POISON_START;
                        break;
                    }
                    switch (obj.m_Type) {
                    case SAC_GENKI_KIND_MARIO_HEART:
                    case SAC_GENKI_KIND_MARIO_HEART_LARGE:
                    case SAC_GENKI_KIND_PARTY_HEART:
                    case SAC_GENKI_KIND_PARTY_HEART_LARGE:
                    case SAC_GENKI_KIND_FLOWER:
                    case SAC_GENKI_KIND_FLOWER_LARGE:
                        if (ac->m_GenkiMarioState != SAC_GENKI_MARIO_POISON && ac->m_ResultAC != ac::ACRESULT_MISS &&
                            (ac->m_GenkiHitCount % 3) == 0) {
                            ac->m_AttackAC = (ac->m_GenkiMode == GENKI_TYPE_GenkiGenki)
                                                 ? ac::ACATTACK_SAC_GENKI
                                                 : ac::ACATTACK_SAC_SUPER_GENKI;
                            ac->m_ResultAC = ac::ACRESULT_SUCCESS;
                        }
                        break;
                    case SAC_GENKI_KIND_POISON:
                        ac->m_AttackAC = (ac->m_GenkiMode == GENKI_TYPE_GenkiGenki)
                                             ? ac::ACATTACK_SAC_GENKI
                                             : ac::ACATTACK_SAC_SUPER_GENKI;
                        ac->m_ResultAC = ac::ACRESULT_MISS;
                        break;
                    }
                }
            }
        }
        break;
    case SAC_GENKI_WEAPON_GONE:
        snd::se::Stop(weapon.m_Se, snd::Fade(0.0f));
        weapon.m_State = SAC_GENKI_WEAPON_FREE;
        break;
    }

    if (item::Item* model = weapon.m_Model.get(); model != nullptr && model->m_StateReady) {
        model->m_Position = weapon.m_Pos * ui::g_DispScale;
        model->m_Scale = math::Vec3(1.125f, 1.125f, 1.125f);
    }
    if (weapon.m_Se.isValid() && weapon.m_State == SAC_GENKI_WEAPON_FLY) {
        snd::se::SetPos(weapon.m_Se, weapon.m_Pos.get_x() * ui::g_DispScale, weapon.m_Pos.get_y() * ui::g_DispScale,
                        ui::g_DispScale * weapon.m_Pos.get_z());
    }
    if (item::Item* trail = weapon.m_Trails[0].get(); trail != nullptr && trail->m_StateReady) {
        trail->m_Position = weapon.m_TrailPos[0] * ui::g_DispScale;
        trail->m_Scale = math::Vec3(1.125f, 1.125f, 1.125f);
    }
    if (item::Item* trail = weapon.m_Trails[1].get(); trail != nullptr && trail->m_StateReady) {
        trail->m_Position = weapon.m_TrailPos[1] * ui::g_DispScale;
        trail->m_Scale = math::Vec3(1.125f, 1.125f, 1.125f);
    }
    if (item::Item* trail = weapon.m_Trails[2].get(); trail != nullptr && trail->m_StateReady) {
        trail->m_Position = weapon.m_TrailPos[2] * ui::g_DispScale;
        trail->m_Scale = math::Vec3(1.125f, 1.125f, 1.125f);
    }
}

/**
 * A frame of falling item `i`. A new one takes the next kind from the shuffled table, or a random
 * one when that is used up, and drops from one of the stars; at Mario's feet it vanishes without
 * scoring.
 */
void object_step(s32 i) {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    SacGenkiObject& obj = ac->m_GenkiObjects[i];
    switch (obj.m_State) {
    case SAC_GENKI_OBJECT_DROP:
        {
            obj.m_State = SAC_GENKI_OBJECT_FALL;
            obj.m_Frame = 0.0f;
            if (s32 num = ac->m_GenkiMode == GENKI_TYPE_GenkiGenki ? s_GenkiTableNum : s_SuperGenkiTableNum;
                ac->m_GenkiTableIndex < num) {
                obj.m_Type = ac->m_GenkiTable[ac->m_GenkiTableIndex];
            } else {
                s32 r = GenkiRandi(ac->m_GenkiMode == GENKI_TYPE_GenkiGenki ? 7 : 14);
                if (r == 0) {
                    obj.m_Type = SAC_GENKI_KIND_POISON;
                } else {
                    static const s32 s_Types[] = {SAC_GENKI_KIND_MARIO_HEART, SAC_GENKI_KIND_FLOWER,
                                                      SAC_GENKI_KIND_PARTY_HEART};
                    obj.m_Type =
                        s_Types[GenkiRandi(ac->m_GenkiPartyId != unit::BTLID_INVALID ? 3 : 2)];
                    if (GenkiRandi(5) == 0 &&
                        ac->m_GenkiMode == GENKI_TYPE_SuperGenki) {
                        if (obj.m_Type == SAC_GENKI_KIND_MARIO_HEART) {
                            obj.m_Type = SAC_GENKI_KIND_MARIO_HEART_LARGE;
                        } else if (obj.m_Type == SAC_GENKI_KIND_PARTY_HEART) {
                            obj.m_Type = SAC_GENKI_KIND_PARTY_HEART_LARGE;
                        } else if (obj.m_Type == SAC_GENKI_KIND_FLOWER) {
                            obj.m_Type = SAC_GENKI_KIND_FLOWER_LARGE;
                        }
                    }
                }
            }
            if (ac->m_GenkiPartyId == unit::BTLID_INVALID) {
                if (obj.m_Type == SAC_GENKI_KIND_PARTY_HEART) {
                    obj.m_Type = SAC_GENKI_KIND_MARIO_HEART;
                } else if (obj.m_Type == SAC_GENKI_KIND_PARTY_HEART_LARGE) {
                    obj.m_Type = SAC_GENKI_KIND_MARIO_HEART_LARGE;
                }
            }
            ac->m_GenkiTableIndex++;
            s32 starIdx = (ac->m_GenkiMode == GENKI_TYPE_GenkiGenki)
                              ? GenkiRandi(SAC_GENKI_STAR_MAX)
                              : 0;
            f32 z = mario->m_Position.get_z();
            obj.m_Pos.set_x(ac->m_GenkiStars[starIdx].m_Pos.get_x());
            obj.m_Pos.set_y(ac->m_GenkiStars[starIdx].m_Pos.get_y());
            obj.m_Pos.set_z(z + static_cast<f32>(i) - 5.0f);
        }
        // fall through
    case SAC_GENKI_OBJECT_FALL:
        {
            bool normal = ac->m_GenkiMode == GENKI_TYPE_GenkiGenki;
            f32 fall = pouch::g_PouchData->fieldTimeStep * (normal ? 1.32f : 1.98f);
            obj.m_Pos.set_y(obj.m_Pos.get_y() - fall);
        }
        if (obj.m_Pos.get_y() <= mario->m_Position.get_y() + 15.0f) {
            obj.m_State = SAC_GENKI_OBJECT_GONE;
            math::Vec3 pos = obj.m_Pos * ui::g_DispScale;
            effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_MAR_BTL_Kirakira", pos, 1.0f,
                          math::Vec3(0.0f, 0.0f, 0.0f));
            snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Vanish", pos.get_x(), pos.get_y(), pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
        {
            f32 frame = pouch::g_PouchData->fieldTimeStep + obj.m_Frame;
            obj.m_Frame = (frame > 120.0f) ? 0.0f : frame;
        }
        break;
    case SAC_GENKI_OBJECT_GONE:
        obj.m_State = SAC_GENKI_OBJECT_FREE;
        break;
    }
}

/**
 * One frame of the big star of Sweet Feast: it rises spinning out of Mario, flies to the top of the stage, sways there
 * and vanishes when the time is up.
 */
// FAKE: `turn` is never read; storing the step there keeps the order of the addition.
void super_star_step(f32* turn) {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    SacGenkiStar& star = ac->m_GenkiStars[0];
    switch (star.m_Active) {
    case SAC_GENKI_STAR_RISE_START:
        star.m_Active = SAC_GENKI_STAR_RISE;
        star.m_Frame = 0.0f;
        star.m_Model = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, 4, false);
        star.m_Pos.set_x(mario->m_Position.get_x());
        star.m_Pos.set_y(mario->m_Position.get_y());
        star.m_Pos.set_z(mario->m_Position.get_z());
        {
            f32 height = mario->m_StatusMg * static_cast<f32>(mario->m_Height) + 37.0f;
            star.m_Pos.set_y(star.m_Pos.get_y() + height);
            star.m_Scale = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            star.m_Rot = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        }
        star.m_Start = star.m_Pos;
        star.m_End = math::Vec3(star.m_Pos.get_x() + 0.0f, star.m_Pos.get_y() + 50.0f, star.m_Pos.get_z() - 1.0f);
        // fall through
    case SAC_GENKI_STAR_RISE:
        star.m_Frame += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(star.m_Frame) <= 100) {
            star.m_Pos.set_x(IntplValue(star.m_Start.get_x(), star.m_End.get_x(), math::MOVE_TYPE_LINEAR,
                                        static_cast<s32>(star.m_Frame), 100, false));
            star.m_Pos.set_y(IntplValue(star.m_Start.get_y(), star.m_End.get_y(), math::MOVE_TYPE_LINEAR,
                                        static_cast<s32>(star.m_Frame), 100, false));
            star.m_Pos.set_z(IntplValue(star.m_Start.get_z(), star.m_End.get_z(), math::MOVE_TYPE_LINEAR,
                                        static_cast<s32>(star.m_Frame), 100, false));
            f32 s = IntplValue(0.0f, 2.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(star.m_Frame), 100, false);
            // FAKE: the scale is copied from the vector's z into x and y instead of being set three times; the
            // original has the extra vector step.
            float32x4_t zv = nn::util::neon::VectorSet(0.0f, 0.0f, s);
            star.m_Scale._v = __builtin_shufflevector(zv, zv, 2, 2, 2, 3);
        } else {
            star.m_Pos = star.m_End;
            star.m_Scale = math::Vec4(2.0f, 2.0f, 2.0f, 0.0f);
        }
        star.m_Rot.set_y(IntplValue(0.0f, 2160.0f, math::MOVE_TYPE_DECEL, static_cast<s32>(star.m_Frame), 120, false));
        if (static_cast<s32>(star.m_Frame) >= 120) {
            star.m_Active = SAC_GENKI_STAR_TO_TOP;
            star.m_Frame = 0.0f;
            star.m_Start = star.m_Pos;
            s32 r = std::uniform_int_distribution<s32>(0, 0x7fff)(math::g_RandomEngine);
            star.m_End = math::Vec3((static_cast<f32>(r) * 200.0f) / 32767.0f, 180.0f, star.m_Start.get_z());
            star.m_Vel =
                math::Vec4(0.0f, ((180.0f - star.m_Start.get_y()) * 2.0f - (0.2f * 60.0f) * 60.0f) / 120.0f, 0.0f, 0.0f);
        }
        break;
    case SAC_GENKI_STAR_TO_TOP:
        if (f32 dt = pouch::g_PouchData->fieldTimeStep; dt > 0.0f) {
            do {
                f32 step = fminf(dt, 1.0f);
                star.m_Frame += step;
                f32 x = IntplValue(star.m_Start.get_x(), star.m_End.get_x(), math::MOVE_TYPE_DECEL, static_cast<s32>(star.m_Frame), 60, false);
                // FAKE: both vectors in locals, so that they are read and written whole.
                f32 dv = 0.2f * step;
                float32x4_t vel = star.m_Vel._v;
                f32 vy = vgetq_lane_f32(vel, 1);
                float32x4_t pos = star.m_Pos._v;
                dt -= step;
                pos = vsetq_lane_f32(x, pos, 0);
                f32 py = vgetq_lane_f32(pos, 1);
                f32 dy = step * vy;
                f32 ny = dv + vy;
                pos = vsetq_lane_f32(py + dy, pos, 1);
                vel = vsetq_lane_f32(ny, vel, 1);
                star.m_Pos._v = pos;
                star.m_Vel._v = vel;
            } while (dt > 0.0f);
        }
        star.m_Rot.set_y(0.0f);
        star.m_Scale = math::Vec4(2.0f, 2.0f, 2.0f, 0.0f);
        if (static_cast<s32>(star.m_Frame) < 60) {
            break;
        }
        {
            star.m_Se = snd::se::PlayPos("", "SE_BTL_CMN_Sp_ChoGenki_Shine_lp", star.m_Pos.get_x() * ui::g_DispScale, star.m_Pos.get_y() * ui::g_DispScale, ui::g_DispScale * star.m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
            star.m_Active = SAC_GENKI_STAR_SWAY;
            star.m_Frame = 0.0f;
            if (std::uniform_int_distribution<s32>(0, 1)(math::g_RandomEngine) == 0) {
                star.m_Vel.set_x(-2.0f);
            }
            star.m_Vel.set_x(2.0f);
            star.m_Vel.set_y(0.0f);
        }
        break;
    case SAC_GENKI_STAR_SWAY:
        {
            // FAKE: only x is taken from the sum, by a shuffle, so that the whole position is read and written.
            float32x4_t pos = star.m_Pos._v;
            star.m_Pos._v = __builtin_shufflevector(vaddq_f32(pos, star.m_Vel._v), pos, 0, 5, 6, 7);
        }
        f32 x = star.m_Pos.get_x();
        if (x < 0.0f) {
            star.m_Vel.set_x(3.0f);
        }
        if (x > 200.0f) {
            star.m_Vel.set_x(-3.0f);
        }
        {
            f32 dv = 0.1f * pouch::g_PouchData->fieldTimeStep;
            *turn = dv;
            star.m_Vel.set_y(dv + star.m_Vel.get_y());
        }
        if (star.m_Vel.get_y() >= 6.283184f) {
            star.m_Vel.set_y(star.m_Vel.get_y() - 6.283184f);
        }
        {
            star.m_Pos.set_y(GenkiSinEst(star.m_Vel.get_y()) * 10.0f + 180.0f);
            f32 scale = ui::g_DispScale;
            snd::se::SetPos(star.m_Se, x * scale, star.m_Pos.get_y() * scale,
                            star.m_Pos.get_z() * scale);
        }
        if (ac->m_GenkiTimeLeft <= 0.0f) {
            snd::se::Stop(star.m_Se, snd::Fade(0.0f));
            star.m_Active = SAC_GENKI_STAR_GONE;
            star.m_Frame = 0.0f;
            star.m_Pos = math::Vec3(0.0f, -1000.0f, 0.0f);
        }
        break;
    }
    if (item::Item* model = star.m_Model.get(); model != nullptr && model->m_StateReady) {
        model->m_Position = star.m_Pos * ui::g_DispScale;
        model->m_2ndRot.set_x(star.m_Rot.get_x());
        model->m_2ndRot.set_y(star.m_Rot.get_y());
        model->m_2ndRot.set_z(star.m_Rot.get_z());
        f32 s = star.m_Scale.get_x() * 1.5f;
        model->m_Scale = math::Vec3(s, s, s);
    }
}

/** One frame of the small star `i` of Sweet Treat: like the big one, but the seven circle Mario as they rise. */
// FAKE: `turn` is never read, as in super_star_step.
void star_step(s32 i, f32* turn) {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    SacGenkiStar& star = ac->m_GenkiStars[i];
    switch (star.m_Active) {
    case SAC_GENKI_STAR_SWAY:
        {
            // FAKE: only x is taken from the sum, as in super_star_step.
            float32x4_t pos = star.m_Pos._v;
            star.m_Pos._v = __builtin_shufflevector(vaddq_f32(pos, star.m_Vel._v), pos, 0, 5, 6, 7);
        }
        if (star.m_Pos.get_x() < 0.0f) {
            star.m_Vel.set_x(3.0f + static_cast<f32>(i) * 0.05f);
        }
        if (star.m_Pos.get_x() > 200.0f) {
            star.m_Vel.set_x(-3.0f - static_cast<f32>(i) * 0.05f);
        }
        {
            f32 dv = (0.1f + static_cast<f32>(i) * 0.01f) * pouch::g_PouchData->fieldTimeStep;
            *turn = dv;
            star.m_Vel.set_y(dv + star.m_Vel.get_y());
        }
        if (star.m_Vel.get_y() >= 6.283184f) {
            star.m_Vel.set_y(star.m_Vel.get_y() - 6.283184f);
        }
        star.m_Pos.set_y(GenkiSinEst(star.m_Vel.get_y()) * 10.0f + 180.0f);
        if (ac->m_GenkiTimeLeft <= 0.0f) {
            if (i == 0) {
                snd::se::Stop(star.m_Se, snd::Fade(0.0f));
            }
            star.m_Active = SAC_GENKI_STAR_GONE;
            star.m_Frame = 0.0f;
            star.m_Pos = math::Vec3(0.0f, -1000.0f, 0.0f);
        }
        break;
    case SAC_GENKI_STAR_RISE_START:
        star.m_Active = SAC_GENKI_STAR_RISE;
        star.m_Frame = 0.0f;
        star.m_Model = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, i, false);
        star.m_Pos.set_x(mario->m_Position.get_x());
        star.m_Pos.set_y(mario->m_Position.get_y());
        star.m_Pos.set_z(mario->m_Position.get_z());
        {
            f32 height = mario->m_StatusMg * static_cast<f32>(mario->m_Height) + 37.0f;
            star.m_Pos.set_y(star.m_Pos.get_y() + height);
            star.m_Scale = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            star.m_Rot = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            star.m_Radius = 0.0f;
        }
        star.m_Start = star.m_Pos;
        star.m_End = star.m_Pos;
        star.m_End.set_y(star.m_End.get_y() + 30.0f);
        star.m_Phase = (static_cast<f32>(i) * 6.283184f) / 7.0f;
        star.m_PhaseSpeed = 0.1f;
        // fall through
    case SAC_GENKI_STAR_RISE:
        star.m_Frame += pouch::g_PouchData->fieldTimeStep;
        float32x4_t scale;
        if (static_cast<s32>(star.m_Frame) <= 100) {
            star.m_Pos.set_y(
                IntplValue(star.m_Start.get_y(), star.m_End.get_y(), math::MOVE_TYPE_LINEAR, static_cast<s32>(star.m_Frame), 100,
                           false));
            f32 px = mario->m_Position.get_x();
            f32 pz = mario->m_Position.get_z();
            star.m_Radius = IntplValue(0.0f, 40.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(star.m_Frame), 100, false);
            star.m_Phase += star.m_PhaseSpeed * pouch::g_PouchData->fieldTimeStep;
            f32 x = px + star.m_Radius * GenkiCosEst(star.m_Phase);
            f32 z = (pz + star.m_Radius * GenkiSinEst(star.m_Phase)) - 20.0f;
            star.m_Pos.set_x(x);
            star.m_Pos.set_z(z);
            f32 sc = IntplValue(0.0f, 0.75f, math::MOVE_TYPE_LINEAR, static_cast<s32>(star.m_Frame), 100, false);
            // FAKE: the scale is copied from the vector's z into x and y instead of being set three times; the
            // original has the extra vector step.
            float32x4_t zv = nn::util::neon::VectorSet(0.0f, 0.0f, sc);
            scale = __builtin_shufflevector(zv, zv, 2, 2, 2, 3);
        } else {
            star.m_Pos.set_y(star.m_End.get_y());
            f32 px = mario->m_Position.get_x();
            f32 pz = mario->m_Position.get_z();
            star.m_Phase += star.m_PhaseSpeed * pouch::g_PouchData->fieldTimeStep;
            f32 x = px + star.m_Radius * GenkiCosEst(star.m_Phase);
            f32 z = pz + star.m_Radius * GenkiSinEst(star.m_Phase);
            star.m_Pos.set_x(x);
            star.m_Pos.set_z(z);
            scale = math::Vec4(0.75f, 0.75f, 0.75f, 0.0f)._v;
        }
        star.m_Scale._v = scale;
        star.m_Rot.set_y(IntplValue(0.0f, 2160.0f, math::MOVE_TYPE_DECEL, static_cast<s32>(star.m_Frame), 120, false));
        if (static_cast<s32>(star.m_Frame) >= 120) {
            star.m_Active = SAC_GENKI_STAR_TO_TOP;
            star.m_Frame = 0.0f;
            star.m_Start = star.m_Pos;
            s32 r = std::uniform_int_distribution<s32>(0, 0x7fff)(math::g_RandomEngine);
            star.m_End = math::Vec3((static_cast<f32>(r) * 200.0f) / 32767.0f, 180.0f, star.m_Start.get_z());
            f32 acc = 0.2f - static_cast<f32>(i) * 0.01f;
            star.m_Vel = math::Vec4(
                0.0f, ((180.0f - star.m_Start.get_y()) * 2.0f - (acc * 60.0f) * 60.0f) / 120.0f, 0.0f, 0.0f);
        }
        break;
    case SAC_GENKI_STAR_TO_TOP:
    {
        f32 dt = pouch::g_PouchData->fieldTimeStep;
        f32& frame = star.m_Frame;
        math::Vec4& starVel = star.m_Vel;
        f32 n = static_cast<f32>(i);
        const float32x4_t& start = star.m_Start._v;
        const float32x4_t& end = star.m_End._v;
        float32x4_t& starPos = star.m_Pos._v;
        if (dt > 0.0f) {
            do {
                f32 step = fminf(dt, 1.0f);
                frame += step;
                f32 x = IntplValue(vgetq_lane_f32(start, 0), vgetq_lane_f32(end, 0), math::MOVE_TYPE_DECEL, static_cast<s32>(frame), 60, false);
                // FAKE: both vectors in locals, so that they are read and written whole.
                float32x4_t pos = starPos;
                f32 dv = (0.2f - n * 0.01f) * step;
                float32x4_t vel = starVel._v;
                f32 vy = vgetq_lane_f32(vel, 1);
                dt -= step;
                pos = vsetq_lane_f32(x, pos, 0);
                f32 py = vgetq_lane_f32(pos, 1);
                f32 dy = step * vy;
                f32 ny = dv + vy;
                pos = vsetq_lane_f32(py + dy, pos, 1);
                vel = vsetq_lane_f32(ny, vel, 1);
                starPos = pos;
                starVel._v = vel;
            } while (dt > 0.0f);
        }
        star.m_Rot.set_y(0.0f);
        star.m_Scale = math::Vec4(0.75f, 0.75f, 0.75f, 0.0f);
        if (static_cast<s32>(frame) < 60) {
            break;
        }
        {
            if (i == 0) {
                star.m_Se = snd::se::Play("", "SE_BTL_CMN_Sp_Genki_Shine_lp", snd::Fade(0.0f), 0.0f, 1.0f);
            }
            star.m_Active = SAC_GENKI_STAR_SWAY;
            frame = 0.0f;
            if (std::uniform_int_distribution<s32>(0, 1)(math::g_RandomEngine) == 0) {
                starVel.set_x(-2.0f - n * 0.05f);
            }
            starVel.set_x(2.0f + n * 0.05f);
            starVel.set_y(0.0f);
        }
        break;
    }
    }
    if (item::Item* model = star.m_Model.get(); model != nullptr && model->m_StateReady) {
        model->m_Position = star.m_Pos * ui::g_DispScale;
        model->m_2ndRot.set_x(star.m_Rot.get_x());
        model->m_2ndRot.set_y(star.m_Rot.get_y());
        model->m_2ndRot.set_z(star.m_Rot.get_z());
        f32 s = star.m_Scale.get_x() * 1.5f;
        model->m_Scale = math::Vec3(s, s, s);
    }
}

/** A frame of each of the stars Mario throws. */
static inline void main_weapon(ACWork* ac) {
    if (ac->m_GenkiWeaponNum > 0) {
        for (s32 i = 0; i < ac->m_GenkiWeaponNum; i++) {
            weapon_step(i);
        }
    }
}

/** A frame of each of the falling hearts, flowers and mushrooms. */
static inline void main_object() {
    ACWork* ac = g_BattleWork->m_AC;
    // Kept (possibly original): not unrolled, so that the step function is inlined once.
#pragma clang loop unroll(disable)
    for (s32 i = 0; i < SAC_GENKI_OBJECT_MAX; i++) {
        object_step(i);
    }
}

/**
 * A frame of the stars that drop the items: seven small ones in Sweet Treat, one big one in Sweet
 * Feast.
 */
static inline void main_star() {
    ACWork* ac = g_BattleWork->m_AC;
    if (ac->m_GenkiMode == GENKI_TYPE_GenkiGenki) {
        // Kept (possibly original): not unrolled, as the loop above.
#pragma clang loop unroll(disable)
        for (s32 i = 0; i < SAC_GENKI_STAR_MAX; i++) {
            f32 turn;
            star_step(i, &turn);
        }
    } else {
        f32 turn;
        super_star_step(&turn);
    }
}

s32 MainGenki(bool first, s32 partyId, s32 mode) {
    ACWork* const top = g_BattleWork->m_AC;
    ACWork* ac = top;
    if (first) {
        // The work is cleared, the time limit and the shot slots are read for the mode.
        ac->m_GenkiFlags = 0;
        ac->m_GenkiStep = SAC_GENKI_STEP_NONE;
        ac->m_GenkiMode = 0;
        ac->m_GenkiHp = 0;
        ac->m_GenkiPhp = 0;
        ac->m_GenkiFp = 0;
        ac->m_GenkiHpDisp = 0.0f;
        ac->m_GenkiPhpDisp = 0.0f;
        ac->m_GenkiFpDisp = 0.0f;
        ac->m_GenkiHpBlink = 0.0f;
        ac->m_GenkiPhpBlink = 0.0f;
        ac->m_GenkiFpBlink = 0.0f;
        ac->m_GenkiTimeLeft = 0.0f;
        ac->m_GenkiMarioState = SAC_GENKI_MARIO_NONE;
        ac->m_GenkiMarioTimer = 0.0f;
        ac->m_GenkiObjectTimer = 0.0f;
        ac->m_GenkiPartyId = 0;
        ac->m_GenkiRepeatTimer = 0.0f;
        ac->m_GenkiWeaponNum = 0;
        ac->m_GenkiTable = nullptr;
        ac->m_GenkiTableIndex = 0;
        ac->m_GenkiHitCount = 0;
        ac->m_GenkiPhase = SAC_GENKI_ARROW_NONE;
        ac->m_GenkiCursorRot = 0.0f;
        ac->m_GenkiArrowAngle = 0.0f;
        ac->m_GenkiArrowSpeed = 0.0f;
        ac->m_GenkiCursorPos = math::Vec3(0.0f, 0.0f, 0.0f);
        for (s32 i = 0; i < SAC_GENKI_WEAPON_MAX; i++) {
            SacGenkiMark& mark = ac->m_GenkiMarks[i];
            mark.m_Timer = 0;
            mark.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
            mark.m_Angle = 0.0f;

            SacGenkiWeapon& weapon = ac->m_GenkiWeapons[i];
            weapon.m_State = SAC_GENKI_WEAPON_FREE;
            weapon.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
            weapon.m_TrailPos[0] = math::Vec3(0.0f, 0.0f, 0.0f);
            weapon.m_TrailPos[1] = math::Vec3(0.0f, 0.0f, 0.0f);
            weapon.m_TrailPos[2] = math::Vec3(0.0f, 0.0f, 0.0f);
            // FAKE: a call that vanishes at the link; it keeps the positions cleared before the timer.
            chr::IsAlbedoPrelinkGuard();
            weapon.m_Timer = 0.0f;
            for (s32 j = 0; j < 3; j++) {
                weapon.m_Trails[j].reset();
            }
            weapon.m_Model.reset();
            weapon.m_Se.Invalidate();
            weapon.m_Vel = math::Vec3(0.0f, 0.0f, 0.0f);

            SacGenkiObject& obj = ac->m_GenkiObjects[i];
            obj.m_State = SAC_GENKI_OBJECT_FREE;
            obj.m_Frame = 0.0f;
            obj.m_Type = SAC_GENKI_KIND_MARIO_HEART;
            // FAKE: the unused fourth element is cleared first, and the condition, which is always false, keeps
            // that store apart from the next one.
            obj.m_Pos._v = vsetq_lane_f32(0.0f, obj.m_Pos._v, 3);
            if (__builtin_constant_p(i)) {
                FAKE_CLOBBER();
            }
            obj.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
            obj.m_Vel = math::Vec2(0.0f, 0.0f);
        }
        for (s32 i = 0; i < SAC_GENKI_STAR_MAX; i++) {
            SacGenkiStar& star = ac->m_GenkiStars[i];
            star.m_Active = SAC_GENKI_STAR_NONE;
            star.m_Frame = 0.0f;
            star.m_IsStarStone = 0;
            star.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
            star.m_Start = math::Vec3(0.0f, 0.0f, 0.0f);
            star.m_End = math::Vec3(0.0f, 0.0f, 0.0f);
            star.m_Vel = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            star.m_Scale = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            star.m_Rot = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            star.m_Radius = 0.0f;
            star.m_Phase = 0.0f;
            star.m_PhaseSpeed = 0.0f;
            star.m_Model.reset();
            star.m_Se.Invalidate();
        }
        ac->m_GenkiPartyId = partyId;
        ac->m_GenkiMode = mode;
        f32 timeLimit = data::GetParamData("SAC_GENKIGENKI_TIME_LIMIT", 0)->m_Value;
        ac->m_GenkiHp = 0;
        ac->m_GenkiPhp = 0;
        ac->m_GenkiFp = 0;
        ac->m_GenkiTimeLeft = timeLimit;
        ac->m_GenkiPhpDisp = 0.0f;
        ac->m_GenkiFpDisp = 0.0f;
        ac->m_GenkiHpDisp = 0.0f;
        ac->m_GenkiWeaponNum = static_cast<s32>(
            data::GetParamData(ac->m_GenkiMode != GENKI_TYPE_GenkiGenki ? "SAC_SUPER_GENKI_WEAPON_MAX"
                                                                        : "SAC_GENKIGENKI_WEAPON_MAX",
                               0)
                ->m_Value);
        s32 size;
        if (ac->m_GenkiMode != GENKI_TYPE_GenkiGenki) {
            s_SuperGenkiTableNum = static_cast<s32>(
                data::GetParamData("SAC_SUPER_GENKI_MARIO_HEART_NUM", 0)->m_Value +
                data::GetParamData("SAC_SUPER_GENKI_DEKA_MARIO_HEART_NUM", 0)->m_Value +
                data::GetParamData("SAC_SUPER_GENKI_PARTY_HEART_NUM", 0)->m_Value +
                data::GetParamData("SAC_SUPER_GENKI_DEKA_PARTY_HEART_NUM", 0)->m_Value +
                data::GetParamData("SAC_SUPER_GENKI_FLOWER_NUM", 0)->m_Value +
                data::GetParamData("SAC_SUPER_GENKI_DEKA_FLOWER_NUM", 0)->m_Value +
                data::GetParamData("SAC_SUPER_GENKI_POISON_KINOKO_NUM", 0)->m_Value);
            size = s_SuperGenkiTableNum;
        } else {
            s_GenkiTableNum = static_cast<s32>(
                data::GetParamData("SAC_GENKIGENKI_MARIO_HEART_NUM", 0)->m_Value +
                data::GetParamData("SAC_GENKIGENKI_MARIO_PARTY_NUM", 0)->m_Value +
                data::GetParamData("SAC_GENKIGENKI_FLOWER_NUM", 0)->m_Value +
                data::GetParamData("SAC_GENKIGENKI_POISON_KINOKO_NUM", 0)->m_Value);
            size = s_GenkiTableNum;
        }
        ac->m_GenkiTable = static_cast<s32*>(g_BattleAllocator.Allocate(size * sizeof(s32), 0x20));
        // Each shot slot gets its star and the star's three trail copies, out of sight.
        for (s32 i = 0; i < SAC_GENKI_WEAPON_MAX; i++) {
            SacGenkiWeapon& weapon = ac->m_GenkiWeapons[i];
            weapon.m_Model = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, i, false);
            weapon.m_Trails[0] = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, i, true);
            weapon.m_Trails[1] = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, i, true);
            weapon.m_Trails[2] = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, i, true);
        }
        ac->m_GenkiHitCount = 0;
        ac->m_ResultAC = ac::ACRESULT_NONE;
        g_BattleWork->m_UIManager->getUI<ui::UIGenki>()->open();
        ac = g_BattleWork->m_AC;
    }
    StepDisp(ac->m_GenkiHpDisp, ac->m_GenkiHp, ac->m_GenkiHpBlink);
    StepDisp(ac->m_GenkiPhpDisp, ac->m_GenkiPhp, ac->m_GenkiPhpBlink);
    StepDisp(ac->m_GenkiFpDisp, ac->m_GenkiFp, ac->m_GenkiFpBlink);
    DecayBlink(ac->m_GenkiHpBlink);
    DecayBlink(ac->m_GenkiPhpBlink);
    DecayBlink(ac->m_GenkiFpBlink);

    switch (ac->m_GenkiStep) {
    case SAC_GENKI_STEP_START:
        ac->m_GenkiStep = SAC_GENKI_STEP_PLAY;
        ac->m_GenkiMarioState = SAC_GENKI_MARIO_READY;
        ac->m_GenkiPhase = SAC_GENKI_ARROW_START;
        ac->m_GenkiTableIndex = 0;
        if (ac->m_GenkiMode != GENKI_TYPE_GenkiGenki) {
            s32 n = 0;
            s32 num = static_cast<s32>(data::GetParamData("SAC_SUPER_GENKI_MARIO_HEART_NUM", 0)->m_Value);
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = SAC_GENKI_KIND_MARIO_HEART;
            }
            num = static_cast<s32>(data::GetParamData("SAC_SUPER_GENKI_DEKA_MARIO_HEART_NUM", 0)->m_Value);
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n] = SAC_GENKI_KIND_MARIO_HEART_LARGE;
                n++;
            }
            num = static_cast<s32>(data::GetParamData("SAC_SUPER_GENKI_PARTY_HEART_NUM", 0)->m_Value);
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = SAC_GENKI_KIND_PARTY_HEART;
            }
            num = static_cast<s32>(data::GetParamData("SAC_SUPER_GENKI_DEKA_PARTY_HEART_NUM", 0)->m_Value);
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = SAC_GENKI_KIND_PARTY_HEART_LARGE;
            }
            num = static_cast<s32>(data::GetParamData("SAC_SUPER_GENKI_FLOWER_NUM", 0)->m_Value);
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = SAC_GENKI_KIND_FLOWER;
            }
            num = static_cast<s32>(data::GetParamData("SAC_SUPER_GENKI_DEKA_FLOWER_NUM", 0)->m_Value);
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = SAC_GENKI_KIND_FLOWER_LARGE;
            }
            num = static_cast<s32>(data::GetParamData("SAC_SUPER_GENKI_POISON_KINOKO_NUM", 0)->m_Value);
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = SAC_GENKI_KIND_POISON;
            }
            for (s32 i = 0; i < 1000; i++) {
                s32 a = GenkiRandi(s_SuperGenkiTableNum);
                s32 b = GenkiRandi(s_SuperGenkiTableNum);
                s32 tmp = ac->m_GenkiTable[a];
                ac->m_GenkiTable[a] = ac->m_GenkiTable[b];
                ac->m_GenkiTable[b] = tmp;
            }
            if (ac->m_GenkiTable[0] == SAC_GENKI_KIND_POISON) {
                for (s32 i = 1; i < n; i++) {
                    if (ac->m_GenkiTable[i] != SAC_GENKI_KIND_POISON) {
                        ac->m_GenkiTable[0] = ac->m_GenkiTable[i];
                        ac->m_GenkiTable[i] = SAC_GENKI_KIND_POISON;
                        break;
                    }
                }
            }
        } else {
            s32 n = 0;
            s32 num = static_cast<s32>(data::GetParamData("SAC_GENKIGENKI_MARIO_HEART_NUM", 0)->m_Value);
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = SAC_GENKI_KIND_MARIO_HEART;
            }
            num = static_cast<s32>(data::GetParamData("SAC_GENKIGENKI_MARIO_PARTY_NUM", 0)->m_Value);
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n] = SAC_GENKI_KIND_PARTY_HEART;
                n++;
            }
            num = static_cast<s32>(data::GetParamData("SAC_GENKIGENKI_FLOWER_NUM", 0)->m_Value);
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = SAC_GENKI_KIND_FLOWER;
            }
            num = static_cast<s32>(data::GetParamData("SAC_GENKIGENKI_POISON_KINOKO_NUM", 0)->m_Value);
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = SAC_GENKI_KIND_POISON;
            }
            for (s32 i = 0; i < 1000; i++) {
                s32 a = GenkiRandi(s_GenkiTableNum);
                s32 b = GenkiRandi(s_GenkiTableNum);
                s32 tmp = ac->m_GenkiTable[a];
                ac->m_GenkiTable[a] = ac->m_GenkiTable[b];
                ac->m_GenkiTable[b] = tmp;
            }
            if (ac->m_GenkiTable[0] == SAC_GENKI_KIND_POISON) {
                for (s32 i = 1; i < n; i++) {
                    if (ac->m_GenkiTable[i] != SAC_GENKI_KIND_POISON) {
                        ac->m_GenkiTable[0] = ac->m_GenkiTable[i];
                        ac->m_GenkiTable[i] = SAC_GENKI_KIND_POISON;
                        break;
                    }
                }
            }
        }
        // fall through
    case SAC_GENKI_STEP_PLAY:
        ac->m_GenkiObjectTimer -= pouch::g_PouchData->fieldTimeStep;
        if (ac->m_GenkiObjectTimer <= 0.0f) {
            ac->m_GenkiObjectTimer =
                data::GetParamData(ac->m_GenkiMode != GENKI_TYPE_GenkiGenki ? "SAC_SUPER_GENKI_OBJECT_INTERVAL"
                                                                            : "SAC_GENKIGENKI_OBJECT_INTERVAL",
                                   0)
                    ->m_Value;
            if (ac->m_GenkiTimeLeft > 0.0f) {
                ACWork* work = g_BattleWork->m_AC;
                for (s32 i = 0; i < SAC_GENKI_OBJECT_MAX; i++) {
                    if (work->m_GenkiObjects[i].m_State == SAC_GENKI_OBJECT_FREE) {
                        work->m_GenkiObjects[i].m_State = SAC_GENKI_OBJECT_DROP;
                        break;
                    }
                }
            }
        }
        if (ac->m_GenkiTimeLeft <= 0.0f) {
            s32 weaponNum = ac->m_GenkiWeaponNum;
            s32 i;
            for (i = 0; i < weaponNum; i++) {
                if (ac->m_GenkiWeapons[i].m_State != SAC_GENKI_WEAPON_FREE) {
                    break;
                }
            }
            s32 j;
            for (j = 0; j < SAC_GENKI_OBJECT_MAX; j++) {
                if (ac->m_GenkiObjects[j].m_State != SAC_GENKI_OBJECT_FREE) {
                    break;
                }
            }
            if (i == weaponNum && j == SAC_GENKI_OBJECT_MAX) {
                ac->m_GenkiStep = SAC_GENKI_STEP_END;
            }
        } else {
            ac->m_GenkiTimeLeft -= pouch::g_PouchData->fieldTimeStep;
        }
        break;
    }

    ac = g_BattleWork->m_AC;
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    unit::UNITPARTS* body = mario->findBodyParts();
    if (ac->m_GenkiMarioState >= SAC_GENKI_MARIO_READY && ac->m_GenkiMarioState <= SAC_GENKI_MARIO_POISON && ac->m_GenkiTimeLeft <= 0.0f) {
        s32 count = 0;
        for (s32 i = 0; i < SAC_GENKI_OBJECT_MAX; i++) {
            if (ac->m_GenkiObjects[i].m_State == SAC_GENKI_OBJECT_FALL) {
                count++;
            }
        }
        if (count == 0) {
            ac->m_GenkiMarioState = SAC_GENKI_MARIO_END;
            ac->m_GenkiPhase = SAC_GENKI_ARROW_END;
            unit::ChangePose(body, "M_S_1", 0.0f, unit::ANIME_FLAGS_SET_POSE, false);
        }
    }

    switch (ac->m_GenkiMarioState) {
    case SAC_GENKI_MARIO_READY:
        if (g_BtlPads[0].m_Hold[0] & BTLPAD_STICK_LEFT) {
            ac->m_GenkiMarioState = SAC_GENKI_MARIO_AIM;
            ac->m_GenkiMarioTimer = 0.0f;
            ac->m_GenkiRepeatTimer = data::GetParamData("SAC_SUPER_GENKI_REPEAT_INTERVAL", 0)->m_Value;
            ChangePoseAfterTable(body, "M_C_2A", 0.0f, unit::ANIME_FLAGS_SET_POSE);
        }
        break;
    case SAC_GENKI_MARIO_AIM:
        if (g_BtlPads[0].m_Hold[0] & BTLPAD_STICK_LEFT) {
            ac->m_GenkiRepeatTimer -= pouch::g_PouchData->fieldTimeStep;
            if (ac->m_GenkiRepeatTimer <= 2.0f && ac->m_GenkiRepeatTimer + pouch::g_PouchData->fieldTimeStep > 2.0f) {
                ChangePoseAfterTable(body, "M_C_2B", 0.0f, unit::ANIME_FLAGS_SET_POSE);
                body->playSe("SE_BTL_CMN_Sp_Genki_Stick_Flick", 0.0f, 1.0f, 0.0f);
            }
            if (ac->m_GenkiRepeatTimer <= 0.0f && ac->m_GenkiMode == GENKI_TYPE_SuperGenki) {
                ac->m_GenkiRepeatTimer = data::GetParamData("SAC_SUPER_GENKI_REPEAT_INTERVAL", 0)->m_Value;
                GenkiWeaponEntry();
            }
        } else {
            ac->m_GenkiMarioState = SAC_GENKI_MARIO_READY;
            GenkiWeaponEntry();
        }
        break;
    case SAC_GENKI_MARIO_POISON_START:
        ac->m_GenkiMarioState = SAC_GENKI_MARIO_POISON;
        ac->m_GenkiMarioTimer = 0.0f;
        unit::ChangePose(body, "M_D_1", 0.0f, unit::ANIME_FLAGS_SET_POSE, false);
        // fall through
    case SAC_GENKI_MARIO_POISON:
        ac->m_GenkiMarioTimer += pouch::g_PouchData->fieldTimeStep;
        {
            f32 prev = ac->m_GenkiMarioTimer - pouch::g_PouchData->fieldTimeStep;
            if (ac->m_GenkiMarioTimer >= 30.0f && prev < 30.0f) {
                unit::ChangePose(body, "M_X_1", 0.0f, unit::ANIME_FLAGS_SET_POSE, false);
            }
        }
        {
            f32 limit = data::GetParamData("SAC_GENKIGENKI_DOKU_KINOKO_TIME", 0)->m_Value;
            if (ac->m_GenkiMarioTimer >= limit) {
                unit::ChangePose(body, "M_I_Y", 0.0f, unit::ANIME_FLAGS_SET_POSE, false);
                ac->m_GenkiMarioState = SAC_GENKI_MARIO_READY;
                ac->m_GenkiMarioTimer = 0.0f;
            }
        }
        break;
    }

    ac = g_BattleWork->m_AC;
    switch (ac->m_GenkiPhase) {
    case SAC_GENKI_ARROW_START:
        ac->m_GenkiCursorRot = 0.0f;
        ac->m_GenkiArrowAngle = 30.0f;
        ac->m_GenkiArrowSpeed = 1.25f;
        ac->m_GenkiPhase = SAC_GENKI_ARROW_UP;
        // fall through
    case SAC_GENKI_ARROW_UP:
        // FAKE: a call that vanishes at the link; it makes the compiler read the rotation again below.
        chr::IsAlbedoPrelinkGuard();
        ac->m_GenkiCursorRot += pouch::g_PouchData->fieldTimeStep;
        if (ac->m_GenkiCursorRot >= 360.0f) {
            ac->m_GenkiCursorRot -= 360.0f;
        }
        ac->m_GenkiArrowAngle += ac->m_GenkiArrowSpeed * pouch::g_PouchData->fieldTimeStep;
        if (ac->m_GenkiArrowAngle >= 60.0f) {
            ac->m_GenkiArrowAngle = 60.0f;
            ac->m_GenkiArrowSpeed = -1.25f;
            ac->m_GenkiPhase = SAC_GENKI_ARROW_DOWN;
        }
        break;
    case SAC_GENKI_ARROW_DOWN:
        ac->m_GenkiCursorRot += pouch::g_PouchData->fieldTimeStep;
        if (ac->m_GenkiCursorRot >= 360.0f) {
            ac->m_GenkiCursorRot -= 360.0f;
        }
        ac->m_GenkiArrowAngle += ac->m_GenkiArrowSpeed * pouch::g_PouchData->fieldTimeStep;
        if (ac->m_GenkiArrowAngle <= 0.0f) {
            ac->m_GenkiArrowAngle = 0.0f;
            ac->m_GenkiArrowSpeed = 1.25f;
            ac->m_GenkiPhase = SAC_GENKI_ARROW_UP;
        }
        break;
    }

    main_weapon(top);
    main_object();
    main_star();
    return 0;
}

/** Ends the game: closes its display and frees the stars, Mario's shots and the table of items. */
void GenkiEnd() {
    ACWork* ac = g_BattleWork->m_AC;
    ui::UIGenki* ui = g_BattleWork->m_UIManager->getUI<ui::UIGenki>();
    ui->m_HealIcons[1]->changeAnime("AC_SpSkill1_6_HealIcon_Out", 3, 0, 0.0f);
    ui->m_HealIcons[0]->changeAnime("AC_SpSkill1_6_HealIcon_Out", 3, 0, 0.0f);
    if (ui->m_HasParty) {
        ui->m_HealIcons[2]->changeAnime("AC_SpSkill1_6_HealIcon_Out", 3, 0, 0.0f);
    }
    ui->m_State = ui::GENKI_STATE_END;
    for (s32 i = 0; i < SAC_GENKI_STAR_MAX; i++) {
        DeleteModel(ac->m_GenkiStars[i].m_Model);
    }
    // A slot's trail goes with its star.
    for (s32 i = 0; i < SAC_GENKI_WEAPON_MAX; i++) {
        SacGenkiWeapon& weapon = ac->m_GenkiWeapons[i];
        item::Item* model = weapon.m_Model.get();
        if (model == nullptr) {
            continue;
        }
        model->remove();
        weapon.m_Model.reset();
        DeleteModel(weapon.m_Trails[0]);
        DeleteModel(weapon.m_Trails[1]);
        DeleteModel(weapon.m_Trails[2]);
    }
    if (ac->m_GenkiTable != nullptr) {
        g_BattleAllocator.Free(ac->m_GenkiTable);
    }
}

/**
 * Mario throws a star: a free shot leaves his hand 7 frames later. Nothing happens when every shot is in the
 * air.
 */
void GenkiWeaponEntry() {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    unit::UNITPARTS* body = mario->findBodyParts();
    // A random idle slot is armed with a 7-frame delay, and Mario throws.
    s32 count = 0;
    s32 free[SAC_GENKI_WEAPON_MAX];
    for (s32 i = 0; i < ac->m_GenkiWeaponNum; i++) {
        if (ac->m_GenkiWeapons[i].m_State == SAC_GENKI_WEAPON_FREE) {
            free[count] = i;
            count++;
        }
    }
    if (count > 0) {
        SacGenkiWeapon& weapon = ac->m_GenkiWeapons[free[math::Randi(0, count - 1)]];
        weapon.m_State = SAC_GENKI_WEAPON_THROW;
        weapon.m_Timer = 7.0f;
        ChangePoseAfterTable(body, "M_C_2C", 0.0f, unit::ANIME_FLAGS_SET_POSE);
    }
}

}  // namespace sac

}  // namespace btl
}  // namespace wld
