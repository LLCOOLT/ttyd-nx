// The elements' AP display (unit wld/btl/ui/ui_element_ap, 0x71007f06ec).

#include <cmath>
#include <random>

#include "eft/manager.h"
#include "gfx/cam/viewproj.h"
#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "ui/hud/hud.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/effect.h"
#include "wld/btl/ui/ui.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace ui {

// The states of a star (UIElementAP::Star::m_State).
enum {
    ELEMENT_AP_STAR_APPEAR,
    ELEMENT_AP_STAR_POP,
    ELEMENT_AP_STAR_WAIT,
    ELEMENT_AP_STAR_VORTEX,
    ELEMENT_AP_STAR_FADE,
    ELEMENT_AP_STAR_END,
};

// The star power the stars have added since the recovery started (0x71025dc1f0).
static s32 s_GainedAp;

UIElementAP::~UIElementAP() {}

// 0x71007f0734
void UIElementAP::entry() {
    m_State = 0;
    for (s32 i = 0; i < 100; i++) {
        Star* star = &m_Stars[i];
        star->m_Active = 0;
        star->m_State = ELEMENT_AP_STAR_APPEAR;
        star->m_Position = math::Vec3::Zero();
        star->m_Speed = math::Vec3::Zero();
        star->m_From = math::Vec3::Zero();
        star->m_To = math::Vec3::Zero();
        star->m_Scale = math::Vec3::Zero();
        star->m_Ap = 0;
        star->m_Angle = 0.0f;
        star->m_AngleSpeed = 0.0f;
        star->m_Time = 0.0f;
        star->m_Duration = 0.0f;
        star->m_Radius = 0.0f;
        star->m_RadiusStart = 0.0f;
        star->m_Alpha = 0;
    }
    if (!m_Entried) {
        m_Entried = true;
    }
}

void UIElementAP::release() {
    UIBase::release();
}

// 0x71007f0974
// Draft of 0x71007f0974 (5116 bytes), not compared yet. Members of other areas that are not
// mapped are noted where main reads them:
//   AudienceWork 0x2f358 (the first amount of the recovery) and 0x2f35c (its total),
//   AudienceMember 0x158 (set when a star leaves the member),
//   the effect owner at BattleWork 0x25b8 with its create at 0x71007ad14c,
//   the screen camera g_Wld->[8]->[0xb8] (gfx::cam::Viewproj).
void UIElementAP::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State != 1) {
        return;
    }
    AudienceWork* audience = g_BattleWork->m_Audience;
    // The star power gauge, where the stars fly to (the constant at 0x7100c36960; the vortex
    // takes its distances from (98, 493)).
    const math::Vec3 gauge(94.0f, 493.0f, 0.0f);
    m_Target = gauge;
    if ((audience->m_BaseFlags & 0x100002) != 2) {
        s_GainedAp = 0;
        m_LastAp = pouch::g_PouchData->ap;
        return;
    }

    for (f32 step = pouch::g_PouchData->fieldTimeStep; step > 0.0f; step += -1.0f) {
        s32 active = 0;
        for (s32 i = 0; i < 100; i++) {
            active += m_Stars[i].m_Active & 1;
        }
        if (audience->m_UpDownPP <= 0) {
            bool any = false;
            for (s32 i = 0; i < 100; i++) {
                if (m_Stars[i].m_Active) {
                    any = true;
                    break;
                }
            }
            if (any) {
                continue;
            }
            // Every star arrived: the recovery is over.
            audience->m_BaseFlags &= ~2u;
            if (m_StarGetSe.isValid()) {
                snd::Voice* voice = m_StarGetSe.Get<snd::Voice>();
                voice->Stop(snd::Fade(0.0f), false);
                m_StarGetSe.clear();
            }
            audience->m_UpDownPP = 0;
            audience->m_UpDownPPTotal = 0;
            g_BattleWork->m_StatusWindowAPRecovery = false;
            g_BattleWork->updateStatusWindow();
            ::ui::hud::StatusFlash(false, false, false, m_LastAp != pouch::g_PouchData->ap);
            return;
        }
        if (audience->m_UpDownPPTotal == 0) {
            audience->m_UpDownPPTotal = audience->m_UpDownPP;
        }
        if (audience->m_UpDownPP > pouch::MAX_AP_MAX) {
            audience->m_UpDownPP = pouch::MAX_AP_MAX;
        }
        Star* star = nullptr;
        for (s32 i = 0; i < 100; i++) {
            if (!m_Stars[i].m_Active) {
                star = &m_Stars[i];
                break;
            }
        }
        if (star != nullptr) {
            s32 members[200];
            s32 count = 0;
            for (s32 i = 0; i < 200; i++) {
                if ((audience->m_Members[i].m_Flags & 0x103) == 1) {
                    members[count++] = i;
                }
            }
            s32 ap = 1;
            if (count != 0) {
                star->m_Active = 0;
                star->m_State = ELEMENT_AP_STAR_APPEAR;
                star->m_Position = math::Vec3::Zero();
                star->m_Speed = math::Vec3::Zero();
                star->m_From = math::Vec3::Zero();
                star->m_To = math::Vec3::Zero();
                star->m_Alpha = 0x80;
                star->m_Ap = 0;
                star->m_Angle = 0.0f;
                star->m_AngleSpeed = 0.0f;
                star->m_Time = 0.0f;
                star->m_Duration = 0.0f;
                star->m_Radius = 0.0f;
                star->m_RadiusStart = 0.0f;
                star->m_Active = 1;
                star->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
                std::uniform_int_distribution<s32> pick(0, std::abs(count) - 1);
                AudienceMember* member = &audience->m_Members[members[pick(math::g_RandomEngine)]];
                star->m_Position.set_x(member->m_Position.get_x());
                star->m_Position.set_y(member->m_Position.get_y() + 20.0f);
                star->m_Position.set_z(member->m_Position.get_z() + 1.0f);
                member->m_GreatCheersStop = true;
                math::Vec3 world = star->m_Position * g_DispScale;
                math::Vec3 screen(0.0f, 0.0f, 0.0f);
                if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
                    screen.set_x(screen.get_x() * 1920.0f * 0.5f);
                    screen.set_y(screen.get_y() * 1080.0f * 0.5f);
                    screen.set_z(0.0f);
                } else {
                    screen = math::Vec3(0.0f, 0.0f, 0.0f);
                }
                star->m_Position = screen;
                if (screen.get_x() == 0.0f && screen.get_y() == 0.0f) {
                    std::uniform_real_distribution<f32> wide(-1.0f, 1.0f);
                    star->m_Position.set_x(wide(math::g_RandomEngine) * 1920.0f * 0.5f);
                    std::uniform_real_distribution<f32> high(-500.0f, -300.0f);
                    star->m_Position.set_y(high(math::g_RandomEngine) + 20.0f);
                    star->m_Position.set_z(0.0f);
                }
                std::uniform_int_distribution<s32> dist(0, 0x7fff);
                star->m_Speed.set_x(static_cast<f32>(dist(math::g_RandomEngine)) * 40.0f / 32767.0f + -20.0f);
                star->m_Speed.set_y(static_cast<f32>(dist(math::g_RandomEngine)) * 10.0f / 32767.0f);
                star->m_Speed.set_z(0.0f);
                star->m_From = star->m_Position;
                star->m_To = math::Vec3(-96.0f, 106.0f, 0.0f);
                *star->m_Effect = effect::Entry(1.0f, g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Starpower",
                                                star->m_Position, math::Vec3());
                s32 total = audience->m_UpDownPPTotal;
                ap = audience->m_UpDownPP <= total / 100 ? 1 : total / 100 + 1;
                star->m_Ap = ap;
            }
            if (ap != 0) {
                if (audience->m_UpDownPP == audience->m_CheerPP) {
                    audience->soundGreatCheers();
                }
                s32 rest = audience->m_UpDownPP - ap;
                audience->m_UpDownPP = rest < 0 ? 0 : rest;
            }
        }
        if (active == 0 && !m_StarGetSe.isValid() && !m_VortexSe.isValid() && audience->m_Num >= 1) {
            m_StarGetSe = snd::se::Play("", "SE_BTL_SYS_Special_Gauge_Star_Get", snd::Fade(0.0f), 0.0f, 1.0f);
            m_VortexSe =
                snd::se::Play("", "SE_BTL_SYS_Special_Gauge_Star_Get_Vortex", snd::Fade(0.0f), 0.0f, 1.0f);
        }
    }

    for (s32 i = 0; i < 100; i++) {
        Star* star = &m_Stars[i];
        if (!star->m_Active) {
            continue;
        }
        switch (star->m_State) {
        case ELEMENT_AP_STAR_APPEAR: {
            star->m_State = ELEMENT_AP_STAR_POP;
            star->m_From = star->m_Position;
            star->m_To = star->m_Position;
            std::uniform_int_distribution<s32> dist(0, 0x7fff);
            f32 side = static_cast<f32>(dist(math::g_RandomEngine)) * 50.0f / 32767.0f + -25.0f;
            star->m_Time = 0.0f;
            star->m_Duration = 30.0f;
            star->m_To.set_x(star->m_To.get_x() + side);
            star->m_To.set_y(star->m_To.get_y() + 25.0f);
        }
            [[fallthrough]];
        case ELEMENT_AP_STAR_POP: {
            star->m_Time += pouch::g_PouchData->fieldTimeStep;
            star->m_Position.set_x(IntplValue(star->m_From.get_x(), star->m_To.get_x(), 5,
                                              static_cast<s32>(star->m_Time),
                                              static_cast<s32>(star->m_Duration), false));
            star->m_Position.set_y(IntplValue(star->m_From.get_y(), star->m_To.get_y(), 5,
                                              static_cast<s32>(star->m_Time),
                                              static_cast<s32>(star->m_Duration), false));
            if (star->m_Time >= static_cast<f32>(static_cast<s32>(star->m_Duration)) + -20.0f) {
                star->m_Scale.set_y(IntplValue(
                    0.9f, 0.8f, 4, static_cast<s32>(star->m_Time) - static_cast<s32>(star->m_Duration) + 20,
                    10, false));
                if (star->m_Time >= star->m_Duration) {
                    star->m_Time = 0.0f;
                    star->m_State = ELEMENT_AP_STAR_WAIT;
                    std::uniform_int_distribution<s32> dist(0, 9);
                    star->m_Duration = static_cast<f32>(dist(math::g_RandomEngine) + 15);
                    star->m_Scale = math::Vec3(0.9f, 0.9f, 0.9f);
                }
            }
            break;
        }
        case ELEMENT_AP_STAR_WAIT: {
            star->m_Time += pouch::g_PouchData->fieldTimeStep;
            if (star->m_Time >= star->m_Duration) {
                star->m_State = ELEMENT_AP_STAR_VORTEX;
                star->m_Time = 0.0f;
                std::uniform_int_distribution<s32> dist(0, 19);
                s32 frames = dist(math::g_RandomEngine);
                star->m_From = star->m_Position;
                star->m_To = gauge;
                star->m_Duration = static_cast<f32>(frames * 2 + 40);
                f32 x = star->m_Position.get_x() + -94.0f;
                f32 y = star->m_Position.get_y() + -493.0f;
                f32 radius = std::sqrt(x * x + y * y);
                star->m_RadiusStart = radius;
                star->m_Radius = radius;
                // TODO: main calls 0x7100ac0b50 (asinf or acosf; not checked).
                star->m_Angle = std::asin(y / radius);
                std::uniform_int_distribution<s32> speed(0, 0x7fff);
                star->m_AngleSpeed =
                    (static_cast<f32>(speed(math::g_RandomEngine)) * 0.2f / 32767.0f + 0.05f) * 2.0f;
                // The vortex sound stops once no other star is still on its way to the vortex.
                bool waiting = false;
                for (s32 j = 0; j < 100; j++) {
                    if (m_Stars[j].m_Active && j != i && m_Stars[j].m_State < ELEMENT_AP_STAR_VORTEX) {
                        waiting = true;
                        break;
                    }
                }
                if (!waiting && m_VortexSe.isValid()) {
                    snd::Voice* voice = m_VortexSe.Get<snd::Voice>();
                    voice->Stop(snd::Fade(0.0f), false);
                    m_VortexSe.clear();
                }
            }
            break;
        }
        case ELEMENT_AP_STAR_VORTEX: {
            if (!(star->m_Time > 0.0f)) {
                if (effect::Effect* eff = static_cast<effect::Effect*>(star->m_Effect->get())) {
                    if (eff->m_Handle.isValid()) {
                        eft::g_Manager->killEffect(eff->m_Handle.m_Effect);
                        eff->m_Handle.m_Effect = nullptr;
                    }
                }
                star->m_Effect->reset();
            } else if (!star->m_Effect->isValid()) {
                *star->m_Effect = effect::Entry(1.0f, g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Starpower",
                                                star->m_Position, math::Vec3());
            }
            star->m_Time += pouch::g_PouchData->fieldTimeStep;
            f32 radius = IntplValue(star->m_RadiusStart, 0.0f, 4, static_cast<s32>(star->m_Time),
                                    static_cast<s32>(star->m_Duration), false);
            star->m_Radius = radius;
            f32 angle = star->m_AngleSpeed + star->m_Angle;
            if (angle < 0.0f) {
                angle += 6.2831855f;
            }
            star->m_Angle = angle;
            f32 sinVal, cosVal;
            nn::util::SinCosEst(&sinVal, &cosVal, angle);
            star->m_Position.set_x(star->m_To.get_x() + radius * cosVal);
            star->m_Position.set_y(star->m_To.get_y() + radius * sinVal);
            if (star->m_Time >= star->m_Duration) {
                star->m_Time = 0.0f;
                star->m_State = ELEMENT_AP_STAR_FADE;
                star->m_Duration = 15.0f;
                star->m_Position = gauge;
            }
            break;
        }
        case ELEMENT_AP_STAR_FADE: {
            star->m_Time += pouch::g_PouchData->fieldTimeStep;
            star->m_Alpha = static_cast<u8>(static_cast<s32>(IntplValue(
                128.0f, 0.0f, 4, static_cast<s32>(star->m_Time), static_cast<s32>(star->m_Duration), false)));
            if (star->m_Time >= star->m_Duration) {
                star->m_Active = 0;
                if (!(g_BattleWork->m_BattleFlags & 0x200000) && !(g_BreakSlotFlags & 0x10)) {
                    pouch::PouchData* data = pouch::g_PouchData;
                    s16 ap = static_cast<s16>(data->ap + static_cast<s16>(star->m_Ap));
                    if (ap < 0) {
                        ap = 0;
                    }
                    if (data->maxAp < ap) {
                        ap = data->maxAp;
                    }
                    data->ap = ap;
                    s_GainedAp += star->m_Ap;
                }
                star->m_State = ELEMENT_AP_STAR_END;
            }
            if (effect::Effect* eff = static_cast<effect::Effect*>(star->m_Effect->get())) {
                if (eff->m_Handle.isValid()) {
                    eft::g_Manager->fadeEffect(eff->m_Handle.m_Effect);
                    eff->m_Handle.m_Effect = nullptr;
                }
            }
            break;
        }
        default:
            break;
        }
    }
}


// Each flying star's effect follows the star.
// 0x71007f1d70
void UIElementAP::draw() {
    if (m_State == 1) {
        // The counter and the pointer advance together at the top of the body (main's loop keeps a
        // 32-bit count with the pointer stepping beside it).
        s32 i = 0;
        Star* next = m_Stars;
        while (i < 100) {
            Star* star = next;
            i++;
            next++;
            if (!(star->m_Active & 1)) {
                continue;
            }
            if (effect::Effect* effect = static_cast<effect::Effect*>(star->m_Effect->get())) {
                effect->m_Position = star->m_Position;
            }
        }
    }
    UIBase::draw();
}

// 0x71007f1ed4
void UIElementAP::show() {
    m_Position = math::Vec3();
}

// 0x71007f1edc
void UIElementAP::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
}

// 0x71007f1eec
void UIElementAP::setup() {
    m_Position = math::Vec3();
    m_State = 1;
    m_Ready = true;
}

// 0x71007f1f04
const UIType* UIElementAP::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
