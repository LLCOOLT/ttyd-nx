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

// The offset tables of the wind's rotation types, by name (filled by the unit's static
// initializer, 0x7100422560).
// TODO: the tables' values (the initializer stores them from .rodata before inserting them).
// 0x7100422560
static std::unordered_map<std::string, WindTable> s_WindTables;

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

// FAKE: explicit instantiation: main keeps the wind tables' rehash out of line for operator[]
// (0x7100421cb4) and the unit's initialiser (0x7100422560), neither matched yet (0x710042216c).
template void std::unordered_map<std::string, wld::chr::WindTable>::__table::__rehash(size_t);
