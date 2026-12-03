// The Genki (Sweet Treat and Sweet Feast) special move (unit ui/hud_3): the GameCube release's
// sac_genki.c. Mario throws stars at the falling hearts and flowers to fill the recovery totals.

#include <math.h>
#include <random>
#include <stdlib.h>

#include "gfx/camera.h"
#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/effect.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_genki.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace ui {

// 0x71004d0160
template <>
UIGenki* Manager::getUI<UIGenki>() {
    return DynamicCast<UIGenki>(m_UIs[UI_INDEX_GENKI].get());
}

}  // namespace ui

namespace sac {

namespace {

s32 s_GenkiTableNum = 25;
s32 s_SuperGenkiTableNum = 50;

inline s32 GenkiRandi(s32 max) {
    if (max == 0) {
        return 0;
    }
    return std::uniform_int_distribution<s32>(0, abs(max) - 1)(math::g_RandomEngine);
}

// Steps a shown total one toward its score, lighting its blink while it moves.
inline void StepDisp(f32& disp, s32 score, f32& blink) {
    if (static_cast<f32>(score) < disp) {
        blink = 60.0f;
        disp -= 1.0f;
    }
    if (disp < static_cast<f32>(score)) {
        blink = 60.0f;
        disp += 1.0f;
    }
}

inline void DecayBlink(f32& blink) {
    if (blink > 0.0f) {
        blink -= pouch::g_PouchData->fieldTimeStep;
        if (blink < 0.0f) {
            blink = 0.0f;
        }
    }
}

}  // namespace

// 0x71004cb9f0
s32 MainGenki(bool first, s32 partyId, s32 mode) {
    ACWork* ac = g_BattleWork->m_AC;
    if (first) {
        // The work is cleared, the time limit and the shot slots are read for the mode.
        ac->m_GenkiFlags = 0;
        ac->m_GenkiStep = 0;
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
        ac->m_GenkiMarioState = 0;
        ac->m_GenkiMarioTimer = 0.0f;
        ac->m_GenkiObjectTimer = 0.0f;
        ac->m_GenkiPartyId = 0;
        ac->m_GenkiRepeatTimer = 0.0f;
        ac->m_GenkiWeaponNum = 0;
        ac->m_GenkiTable = nullptr;
        ac->m_GenkiTableIndex = 0;
        ac->m_GenkiHitCount = 0;
        ac->m_GenkiPhase = 0;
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
            weapon.m_State = 0;
            weapon.m_Timer = 0.0f;
            weapon.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
            weapon.m_TrailPos[0] = math::Vec3(0.0f, 0.0f, 0.0f);
            weapon.m_TrailPos[1] = math::Vec3(0.0f, 0.0f, 0.0f);
            weapon.m_TrailPos[2] = math::Vec3(0.0f, 0.0f, 0.0f);
            weapon.m_Vel = math::Vec3(0.0f, 0.0f, 0.0f);
            weapon.m_Model = unit::ModelHandle();
            weapon.m_Trails[0] = unit::ModelHandle();
            weapon.m_Trails[1] = unit::ModelHandle();
            weapon.m_Trails[2] = unit::ModelHandle();
            weapon.m_Se = snd::VoiceHandle();

            SacGenkiObject& obj = ac->m_GenkiObjects[i];
            obj.m_State = 0;
            obj.m_Frame = 0.0f;
            obj.m_Type = 0;
            obj.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
            obj.m_Vel = math::Vec2(0.0f, 0.0f);
        }
        for (s32 i = 0; i < SAC_GENKI_STAR_MAX; i++) {
            SacGenkiStar& star = ac->m_GenkiStars[i];
            star.m_Active = 0;
            star.m_Frame = 0.0f;
            star.m_IsStarStone = 0;
            star.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
            star.m_Start = math::Vec3(0.0f, 0.0f, 0.0f);
            star.m_End = math::Vec3(0.0f, 0.0f, 0.0f);
            star.m_Vel = math::Vec3(0.0f, 0.0f, 0.0f);
            star.m_Scale = math::Vec3(0.0f, 0.0f, 0.0f);
            star.m_Rot = math::Vec3(0.0f, 0.0f, 0.0f);
            star.m_Radius = 0.0f;
            star.m_Phase = 0.0f;
            star.m_PhaseSpeed = 0.0f;
            star.m_Model = unit::ModelHandle();
            star.m_Se = snd::VoiceHandle();
        }
        ac->m_GenkiPartyId = partyId;
        ac->m_GenkiMode = mode;
        ac->m_GenkiTimeLeft = GetParam("SAC_GENKIGENKI_TIME_LIMIT");
        ac->m_GenkiHp = 0;
        ac->m_GenkiPhp = 0;
        ac->m_GenkiFp = 0;
        ac->m_GenkiHpDisp = 0.0f;
        ac->m_GenkiPhpDisp = 0.0f;
        ac->m_GenkiFpDisp = 0.0f;
        ac->m_GenkiWeaponNum = static_cast<s32>(
            GetParam(ac->m_GenkiMode != 0 ? "SAC_SUPER_GENKI_WEAPON_MAX" : "SAC_GENKIGENKI_WEAPON_MAX"));
        s32 size;
        if (ac->m_GenkiMode != 0) {
            s_SuperGenkiTableNum = static_cast<s32>(
                GetParam("SAC_SUPER_GENKI_MARIO_HEART_NUM") +
                GetParam("SAC_SUPER_GENKI_DEKA_MARIO_HEART_NUM") +
                GetParam("SAC_SUPER_GENKI_PARTY_HEART_NUM") +
                GetParam("SAC_SUPER_GENKI_DEKA_PARTY_HEART_NUM") +
                GetParam("SAC_SUPER_GENKI_FLOWER_NUM") +
                GetParam("SAC_SUPER_GENKI_DEKA_FLOWER_NUM") +
                GetParam("SAC_SUPER_GENKI_POISON_KINOKO_NUM"));
            size = s_SuperGenkiTableNum;
        } else {
            s_GenkiTableNum = static_cast<s32>(
                GetParam("SAC_GENKIGENKI_MARIO_HEART_NUM") +
                GetParam("SAC_GENKIGENKI_MARIO_PARTY_NUM") +
                GetParam("SAC_GENKIGENKI_FLOWER_NUM") +
                GetParam("SAC_GENKIGENKI_POISON_KINOKO_NUM"));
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
        ac->m_ResultAC = 0;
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
    case 1:
        ac->m_GenkiStep = 2;
        ac->m_GenkiMarioState = 1;
        ac->m_GenkiPhase = 1;
        ac->m_GenkiTableIndex = 0;
        if (ac->m_GenkiMode != 0) {
            s32 n = 0;
            s32 num = static_cast<s32>(GetParam("SAC_SUPER_GENKI_MARIO_HEART_NUM"));
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = 0;
            }
            num = static_cast<s32>(GetParam("SAC_SUPER_GENKI_DEKA_MARIO_HEART_NUM"));
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = 1;
            }
            num = static_cast<s32>(GetParam("SAC_SUPER_GENKI_PARTY_HEART_NUM"));
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = 2;
            }
            num = static_cast<s32>(GetParam("SAC_SUPER_GENKI_DEKA_PARTY_HEART_NUM"));
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = 3;
            }
            num = static_cast<s32>(GetParam("SAC_SUPER_GENKI_FLOWER_NUM"));
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = 4;
            }
            num = static_cast<s32>(GetParam("SAC_SUPER_GENKI_DEKA_FLOWER_NUM"));
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = 5;
            }
            num = static_cast<s32>(GetParam("SAC_SUPER_GENKI_POISON_KINOKO_NUM"));
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = 6;
            }
            for (s32 i = 0; i < 1000; i++) {
                s32 a = GenkiRandi(s_SuperGenkiTableNum);
                s32 b = GenkiRandi(s_SuperGenkiTableNum);
                s32 tmp = ac->m_GenkiTable[a];
                ac->m_GenkiTable[a] = ac->m_GenkiTable[b];
                ac->m_GenkiTable[b] = tmp;
            }
            if (ac->m_GenkiTable[0] == 6) {
                for (s32 i = 1; i < n; i++) {
                    if (ac->m_GenkiTable[i] != 6) {
                        ac->m_GenkiTable[0] = ac->m_GenkiTable[i];
                        ac->m_GenkiTable[i] = 6;
                        break;
                    }
                }
            }
        } else {
            s32 n = 0;
            s32 num = static_cast<s32>(GetParam("SAC_GENKIGENKI_MARIO_HEART_NUM"));
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = 0;
            }
            num = static_cast<s32>(GetParam("SAC_GENKIGENKI_MARIO_PARTY_NUM"));
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = 2;
            }
            num = static_cast<s32>(GetParam("SAC_GENKIGENKI_FLOWER_NUM"));
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = 4;
            }
            num = static_cast<s32>(GetParam("SAC_GENKIGENKI_POISON_KINOKO_NUM"));
            for (s32 i = 0; i < num; i++) {
                ac->m_GenkiTable[n++] = 6;
            }
            for (s32 i = 0; i < 1000; i++) {
                s32 a = GenkiRandi(s_GenkiTableNum);
                s32 b = GenkiRandi(s_GenkiTableNum);
                s32 tmp = ac->m_GenkiTable[a];
                ac->m_GenkiTable[a] = ac->m_GenkiTable[b];
                ac->m_GenkiTable[b] = tmp;
            }
            if (ac->m_GenkiTable[0] == 6) {
                for (s32 i = 1; i < n; i++) {
                    if (ac->m_GenkiTable[i] != 6) {
                        ac->m_GenkiTable[0] = ac->m_GenkiTable[i];
                        ac->m_GenkiTable[i] = 6;
                        break;
                    }
                }
            }
        }
        // fall through
    case 2:
        ac->m_GenkiObjectTimer -= pouch::g_PouchData->fieldTimeStep;
        if (ac->m_GenkiObjectTimer <= 0.0f) {
            ac->m_GenkiObjectTimer =
                GetParam(ac->m_GenkiMode != 0 ? "SAC_SUPER_GENKI_OBJECT_INTERVAL" : "SAC_GENKIGENKI_OBJECT_INTERVAL");
            if (ac->m_GenkiTimeLeft > 0.0f) {
                ACWork* work = g_BattleWork->m_AC;
                for (s32 i = 0; i < SAC_GENKI_OBJECT_MAX; i++) {
                    if (work->m_GenkiObjects[i].m_State == 0) {
                        work->m_GenkiObjects[i].m_State = 1;
                        break;
                    }
                }
            }
        }
        if (ac->m_GenkiTimeLeft > 0.0f) {
            ac->m_GenkiTimeLeft -= pouch::g_PouchData->fieldTimeStep;
        } else {
            s32 weaponNum = ac->m_GenkiWeaponNum;
            s32 i;
            for (i = 0; i < weaponNum; i++) {
                if (ac->m_GenkiWeapons[i].m_State != 0) {
                    break;
                }
            }
            s32 j;
            for (j = 0; j < SAC_GENKI_OBJECT_MAX; j++) {
                if (ac->m_GenkiObjects[j].m_State != 0) {
                    break;
                }
            }
            if (i == weaponNum && j == SAC_GENKI_OBJECT_MAX) {
                ac->m_GenkiStep = 3;
            }
        }
        break;
    }

    ac = g_BattleWork->m_AC;
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    unit::UNITPARTS* body = mario->getBodyParts();
    if (ac->m_GenkiMarioState >= 1 && ac->m_GenkiMarioState <= 4 && ac->m_GenkiTimeLeft <= 0.0f) {
        s32 count = 0;
        for (s32 i = 0; i < SAC_GENKI_OBJECT_MAX; i++) {
            if (ac->m_GenkiObjects[i].m_State == 2) {
                count++;
            }
        }
        if (count == 0) {
            ac->m_GenkiMarioState = 5;
            ac->m_GenkiPhase = 4;
            unit::ChangePose(body, "M_S_1", 0.0f, 3, false);
        }
    }

    switch (ac->m_GenkiMarioState) {
    case 1:
        if (g_BtlPads[0].m_Hold[0] & BTLPAD_STICK_LEFT) {
            ac->m_GenkiMarioState = 2;
            ac->m_GenkiMarioTimer = 0.0f;
            ac->m_GenkiRepeatTimer = GetParam("SAC_SUPER_GENKI_REPEAT_INTERVAL");
            unit::ChangePose(body, "M_C_2A", 0.0f, 3, false);
        }
        break;
    case 2:
        if (g_BtlPads[0].m_Hold[0] & BTLPAD_STICK_LEFT) {
            ac->m_GenkiRepeatTimer -= pouch::g_PouchData->fieldTimeStep;
            if (ac->m_GenkiRepeatTimer <= 2.0f && ac->m_GenkiRepeatTimer + pouch::g_PouchData->fieldTimeStep > 2.0f) {
                unit::ChangePose(body, "M_C_2B", 0.0f, 3, false);
                body->playSe("SE_BTL_CMN_Sp_Genki_Stick_Flick", 0.0f, 1.0f, 0.0f);
            }
            if (ac->m_GenkiRepeatTimer <= 0.0f && ac->m_GenkiMode == 1) {
                ac->m_GenkiRepeatTimer = GetParam("SAC_SUPER_GENKI_REPEAT_INTERVAL");
                GenkiWeaponEntry();
            }
        } else {
            ac->m_GenkiMarioState = 1;
            GenkiWeaponEntry();
        }
        break;
    case 3:
        ac->m_GenkiMarioState = 4;
        ac->m_GenkiMarioTimer = 0.0f;
        unit::ChangePose(body, "M_D_1", 0.0f, 3, false);
        // fall through
    case 4:
        ac->m_GenkiMarioTimer += pouch::g_PouchData->fieldTimeStep;
        if (ac->m_GenkiMarioTimer >= 30.0f && ac->m_GenkiMarioTimer - pouch::g_PouchData->fieldTimeStep < 30.0f) {
            unit::ChangePose(body, "M_X_1", 0.0f, 3, false);
        }
        if (ac->m_GenkiMarioTimer >= GetParam("SAC_GENKIGENKI_DOKU_KINOKO_TIME")) {
            unit::ChangePose(body, "M_I_Y", 0.0f, 3, false);
            ac->m_GenkiMarioState = 1;
            ac->m_GenkiMarioTimer = 0.0f;
        }
        break;
    }

    ac = g_BattleWork->m_AC;
    switch (ac->m_GenkiPhase) {
    case 1:
        ac->m_GenkiPhase = 2;
        ac->m_GenkiCursorRot = 0.0f;
        ac->m_GenkiArrowAngle = 30.0f;
        ac->m_GenkiArrowSpeed = 1.25f;
        // fall through
    case 2:
        ac->m_GenkiCursorRot += pouch::g_PouchData->fieldTimeStep;
        if (ac->m_GenkiCursorRot >= 360.0f) {
            ac->m_GenkiCursorRot -= 360.0f;
        }
        ac->m_GenkiArrowAngle += ac->m_GenkiArrowSpeed * pouch::g_PouchData->fieldTimeStep;
        if (ac->m_GenkiArrowAngle >= 60.0f) {
            ac->m_GenkiArrowAngle = 60.0f;
            ac->m_GenkiArrowSpeed = -1.25f;
            ac->m_GenkiPhase = 3;
        }
        break;
    case 3:
        ac->m_GenkiCursorRot += pouch::g_PouchData->fieldTimeStep;
        if (ac->m_GenkiCursorRot >= 360.0f) {
            ac->m_GenkiCursorRot -= 360.0f;
        }
        ac->m_GenkiArrowAngle += ac->m_GenkiArrowSpeed * pouch::g_PouchData->fieldTimeStep;
        if (ac->m_GenkiArrowAngle <= 0.0f) {
            ac->m_GenkiArrowAngle = 0.0f;
            ac->m_GenkiArrowSpeed = 1.25f;
            ac->m_GenkiPhase = 2;
        }
        break;
    }

    for (s32 i = 0; i < ac->m_GenkiWeaponNum; i++) {
        unit::BTLUNIT* mario = g_BattleWork->getMario();
        SacGenkiWeapon& weapon = ac->m_GenkiWeapons[i];
        weapon.m_TrailPos[2] = weapon.m_TrailPos[1];
        weapon.m_TrailPos[1] = weapon.m_TrailPos[0];
        weapon.m_TrailPos[0] = weapon.m_Pos;

        switch (weapon.m_State) {
        case 0:
            weapon.m_Pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            break;
        case 1:
            weapon.m_Timer -= pouch::g_PouchData->fieldTimeStep;
            if (weapon.m_Timer >= 0.0f) {
                break;
            }
            weapon.m_State = 2;
            {
                f32 rad = (ac->m_GenkiArrowAngle * 2.0f) * 3.141592f / 360.0f;
                weapon.m_Pos.set_x(mario->m_Position.get_x());
                weapon.m_Pos.set_y(mario->m_Position.get_y());
                weapon.m_Pos.set_z(mario->m_Position.get_z());
                weapon.m_Pos.set_x(weapon.m_Pos.get_x() + mario->m_StatusMg * 20.0f);
                weapon.m_Pos.set_y(weapon.m_Pos.get_y() + mario->m_StatusMg * 10.0f);
                weapon.m_Vel = math::Vec3(nn::util::CosEst(rad) * 10.0f, nn::util::SinEst(rad) * 10.0f, 0.0f);
                for (s32 j = 0; j < SAC_GENKI_WEAPON_MAX; j++) {
                    if (ac->m_GenkiMarks[j].m_Timer <= 0) {
                        ac->m_GenkiMarks[j].m_Timer = 30;
                        ac->m_GenkiMarks[j].m_Pos = ac->m_GenkiCursorPos;
                        ac->m_GenkiMarks[j].m_Angle = ac->m_GenkiCursorRot * 2.0f;
                        break;
                    }
                }
                f32 scale = ui::g_DispScale;
                weapon.m_Se = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Star_Shot", weapon.m_Pos.get_x() * scale,
                                               weapon.m_Pos.get_y() * scale, weapon.m_Pos.get_z() * scale,
                                               snd::Fade(0.0f), 0.0f, 1.0f);
            }
            // fall through
        case 2:
            for (f32 dt = pouch::g_PouchData->fieldTimeStep; dt > 0.0f;) {
                f32 step = fminf(dt, 1.0f);
                dt -= step;
                weapon.m_Pos.set_x(weapon.m_Pos.get_x() + weapon.m_Vel.get_x() * step);
                weapon.m_Pos.set_y(weapon.m_Pos.get_y() + weapon.m_Vel.get_y() * step);
                weapon.m_Vel.set_y(weapon.m_Vel.get_y() - 0.15f * step);
            }
            if (weapon.m_Pos.get_x() >= 250.0f || weapon.m_Pos.get_y() >= 180.0f ||
                weapon.m_Pos.get_y() <= mario->m_Position.get_y()) {
                weapon.m_State = 3;
            } else {
                f32 minDistSq = 10000000.0f;
                s32 hitIdx = -1;
                for (s32 j = 0; j < SAC_GENKI_OBJECT_MAX; j++) {
                    if (ac->m_GenkiObjects[j].m_State == 2) {
                        f32 dx = weapon.m_Pos.get_x() - ac->m_GenkiObjects[j].m_Pos.get_x();
                        f32 dy = weapon.m_Pos.get_y() - ac->m_GenkiObjects[j].m_Pos.get_y();
                        f32 distSq = dx * dx + dy * dy;
                        if (distSq < minDistSq) {
                            minDistSq = distSq;
                            hitIdx = j;
                        }
                    }
                }
                if (hitIdx != -1) {
                    SacGenkiObject& obj = ac->m_GenkiObjects[hitIdx];
                    f32 hitDistSq;
                    switch (obj.m_Type) {
                    case 0:
                    case 2:
                    case 4:
                        hitDistSq = 576.0f;
                        break;
                    case 1:
                    case 3:
                    case 5:
                        hitDistSq = 1296.0f;
                        break;
                    case 6:
                        hitDistSq = 344.0f;
                        break;
                    default:
                        hitDistSq = 1296.0f;
                        break;
                    }
                    f32 scale = ui::g_DispScale;
                    math::Vec3 screen(0.0f, 0.0f, 0.0f);
                    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, obj.m_Pos * scale)) {
                        screen = math::Vec3((screen.get_x() * 1920.0f) * 0.5f, (screen.get_y() * 1080.0f) * 0.5f, 0.0f);
                    } else {
                        screen = math::Vec3(0.0f, 0.0f, 0.0f);
                    }
                    f32 maxScreenY;
                    switch (obj.m_Type) {
                    case 1:
                    case 3:
                    case 5:
                        maxScreenY = 375.0f;
                        break;
                    default:
                        maxScreenY = 325.0f;
                        break;
                    }
                    if (minDistSq <= hitDistSq && screen.get_y() < maxScreenY) {
                        weapon.m_State = 3;
                        obj.m_State = 3;
                        scale = ui::g_DispScale;
                        effect::Entry(1.0f, g_BattleWork->m_EffectManager, "", "Eff_MAR_BTL_Kirakira",
                                      obj.m_Pos * scale, math::Vec3(0.0f, 0.0f, 0.0f));
                        effect::Entry(1.0f, g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Hit_Hanyou",
                                      obj.m_Pos * scale, math::Vec3(0.0f, 0.0f, 0.0f));
                        scale = ui::g_DispScale;
                        f32 sx = weapon.m_Pos.get_x() * scale;
                        f32 sy = weapon.m_Pos.get_y() * scale;
                        f32 sz = weapon.m_Pos.get_z() * scale;
                        switch (obj.m_Type) {
                        case 0:
                            snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Get_HP", sx, sy, sz, snd::Fade(0.0f), 0.0f, 1.0f);
                            ac->m_GenkiHp++;
                            if (ac->m_GenkiHp >= 99) {
                                ac->m_GenkiHp = 99;
                            }
                            ac->m_GenkiHitCount++;
                            break;
                        case 1:
                            snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Get_HP", sx, sy, sz, snd::Fade(0.0f), 0.0f, 1.0f);
                            ac->m_GenkiHp += 3;
                            if (ac->m_GenkiHp >= 99) {
                                ac->m_GenkiHp = 99;
                            }
                            ac->m_GenkiHitCount++;
                            break;
                        case 2:
                            snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Get_HP", sx, sy, sz, snd::Fade(0.0f), 0.0f, 1.0f);
                            ac->m_GenkiPhp++;
                            if (ac->m_GenkiPhp >= 99) {
                                ac->m_GenkiPhp = 99;
                            }
                            ac->m_GenkiHitCount++;
                            break;
                        case 3:
                            snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Get_HP", sx, sy, sz, snd::Fade(0.0f), 0.0f, 1.0f);
                            ac->m_GenkiPhp += 3;
                            if (ac->m_GenkiPhp >= 99) {
                                ac->m_GenkiPhp = 99;
                            }
                            ac->m_GenkiHitCount++;
                            break;
                        case 4:
                            snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Get_FP", sx, sy, sz, snd::Fade(0.0f), 0.0f, 1.0f);
                            ac->m_GenkiFp++;
                            if (ac->m_GenkiFp >= 99) {
                                ac->m_GenkiFp = 99;
                            }
                            ac->m_GenkiHitCount++;
                            break;
                        case 5:
                            snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Get_FP", sx, sy, sz, snd::Fade(0.0f), 0.0f, 1.0f);
                            ac->m_GenkiFp += 3;
                            if (ac->m_GenkiFp >= 99) {
                                ac->m_GenkiFp = 99;
                            }
                            ac->m_GenkiHitCount++;
                            break;
                        case 6:
                            snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Get_Poison", sx, sy, sz, snd::Fade(0.0f), 0.0f,
                                             1.0f);
                            scale = ui::g_DispScale;
                            effect::Entry(1.0f, g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Genki_Poison",
                                          obj.m_Pos * scale, math::Vec3(0.0f, 0.0f, 0.0f));
                            ac->m_GenkiMarioState = 3;
                            break;
                        }
                        if (obj.m_Type < 6) {
                            if (ac->m_GenkiMarioState != 4 && ac->m_ResultAC != 4 &&
                                (ac->m_GenkiHitCount % 3) == 0) {
                                ac->m_AttackAC = (ac->m_GenkiMode == 0) ? 29 : 34;
                                ac->m_ResultAC = 3;
                            }
                        } else if (obj.m_Type == 6) {
                            ac->m_AttackAC = (ac->m_GenkiMode == 0) ? 29 : 34;
                            ac->m_ResultAC = 4;
                        }
                    }
                }
            }
            break;
        case 3:
            snd::se::Stop(weapon.m_Se, snd::Fade(0.0f));
            weapon.m_State = 0;
            break;
        }

        if (unit::Model* model = weapon.m_Model.get(); model != nullptr && model->m_StateReady) {
            model->m_Position = weapon.m_Pos * ui::g_DispScale;
            model->m_Scale = math::Vec3(1.125f, 1.125f, 1.125f);
        }
        if (weapon.m_Se.isValid() && weapon.m_State == 2) {
            f32 scale = ui::g_DispScale;
            snd::se::SetPos(weapon.m_Se, weapon.m_Pos.get_x() * scale, weapon.m_Pos.get_y() * scale,
                            weapon.m_Pos.get_z() * scale);
        }
        for (s32 j = 0; j < 3; j++) {
            if (unit::Model* trail = weapon.m_Trails[j].get(); trail != nullptr && trail->m_StateReady) {
                trail->m_Position = weapon.m_TrailPos[j] * ui::g_DispScale;
                trail->m_Scale = math::Vec3(1.125f, 1.125f, 1.125f);
            }
        }
    }

    for (s32 i = 0; i < SAC_GENKI_OBJECT_MAX; i++) {
        unit::BTLUNIT* mario = g_BattleWork->getMario();
        SacGenkiObject& obj = ac->m_GenkiObjects[i];
        switch (obj.m_State) {
        case 1:
            obj.m_State = 2;
            obj.m_Frame = 0.0f;
            {
                s32 maxTable = (ac->m_GenkiMode == 0) ? s_GenkiTableNum : s_SuperGenkiTableNum;
                if (ac->m_GenkiTableIndex < maxTable) {
                    obj.m_Type = ac->m_GenkiTable[ac->m_GenkiTableIndex];
                } else {
                    s32 r = std::uniform_int_distribution<s32>(0, ac->m_GenkiMode == 0 ? 6 : 13)(math::g_RandomEngine);
                    if (r == 0) {
                        obj.m_Type = 6;
                    } else {
                        static const s32 s_Types[] = {0, 4, 2};
                        obj.m_Type =
                            s_Types[std::uniform_int_distribution<s32>(0, ac->m_GenkiPartyId != -1 ? 2 : 1)(
                                math::g_RandomEngine)];
                        if (std::uniform_int_distribution<s32>(0, 4)(math::g_RandomEngine) == 0 &&
                            ac->m_GenkiMode == 1) {
                            if (obj.m_Type == 0) {
                                obj.m_Type = 1;
                            } else if (obj.m_Type == 2) {
                                obj.m_Type = 3;
                            } else if (obj.m_Type == 4) {
                                obj.m_Type = 5;
                            }
                        }
                    }
                }
                if (ac->m_GenkiPartyId == -1) {
                    if (obj.m_Type == 2) {
                        obj.m_Type = 0;
                    } else if (obj.m_Type == 3) {
                        obj.m_Type = 1;
                    }
                }
                ac->m_GenkiTableIndex++;
                s32 starIdx = (ac->m_GenkiMode == 0)
                                  ? std::uniform_int_distribution<s32>(0, 6)(math::g_RandomEngine)
                                  : 0;
                const math::Vec3& starPos = ac->m_GenkiStars[starIdx].m_Pos;
                obj.m_Pos.set_x(starPos.get_x());
                obj.m_Pos.set_y(starPos.get_y());
                obj.m_Pos.set_z(mario->m_Position.get_z() + static_cast<f32>(i) - 5.0f);
            }
            // fall through
        case 2:
            obj.m_Pos.set_y(obj.m_Pos.get_y() -
                            ((ac->m_GenkiMode == 0) ? 1.32f : 1.98f) * pouch::g_PouchData->fieldTimeStep);
            if (obj.m_Pos.get_y() <= mario->m_Position.get_y() + 15.0f) {
                obj.m_State = 3;
                math::Vec3 pos = obj.m_Pos * ui::g_DispScale;
                effect::Entry(1.0f, g_BattleWork->m_EffectManager, "", "Eff_MAR_BTL_Kirakira", pos,
                              math::Vec3(0.0f, 0.0f, 0.0f));
                snd::se::PlayPos("", "SE_BTL_CMN_Sp_Genki_Vanish", pos.get_x(), pos.get_y(), pos.get_z(),
                                 snd::Fade(0.0f), 0.0f, 1.0f);
            }
            obj.m_Frame += pouch::g_PouchData->fieldTimeStep;
            if (obj.m_Frame > 120.0f) {
                obj.m_Frame = 0.0f;
            }
            break;
        case 3:
            obj.m_State = 0;
            break;
        }
    }

    ac = g_BattleWork->m_AC;
    if (ac->m_GenkiMode != 0) {
        unit::BTLUNIT* mario = g_BattleWork->getMario();
        SacGenkiStar& star = ac->m_GenkiStars[0];
        switch (star.m_Active) {
        case 1:
            star.m_Active = 2;
            star.m_Frame = 0.0f;
            star.m_Model = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, 4, false);
            star.m_Pos.set_x(mario->m_Position.get_x());
            star.m_Pos.set_y(mario->m_Position.get_y());
            star.m_Pos.set_z(mario->m_Position.get_z());
            star.m_Scale = math::Vec3(0.0f, 0.0f, 0.0f);
            star.m_Rot = math::Vec3(0.0f, 0.0f, 0.0f);
            star.m_Pos.set_y(star.m_Pos.get_y() + mario->m_StatusMg * static_cast<f32>(mario->m_Height) + 37.0f);
            star.m_Start = star.m_Pos;
            star.m_End = math::Vec3(star.m_Pos.get_x() + 1.0f, star.m_Pos.get_y() + 50.0f, star.m_Pos.get_z() - 1.0f);
            // fall through
        case 2:
            star.m_Frame += pouch::g_PouchData->fieldTimeStep;
            if (static_cast<s32>(star.m_Frame) <= 100) {
                star.m_Pos.set_x(IntplValue(star.m_Start.get_x(), star.m_End.get_x(), 0,
                                            static_cast<s32>(star.m_Frame), 100, false));
                star.m_Pos.set_y(IntplValue(star.m_Start.get_y(), star.m_End.get_y(), 0,
                                            static_cast<s32>(star.m_Frame), 100, false));
                star.m_Pos.set_z(IntplValue(star.m_Start.get_z(), star.m_End.get_z(), 0,
                                            static_cast<s32>(star.m_Frame), 100, false));
                f32 s = IntplValue(0.0f, 2.0f, 0, static_cast<s32>(star.m_Frame), 100, false);
                star.m_Scale = math::Vec3(s, s, s);
            } else {
                star.m_Pos = star.m_End;
                star.m_Scale = math::Vec3(2.0f, 2.0f, 2.0f);
            }
            star.m_Rot.set_y(IntplValue(0.0f, 2160.0f, 4, static_cast<s32>(star.m_Frame), 120, false));
            if (static_cast<s32>(star.m_Frame) >= 120) {
                star.m_Active = 3;
                star.m_Frame = 0.0f;
                star.m_Start = star.m_Pos;
                s32 r = std::uniform_int_distribution<s32>(0, 0x7fff)(math::g_RandomEngine);
                star.m_End = math::Vec3((static_cast<f32>(r) * 200.0f) / 32767.0f, 180.0f, star.m_Start.get_z());
                star.m_Vel =
                    math::Vec3(0.0f, ((180.0f - star.m_Start.get_y()) * 2.0f - (0.2f * 60.0f) * 60.0f) / 120.0f, 0.0f);
            }
            break;
        case 3:
            for (f32 dt = pouch::g_PouchData->fieldTimeStep; dt > 0.0f;) {
                f32 step = fminf(dt, 1.0f);
                dt -= step;
                star.m_Frame += step;
                star.m_Pos.set_x(
                    IntplValue(star.m_Start.get_x(), star.m_End.get_x(), 4, static_cast<s32>(star.m_Frame), 60, false));
                star.m_Pos.set_y(star.m_Pos.get_y() + star.m_Vel.get_y() * step);
                star.m_Vel.set_y(star.m_Vel.get_y() + 0.2f * step);
            }
            star.m_Rot.set_y(0.0f);
            star.m_Scale = math::Vec3(2.0f, 2.0f, 2.0f);
            if (static_cast<s32>(star.m_Frame) >= 60) {
                f32 scale = ui::g_DispScale;
                star.m_Se = snd::se::PlayPos("", "SE_BTL_CMN_Sp_ChoGenki_Shine_lp", star.m_Pos.get_x() * scale,
                                             star.m_Pos.get_y() * scale, star.m_Pos.get_z() * scale, snd::Fade(0.0f),
                                             0.0f, 1.0f);
                star.m_Active = 4;
                if (std::uniform_int_distribution<s32>(0, 1)(math::g_RandomEngine) == 0) {
                    star.m_Vel.set_x(-2.0f);
                }
                star.m_Vel.set_x(2.0f);
                star.m_Vel.set_y(0.0f);
            }
            break;
        case 4:
            star.m_Pos.set_x(star.m_Pos.get_x() + star.m_Vel.get_x());
            if (star.m_Pos.get_x() < 0.0f) {
                star.m_Vel.set_x(3.0f);
            }
            if (star.m_Pos.get_x() > 200.0f) {
                star.m_Vel.set_x(-3.0f);
            }
            star.m_Vel.set_y(star.m_Vel.get_y() + 0.1f * pouch::g_PouchData->fieldTimeStep);
            if (star.m_Vel.get_y() >= 6.283184f) {
                star.m_Vel.set_y(star.m_Vel.get_y() - 6.283184f);
            }
            {
                star.m_Pos.set_y(nn::util::SinEst(star.m_Vel.get_y()) * 10.0f + 180.0f);
                f32 scale = ui::g_DispScale;
                snd::se::SetPos(star.m_Se, star.m_Pos.get_x() * scale, star.m_Pos.get_y() * scale,
                                star.m_Pos.get_z() * scale);
            }
            if (ac->m_GenkiTimeLeft <= 0.0f) {
                snd::se::Stop(star.m_Se, snd::Fade(0.0f));
                star.m_Active = 5;
                star.m_Frame = 0.0f;
                star.m_Pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            }
            break;
        }
        if (unit::Model* model = star.m_Model.get(); model != nullptr && model->m_StateReady) {
            model->m_Position = star.m_Pos * ui::g_DispScale;
            model->m_2ndRot.set_x(star.m_Rot.get_x());
            model->m_2ndRot.set_y(star.m_Rot.get_y());
            model->m_2ndRot.set_z(star.m_Rot.get_z());
            f32 s = star.m_Scale.get_x() * 1.5f;
            model->m_Scale = math::Vec3(s, s, s);
        }
    } else {
        for (s32 i = 0; i < SAC_GENKI_STAR_MAX; i++) {
            unit::BTLUNIT* mario = g_BattleWork->getMario();
            SacGenkiStar& star = ac->m_GenkiStars[i];
            switch (star.m_Active) {
            case 1:
                star.m_Active = 2;
                star.m_Frame = 0.0f;
                star.m_Model = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, i, false);
                star.m_Pos.set_x(mario->m_Position.get_x());
                star.m_Pos.set_y(mario->m_Position.get_y());
                star.m_Pos.set_z(mario->m_Position.get_z());
                star.m_Scale = math::Vec3(0.0f, 0.0f, 0.0f);
                star.m_Rot = math::Vec3(0.0f, 0.0f, 0.0f);
                star.m_Radius = 0.0f;
                {
                    f32 baseY = star.m_Pos.get_y() + (mario->m_StatusMg * static_cast<f32>(mario->m_Height) + 37.0f);
                    star.m_Start = math::Vec3(star.m_Pos.get_x(), baseY, star.m_Pos.get_z());
                    star.m_Pos.set_y(baseY);
                    star.m_End = math::Vec3(star.m_Pos.get_x(), baseY + 30.0f, star.m_Pos.get_z());
                }
                star.m_Phase = (static_cast<f32>(i) * 6.283184f) / 7.0f;
                star.m_PhaseSpeed = 0.1f;
                // fall through
            case 2:
                star.m_Frame += pouch::g_PouchData->fieldTimeStep;
                if (static_cast<s32>(star.m_Frame) <= 100) {
                    star.m_Pos.set_y(
                        IntplValue(star.m_Start.get_y(), star.m_End.get_y(), 0, static_cast<s32>(star.m_Frame), 100,
                                   false));
                    star.m_Radius = IntplValue(0.0f, 40.0f, 0, static_cast<s32>(star.m_Frame), 100, false);
                    star.m_Phase += star.m_PhaseSpeed * pouch::g_PouchData->fieldTimeStep;
                    star.m_Pos.set_x(mario->m_Position.get_x() + star.m_Radius * nn::util::CosEst(star.m_Phase));
                    star.m_Pos.set_z((mario->m_Position.get_z() + star.m_Radius * nn::util::SinEst(star.m_Phase)) -
                                     20.0f);
                    f32 sc = IntplValue(0.0f, 0.75f, 0, static_cast<s32>(star.m_Frame), 100, false);
                    star.m_Scale = math::Vec3(sc, sc, sc);
                } else {
                    star.m_Pos.set_y(star.m_End.get_y());
                    star.m_Phase += star.m_PhaseSpeed * pouch::g_PouchData->fieldTimeStep;
                    star.m_Pos.set_x(mario->m_Position.get_x() + star.m_Radius * nn::util::CosEst(star.m_Phase));
                    star.m_Pos.set_z(mario->m_Position.get_z() + star.m_Radius * nn::util::SinEst(star.m_Phase));
                    star.m_Scale = math::Vec3(0.75f, 0.75f, 0.75f);
                }
                star.m_Rot.set_y(IntplValue(0.0f, 2160.0f, 4, static_cast<s32>(star.m_Frame), 120, false));
                if (static_cast<s32>(star.m_Frame) >= 120) {
                    star.m_Active = 3;
                    star.m_Frame = 0.0f;
                    star.m_Start = star.m_Pos;
                    s32 r = std::uniform_int_distribution<s32>(0, 0x7fff)(math::g_RandomEngine);
                    star.m_End = math::Vec3((static_cast<f32>(r) * 200.0f) / 32767.0f, 180.0f, star.m_Start.get_z());
                    f32 acc = 0.2f - static_cast<f32>(i) * 0.01f;
                    star.m_Vel = math::Vec3(
                        0.0f, ((180.0f - star.m_Start.get_y()) * 2.0f - (acc * 60.0f) * 60.0f) / 120.0f, 0.0f);
                }
                break;
            case 3:
                for (f32 dt = pouch::g_PouchData->fieldTimeStep; dt > 0.0f;) {
                    f32 step = fminf(dt, 1.0f);
                    dt -= step;
                    star.m_Frame += step;
                    star.m_Pos.set_x(IntplValue(star.m_Start.get_x(), star.m_End.get_x(), 4,
                                                static_cast<s32>(star.m_Frame), 60, false));
                    f32 acc = 0.2f - static_cast<f32>(i) * 0.01f;
                    star.m_Pos.set_y(star.m_Pos.get_y() + star.m_Vel.get_y() * step);
                    star.m_Vel.set_y(star.m_Vel.get_y() + acc * step);
                }
                star.m_Rot.set_y(0.0f);
                star.m_Scale = math::Vec3(0.75f, 0.75f, 0.75f);
                if (static_cast<s32>(star.m_Frame) >= 60) {
                    if (i == 0) {
                        ac->m_GenkiStars[0].m_Se =
                            snd::se::Play("", "SE_BTL_CMN_Sp_Genki_Shine_lp", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    star.m_Active = 4;
                    star.m_Frame = 0.0f;
                    if (std::uniform_int_distribution<s32>(0, 1)(math::g_RandomEngine) == 0) {
                        star.m_Vel.set_x(-2.0f - static_cast<f32>(i) * 0.05f);
                    }
                    star.m_Vel.set_x(2.0f + static_cast<f32>(i) * 0.05f);
                    star.m_Vel.set_y(0.0f);
                }
                break;
            case 4:
                star.m_Pos.set_x(star.m_Pos.get_x() + star.m_Vel.get_x());
                if (star.m_Pos.get_x() < 0.0f) {
                    star.m_Vel.set_x(3.0f + static_cast<f32>(i) * 0.05f);
                }
                if (star.m_Pos.get_x() > 200.0f) {
                    star.m_Vel.set_x(-3.0f - static_cast<f32>(i) * 0.05f);
                }
                star.m_Vel.set_y(star.m_Vel.get_y() +
                                 (0.1f + static_cast<f32>(i) * 0.01f) * pouch::g_PouchData->fieldTimeStep);
                if (star.m_Vel.get_y() >= 6.283184f) {
                    star.m_Vel.set_y(star.m_Vel.get_y() - 6.283184f);
                }
                star.m_Pos.set_y(nn::util::SinEst(star.m_Vel.get_y()) * 10.0f + 180.0f);
                if (ac->m_GenkiTimeLeft <= 0.0f) {
                    if (i == 0) {
                        snd::se::Stop(ac->m_GenkiStars[0].m_Se, snd::Fade(0.0f));
                    }
                    star.m_Active = 5;
                    star.m_Frame = 0.0f;
                    star.m_Pos = math::Vec3(0.0f, -1000.0f, 0.0f);
                }
                break;
            }
            if (unit::Model* model = star.m_Model.get(); model != nullptr && model->m_StateReady) {
                model->m_Position = star.m_Pos * ui::g_DispScale;
                model->m_2ndRot.set_x(star.m_Rot.get_x());
                model->m_2ndRot.set_y(star.m_Rot.get_y());
                model->m_2ndRot.set_z(star.m_Rot.get_z());
                f32 s = star.m_Scale.get_x() * 1.5f;
                model->m_Scale = math::Vec3(s, s, s);
            }
        }
    }
    return 0;
}

// 0x71004d0260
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
        unit::Model* model = weapon.m_Model.get();
        if (model == nullptr) {
            continue;
        }
        model->attach();
        weapon.m_Model.reset();
        DeleteModel(weapon.m_Trails[0]);
        DeleteModel(weapon.m_Trails[1]);
        DeleteModel(weapon.m_Trails[2]);
    }
    if (ac->m_GenkiTable != nullptr) {
        g_BattleAllocator.Free(ac->m_GenkiTable);
    }
}

// 0x71004d0700
void GenkiWeaponEntry() {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    unit::UNITPARTS* body = mario->getBodyParts();
    // A random idle slot is armed with a 7-frame delay, and Mario throws.
    s32 count = 0;
    s32 free[SAC_GENKI_WEAPON_MAX];
    for (s32 i = 0; i < ac->m_GenkiWeaponNum; i++) {
        if (ac->m_GenkiWeapons[i].m_State == 0) {
            free[count] = i;
            count++;
        }
    }
    if (count > 0) {
        SacGenkiWeapon& weapon = ac->m_GenkiWeapons[free[math::Randi(0, count - 1)]];
        weapon.m_State = 1;
        weapon.m_Timer = 7.0f;
        unit::ChangePose(body, "M_C_2C", 0.0f, 3, false);
    }
}

}  // namespace sac

}  // namespace btl
}  // namespace wld
