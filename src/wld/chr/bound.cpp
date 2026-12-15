// wld::chr::Bound, StyleMode::update and Wind: the unit after chr::Manager's in main (0x7100421288-
// 0x710042216c, between the two units' basic_string throw stubs; the wind tables' initialiser with it).
// Split from manager.cpp.

#include <math.h>
#include <list>
#include <string>
#include <unordered_map>
#include "as/string.h"
#include "dbg/draw_manager.h"
#include "gfx/cam/viewproj.h"
#include "math/angle.h"
#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"
#include "wld/chr/manager.h"
#include "wld/chr/style_mode.h"
#include "wld/chr/wind.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "gfx/scene_obj.h"

namespace wld {
namespace chr {

// 0x7100421288
void Bound::update() {
    // One step per frame the owner's clock advanced; the last step is the fraction left.
    f32 frames = chr->m_Owner->m_Clock->m_Frames;
    u32 grounded = chr->m_GroundFlags & 0x80;
    for (; frames > 0.0f; frames -= 1.0f) {
        f32 step = frames < 1.0f ? frames : 1.0f;
        f32 y = chr->m_Position.get_y();
        if (y <= 0.0f || grounded != 0) {
            // On the ground: bounce, and slow the slide.
            if (y < 0.0f) {
                chr->m_Position.set_y(0.0f);
            }
            speedY = fabsf(speedY) * (bounce * 0.5f / chr->m_Weight);
            speed = speed / (damping * chr->m_Weight * 1.75f);
            if (speedY < step * 0.1f) {
                speedY = 0.0f;
                chr->m_StatusFlags &= ~(STATUS_JUMP | STATUS_FALL);
            }
        }
        if (speedY >= 0.0f) {
            speedY -= step * gravity * 0.07f;
        } else {
            speedY -= 0.07f / (step * gravity);
        }
        y += step * speedY;
        chr->m_Position.set_y(y < 0.0f ? 0.0f : y);
        math::Vec3 pos = chr->m_Position;
        math::MoveDir(pos, step * speed, dir);
        chr->m_Position = math::Vec3(pos.get_x(), pos.get_y(), pos.get_z());
        if (speed < step * 0.1f) {
            speed = 0.0f;
        }
        if ((chr->m_StatusFlags & (STATUS_JUMP | STATUS_FALL)) == 0) {
            f32 drag = damping * chr->m_Weight * 1.75f;
            speed /= drag < 1.0f ? 1.0f : drag;
        } else if (speedY < 0.0f) {
            chr->m_StatusFlags &= ~STATUS_JUMP;
            chr->m_StatusFlags |= STATUS_FALL;
        }
    }
}

// Whether `pos` lies in a hit shape whose name contains `keyword` (the keyword's string is built
// inside the helper: its stack slot is above the caller's copy of the position, as in main).
static inline bool IsInHitShape(const char* keyword, const math::Vec3& pos) {
    return !fld::col::FindHitShape(keyword, pos, 0.0f).empty();
}

// Each STYLE_* mode bit and the mode it selects; the duct mode wins over them.
// 0x71004215f8
void StyleMode::update() {
    static const u32 MODE_BITS[] = {0x100, 0x200, 0x400, 0x800, 0x1000, 0x2000, 0x4000};
    math::Vec3 pos = m_Chr->m_Position;
    bool inDuct = IsInHitShape("BB_Duct", pos);
    u32 style = m_Chr->m_StyleFlags;
    bool any = inDuct;
    for (u32 bit : MODE_BITS) {
        any = any || (style & bit) != 0;
    }
    if (!any && m_Type != 0) {
        m_Chr->onAnimeEvent(0);  // slot 75: the change of the paper mode
        m_Type = 0;
    }
    auto enter = [this](s32 type) {
        if (m_Type != 0) {
            if (m_Type == type) {
                return;
            }
            m_Chr->onAnimeEvent(0);
            m_Type = 0;
        }
        m_Chr->onAnimeEvent(type);
        m_Type = type;
    };
    if (inDuct) {
        enter(1);
    }
    for (s32 i = 0; i < 7; i++) {
        if (style & MODE_BITS[i]) {
            enter(i + 2);
        }
    }
}

// 0x7100421488
void Bound::start(f32 speed, f32 dir, f32 angle) {
    f32 s = speed / chr->m_Weight;
    f32 rad = nn::util::DegreeToRadian(angle);
    speedY = s * nn::util::SinEst(rad);
    this->dir = dir;
    this->speed = s * nn::util::CosEst(rad);
    chr->m_StatusFlags |= STATUS_JUMP;
}

// The offset tables of the wind's rotation types (dynamically initialised: Vec3 has no constexpr
// constructor). Provisional names.
static math::Vec3 s_WindNone[] = {
    math::Vec3(0.0f, 0.0f, 0.0f),
};
static math::Vec3 s_WindChara[] = {
    math::Vec3(0.0f, 0.0f, 0.0f),
    math::Vec3(-1.3158119f, 0.0f, 0.0f),
    math::Vec3(-2.9250906f, 0.0f, 0.0f),
    math::Vec3(-4.7020645f, 0.0f, 0.0f),
    math::Vec3(-6.5209627f, 0.0f, 0.0f),
    math::Vec3(-8.256013f, -16.223946f, 0.0f),
    math::Vec3(-9.781444f, -12.309726f, 0.0f),
    math::Vec3(-10.971484f, -5.04165f, 0.0f),
    math::Vec3(-11.700362f, 3.4033682f, 0.0f),
    math::Vec3(-11.842306f, 10.848403f, 0.0f),
    math::Vec3(-11.271545f, 15.116541f, 0.0f),
    math::Vec3(-8.253305f, 15.541907f, -1.0354145e-17f),
    math::Vec3(-2.3473847f, 13.575779f, -3.5044797e-17f),
    math::Vec3(4.6301265f, 10.21697f, -6.4514284e-17f),
    math::Vec3(10.863138f, 6.464294f, -8.920494e-17f),
    math::Vec3(14.535562f, 3.3165636f, -9.955908e-17f),
    math::Vec3(15.217593f, 0.18101579f, -8.9204924e-17f),
    math::Vec3(14.119962f, -3.608215f, -6.45143e-17f),
    math::Vec3(11.887366f, -7.1620026f, -3.5044787e-17f),
    math::Vec3(9.164517f, -9.591194f, -1.0354158e-17f),
    math::Vec3(6.5961094f, -10.0066595f, 0.0f),
    math::Vec3(3.9687812f, -6.9641194f, 0.0f),
    math::Vec3(0.7800744f, -1.0563217f, 0.0f),
    math::Vec3(-2.758914f, 5.550297f, 0.0f),
    math::Vec3(-6.43711f, 10.68934f, 0.0f),
    math::Vec3(-10.043415f, 12.194371f, 0.0f),
    math::Vec3(-13.3667555f, 8.521071f, 8.819812e-17f),
    math::Vec3(-16.196032f, 1.1137311f, 2.9851625e-16f),
    math::Vec3(-18.320171f, -7.7111835f, 5.4954153e-16f),
    math::Vec3(-19.528076f, -15.637154f, 7.598596e-16f),
    math::Vec3(-19.60867f, -20.347715f, 8.4805775e-16f),
    math::Vec3(-18.18939f, -21.488918f, 7.5985986e-16f),
    math::Vec3(-15.282161f, -20.605093f, 5.495409e-16f),
    math::Vec3(-11.252641f, -18.227142f, 2.9851598e-16f),
    math::Vec3(-6.4664598f, -14.885961f, 8.819789e-17f),
    math::Vec3(-1.2892591f, -11.112446f, 0.0f),
    math::Vec3(3.9133418f, -5.853558f, -4.3421228e-17f),
    math::Vec3(8.775665f, 1.2445923f, -1.4696366e-16f),
    math::Vec3(12.93209f, 8.602498f, -2.7054648e-16f),
    math::Vec3(16.01698f, 14.640637f, -3.7408892e-16f),
    math::Vec3(17.664694f, 17.779495f, -4.1751014e-16f),
    math::Vec3(15.663282f, 17.298124f, -3.7473524e-16f),
    math::Vec3(9.685183f, 14.2495575f, -2.7273347e-16f),
    math::Vec3(2.1913114f, 9.715172f, -1.5098938e-16f),
    math::Vec3(-4.357435f, 4.7763267f, -4.8987194e-17f),
    math::Vec3(-7.5000873f, 0.51443917f, -6.212271e-18f),
    math::Vec3(-7.7001047f, -3.4883475f, -5.566196e-18f),
    math::Vec3(-7.149801f, -7.9529696f, -4.025548e-18f),
    math::Vec3(-5.9815893f, -12.252635f, -2.1867169e-18f),
    math::Vec3(-4.327878f, -15.760601f, -6.4607536e-19f),
    math::Vec3(-2.3210762f, -17.85011f, 0.0f),
    math::Vec3(-0.09358402f, -18.193687f, 0.0f),
    math::Vec3(2.222173f, -17.20917f, 0.0f),
    math::Vec3(4.493794f, -15.387774f, 0.0f),
    math::Vec3(6.5888696f, -13.220711f, 0.0f),
    math::Vec3(8.374997f, -11.199184f, 0.0f),
    math::Vec3(8.374997f, -9.250439f, 0.0f),
    math::Vec3(8.374997f, -7.0469894f, 0.0f),
    math::Vec3(8.374997f, -4.6979957f, 0.0f),
    math::Vec3(8.374997f, -2.3126075f, 0.0f),
    math::Vec3(8.374997f, 0.0f, 0.0f),
};
static math::Vec3 s_WindRotZ[] = {
    math::Vec3(0.0f, 0.0f, 10.0f),
    math::Vec3(0.0f, 0.0f, 10.516459f),
    math::Vec3(0.0f, 0.0f, 11.955482f),
    math::Vec3(0.0f, 0.0f, 14.175054f),
    math::Vec3(0.0f, 0.0f, 17.033163f),
    math::Vec3(0.0f, 0.0f, 20.387794f),
    math::Vec3(0.0f, 0.0f, 24.096935f),
    math::Vec3(0.0f, 0.0f, 28.018574f),
    math::Vec3(0.0f, 0.0f, 32.0107f),
    math::Vec3(0.0f, 0.0f, 35.93129f),
    math::Vec3(0.0f, 0.0f, 39.638344f),
    math::Vec3(0.0f, 0.0f, 42.989838f),
    math::Vec3(0.0f, 0.0f, 45.843765f),
    math::Vec3(0.0f, 0.0f, 48.05811f),
    math::Vec3(0.0f, 0.0f, 49.49086f),
    math::Vec3(0.0f, 0.0f, 50.0f),
    math::Vec3(0.0f, 0.0f, 49.490788f),
    math::Vec3(0.0f, 0.0f, 48.05785f),
    math::Vec3(0.0f, 0.0f, 45.843227f),
    math::Vec3(0.0f, 0.0f, 42.988964f),
    math::Vec3(0.0f, 0.0f, 39.6371f),
    math::Vec3(0.0f, 0.0f, 35.929688f),
    math::Vec3(0.0f, 0.0f, 32.00875f),
    math::Vec3(0.0f, 0.0f, 28.016356f),
    math::Vec3(0.0f, 0.0f, 24.094526f),
    math::Vec3(0.0f, 0.0f, 20.385319f),
    math::Vec3(0.0f, 0.0f, 17.030764f),
    math::Vec3(0.0f, 0.0f, 14.1729145f),
    math::Vec3(0.0f, 0.0f, 11.953807f),
    math::Vec3(0.0f, 0.0f, 10.51549f),
    math::Vec3(0.0f, 0.0f, 10.0f),
};
static math::Vec3 s_WindRotX[] = {
    math::Vec3(20.0f, 0.0f, 0.0f),
    math::Vec3(17.167408f, 0.0f, 0.0f),
    math::Vec3(14.05037f, 0.0f, 0.0f),
    math::Vec3(10.72f, 0.0f, 0.0f),
    math::Vec3(7.247407f, 0.0f, 0.0f),
    math::Vec3(3.7037032f, 0.0f, 0.0f),
    math::Vec3(0.15999979f, 0.0f, 0.0f),
    math::Vec3(-3.3125925f, 0.0f, 0.0f),
    math::Vec3(-6.6429644f, 0.0f, 0.0f),
    math::Vec3(-9.760001f, 0.0f, 0.0f),
    math::Vec3(-12.592593f, 0.0f, 0.0f),
    math::Vec3(-15.06963f, 0.0f, 0.0f),
    math::Vec3(-17.12f, 0.0f, 0.0f),
    math::Vec3(-18.672592f, 0.0f, 0.0f),
    math::Vec3(-19.656296f, 0.0f, 0.0f),
    math::Vec3(-20.0f, 0.0f, 0.0f),
    math::Vec3(-19.656296f, 0.0f, 0.0f),
    math::Vec3(-18.672592f, 0.0f, 0.0f),
    math::Vec3(-17.119999f, 0.0f, 0.0f),
    math::Vec3(-15.06963f, 0.0f, 0.0f),
    math::Vec3(-12.592591f, 0.0f, 0.0f),
    math::Vec3(-9.760001f, 0.0f, 0.0f),
    math::Vec3(-6.6429615f, 0.0f, 0.0f),
    math::Vec3(-3.3125942f, 0.0f, 0.0f),
    math::Vec3(0.16000137f, 0.0f, 0.0f),
    math::Vec3(3.7037017f, 0.0f, 0.0f),
    math::Vec3(7.2474084f, 0.0f, 0.0f),
    math::Vec3(10.719997f, 0.0f, 0.0f),
    math::Vec3(14.050371f, 0.0f, 0.0f),
    math::Vec3(17.167404f, 0.0f, 0.0f),
    math::Vec3(20.0f, 0.0f, 0.0f),
};

// 0x7100422770 (the unit's initialiser; 1.0.0 0x7100422560)
static std::unordered_map<std::string, WindTable> s_WindTables = {
    {"None", WindTable(s_WindNone, sizeof(s_WindNone) / sizeof(s_WindNone[0]))},
    {"Chara", WindTable(s_WindChara, sizeof(s_WindChara) / sizeof(s_WindChara[0]))},
    {"RotZ", WindTable(s_WindRotZ, sizeof(s_WindRotZ) / sizeof(s_WindRotZ[0]))},
    {"RotX", WindTable(s_WindRotX, sizeof(s_WindRotX) / sizeof(s_WindRotX[0]))},
};

// 0x71004219b0
void Wind::setRotType(const char* rotType) {
    m_Table = s_WindTables[std::string(rotType)];
    if (m_Table.size == 0) {
        m_Phase = 0.0f;
    } else {
        std::uniform_int_distribution<s32> dist(0, m_Table.size - 1);
        m_Phase = static_cast<f32>(dist(math::g_RandomEngine));
    }
    updateOffset();
}

// 0x7100421b38
void Wind::update() {
    if (!m_Enabled) {
        return;
    }
    bool full;
    if (m_State == STATE_ON) {
        full = true;
    } else {
        f32 rate = m_Paused ? sys::time::g_TimeManager->m_Timers[3].m_Rate
                            : sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        f32 msec = rate * (1000.0f / 60.0f);
        full = false;
        switch (m_State) {
        case STATE_FADE_IN:
            m_FadeTime += msec;
            if (m_FadeTime >= m_FadeMsec) {
                m_State = STATE_ON;
                m_FadeTime = 0.0f;
                m_FadeMsec = 0.0f;
                full = true;
            }
            break;
        case STATE_FADE_OUT:
            m_FadeTime -= msec;
            if (m_FadeTime < 0.0f) {
                m_State = STATE_ON;
                m_FadeTime = 0.0f;
                m_FadeMsec = 0.0f;
                m_Enabled = false;
                return;
            }
            break;
        default:
            break;
        }
    }
    if ((sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) == 0) {
        f32 delta = m_Paused ? sys::time::g_TimeManager->m_Timers[3].m_Rate
                             : sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        m_Phase += delta * m_RotSpeed;
        f32 size = static_cast<f32>(m_Table.size);
        while (size <= m_Phase) {
            m_Phase -= size;
        }
        if (m_Phase < 0.0f) {
            m_Phase = 0.0f;
        }
    }
    if (m_Table.size == 0) {
        return;
    }
    f32 fade = full ? 1.0f : m_FadeTime / m_FadeMsec;
    m_Offset = m_Table.table[static_cast<s32>(m_Phase)] * (fade * m_RotScale);
}

}  // namespace chr
}  // namespace wld
