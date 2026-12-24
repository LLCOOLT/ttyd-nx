// The stars that fly from the audience to the star power gauge.

#include <algorithm>
#include <cmath>
#include <random>

#include "eft/manager.h"
#include "gfx/cam/viewproj.h"
#include "math/interp.h"
#include "math/math.h"
#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "ui/hud/hud.h"
#include "wld/btl/audience.h"
#include "wld/btl/audience/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/effect.h"
#include "wld/btl/event.h"
#include "wld/btl/ui/ui.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/system.h"

namespace wld {
namespace btl {
namespace ui {

/** The states of a star (UIElementAP::Star::m_State). */
enum {
    ELEMENT_AP_STAR_APPEAR,
    ELEMENT_AP_STAR_POP,
    ELEMENT_AP_STAR_WAIT,
    ELEMENT_AP_STAR_VORTEX,
    ELEMENT_AP_STAR_FADE,
    ELEMENT_AP_STAR_END,
};

/** The star power the stars have added since the recovery started. */
static s32 s_GainedAp;

UIElementAP::~UIElementAP() {}

/** Clears `star`. */
static inline void ResetStar(UIElementAP::Star* star) {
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

/** Clears the hundred stars that carry star power to the gauge. */
void UIElementAP::entry() {
    m_State = UI_STATE_NONE;
    for (s32 i = 0; i < ELEMENT_AP_STAR_MAX; i++) {
        Star* star = &m_Stars[i];
        ResetStar(star);
    }
    if (!m_Entried) {
        m_Entried = true;
    }
}

/** Ends the display. */
void UIElementAP::release() {
    UIBase::release();
}

/** Stops the voice of `se` at once, if it plays. */
static inline void StopSe(snd::VoiceHandle& se) {
    if (se.isValid()) {
        se.Get<snd::Voice>()->Stop(snd::Fade(0.0f), false);
        se.clear();
    }
}

/**
 * Where the battle position `world` is on the screen, in the UI's units from the centre; the centre when it
 * is not in view.
 */
static inline math::Vec3 GetScreenPosition(const math::Vec3& world) {
    math::Vec3 screen(0.0f, 0.0f, 0.0f);
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        return math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f);
    }
    return math::Vec3(0.0f, 0.0f, 0.0f);
}

/**
 * Lets one more star leave a member of the audience; the star power it carries (0 when every star is in use,
 * 1 when nobody is seated).
 */
// FAKE: not static, which gives update the original's code.
s32 AppearStar(UIElementAP* ui) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    UIElementAP::Star* star = ui->m_Stars;
    s32 no;
    for (no = 0; no < ELEMENT_AP_STAR_MAX; no++, star++) {
        if (!(star->m_Active & 1)) {
            break;
        }
    }
    if (no >= ELEMENT_AP_STAR_MAX) {
        return 0;
    }
    s32 members[AUDIENCE_MAX];
    s32 count = 0;
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        if ((audience->m_Members[i].m_Flags &
             (audience::BATTLE_AUDIENCE_FLAG_ENABLE | audience::BATTLE_AUDIENCE_FLAG_YAKUTATAZU |
              audience::BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) == audience::BATTLE_AUDIENCE_FLAG_ENABLE) {
            members[count++] = i;
        }
    }
    if (count == 0) {
        return 1;
    }
    ResetStar(star);
    star->m_Active = 1;
    star->m_Alpha = 0x80;
    star->m_State = ELEMENT_AP_STAR_APPEAR;
    star->m_Time = 0.0f;
    star->m_Scale = math::Vec3(0.75f, 0.75f, 0.75f);
    AudienceMember* member = &audience->m_Members[members[wld::Irand(count)]];
    star->m_Position.set_x(member->m_Position.get_x());
    star->m_Position.set_y(member->m_Position.get_y() + 20.0f);
    star->m_Position.set_z(member->m_Position.get_z() + 1.0f);
    member->m_GreatCheersStop = true;
    math::Vec3 screen = GetScreenPosition(star->m_Position * g_DispScale);
    star->m_Position = screen;
    if (screen == math::Vec3(0.0f, 0.0f, 0.0f)) {
        // Out of view: somewhere along the bottom of the screen.
        star->m_Position.set_x((math::Randf(2.0f) - 1.0f) * 1920.0f * 0.5f);
        f32 y = math::Randf(1.0f) * 200.0f - 540.0f + 20.0f;
        star->m_Position.set_y(y);
    }
    star->m_Position.set_z(0.0f);
    star->m_Speed.set_x(static_cast<f32>(math::Randi(0x7fff)) * 40.0f / 32767.0f + -20.0f);
    f32 speedY = static_cast<f32>(math::Randi(0x7fff)) * 10.0f / 32767.0f;
    star->m_Speed = math::Vec3(star->m_Speed.get_x(), speedY, 0.0f);
    star->m_From = star->m_Position;
    star->m_To = math::Vec3(-96.0f, 106.0f, 0.0f);
    *star->m_Effect = effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Starpower", star->m_Position,
                                    1.0f, math::Vec3());
    s32 unit = audience->m_UpDownPPTotal / 100;
    s32 ap = audience->m_UpDownPP <= unit ? 1 : unit + 1;
    star->m_Ap = ap;
    return ap;
}

/**
 * Moves the stars: each pops up from the audience, waits, circles into the gauge and fades, adding its star power as it
 * goes out.
 */
static void UpdateStars(UIElementAP* ui) {
    const math::Vec3 gauge(94.0f, 493.0f, 0.0f);
    for (s32 i = 0; i < ELEMENT_AP_STAR_MAX; i++) {
        UIElementAP::Star* star = &ui->m_Stars[i];
        if (!(star->m_Active & 1)) {
            continue;
        }
        switch (star->m_State) {
        case ELEMENT_AP_STAR_APPEAR: {
            star->m_State = ELEMENT_AP_STAR_POP;
            star->m_From = star->m_Position;
            star->m_To = star->m_Position;
            f32 side = static_cast<f32>(math::Randi(0x7fff)) * 50.0f / 32767.0f + -25.0f;
            star->m_To.set_x(star->m_To.get_x() + side);
            star->m_To.set_y(star->m_To.get_y() + 25.0f);
            star->m_Time = 0.0f;
            star->m_Duration = 30.0f;
        }
            [[fallthrough]];
        case ELEMENT_AP_STAR_POP: {
            star->m_Time = star->m_Time + GetFieldTimeStep();
            star->m_Position.set_x(IntplValue(star->m_From.get_x(), star->m_To.get_x(), math::MOVE_TYPE_DOUBLE_DECEL,
                                              static_cast<s32>(star->m_Time), static_cast<s32>(star->m_Duration),
                                              false));
            star->m_Position.set_y(IntplValue(star->m_From.get_y(), star->m_To.get_y(), math::MOVE_TYPE_DOUBLE_DECEL,
                                              static_cast<s32>(star->m_Time), static_cast<s32>(star->m_Duration),
                                              false));
            if (star->m_Time >= static_cast<f32>(static_cast<s32>(star->m_Duration)) + -20.0f) {
                star->m_Scale.set_y(
                    IntplValue(0.9f, 0.8f, math::MOVE_TYPE_DECEL,
                               static_cast<s32>(star->m_Time) - static_cast<s32>(star->m_Duration) + 20, 10, false));
            }
            if (star->m_Time >= star->m_Duration) {
                star->m_Time = 0.0f;
                star->m_State = ELEMENT_AP_STAR_WAIT;
                star->m_Duration = static_cast<f32>(math::Randi(9) + 15);
                star->m_Scale = math::Vec3(0.9f, 0.9f, 0.9f);
            }
            break;
        }
        case ELEMENT_AP_STAR_WAIT: {
            star->m_Time += GetFieldTimeStep();
            if (star->m_Time >= star->m_Duration) {
                star->m_State = ELEMENT_AP_STAR_VORTEX;
                star->m_Time = 0.0f;
                s32 frames = math::Randi(19);
                star->m_From = star->m_Position;
                star->m_To = gauge;
                star->m_Duration = static_cast<f32>(frames * 2 + 40);
                f32 x = star->m_Position.get_x() + -94.0f;
                f32 y = star->m_Position.get_y() + -493.0f;
                f32 radius = std::sqrt(x * x + y * y);
                star->m_RadiusStart = radius;
                star->m_Radius = radius;
                star->m_Angle = std::asin(y / radius);
                star->m_AngleSpeed = (static_cast<f32>(math::Randi(0x7fff)) * 0.2f / 32767.0f + 0.05f) * 2.0f;
                // The vortex sound stops once no other star is still on its way to the vortex.
                bool waiting = false;
                for (s32 j = 0; j < ELEMENT_AP_STAR_MAX; j++) {
                    if ((ui->m_Stars[j].m_Active & 1) && i != j && ui->m_Stars[j].m_State < ELEMENT_AP_STAR_VORTEX) {
                        waiting = true;
                        break;
                    }
                }
                if (!waiting && ui->m_VortexSe.isValid()) {
                    ui->m_VortexSe.Get<snd::Voice>()->Stop(snd::Fade(0.0f), false);
                    ui->m_VortexSe.clear();
                }
            }
            break;
        }
        case ELEMENT_AP_STAR_VORTEX: {
            if (star->m_Time <= 0.0f) {
                if (effect::Effect* eff = static_cast<effect::Effect*>(star->m_Effect->get())) {
                    if (eff->m_Handle.isValid()) {
                        eft::g_Manager->killEffect(eff->m_Handle.m_Effect);
                        eff->m_Handle.m_Effect = nullptr;
                    }
                }
                star->m_Effect->reset();
            } else if (!star->m_Effect->isValid()) {
                *star->m_Effect = effect::Entry(g_BattleWork->m_EffectManager, "", "Eff_CMN_BTL_Starpower",
                                                star->m_Position, 1.0f, math::Vec3());
            }
            star->m_Time += GetFieldTimeStep();
            f32 radius = IntplValue(star->m_RadiusStart, 0.0f, math::MOVE_TYPE_DECEL, static_cast<s32>(star->m_Time),
                                    static_cast<s32>(star->m_Duration), false);
            star->m_Radius = radius;
            f32 angle = star->m_AngleSpeed + star->m_Angle;
            if (angle < 0.0f) {
                angle += 2.0f * 3.141592f;
            }
            star->m_Angle = angle;
            star->m_Position.set_x(star->m_To.get_x() + radius * math::CosRad(angle));
            star->m_Position.set_y(star->m_To.get_y() + radius * math::SinRad(angle));
            if (star->m_Time >= star->m_Duration) {
                star->m_Time = 0.0f;
                star->m_State = ELEMENT_AP_STAR_FADE;
                star->m_Duration = 15.0f;
                star->m_Position = gauge;
            }
            break;
        }
        case ELEMENT_AP_STAR_FADE: {
            star->m_Time += GetFieldTimeStep();
            star->m_Alpha = static_cast<u8>(static_cast<s32>(IntplValue(128.0f, 0.0f, math::MOVE_TYPE_DECEL,
                                                                        static_cast<s32>(star->m_Time),
                                                                        static_cast<s32>(star->m_Duration), false)));
            if (star->m_Time >= star->m_Duration) {
                star->m_Active = 0;
                if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) && !(g_BreakSlotFlags & 0x10)) {
                    pouch::PouchData* data = pouch::g_PouchData;
                    data->ap += star->m_Ap;
                    if (data->ap < 0) {
                        data->ap = 0;
                    }
                    if (data->ap > data->maxAp) {
                        data->ap = data->maxAp;
                    }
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

/**
 * Lets out the stars for the star power the audience gives and flies them to the gauge. When the last one is
 * in, the gauge flashes and the recovery is over.
 */
void UIElementAP::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == UI_STATE_READY) {
        AudienceWork* audience = g_BattleWork->m_Audience;
        // The star power gauge, where the stars fly to (the vortex takes its distances from (98, 493)).
        const math::Vec3 gauge(94.0f, 493.0f, 0.0f);
        m_Target = gauge;
        if ((audience->m_BaseFlags & 0x100002) == 2) {
            for (f32 step = GetFieldTimeStep(); step > 0.0f; step += -1.0f) {
                s32 active = 0;
                for (s32 i = 0; i < ELEMENT_AP_STAR_MAX; i++) {
                    active += m_Stars[i].m_Active & 1;
                }
                if (audience->m_UpDownPP <= 0) {
                    bool any = false;
                    for (s32 i = 0; i < ELEMENT_AP_STAR_MAX; i++) {
                        if (m_Stars[i].m_Active & 1) {
                            any = true;
                            break;
                        }
                    }
                    if (any) {
                        continue;
                    }
                    // Every star arrived: the recovery is over.
                    audience->m_BaseFlags &= ~audience::BATTLE_AUDIENCEBASE_FLAG_APSRC_APPEAR_TRG;
                    StopSe(m_StarGetSe);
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
                s32 ap = AppearStar(this);
                if (ap != 0) {
                    if (audience->m_UpDownPP == audience->m_CheerPP) {
                        g_BattleWork->m_Audience->soundGreatCheers();
                    }
                    s32 rest = audience->m_UpDownPP - ap;
                    audience->m_UpDownPP = rest < 0 ? 0 : rest;
                }
                if (active == 0 && !m_StarGetSe.isValid() && !m_VortexSe.isValid() && audience->m_Num >= 1) {
                    m_StarGetSe = snd::se::Play("", "SE_BTL_SYS_Special_Gauge_Star_Get", snd::Fade(0.0f), 0.0f, 1.0f);
                    m_VortexSe =
                        snd::se::Play("", "SE_BTL_SYS_Special_Gauge_Star_Get_Vortex", snd::Fade(0.0f), 0.0f, 1.0f);
                }
            }

            UpdateStars(this);
        } else {
            s_GainedAp = 0;
            m_LastAp = pouch::g_PouchData->ap;
        }
    }
}

/** Each flying star's effect follows the star. */
void UIElementAP::draw() {
    if (m_State == UI_STATE_READY) {
        s32 i = 0;
        Star* next = m_Stars;
        while (i < ELEMENT_AP_STAR_MAX) {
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

/** Lets the stars be seen. */
void UIElementAP::show() {
    m_Position = math::Vec3();
}

/** Moves the display out of sight. */
void UIElementAP::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
}

/** Once the layouts are loaded, readies the object. */
void UIElementAP::setup() {
    m_Position = math::Vec3();
    m_State = UI_STATE_READY;
    m_Ready = true;
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIElementAP::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
