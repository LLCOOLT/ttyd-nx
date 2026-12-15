// The battle's helpers (no RTTI): the key record (BtlPad), the display's frame, the move and
// interpolation maths, the unit id lookup, the splines, the camera, the audience members' status
// events and the target sampling. They follow GameCube TTYD's battle_pad.c, battle_disp.c,
// battle_sub.c, battle_camera.c and battle_detect.c (0x7100450200-0x7100457428).

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>

#include "as/context.h"
#include "gfx/cam/viewproj.h"
#include "math/angle.h"
#include "math/math.h"
#include "math/random.h"
#include "nn/mem/mem_StandardAllocator.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/actor.h"
#include "snd/game.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "ui/hud/monosiri.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/target.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/btl/unit/constants.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/data.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"
#include "wld/manager.h"
#include "wld/res/res.h"
#include "wld/gfx_obj.h"
#include "wld/btl/effect.h"
#include "wld/btl/item/item.h"
#include "wld/btl/item/manager.h"

namespace wld {
namespace btl {

namespace ui {
// Defined here: BattleCamera::main and moveTo read it directly (0x7100ece6c8).
f32 g_DispScale = 1.0f;
}  // namespace ui

namespace {

// The direction keys the sticks add to the system's buttons (BTLPAD_STICK_*, BTLPAD_SUBSTICK_*).
const u32 BTLPAD_STICK_BITS = 0xffff0000;
// The BattleWork::m_BattleFlags bit that shuts the keys out (it has no BATTLEFLAG_* name).
const u32 BATTLEFLAG_PAD_DISABLE = 0x2000000;

// Moves each history of `pad` on by one entry; the newest entry stays where it is.
inline void ShiftHistory(BtlPad* pad) {
    for (s32 i = BTL_PAD_HISTORY - 1; i > 0; i--) {
        pad->m_Trigger[i] = pad->m_Trigger[i - 1];
        pad->m_Repeat[i] = pad->m_Repeat[i - 1];
        pad->m_Hold[i] = pad->m_Hold[i - 1];
    }
}

}  // namespace

// 0x7100450200
void BtlPad::update(s32 chan) {
    m_Data[1] = m_Data[0];
    m_FrameTime += pouch::g_PouchData->fieldTimeStep;
    if (m_FrameTime >= 1.0f) {
        ShiftHistory(this);
    }

    u32 buttons = pouch::g_PouchData->buttonHold[chan];
    m_Data[0].buttons = buttons;
    m_Data[0].stickX = pouch::g_PouchData->stickX[chan];
    m_Data[0].stickY = pouch::g_PouchData->stickY[chan];
    m_Data[0].substickX = pouch::g_PouchData->substickX[chan];
    m_Data[0].substickY = pouch::g_PouchData->substickY[chan];
    m_Data[0].triggerLeft = pouch::g_PouchData->triggerLeft[chan];
    m_Data[0].triggerRight = pouch::g_PouchData->triggerRight[chan];
    m_Data[0].analogA = 0;
    m_Data[0].analogB = 0;
    m_Hold[0] = buttons;
    u32 repeat = pouch::g_PouchData->buttonRepeat[chan];
    m_Repeat[0] = repeat;
    u32 trigger = pouch::g_PouchData->buttonTriggers[chan];
    m_Trigger[0] = trigger;
    u32 up = pouch::g_PouchData->buttonUp[chan];
    m_Up[0] = up;

    // The sticks' tilts past the threshold count as direction keys.
    s32 threshold = g_BtlPadStickThreshold;
    if (m_Data[0].stickY >= threshold) {
        m_Hold[0] |= BTLPAD_STICK_UP;
    }
    if (m_Data[0].stickY <= -threshold) {
        m_Hold[0] |= BTLPAD_STICK_DOWN;
    }
    if (m_Data[0].stickX <= -threshold) {
        m_Hold[0] |= BTLPAD_STICK_LEFT;
    }
    if (m_Data[0].stickX >= threshold) {
        m_Hold[0] |= BTLPAD_STICK_RIGHT;
    }
    if (m_Data[0].substickY >= threshold) {
        m_Hold[0] |= BTLPAD_SUBSTICK_UP;
    }
    if (m_Data[0].substickY <= -threshold) {
        m_Hold[0] |= BTLPAD_SUBSTICK_DOWN;
    }
    if (m_Data[0].substickX <= -threshold) {
        m_Hold[0] |= BTLPAD_SUBSTICK_LEFT;
    }
    if (m_Data[0].substickX >= threshold) {
        m_Hold[0] |= BTLPAD_SUBSTICK_RIGHT;
    }

    // The battle can shut the keys out.
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_PAD_DISABLE) {
        up = 0;
        m_Hold[0] = 0;
        repeat = 0;
        trigger = 0;
        m_Repeat[0] = 0;
        m_Up[0] = 0;
        m_Data[0] = Data();
    }

    u32 now = m_Hold[0];
    u32 prev = m_Hold[1];
    trigger |= now & BTLPAD_STICK_BITS & ~prev;
    m_Trigger[0] = trigger;
    if (now == 0) {
        m_Repeat[0] = 0;
        m_RepeatState = 0;
        m_RepeatTime = 0.0f;
    } else if (now == prev) {
        m_RepeatTime += pouch::g_PouchData->fieldTimeStep;
        f32 limit = m_RepeatState == 1 ? 16.0f : 8.0f;
        if (m_RepeatTime >= limit) {
            m_Repeat[0] = repeat | (now & BTLPAD_STICK_BITS);
            m_RepeatState = 2;
            m_RepeatTime = 0.0f;
        }
    } else {
        m_Repeat[0] = (trigger | 0xffff) & ((now & BTLPAD_STICK_BITS) | repeat);
        m_RepeatState = 1;
        m_RepeatTime = 0.0f;
    }
    m_Up[0] = up | (prev & ~now & BTLPAD_STICK_BITS);

    // A slow frame moves the histories on once more for each whole frame beyond the first.
    if (m_FrameTime >= 1.0f) {
        m_FrameTime -= 1.0f;
        while (m_FrameTime >= 1.0f) {
            ShiftHistory(this);
            m_Trigger[1] = 0;
            m_FrameTime -= 1.0f;
        }
    }
}

// 0x71004505a0
const char* SearchPoseTable(const data::BATTLEPOSE* table, s32 type) {
    if (table == nullptr) {
        return nullptr;
    }
    for (s32 i = 0; i < STATUS_NORMAL; i++, table++) {
        if (table->m_Type == type || table->m_Type == STATUS_NORMAL) {
            return table->m_Pose;
        }
    }
    return nullptr;
}

// The colour the units' rainbow cycles through, a step of 6 (0x71025d6ac0, 0x7100ee01d0,
// 0x7100ee01d4, 0x7100ee01d8).
extern __attribute__((visibility("hidden"))) u8 g_RainbowStep;
extern __attribute__((visibility("hidden"))) u8 g_RainbowR;
extern __attribute__((visibility("hidden"))) u8 g_RainbowG;
extern __attribute__((visibility("hidden"))) u8 g_RainbowB;

// 0x71004508d0
void DispMain() {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        // FAKE: a volatile read of g_BattleWork. Main reads it at the top of each iteration; written
        // plainly, GVN load PRE moves the read to the preheader and after the disp call (an empty asm
        // also works but makes the jump table below 4-byte entries).
        unit::BTLUNIT* unit = (*static_cast<BattleWork* volatile*>(&g_BattleWork))->m_Units[i];
        if (unit != nullptr) {
            unit->disp();
        }
    }

    BattleWork* work = g_BattleWork;
    switch (g_RainbowStep) {
    case 0:
        if (++g_RainbowG == 0xff) {
            g_RainbowStep = 1;
        }
        break;
    case 1:
        if (--g_RainbowR == 0xc0) {
            g_RainbowStep = 2;
        }
        break;
    case 2:
        if (++g_RainbowB == 0xff) {
            g_RainbowStep = 3;
        }
        break;
    case 3:
        if (--g_RainbowG == 0xc0) {
            g_RainbowStep = 4;
        }
        break;
    case 4:
        if (++g_RainbowR == 0xff) {
            g_RainbowStep = 5;
        }
        break;
    case 5:
        if (--g_RainbowB == 0xc0) {
            g_RainbowStep = 0;
        }
        break;
    }

    // The members' damage timers run down while they are seated and awake.
    AudienceWork* audience = work->m_Audience;
    AudienceMember* member = audience->m_Members;
    s32 i = 0;
    do {
        if ((member->m_Flags & 5) == 5 && member->m_Timer > 0.0f) {
            member->m_Timer -= pouch::g_PouchData->fieldTimeStep;
        }
        member++;
    } while (++i < AUDIENCE_MAX + AUDIENCE_GUEST_MAX);
    if (!(audience->m_BaseFlags & AUDIENCE_BASE_FLAG_STOP)) {
        audience->dispAudience();
        audience->dispItem();
        work = g_BattleWork;
    }
    u32 flags = work->m_BattleFlags2;
    if (flags & 0x30000) {
        work->m_BattleFlags2 = flags & ((flags & 0x20000) ^ ~0x10000u);
    }
    work->m_Camera->main();
}

// 0x7100450ac0
// math::SinRad and math::CosRad, not the SDK estimates inline: link-time optimisation inlines the
// bodies already simplified in math.cpp, so the sine's reduced angle (selects only, its sign
// unused) stays apart from the cosine's (branches with the sign), as in main.
void MovePos(f32 distance, f32 angle, f32* x, f32* z) {
    f32 rad = angle * 6.2831855f / 360.0f;
    f32 s = math::SinRad(rad);
    f32 c = math::CosRad(rad);
    *x = s * distance + *x;
    *z = *z - c * distance;
}

// 0x7100450c50
void MovePos(f32 distance, f32 angle, math::Vec3& pos) {
    f32 rad = angle * 6.2831855f / 360.0f;
    f32 s = math::SinRad(rad);
    f32 c = math::CosRad(rad);
    f32 x = s * distance + pos.get_x();
    pos.set_z(pos.get_z() - c * distance);
    pos.set_x(x);
}

// 0x7100450de0
f32 IntplSub(s32 mode, f32 start, f32 end, s32 cur, s32 steps) {
    if (steps == 0 || cur >= steps) {
        return end;
    }
    s32 rest = steps - cur;
    f32 c;
    switch (mode) {
    case 0:
        return start + ((end - start) * cur) / steps;
    case 1:
        return start + ((end - start) * (cur * cur)) / (steps * steps);
    case 2:
        return start + ((end - start) * (cur * cur * cur)) / (steps * steps * steps);
    case 3:
        return start + ((end - start) * (cur * cur * cur * cur)) / (steps * steps * steps * steps);
    case 4:
        return ((end - start) + start) - ((end - start) * (rest * rest)) / (steps * steps);
    case 5:
        return ((end - start) + start) - ((end - start) * (rest * rest * rest)) / (steps * steps * steps);
    case 6:
        return ((end - start) + start) -
               ((end - start) * (rest * rest * rest * rest)) / (steps * steps * steps * steps);
    case 7: {
        f32 diff = end - start;
        c = nn::util::CosEst(cur / (steps * 3.141592f * 4.0f));
        return end - (diff * c * rest * rest) / (static_cast<f32>(steps) * steps);
    }
    case 8: {
        f32 diff = end - start;
        c = nn::util::CosEst((cur * cur) / ((steps * 3.141592f * 4.0f) / 15.0f));
        return end - (diff * c * rest * rest) / (static_cast<f32>(steps) * steps);
    }
    case 10:
        c = nn::util::CosEst((cur * cur) / ((steps * 3.141592f * 4.0f) / 40.0f));
        c = (c * rest * rest) / (static_cast<f32>(steps) * steps);
        if (c < 0.0f) {
            c = -c;
        }
        return end - (end - start) * c;
    case 11: {
        f32 diff = end - start;
        c = nn::util::CosEst((cur * 3.141592f) / steps);
        return start + diff * (1.0f - c) * 0.5f;
    }
    case 12:
        // An ease of the ease: the cosine ease of cur, eased again.
    {
        c = nn::util::CosEst((cur * 3.141592f) / steps);
        f32 diff = end - start;
        c = nn::util::CosEst((1.0f - c) * 0.5f * 3.141592f);
        return start + diff * ((1.0f - c) * 0.5f);
    }
    case 13: {
        f32 diff = end - start;
        c = nn::util::SinEst((cur * 1.570796f) / steps);
        return start + diff * c;
    }
    case 14: {
        f32 diff = end - start;
        c = nn::util::CosEst((cur * 1.570796f) / steps);
        return start + diff * (1.0f - c);
    }
    }
    return 0.0f;
}

// 0x7100451730
s32 BattleTransID(as::Context* context, s64 id) {
    if (id >= 0) {
        return id;
    }
    switch (id) {
    case unit::BTLID_SELF:
        return context->m_BattleUnitId;
    case unit::BTLID_MARIO:
        return g_BattleWork->getMario()->m_Id;
    case unit::BTLID_PARTY: {
        unit::BTLUNIT* party = g_BattleWork->getParty();
        return party != nullptr ? party->m_Id : unit::BTLID_INVALID;
    }
    case unit::BTLID_SYSTEM:
        for (s32 i = 0;; i++) {
            unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
            if (unit != nullptr && unit->m_Kind == "UNITKIND_NPC_SYSTEM") {
                return unit->m_Id;
            }
        }
    case unit::BTLID_LECTURE:
        return g_BattleWork->m_LectureUnitId;
    case unit::BTLID_INVALID:
        return unit::BTLID_INVALID;
    }
    return id;
}

// The heap the battle allocates its work from (0x710254cbd8).
extern __attribute__((visibility("hidden"))) nn::mem::StandardAllocator g_BattleAllocator;

// 0x71004518b0
void SplineMakeTable(s32 n, math::Vec3* points, f32* times, math::Vec3* table) {
    f32* h = static_cast<f32*>(g_BattleAllocator.Allocate(n * sizeof(f32), 0x20));
    math::Vec3* d = static_cast<math::Vec3*>(g_BattleAllocator.Allocate(n * sizeof(math::Vec3), 0x20));

    // The times are the lengths of the polyline up to each point, over its whole length.
    times[0] = 0.0f;
    f32 length = 0.0f;
    for (s32 i = 1; i < n; i++) {
        math::Vec3 delta = points[i] - points[i - 1];
        length += std::sqrt(delta.get_x() * delta.get_x() + delta.get_y() * delta.get_y() +
                            delta.get_z() * delta.get_z());
        times[i] = length;
    }
    for (s32 i = 1; i < n; i++) {
        times[i] /= times[n - 1];
    }
    table[0] = math::Vec3(0.0f, 0.0f, 0.0f);
    table[n - 1] = math::Vec3(0.0f, 0.0f, 0.0f);

    // The tridiagonal system of a natural spline, one coordinate at a time: the steps and the
    // slopes of the segments first, then the elimination, then the back substitution.
    for (s32 i = 0; i < n - 1; i++) {
        h[i] = times[i + 1] - times[i];
        if (h[i] == 0.0f) {
            h[i] = 0.0001f;
        }
        d[i + 1].set_x((points[i + 1].get_x() - points[i].get_x()) / h[i]);
        d[i + 1].set_y((points[i + 1].get_y() - points[i].get_y()) / h[i]);
        d[i + 1].set_z((points[i + 1].get_z() - points[i].get_z()) / h[i]);
    }
    table[1].set_x(d[2].get_x() - d[1].get_x());
    table[1].set_y(d[2].get_y() - d[1].get_y());
    table[1].set_z(d[2].get_z() - d[1].get_z());
    d[1].set_x(2.0f * (times[2] - times[0]));
    d[1].set_y(2.0f * (times[2] - times[0]));
    d[1].set_z(2.0f * (times[2] - times[0]));
    for (s32 i = 1; i < n - 2; i++) {
        f32 rx = h[i] / d[i].get_x();
        f32 ry = h[i] / d[i].get_y();
        f32 rz = h[i] / d[i].get_z();
        table[i + 1].set_x((d[i + 2].get_x() - d[i + 1].get_x()) - rx * table[i].get_x());
        table[i + 1].set_y((d[i + 2].get_y() - d[i + 1].get_y()) - ry * table[i].get_y());
        table[i + 1].set_z((d[i + 2].get_z() - d[i + 1].get_z()) - rz * table[i].get_z());
        d[i + 1].set_x(2.0f * (times[i + 2] - times[i]) - rx * h[i]);
        d[i + 1].set_y(2.0f * (times[i + 2] - times[i]) - ry * h[i]);
        d[i + 1].set_z(2.0f * (times[i + 2] - times[i]) - rz * h[i]);
    }
    table[n - 2].set_x(table[n - 2].get_x() - h[n - 2] * table[n - 1].get_x());
    table[n - 2].set_y(table[n - 2].get_y() - h[n - 2] * table[n - 1].get_y());
    table[n - 2].set_z(table[n - 2].get_z() - h[n - 2] * table[n - 1].get_z());
    for (s32 i = n - 2; i > 0; i--) {
        // x through named locals: their debug values put table[i]'s load more than 30 instructions
        // before the x store, so VectorCombine leaves it a whole q store as in main.
        f32 cx = table[i].get_x();
        f32 nx = table[i + 1].get_x();
        f32 x = (cx - h[i] * nx) / d[i].get_x();
        table[i].set_x(x);
        table[i].set_y((table[i].get_y() - h[i] * table[i + 1].get_y()) / d[i].get_y());
        table[i].set_z((table[i].get_z() - h[i] * table[i + 1].get_z()) / d[i].get_z());
    }
    g_BattleAllocator.Free(d);
    g_BattleAllocator.Free(h);
}

// 0x7100451ea0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from BarriernSatelliteToMain and UpdateSatelliteMove.
__attribute__((noinline)) void SplineGetValue(math::Vec3* out, f32 t, s32 n, math::Vec3* points, f32* times, math::Vec3* table) {
    if (n == 2) {
        out->set_x(points[0].get_x() + (points[1].get_x() - points[0].get_x()) * t);
        out->set_y(points[0].get_y() + (points[1].get_y() - points[0].get_y()) * t);
        out->set_z(points[0].get_z() + (points[1].get_z() - points[0].get_z()) * t);
        return;
    }
    // The segment t is in, found by bisection.
    s32 lo = 0;
    s32 hi = n - 1;
    while (lo < hi) {
        s32 mid = (lo + hi) / 2;
        if (times[mid] < t) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    s32 i = lo > 0 ? lo - 1 : lo;
    f32 dt = t - times[i];
    f32 h = times[i + 1] - times[i];
    // One coordinate at a time.
    out->set_x(points[i].get_x() +
               dt * ((points[i + 1].get_x() - points[i].get_x()) / h -
                     h * (table[i + 1].get_x() + 2.0f * table[i].get_x()) +
                     dt * (3.0f * table[i].get_x() + dt * (table[i + 1].get_x() - table[i].get_x()) / h)));
    out->set_y(points[i].get_y() +
               dt * ((points[i + 1].get_y() - points[i].get_y()) / h -
                     h * (table[i + 1].get_y() + 2.0f * table[i].get_y()) +
                     dt * (3.0f * table[i].get_y() + dt * (table[i + 1].get_y() - table[i].get_y()) / h)));
    out->set_z(points[i].get_z() +
               dt * ((points[i + 1].get_z() - points[i].get_z()) / h -
                     h * (table[i + 1].get_z() + 2.0f * table[i].get_z()) +
                     dt * (3.0f * table[i].get_z() + dt * (table[i + 1].get_z() - table[i].get_z()) / h)));
}

// 0x7100452080
s32 TransPartyId(const std::string& kind) {
    if (kind == "UNITKIND_PARTY_CHRISTINE") {
        return 0;
    }
    if (kind == "UNITKIND_PARTY_NOKOTAROU") {
        return 1;
    }
    if (kind == "UNITKIND_PARTY_YOSHI") {
        return 2;
    }
    if (kind == "UNITKIND_PARTY_CLAUDA") {
        return 3;
    }
    if (kind == "UNITKIND_PARTY_VIVIAN") {
        return 4;
    }
    if (kind == "UNITKIND_PARTY_BARREL") {
        return 5;
    }
    if (kind == "UNITKIND_PARTY_CHUCHURINA") {
        return 6;
    }
    return 0;
}

namespace unit {

// The common battle script the recovery events run in (0x7102573ba8).
extern __attribute__((visibility("hidden"))) res::ResHandle g_CommonScript;

namespace {

// Runs `func` of the common battle script as event `name` for `unit`, with `amount` in its
// first local work variable.
inline void RunRecoverEvent(BTLUNIT* unit, s32 amount, const char* name, const char* func) {
    as::ContextHandle handle = RunEvent(g_CommonScript.getAs<res::ResScript>(), name, unit->m_Id, func, 0);
    as::Context* context = handle.get();
    if (context == nullptr) {
        return;
    }
    context->m_BattleUnitId = unit->m_Id;
    handle.get()->m_LocalWork[0].setInt(amount);
}

}  // namespace

// 0x71004525f0
void RunRecoverHpEvent(BTLUNIT* unit, s32 amount) {
    RunRecoverEvent(unit, amount, "heal_hp", "btl_recover_hp");
}

// 0x7100452720
void RunRecoverFpEvent(BTLUNIT* unit, s32 amount) {
    RunRecoverEvent(unit, amount, "heal_fp", "btl_recover_fp");
}

// 0x7100452850
std::string GetSoundSignalName(BTLUNIT* unit, const char* name) {
    s32 turn;
    s32 strength;
    std::string signal(name);
    unit->getStatus(STATUS_BIG, &turn, &strength);
    if (turn != 0) {
        signal.append("_Big");
    } else {
        unit->getStatus(STATUS_SMALL, &turn, &strength);
        if (turn != 0) {
            signal.append("_Small");
        }
    }
    if (!unit->m_SoundSignalAddName.empty() || unit->m_SoundSignalAddName != "") {
        signal.append(unit->m_SoundSignalAddName);
    }
    // A variant the sound data does not have falls back to the plain name.
    if (snd::g_Manager->FindData(signal.c_str()) != 0xffffffff) {
        return signal;
    }
    return std::string(name);
}

}  // namespace unit

// 0x71004549c4
void BattleCamera::setMode(s32 pri, s32 mode) {
    if (m_PriLimit > pri) {
        return;
    }
    m_Mode = mode;
    m_Zoom = 0.0f;
    m_MoveSpeedLv = 1;
    m_ModeCount = 0;
    m_ZoomSpeedLv = 1;
    m_ModeReset = true;
    m_Limit = false;
    m_PosOffset = math::Vec3(0.0f, 0.0f, 0.0f);
    // A request above the lowest priority keeps the axis locks.
    u32 flags = m_Flags;
    if (!(m_PriLimit > 0)) {
        flags &= ~(CAMERA_FLAG_NO_MOVE_X | CAMERA_FLAG_NO_MOVE_Y | CAMERA_FLAG_NO_MOVE_Z | CAMERA_FLAG_POS_OFFSET);
    }
    m_Flags = flags & ~CAMERA_FLAG_POS_OFFSET;
    m_ModeStep = 0;
}

// 0x71004572d0
// FAKE: noescape, as declared in wld/btl/battle.h.
void GetFirstAttackUnit(unit::BTLUNIT** __attribute__((noescape)) attacker,
                        unit::BTLUNIT** __attribute__((noescape)) target) {
    BattleWork* work = g_BattleWork;
    // The first monster.
    unit::BTLUNIT* monster = nullptr;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        monster = work->m_Units[i];
        if (monster != nullptr && monster->m_Belong == unit::BTL_BELONG_MONSTER) {
            break;
        }
    }
    unit::BTLUNIT* first = monster;
    unit::BTLUNIT* second = monster;
    switch (work->m_FieldBattleInfo->m_FirstAttack) {
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
        // Mario struck first.
        first = work->getMario();
        break;
    case 7:
    case 8: {
        // The partner struck first: Mario's partner.
        unit::BTLUNIT* mario = work->getMario();
        first = mario->m_KindId == unit::KIND_ID_MARIO ? work->getParty() : work->getMario();
        break;
    }
    default:
        // The monster struck first, at Mario.
        second = work->getMario();
        // FAKE: keeps the inlined getMario's result in its own block before the stores (docs/FAKES.md).
        FAKE_BARRIER();
        break;
    }
    *attacker = first;
    *target = second;
}

}  // namespace btl
}  // namespace wld

namespace wld {
namespace btl {

// 0x7100454a0c
void AudienceWork::checkMemberOutOfScreen(s32 no) {
    AudienceMember* member = &m_Members[no];
    if (member->m_Event.get() == nullptr) {
        return;
    }
    if (!member->m_OutOfScreenCtrl) {
        member->m_OutOfScreen = false;
        return;
    }
    math::Vec3 screen(0.0f, 0.0f, 0.0f);
    math::Vec3 world = member->m_DispPosition * ui::g_DispScale;
    math::Vec3 pos(0.0f, 0.0f, 0.0f);
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        pos.set_x(screen.get_x() * 1920.0f * 0.5f);
        pos.set_y(screen.get_y() * 1080.0f * 0.5f);
    }
    // A margin keeps a member at the edge from blinking in and out.
    bool outside = (pos.get_x() < -1010.0f) | (pos.get_x() > 1010.0f) | (pos.get_y() < -690.0f);
    bool inside = (pos.get_x() >= -980.0f) & (pos.get_x() <= 980.0f) & (pos.get_y() >= -640.0f);
    bool step;
    if (member->m_OutOfScreen) {
        if (outside) {
            return;
        }
        if (inside) {
            member->m_OutOfScreen = false;
            step = (m_FrameCount & 1) != (no & 1);
        } else {
            step = true;
        }
    } else if (outside) {
        member->m_OutOfScreen = true;
        step = true;
    } else {
        step = (m_FrameCount & 1) != (no & 1);
    }
    // A member out of the screen, and every other one on alternate frames, holds its event.
    as::Context* event = member->m_Event.get();
    if (event->m_State != as::Context::STATE_RUNNING) {
        return;
    }
    if (step) {
        event->m_Flags |= as::Context::FLAG_STEP;
    } else {
        event->m_Flags &= ~as::Context::FLAG_STEP;
    }
}

// 0x7100454c80
void AudienceWork::mainMemberStatus(s32 no) {
    AudienceMember* member = &m_Members[no];
    if (static_cast<u32>(member->m_Status) >= AUDIENCE_STATUS_NUM) {
        return;
    }
    // The side of the camera the member faces decides the pose's direction.
    gfx::cam::View* view = g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->m_View;
    math::Vec3 dir = math::Vec3(view->m_At) - math::Vec3(view->m_Eye);
    f32 facing = dir.get_x() * member->m_Front.get_x() + dir.get_y() * member->m_Front.get_y() +
                 dir.get_z() * member->m_Front.get_z();
    switch (member->m_Status) {
    case 0:
        // Waiting: the member's wait event starts on its frame.
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, facing < 0.0f, "audience_wait", "btl_audience_kinopio_wait");
            member->m_OutOfScreen = false;
            member->m_Seq++;
        } else if (member->m_Seq != 1) {
            break;
        }
        checkMemberOutOfScreen(no);
        break;
    case 1:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, facing < 0.0f, "audience_wait", "btl_audience_kinopio_wait_hurimuki");
            member->m_Seq++;
        }
        break;
    case 2:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, facing < 0.0f, "audience_wait", "btl_audience_kinopio_kubi_katamuke");
            member->m_Seq++;
        }
        break;
    case 3:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, facing < 0.0f, "audience_wait", "btl_audience_kinopio_wait_jump");
            member->m_Seq++;
        }
        break;
    case 4:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, facing < 0.0f, "audience_joy", "btl_audience_kinopio_joy_raise_arm");
            member->m_Seq++;
        }
        break;
    case 5:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, facing < 0.0f, "audience_joy", "btl_audience_kinopio_joy_jump");
            member->m_Seq++;
        }
        break;
    case 6:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, facing < 0.0f, "audience_joy", "btl_audience_kinopio_joy_jump2");
            member->m_Seq++;
        }
        break;
    case 7:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, facing < 0.0f, "audience_small_jump", "btl_audience_kinopio_small_jump");
            member->m_Seq++;
        }
        break;
    case 8:
        if (member->m_Seq == 0) {
            runMemberEvent(no, facing < 0.0f, "audience_wait", "btl_audience_kinopio_item_on");
            member->m_Seq++;
        }
        break;
    case 9:
        if (member->m_Seq == 0) {
            runMemberEvent(no, facing < 0.0f, "audience_wait", "btl_audience_kinopio_item_throw");
            member->m_Seq++;
        }
        break;
    case 10:
        if (member->m_Seq == 0) {
            runMemberEvent(no, facing < 0.0f, "audience_damage", "btl_audience_kinopio_booing");
            member->m_Seq++;
        }
        break;
    case 11:
        if (member->m_Seq == 0) {
            runMemberEvent(no, facing < 0.0f, "audience_damage", "btl_audience_kinopio_damage");
            member->m_Seq++;
        }
        break;
    case 12:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, facing < 0.0f, "audience_in_out", "btl_audience_kinopio_enter");
            member->m_Seq++;
        }
        break;
    case 13:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, facing < 0.0f, "audience_in_out", "btl_audience_kinopio_enter_side");
            member->m_Seq++;
        }
        break;
    case 14:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, facing < 0.0f, "audience_in_out", "btl_audience_kinopio_escape");
            member->m_Seq++;
        }
        break;
    case 15:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, facing < 0.0f, "audience_in_out", "btl_audience_kinopio_escape_side");
            member->m_Seq++;
        }
        break;
    case 17:
        if (member->m_Seq == 0) {
            runMemberEvent(no, facing < 0.0f, "audience_damage", "btl_audience_kinopio_sleep");
            member->m_Seq++;
        }
        break;
    case 18:
        if (member->m_Seq == 0) {
            runMemberEvent(no, facing < 0.0f, "audience_trans", "btl_audience_kinopio_trans");
            member->m_Seq++;
        }
        break;
    case 19:
        if (member->m_Seq == 0) {
            runMemberEvent(no, facing < 0.0f, "audience_wait", "btl_audience_kinopio_intrude");
            member->m_Seq++;
        }
        break;
    case 20:
        if (member->m_Seq == 0) {
            runMemberEvent(no, facing < 0.0f, "audience_sing", "btl_audience_kinopio_sing");
            member->m_Seq++;
        }
        break;
    case 21:
        if (member->m_Seq == 0) {
            runMemberEvent(no, facing < 0.0f, "audience_shell", "btl_audience_kinopio_shell");
            member->m_Seq++;
        }
        break;
    case 22:
        if (member->m_Seq == 0) {
            runMemberEvent(no, facing < 0.0f, "audience_wait", "btl_audience_kinopio_ignite");
            member->m_Seq++;
        }
        break;
    case 23:
        if (member->m_Seq == 0) {
            runMemberEvent(no, facing < 0.0f, "audience_wait", "btl_audience_kinopio_fire");
            member->m_Seq++;
        }
        break;
    case 24:
        if (member->m_Seq == 0) {
            runMemberEvent(no, facing < 0.0f, "audience_eat", "btl_audience_kinopio_eat");
            member->m_Seq++;
        }
        break;
    case 25:
        if (member->m_Seq == 0) {
            runMemberEvent(no, facing < 0.0f, "audience_wait", "btl_audience_kinopio_out_stage");
            member->m_Seq++;
        }
        break;
    case 26:
        if (member->m_Seq == 0) {
            runMemberEvent(no, facing < 0.0f, "audience_wait", "btl_audience_kinopio_nozzle_return");
            member->m_Seq++;
        }
        break;
    case 27:
        if (member->m_Seq == 0) {
            if (((m_FrameCount ^ no) & 7) != 0) {
                break;
            }
            runMemberEvent(no, facing < 0.0f, "audience_event", "btl_audience_kinopio_event");
            member->m_Seq++;
        }
        break;
    default:
        break;
    }

    if (member->m_Status == 22) {
        s32 attacked = m_AttackedNum++;
        math::Vec3 pos = member->m_Position * ui::g_DispScale;
        m_AttackedPosition = attacked == 0 ? pos : (m_AttackedPosition + pos) / 2.0f;
    }

    for (f32 rem = pouch::g_PouchData->fieldTimeStep; rem > 0.0f;) {
        f32 dt = std::fmin(rem, 1.0f);
        rem -= dt;
        member->m_Position = math::Vec3(member->m_Position.get_x() + member->m_Move.get_x() * dt,
                                        member->m_Position.get_y() + member->m_Move.get_y() * dt,
                                        member->m_Position.get_z() + member->m_Move.get_z() * dt);
        member->m_Move = math::Vec3(member->m_Move.get_x() + member->m_SubMove.get_x() * dt,
                                    member->m_Move.get_y() + member->m_SubMove.get_y() * dt,
                                    member->m_Move.get_z() + member->m_SubMove.get_z() * dt);
        if (member->m_Move.get_x() > 0.0f) {
            member->m_Dir = 90.0f;
        } else if (member->m_Move.get_x() < 0.0f) {
            member->m_Dir = 270.0f;
        }
    }

    if (member->m_Kind == 13) {
        member->m_OffsetPosition.set_y(0.0f);
        member->m_SubOffsetPosition.set_y(0.0f);
        member->m_Gravity = 0.0f;
    } else {
        for (f32 rem = pouch::g_PouchData->fieldTimeStep; rem > 0.0f;) {
            f32 dt = std::fmin(rem, 1.0f);
            rem -= dt;
            member->m_OffsetPosition.set_y(member->m_OffsetPosition.get_y() +
                                           member->m_SubOffsetPosition.get_y() * dt);
            member->m_SubOffsetPosition.set_y(member->m_SubOffsetPosition.get_y() +
                                              member->m_Gravity * dt);
        }
    }
    if (member->m_OffsetPosition.get_y() < 0.0f) {
        member->m_OffsetPosition.set_y(0.0f);
        member->m_SubOffsetPosition.set_y(0.0f);
        member->m_Gravity = 0.0f;
    }

    f32 dispY;
    if (member->m_Kind == 4) {
        f32 phase = member->m_Unk1B4 + pouch::g_PouchData->fieldTimeStep * 0.05f;
        if (phase >= 6.283184f) {
            phase -= 6.283184f;
        }
        member->m_Unk1B4 = phase;
        f32 s, c;
        nn::util::SinCosEst(&s, &c, phase);
        f32 extraY = s * 5.0f;
        member->m_Unk1B8 = extraY;
        dispY = (member->m_Position + member->m_OffsetPosition).get_y() + extraY;
    } else {
        dispY = (member->m_Position + member->m_OffsetPosition).get_y();
    }
    // The bob is added to the height alone (no 0 added for the other kinds).
    math::Vec3 disp = member->m_Position + member->m_OffsetPosition;
    member->m_DispPosition = math::Vec3(disp.get_x(), dispY, disp.get_z());

    if (!member->m_OutOfScreenCtrl || !member->m_OutOfScreen) {
        if (snd::Actor* actor = member->m_SoundHandle.Get<snd::Actor>()) {
            f32 scale = ui::g_DispScale;
            actor->SetPos(member->m_DispPosition.get_x() * scale,
                          member->m_DispPosition.get_y() * scale,
                          member->m_DispPosition.get_z() * scale);
        }
        if (base::Model* model = member->m_Model.get()) {
            if (snd::SoundSignal* signal = model->m_SoundSignal.Get<snd::SoundSignal>()) {
                if (signal->m_LastFrame == 1) {
                    if (member->m_SoundSignal) {
                        static const char* const s_AudienceLandSuffixLow[] = {
                            "_AudienceGymnasium",
                            "_AudienceSmallTheater",
                            "_AudienceLargeTheater",
                            "_AudienceOperaHouse",
                        };
                        static const char* const s_AudienceLandSuffixHigh[] = {
                            "_Gymnasium",
                            "_SmallTheater",
                            "_LargeTheater",
                            "_OperaHouse",
                        };
                        const char* const* suffixes = member->m_DispPosition.get_y() < -25.0f
                                                          ? s_AudienceLandSuffixLow
                                                          : s_AudienceLandSuffixHigh;
                        const char* suffix = suffixes[pouch::g_PouchData->batStageSet];
                        char name[0x100];
                        std::strcpy(name, signal->m_LastName);
                        std::strcat(name, suffix);
                        if (snd::g_Manager->FindData(name) == -1) {
                            std::strcpy(name, signal->m_LastName);
                            std::strcat(name, "_Plain");
                        }
                        snd::se::Play("", name, member->m_SoundHandle, snd::Fade(0.0f), 0, 1.0f);
                    }
                    signal->m_LastFrame = 0;
                    signal->m_LastLabel[0] = '\0';
                    signal->m_LastName[0] = '\0';
                }
            }
        }
    }
}

}  // namespace btl
}  // namespace wld

namespace wld {
namespace btl {

namespace sac {

// The models of the crystal stars (0x7100ece690).
extern __attribute__((visibility("hidden"))) const char* g_StarModelNames[];

// 0x7100452290
item::ItemHandle CreateStarModel(f32 x, f32 y, f32 z, f32 scale, s32 star, bool noEffect) {
    item::ItemHandle handle;
    item::Manager* manager = static_cast<item::Manager*>(g_BattleWork->m_ItemManager);
    const char* name = g_StarModelNames[star];
    handle = manager->entry(0.0f, name, name);
    handle.get()->m_Position = math::Vec3(x, y, z);
    handle.get()->m_ModelScale = math::Vec3(0.75f, 0.75f, 0.75f);
    math::Vec3 scales(nn::util::neon::VectorSetLanes(scale, scale, scale));
    handle.get()->m_Scale = scales;
    if (noEffect) {
        return handle;
    }

    // The sparkles rising from the star, and the star's own around it, follow its locator.
    {
        effect::EffectHandle rise = effect::Entry(1.0f, g_BattleWork->m_EffectManager,
                                                  "Eff_CMN_GEN_Starstone_Kirakira_Rise",
                                                  "Eff_CMN_GEN_Starstone_Kirakira_Rise",
                                                  math::Vec3(0.0f, -1000.0f, 0.0f), math::Vec3(0.0f, 0.0f, 0.0f));
        rise.get()->setFollowItem(handle.get(), "Lct_Eff", true, false);
        rise.get()->m_LifeTime = 60.0f;
        rise.get()->m_Scale = scales;
    }
    {
        static const char* const s_EffectNames[] = {
            "Eff_CMN_GEN_Starstone_Kirakira_01", "Eff_CMN_GEN_Starstone_Kirakira_02",
            "Eff_CMN_GEN_Starstone_Kirakira_03", "Eff_CMN_GEN_Starstone_Kirakira_04",
            "Eff_CMN_GEN_Starstone_Kirakira_05", "Eff_CMN_GEN_Starstone_Kirakira_06",
            "Eff_CMN_GEN_Starstone_Kirakira_07",
        };
        effect::EffectHandle sparkle = effect::Entry(1.0f, g_BattleWork->m_EffectManager, name, s_EffectNames[star],
                                                     math::Vec3(0.0f, -1000.0f, 0.0f), math::Vec3(0.0f, 0.0f, 0.0f));
        sparkle.get()->setFollowItem(handle.get(), "Lct_Eff", true, false);
        sparkle.get()->m_Scale = scales;
        // The item keeps its sparkles.
        handle.get()->m_Effect = sparkle;
    }
    return handle;
}

}  // namespace sac

}  // namespace btl
}  // namespace wld

namespace wld {
namespace btl {

namespace {

// The 3D camera's view, which the battle camera moves.
inline gfx::cam::View* GetView() {
    return g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->m_View;
}

// The fraction of the distance a speed level steps each frame: 1 / 1.5, 1 / 15, 1 / 5, all of it,
// 1 / 200, 1 / 100, 1 / 400, 1 / 8; levels 8 and up are 1 / 10 for the zoom and none for the
// move.
inline bool GetMoveDivisor(s32 lv, f32* divisor) {
    static const f32 s_Divisors[] = {1.5f, 15.0f, 5.0f, 1.0f, 200.0f, 100.0f, 400.0f, 8.0f};
    if (lv < 0 || lv > 7) {
        return false;
    }
    *divisor = s_Divisors[lv];
    return true;
}

}  // namespace

// 0x7100453e84
void BattleCamera::moveTo(s32 applyOffsets, s32 clampX, f32 x, f32 y, f32 z, f32 atX, f32 atY, f32 atZ,
                          f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    BattleWork* work = g_BattleWork;
    unit::BTLUNIT* mario = work->getMario();
    if (static_cast<u32>(m_MoveSpeedLv) > 9) {
        m_MoveSpeedLv = 1;
    }
    if (static_cast<u32>(m_ZoomSpeedLv) > 9) {
        m_ZoomSpeedLv = 1;
    }
    if (applyOffsets != 0) {
        // On the audience's area the camera keeps both of the player's units in view.
        if (work->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) {
            unit::BTLUNIT* party = work->getParty();
            math::Vec3 marioPos = mario->m_HomePosition;
            math::Vec3 partyPos = party->m_HomePosition;
            f32 back = (marioPos.get_z() < partyPos.get_z() ? partyPos : marioPos).get_z();
            f32 front = marioPos.get_z() < partyPos.get_z() ? marioPos.get_z() : partyPos.get_z();
            x += 0.0f;
            atX += 0.0f;
            y += front * -0.1f;
            atY += front * -0.1f;
            z += back;
            atZ += back;
        }
        x += m_PosOffset.get_x();
        y += m_PosOffset.get_y();
        z += m_PosOffset.get_z();
        atX += m_PosOffset.get_x();
        atY += m_PosOffset.get_y();
        atZ += m_PosOffset.get_z();
    }
    x += m_CameraOffset.get_x();
    y += m_CameraOffset.get_y();
    z += m_CameraOffset.get_z();
    atX += m_TargetOffset.get_x();
    atY += m_TargetOffset.get_y();
    atZ += m_TargetOffset.get_z();
    if (clampX != 0) {
        f32 half = (600.0f - z) * 0.5f;
        if (half < 0.0f) {
            half = 0.0f;
        }
        f32 right = 100.0f + half;
        f32 left = -100.0f - half;
        if (x > right) {
            x = right;
        }
        if (x < left) {
            x = left;
        }
        if (atX > right) {
            atX = right;
        }
        if (atX < left) {
            atX = left;
        }
    }

    // The steps run once for each frame of the field clock, the last one for what is left.
    f32 time = pouch::g_PouchData->fieldTimeStep;
    if (time > 0.0f) {
        do {
            f32 rate = std::fmin(time, 1.0f);
            switch (m_MoveSpeedLv) {
            case 0:
                *dX = (x - GetView()->m_Eye.GetX() / ui::g_DispScale) / 1.5f;
                *dY = (y - GetView()->m_Eye.GetY() / ui::g_DispScale) / 1.5f;
                *dAtX = (atX - GetView()->m_At.GetX() / ui::g_DispScale) / 1.5f;
                *dAtY = (atY - GetView()->m_At.GetY() / ui::g_DispScale) / 1.5f;
                GetView()->m_Eye.SetX(GetView()->m_Eye.GetX() + rate * (*dX * ui::g_DispScale));
                GetView()->m_Eye.SetY(GetView()->m_Eye.GetY() + rate * (*dY * ui::g_DispScale));
                GetView()->m_At.SetX(GetView()->m_At.GetX() + rate * (*dAtX * ui::g_DispScale));
                GetView()->m_At.SetY(GetView()->m_At.GetY() + rate * (*dAtY * ui::g_DispScale));
                GetView()->m_Up.SetX(0.0f);
                GetView()->m_Up.SetY(1.0f);
                GetView()->m_Up.SetZ(0.0f);
                break;
            case 1:
                *dX = (x - GetView()->m_Eye.GetX() / ui::g_DispScale) / 15.0f;
                *dY = (y - GetView()->m_Eye.GetY() / ui::g_DispScale) / 15.0f;
                *dAtX = (atX - GetView()->m_At.GetX() / ui::g_DispScale) / 15.0f;
                *dAtY = (atY - GetView()->m_At.GetY() / ui::g_DispScale) / 15.0f;
                GetView()->m_Eye.SetX(GetView()->m_Eye.GetX() + rate * (*dX * ui::g_DispScale));
                GetView()->m_Eye.SetY(GetView()->m_Eye.GetY() + rate * (*dY * ui::g_DispScale));
                GetView()->m_Eye.SetZ(GetView()->m_Eye.GetZ() + rate * (*dZ * ui::g_DispScale));
                GetView()->m_At.SetX(GetView()->m_At.GetX() + rate * (*dAtX * ui::g_DispScale));
                GetView()->m_At.SetY(GetView()->m_At.GetY() + rate * (*dAtY * ui::g_DispScale));
                GetView()->m_Up.SetX(0.0f);
                GetView()->m_Up.SetY(1.0f);
                GetView()->m_Up.SetZ(0.0f);
                break;
            case 2:
                *dX = (x - GetView()->m_Eye.GetX() / ui::g_DispScale) / 5.0f;
                *dY = (y - GetView()->m_Eye.GetY() / ui::g_DispScale) / 5.0f;
                *dAtX = (atX - GetView()->m_At.GetX() / ui::g_DispScale) / 5.0f;
                *dAtY = (atY - GetView()->m_At.GetY() / ui::g_DispScale) / 5.0f;
                GetView()->m_Eye.SetX(GetView()->m_Eye.GetX() + rate * (*dX * ui::g_DispScale));
                GetView()->m_Eye.SetY(GetView()->m_Eye.GetY() + rate * (*dY * ui::g_DispScale));
                GetView()->m_At.SetX(GetView()->m_At.GetX() + rate * (*dAtX * ui::g_DispScale));
                GetView()->m_At.SetY(GetView()->m_At.GetY() + rate * (*dAtY * ui::g_DispScale));
                GetView()->m_Up.SetX(0.0f);
                GetView()->m_Up.SetY(1.0f);
                GetView()->m_Up.SetZ(0.0f);
                break;
            case 3:
                *dX = x - GetView()->m_Eye.GetX() / ui::g_DispScale;
                *dY = y - GetView()->m_Eye.GetY() / ui::g_DispScale;
                *dAtX = atX - GetView()->m_At.GetX() / ui::g_DispScale;
                *dAtY = atY - GetView()->m_At.GetY() / ui::g_DispScale;
                GetView()->m_Eye.SetX(GetView()->m_Eye.GetX() + *dX * ui::g_DispScale);
                GetView()->m_Eye.SetY(GetView()->m_Eye.GetY() + *dY * ui::g_DispScale);
                GetView()->m_At.SetX(GetView()->m_At.GetX() + *dAtX * ui::g_DispScale);
                GetView()->m_At.SetY(GetView()->m_At.GetY() + *dAtY * ui::g_DispScale);
                GetView()->m_Up.SetX(0.0f);
                GetView()->m_Up.SetY(1.0f);
                GetView()->m_Up.SetZ(0.0f);
                break;
            case 4:
                *dX = (x - GetView()->m_Eye.GetX() / ui::g_DispScale) / 200.0f;
                *dY = (y - GetView()->m_Eye.GetY() / ui::g_DispScale) / 200.0f;
                *dAtX = (atX - GetView()->m_At.GetX() / ui::g_DispScale) / 200.0f;
                *dAtY = (atY - GetView()->m_At.GetY() / ui::g_DispScale) / 200.0f;
                GetView()->m_Eye.SetX(GetView()->m_Eye.GetX() + rate * (*dX * ui::g_DispScale));
                GetView()->m_Eye.SetY(GetView()->m_Eye.GetY() + rate * (*dY * ui::g_DispScale));
                GetView()->m_At.SetX(GetView()->m_At.GetX() + rate * (*dAtX * ui::g_DispScale));
                GetView()->m_At.SetY(GetView()->m_At.GetY() + rate * (*dAtY * ui::g_DispScale));
                GetView()->m_Up.SetX(0.0f);
                GetView()->m_Up.SetY(1.0f);
                GetView()->m_Up.SetZ(0.0f);
                break;
            case 5:
                *dX = (x - GetView()->m_Eye.GetX() / ui::g_DispScale) / 100.0f;
                *dY = (y - GetView()->m_Eye.GetY() / ui::g_DispScale) / 100.0f;
                *dAtX = (atX - GetView()->m_At.GetX() / ui::g_DispScale) / 100.0f;
                *dAtY = (atY - GetView()->m_At.GetY() / ui::g_DispScale) / 100.0f;
                GetView()->m_Eye.SetX(GetView()->m_Eye.GetX() + rate * (*dX * ui::g_DispScale));
                GetView()->m_Eye.SetY(GetView()->m_Eye.GetY() + rate * (*dY * ui::g_DispScale));
                GetView()->m_At.SetX(GetView()->m_At.GetX() + rate * (*dAtX * ui::g_DispScale));
                GetView()->m_At.SetY(GetView()->m_At.GetY() + rate * (*dAtY * ui::g_DispScale));
                GetView()->m_Up.SetX(0.0f);
                GetView()->m_Up.SetY(1.0f);
                GetView()->m_Up.SetZ(0.0f);
                break;
            case 6:
                *dX = (x - GetView()->m_Eye.GetX() / ui::g_DispScale) / 400.0f;
                *dY = (y - GetView()->m_Eye.GetY() / ui::g_DispScale) / 400.0f;
                *dAtX = (atX - GetView()->m_At.GetX() / ui::g_DispScale) / 400.0f;
                *dAtY = (atY - GetView()->m_At.GetY() / ui::g_DispScale) / 400.0f;
                GetView()->m_Eye.SetX(GetView()->m_Eye.GetX() + rate * (*dX * ui::g_DispScale));
                GetView()->m_Eye.SetY(GetView()->m_Eye.GetY() + rate * (*dY * ui::g_DispScale));
                GetView()->m_At.SetX(GetView()->m_At.GetX() + rate * (*dAtX * ui::g_DispScale));
                GetView()->m_At.SetY(GetView()->m_At.GetY() + rate * (*dAtY * ui::g_DispScale));
                GetView()->m_Up.SetX(0.0f);
                GetView()->m_Up.SetY(1.0f);
                GetView()->m_Up.SetZ(0.0f);
                break;
            case 7:
                *dX = (x - GetView()->m_Eye.GetX() / ui::g_DispScale) / 8.0f;
                *dY = (y - GetView()->m_Eye.GetY() / ui::g_DispScale) / 8.0f;
                *dAtX = (atX - GetView()->m_At.GetX() / ui::g_DispScale) / 8.0f;
                *dAtY = (atY - GetView()->m_At.GetY() / ui::g_DispScale) / 8.0f;
                GetView()->m_Eye.SetX(GetView()->m_Eye.GetX() + rate * (*dX * ui::g_DispScale));
                GetView()->m_Eye.SetY(GetView()->m_Eye.GetY() + rate * (*dY * ui::g_DispScale));
                GetView()->m_Eye.SetZ(GetView()->m_Eye.GetZ() + rate * (*dZ * ui::g_DispScale));
                GetView()->m_At.SetX(GetView()->m_At.GetX() + rate * (*dAtX * ui::g_DispScale));
                GetView()->m_At.SetY(GetView()->m_At.GetY() + rate * (*dAtY * ui::g_DispScale));
                GetView()->m_Up.SetX(0.0f);
                GetView()->m_Up.SetY(1.0f);
                GetView()->m_Up.SetZ(0.0f);
                break;
            }
            switch (m_ZoomSpeedLv) {
            case 0:
                *dZ = (z - GetView()->m_Eye.GetZ() / ui::g_DispScale) / 1.5f;
                *dAtZ = (atZ - GetView()->m_At.GetZ() / ui::g_DispScale) / 1.5f;
                GetView()->m_Eye.SetZ(GetView()->m_Eye.GetZ() + rate * (*dZ * ui::g_DispScale));
                GetView()->m_At.SetZ(GetView()->m_At.GetZ() + rate * (*dAtZ * ui::g_DispScale));
                break;
            case 1:
                *dZ = (z - GetView()->m_Eye.GetZ() / ui::g_DispScale) / 15.0f;
                *dAtZ = (atZ - GetView()->m_At.GetZ() / ui::g_DispScale) / 15.0f;
                GetView()->m_Eye.SetZ(GetView()->m_Eye.GetZ() + rate * (*dZ * ui::g_DispScale));
                GetView()->m_At.SetZ(GetView()->m_At.GetZ() + rate * (*dAtZ * ui::g_DispScale));
                break;
            case 2:
                *dZ = (z - GetView()->m_Eye.GetZ() / ui::g_DispScale) / 5.0f;
                *dAtZ = (atZ - GetView()->m_At.GetZ() / ui::g_DispScale) / 5.0f;
                GetView()->m_Eye.SetZ(GetView()->m_Eye.GetZ() + rate * (*dZ * ui::g_DispScale));
                GetView()->m_At.SetZ(GetView()->m_At.GetZ() + rate * (*dAtZ * ui::g_DispScale));
                break;
            case 3:
                *dZ = z - GetView()->m_Eye.GetZ() / ui::g_DispScale;
                *dAtZ = atZ - GetView()->m_At.GetZ() / ui::g_DispScale;
                GetView()->m_Eye.SetZ(GetView()->m_Eye.GetZ() + *dZ * ui::g_DispScale);
                GetView()->m_At.SetZ(GetView()->m_At.GetZ() + *dAtZ * ui::g_DispScale);
                break;
            case 4:
                *dZ = (z - GetView()->m_Eye.GetZ() / ui::g_DispScale) / 200.0f;
                *dAtZ = (atZ - GetView()->m_At.GetZ() / ui::g_DispScale) / 200.0f;
                GetView()->m_Eye.SetZ(GetView()->m_Eye.GetZ() + rate * (*dZ * ui::g_DispScale));
                GetView()->m_At.SetZ(GetView()->m_At.GetZ() + rate * (*dAtZ * ui::g_DispScale));
                break;
            case 5:
                *dZ = (z - GetView()->m_Eye.GetZ() / ui::g_DispScale) / 100.0f;
                *dAtZ = (atZ - GetView()->m_At.GetZ() / ui::g_DispScale) / 100.0f;
                GetView()->m_Eye.SetZ(GetView()->m_Eye.GetZ() + rate * (*dZ * ui::g_DispScale));
                GetView()->m_At.SetZ(GetView()->m_At.GetZ() + rate * (*dAtZ * ui::g_DispScale));
                break;
            case 7:
                *dZ = (z - GetView()->m_Eye.GetZ() / ui::g_DispScale) / 10.0f;
                *dAtZ = (atZ - GetView()->m_At.GetZ() / ui::g_DispScale) / 10.0f;
                GetView()->m_Eye.SetZ(GetView()->m_Eye.GetZ() + rate * (*dZ * ui::g_DispScale));
                GetView()->m_At.SetZ(GetView()->m_At.GetZ() + rate * (*dAtZ * ui::g_DispScale));
                break;
            }
            time -= rate;
        } while (time > 0.0f);
    }
}

// 0x7100452ae8
void BattleCamera::main() {
    f32 dX = 0.0f;
    f32 dY = 0.0f;
    f32 dZ = 0.0f;
    f32 dAtX = 0.0f;
    f32 dAtY = 0.0f;
    f32 dAtZ = 0.0f;
    if (m_Mode != 3) {
        m_MoveToCount = 0.0f;
    }
    gfx::cam::Viewproj* vp = g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d;
    gfx::cam::View* view = vp->m_View;
    gfx::cam::Projection* proj = vp->m_Projection;
    view->m_Eye.SetX(m_Pos.get_x() * ui::g_DispScale);
    view->m_Eye.SetY(m_Pos.get_y() * ui::g_DispScale);
    view->m_Eye.SetZ(m_Pos.get_z() * ui::g_DispScale);
    view->m_At.SetX(m_At.get_x() * ui::g_DispScale);
    view->m_At.SetY(m_At.get_y() * ui::g_DispScale);
    view->m_At.SetZ(m_At.get_z() * ui::g_DispScale);
    proj->m_Near = 25.0f;
    proj->m_FovyRad = nn::util::DegreeToRadian(proj->m_FovyDeg);
    proj->setTypeToPerspective(false);

    f32 invScale = 1.0f / ui::g_DispScale;
    m_PrevPos = math::Vec3(view->m_Eye.GetX() * invScale, view->m_Eye.GetY() * invScale, view->m_Eye.GetZ() * invScale);
    m_PrevAt = math::Vec3(view->m_At.GetX() * invScale, view->m_At.GetY() * invScale, view->m_At.GetZ() * invScale);

    unit::BTLUNIT* units[2];
    unit::UNITPARTS* parts[2];
    switch (m_Mode) {
    case 0:
        moveTo(1, 1, m_DefaultPos[0], m_DefaultPos[1], m_DefaultPos[2], m_DefaultAt[0], m_DefaultAt[1],
               m_DefaultAt[2], &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        std::strcpy(m_ModeName, "かめら　でふぉると");
        break;
    case 1:
        moveTo(1, 1, m_DefaultPos[0], m_DefaultPos[1], m_DefaultPos[2] - m_Zoom * 0.5f, m_DefaultAt[0],
               m_DefaultAt[1], m_DefaultAt[2] - m_Zoom * 0.5f, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        std::strcpy(m_ModeName, "かめら　でふぉるとズーム");
        break;
    case 2:
        moveTo(1, 1, 0.0f, 160.0f, 750.0f, 0.0f, 110.0f, 0.0f, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        std::strcpy(m_ModeName, "かめら　かーそるがうえに");
        break;
    case 3:
        modeMoveTo(this, units, parts, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 4: {
        math::Vec3 eye;
        math::Vec3 at;
        if (m_ModeReset) {
            eye = math::Vec3(view->m_Eye.GetX() * invScale, view->m_Eye.GetY() * invScale,
                             view->m_Eye.GetZ() * invScale);
            m_MoveToStartEye = eye;
            at = math::Vec3(view->m_At.GetX() * invScale, view->m_At.GetY() * invScale,
                            view->m_At.GetZ() * invScale);
            m_MoveToEye = at;
        } else {
            eye = m_MoveToStartEye;
            at = m_MoveToEye;
        }
        moveTo(0, 0, eye.get_x(), eye.get_y(), eye.get_z(), at.get_x(), at.get_y(), at.get_z(), &dX, &dY, &dZ, &dAtX,
               &dAtY, &dAtZ);
        m_ModeReset = false;
        std::strcpy(m_ModeName, "かめら　ふぃっくす");
        break;
    }
    case 5:
        moveTo(1, 1, 0.0f, 110.0f, -750.0f, 0.0f, 60.0f, 0.0f, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        std::strcpy(m_ModeName, "かめら　ぶたいうら");
        break;
    case 6:
        moveTo(1, 1, 0.0f, 400.0f, -617.0f, 0.0f, 60.0f, 0.0f, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        std::strcpy(m_ModeName, "かめら　ぶたいうら２");
        break;
    case 7: {
        static const f32 s_StageSetDistance[3] = {830.0f, 920.0f, 1000.0f};
        s32 set = pouch::g_PouchData->batStageSet - 1;
        f32 z = static_cast<u32>(set) < 3 ? s_StageSetDistance[set] : 717.0f;
        moveTo(1, 1, 0.0f, 109.0f, z, 0.0f, 60.0f, -32.0f, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        std::strcpy(m_ModeName, "かめら　かんきゃく");
        break;
    }
    case 8:
        modeHomingUnit(this, units, parts, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 9:
        modeHomingUnit2(this, units, parts, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 10:
        modeZoomUnit2(this, units, parts, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 11:
        modeHomingParts(this, units, parts, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 12:
        modeHomingParts2(this, units, parts, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 13: {
        AudienceMember* member = &g_BattleWork->m_Audience->m_Members[m_HomingAudience];
        f32 x = member->m_Position.get_x();
        f32 z = member->m_Position.get_z();
        moveTo(1, 0, x, 200.0f, z + 400.0f, x, 0.0f, z, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        std::strcpy(m_ModeName, "かめら　かんきゃくずーむついび");
        break;
    }
    case 14: {
        AudienceMember* member = &g_BattleWork->m_Audience->m_Members[m_HomingAudience];
        f32 y = member->m_Position.get_y() + g_AudienceKindParams[member->m_Kind].m_ItemOffsetY;
        moveTo(1, 0, member->m_Position.get_x(), y + 49.0f, member->m_Position.get_z() + 200.0f,
               member->m_Position.get_x(), y, member->m_Position.get_z(), &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        std::strcpy(m_ModeName, "かめら　かんきゃくついび");
        break;
    }
    case 15:
        moveTo(1, 0, 0.0f, 79.0f, 717.0f, 0.0f, 30.0f, -32.0f, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        std::strcpy(m_ModeName, "かめら　かんきゃくものなげ");
        break;
    case 16:
        modeHomingUnitAudience(this, units, parts, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 17:
        modeEntry(this, units, parts, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 18:
        m_MoveSpeedLv = 3;
        m_ZoomSpeedLv = 3;
        moveTo(1, 1, 0.0f, 110.0f, 500.0f, 0.0f, 60.0f, 0.0f, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        std::strcpy(m_ModeName, "かめら　うまくはいった");
        break;
    case 19:
        m_MoveSpeedLv = 3;
        m_ZoomSpeedLv = 3;
        moveTo(1, 1, -100.0f, 110.0f, 500.0f, -100.0f, 60.0f, 0.0f, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        std::strcpy(m_ModeName, "かめら　だめにはいった");
        break;
    case 20:
    case 21: {
        unit::BTLUNIT* mario = g_BattleWork->getMario();
        unit::BTLUNIT* party = g_BattleWork->getParty();
        f32 x, y, z;
        if (party != nullptr) {
            x = (mario->m_Position.get_x() + party->m_Position.get_x()) * 0.5f;
            y = (mario->m_Position.get_y() + party->m_Position.get_y()) * 0.5f;
            z = (mario->m_Position.get_z() + party->m_Position.get_z()) * 0.5f;
            if (m_Mode == 21) {
                y -= 20.0f;
            }
        } else {
            x = mario->m_Position.get_x();
            y = mario->m_Position.get_y();
            z = mario->m_Position.get_z();
        }
        moveTo(0, 1, x, y + 100.0f, z + 350.0f, x, y + 50.0f, 0.0f, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        std::strcpy(m_ModeName, "かめら　しょうり");
        break;
    }
    case 22:
        std::strcpy(m_ModeName, "かめら　はいぼく");
        break;
    case 23:
        m_MoveSpeedLv = 2;
        m_ZoomSpeedLv = 2;
        moveTo(1, 1, -100.0f, 100.0f, 400.0f, -100.0f, 50.0f, 0.0f, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        std::strcpy(m_ModeName, "かめら　にげてる");
        break;
    default:
        std::strcpy(m_ModeName, "かめら　おかしい");
        break;
    }

    if (view->m_Eye.GetZ() >= ui::g_DispScale * 1000.0f) {
        view->m_Eye.SetZ(ui::g_DispScale * 1000.0f);
    }
    if (m_Flags & CAMERA_FLAG_NO_MOVE_X) {
        view->m_Eye.SetX(ui::g_DispScale * m_PrevPos.get_x());
        view->m_At.SetX(ui::g_DispScale * m_PrevAt.get_x());
        dX = 0.0f;
        dAtX = 0.0f;
    }
    if (m_Flags & CAMERA_FLAG_NO_MOVE_Y) {
        view->m_Eye.SetY(ui::g_DispScale * m_PrevPos.get_y());
        view->m_At.SetY(ui::g_DispScale * m_PrevAt.get_y());
        dY = 0.0f;
        dAtY = 0.0f;
    }
    if (m_Flags & CAMERA_FLAG_NO_MOVE_Z) {
        view->m_Eye.SetZ(ui::g_DispScale * m_PrevPos.get_z());
        view->m_At.SetZ(ui::g_DispScale * m_PrevAt.get_z());
        dZ = 0.0f;
        dAtZ = 0.0f;
    }

    m_Pos = math::Vec3(view->m_Eye.GetX() / ui::g_DispScale, view->m_Eye.GetY() / ui::g_DispScale,
                       view->m_Eye.GetZ() / ui::g_DispScale);
    m_At = math::Vec3(view->m_At.GetX() / ui::g_DispScale, view->m_At.GetY() / ui::g_DispScale,
                      view->m_At.GetZ() / ui::g_DispScale);
    m_MoveSpeed = math::Vec3(dX, dY, dZ);
    m_AtMoveSpeed = math::Vec3(dAtX, dAtY, dAtZ);

    f32 listenerDir;
    math::Vec3 listenerPos;
    if (!m_DirectListener) {
        m_ListenerPos = math::Vec3(m_At.get_x() * ui::g_DispScale, m_At.get_y() * ui::g_DispScale,
                                   m_At.get_z() * ui::g_DispScale);
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) {
            m_ListenerPos.set_y(m_ListenerPos.get_y() + ui::g_DispScale * -50.0f);
            m_ListenerPos.set_z(ui::g_DispScale * 180.0f);
        } else if (m_Mode == 7 || m_Mode == 16) {
            m_ListenerPos.set_z(m_ListenerPos.get_z() + (ui::g_DispScale * 120.0f - m_ListenerPos.get_z()) / 3.0f);
        } else if (m_Mode != 3) {
            m_ListenerPos.set_z(ui::g_DispScale * 0.0f);
        }
        listenerDir = math::AngleABf(m_Pos, m_ListenerPos);
        listenerPos = m_ListenerPos;
    } else {
        listenerDir = math::AngleABf(m_Pos, m_ListenerPos);
        listenerPos = m_DirectListenerPos;
    }
    wld::fld::Manager* field = wld::fld::g_Manager;
    if (field != nullptr && field->isBattle()) {
        snd::Game::s_Instance->SetListener(listenerPos.get_x(), listenerPos.get_y(), listenerPos.get_z(), listenerDir);
        if (!m_DirectListener) {
            snd::SetPlayerPos(m_ListenerPos.get_x(), m_ListenerPos.get_y(), m_ListenerPos.get_z());
        } else {
            snd::SetPlayerPos(m_DirectListenerPos.get_x(), m_DirectListenerPos.get_y(), m_DirectListenerPos.get_z());
        }
    }
    if (!m_DirectListener) {
        snd::Game::s_Instance->SetSubListener(m_ListenerPos.get_x(), m_ListenerPos.get_y(), m_ListenerPos.get_z(),
                                              listenerDir);
    } else {
        snd::Game::s_Instance->SetSubListener(m_DirectListenerPos.get_x(), m_DirectListenerPos.get_y(),
                                              m_DirectListenerPos.get_z(), listenerDir);
    }

    if (m_Flags & CAMERA_FLAG_SHAKE_W) {
        s32 prevMove = m_MoveSpeedLv;
        s32 prevZoom = m_ZoomSpeedLv;
        s32 step = m_ShakeFrameW - static_cast<s32>(m_ShakeCountW);
        m_MoveSpeedLv = 3;
        m_ZoomSpeedLv = 3;
        f32 from = (step & 4) ? m_ShakeW0 : m_ShakeW1;
        f32 to = (step & 4) ? m_ShakeW1 : m_ShakeW0;
        f32 total = static_cast<f32>(m_ShakeFrameW) * 100.0f;
        m_ShakePosX = IntplValue(from, to, m_ShakeTypeW, static_cast<s32>((total - m_ShakeCountW * 100.0f) * 0.25f),
                                 static_cast<s32>(total * 0.25f), false);
        if (m_ShakeCountW <= 0.0f) {
            m_Flags &= ~CAMERA_FLAG_SHAKE_W;
        } else {
            f32 eyeX = view->m_Eye.GetX() / ui::g_DispScale;
            f32 atX = view->m_At.GetX() / ui::g_DispScale;
            if (step & 2) {
                eyeX -= m_ShakePosX;
                atX -= m_ShakePosX;
            } else {
                eyeX += m_ShakePosX;
                atX += m_ShakePosX;
            }
            moveTo(0, 0, eyeX, view->m_Eye.GetY() / ui::g_DispScale, view->m_Eye.GetZ() / ui::g_DispScale, atX,
                   view->m_At.GetY() / ui::g_DispScale, view->m_At.GetZ() / ui::g_DispScale, &dX, &dY, &dZ, &dAtX,
                   &dAtY, &dAtZ);
        }
        m_MoveSpeedLv = prevMove;
        m_ZoomSpeedLv = prevZoom;
        m_ShakeCountW -= pouch::g_PouchData->fieldTimeStep;
    }

    if (m_Flags & CAMERA_FLAG_SHAKE_H) {
        s32 prevMove = m_MoveSpeedLv;
        s32 prevZoom = m_ZoomSpeedLv;
        s32 step = m_ShakeFrameH - static_cast<s32>(m_ShakeCountH);
        m_MoveSpeedLv = 3;
        m_ZoomSpeedLv = 3;
        f32 from = (step & 1) ? m_ShakeH0 : m_ShakeH1;
        f32 to = (step & 1) ? m_ShakeH1 : m_ShakeH0;
        f32 total = static_cast<f32>(m_ShakeFrameH) * 100.0f;
        m_ShakePosY = IntplValue(from, to, m_ShakeTypeH, static_cast<s32>((total - m_ShakeCountH * 100.0f) * 0.25f),
                                 static_cast<s32>(total * 0.25f), false);
        if (m_ShakeCountH <= 0.0f) {
            m_Flags &= ~CAMERA_FLAG_SHAKE_H;
        } else {
            f32 eyeY = view->m_Eye.GetY() / ui::g_DispScale;
            f32 atY = view->m_At.GetY() / ui::g_DispScale;
            if (step & 2) {
                eyeY -= m_ShakePosY;
                atY -= m_ShakePosY;
            } else {
                eyeY += m_ShakePosY;
                atY += m_ShakePosY;
            }
            moveTo(0, 0, view->m_Eye.GetX() / ui::g_DispScale, eyeY, view->m_Eye.GetZ() / ui::g_DispScale,
                   view->m_At.GetX() / ui::g_DispScale, atY, view->m_At.GetZ() / ui::g_DispScale, &dX, &dY, &dZ,
                   &dAtX, &dAtY, &dAtZ);
        }
        m_MoveSpeedLv = prevMove;
        m_ZoomSpeedLv = prevZoom;
        m_ShakeCountH -= pouch::g_PouchData->fieldTimeStep;
    }

    f32 rad = nn::util::DegreeToRadian(m_ViewR);
    f32 s = std::sin(rad);
    f32 c = std::cos(rad);
    view->m_Up.SetX(-s);
    view->m_Up.SetY(c);
    view->m_Up.SetZ(0.0f);
    view->calcLookAt(false);
    m_ViewAngle = math::CalcDir(view->m_At.GetX() - view->m_Eye.GetX(), view->m_At.GetZ() - view->m_Eye.GetZ());
}

}  // namespace btl
}  // namespace wld

namespace wld {
namespace btl {

namespace {

// The forward level of a position: 40-unit bands from x = -800, 0 to 48, turned round for a
// negative `dir` (GameCube TTYD's BtlCompForwardLv).
inline s32 CompForwardLv(s32 dir, f32 x) {
    s32 lv = 0;
    if (x > -1500.0f) {
        lv = static_cast<s32>((x + 800.0f) / 40.0f);
        if (lv > 47) {
            lv = 48;
        }
    }
    return dir < 0 ? 48 - lv : lv;
}

}  // namespace

static unit::UNITPARTS* FindPartsById(unit::BTLUNIT* unit, s32 id) {
    // A unit of one part, or a negative id, gives its first part.
    unit::UNITPARTS* parts = unit->m_Parts;
    if (id >= 0 && parts->m_Next != nullptr) {
        do {
            if (parts->m_Data->m_Id == id) {
                break;
            }
            parts = parts->m_Next;
        } while (parts != nullptr);
    }
    return parts;
}

static void RemoveTargetAt(WeaponTargetWork* work, s32& count, s32& idx) {
    for (s32 k = idx; k < count - 1; k++) {
        work->m_Targets[k] = work->m_Targets[k + 1];
    }
    count--;
    idx--;
}

// 0x71004558c0
void SamplingEnemy(WeaponTargetWork* work) {
    if (work->m_SamplingUnitId < 0) {
        work->m_TargetCount = -1;
        return;
    }
    s32 count = 0;
    WeaponTarget* target = work->m_Targets;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr) {
            continue;
        }
        s32 turn;
        s32 strength;
        unit->getStatus(STATUS_DEAD, &turn, &strength);
        if (turn != 0 || (unit->m_Attribute & unit::UNITATTR_KouraGuardEnable)) {
            continue;
        }
        // m_Group of the kind's fixed data counts its parts.
        unit::UNITPARTS* parts = unit->m_Parts;
        for (s32 n = 0; n < unit->m_FixData->m_Group; n++, parts = parts->m_Next) {
            if (parts->m_Attribute & 0x10000) {
                continue;
            }
            math::Vec3 pos;
            f32 scale = 1.0f;
            if (parts->m_Attribute & 0x10000000) {
                pos = parts->m_Position;
                if (!(unit->m_Attribute & unit::UNITATTR_Ceil)) {
                    scale = unit->m_Scale.get_y();
                    pos.set_y(pos.get_y() + parts->m_OffsetPos.get_y() * scale);
                }
            } else {
                pos.set_x(unit->m_Position.get_x() +
                          parts->m_OffsetPos.get_x() * static_cast<f32>(unit->m_FaceDirection));
                pos.set_y(unit->m_Position.get_y() + parts->m_OffsetPos.get_y());
                pos.set_z(unit->m_Position.get_z() + parts->m_OffsetPos.get_z());
                if (unit->m_Attribute & unit::UNITATTR_Ceil) {
                    scale = unit->m_Scale.get_y();
                }
            }
            math::Vec3 hitOff = (parts->m_HitOffset + parts->m_HitBaseOffset) * scale;
            f32 dirScale = static_cast<f32>(parts->m_FaceDirection);
            target->m_UnitId = i;
            target->m_OffsetX = 0;
            target->m_Reserved = -1;
            target->m_PartsId = parts->m_Data->m_Id;
            target->m_Position[0] = pos.get_x() + hitOff.get_x() * dirScale;
            target->m_Position[1] = pos.get_y() + hitOff.get_y();
            target->m_Position[2] = pos.get_z() + hitOff.get_z();
            s32 offsetX = 0;
            if ((unit->m_Attribute & unit::UNITATTR_MapObj) && !(parts->m_Attribute & 0x20000)) {
                offsetX = work->m_Dir * 300;
            }
            offsetX += parts->m_HitSortOffset * parts->m_FaceDirection;
            target->m_OffsetX = offsetX;
            f32 aimX = pos.get_x() + static_cast<f32>(offsetX);
            target->m_AimPosition[0] = aimX;
            target->m_AimPosition[1] = pos.get_y();
            target->m_AimPosition[2] = pos.get_z() + 5.0f;
            target->m_ForwardLv = CompForwardLv(work->m_Dir, aimX);
            target->m_InFront = !(target->m_AimPosition[2] < -30.0f);
            target++;
            count++;
        }
    }
    work->m_Current = 0;
    work->m_TargetCount = count;

    for (s32 i = 0; i < count; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[work->m_Targets[i].m_UnitId];
        unit::UNITPARTS* parts = FindPartsById(unit, work->m_Targets[i].m_PartsId);
        u32 tflags = work->m_TargetFlags;
        if ((tflags & 0x80000000) || ((tflags & 0x10000) && unit->m_KindId != 4) ||
            ((tflags & 0x20000) && unit->m_KindId != 2) || ((tflags & 0x1) && (unit->m_KindId & ~1) == 4) ||
            ((tflags & 0x2) && unit->m_KindId == 6) || ((tflags & 0x10) && unit->m_KindId == 1) ||
            ((tflags & 0x40) && unit->m_KindId == 3) || ((tflags & 0x20) && unit->m_KindId == 2) ||
            ((tflags & 0x1000) && work->m_AttackUnitId == unit->m_Id) ||
            ((tflags & 0x100) && work->m_TargetBelong == unit->m_Belong) ||
            ((tflags & 0x200) && work->m_TargetBelong != unit->m_Belong && unit->m_Belong != 2) ||
            ((tflags & 0x2000) && work->m_AttackUnitId != unit->m_Id &&
             g_BattleWork->m_Units[work->m_AttackUnitId]->m_Kind == unit->m_Kind) ||
            ((tflags & 0x4000) && work->m_AttackUnitId != unit->m_Id) ||
            ((tflags & 0x100000) &&
             ((parts->m_Attribute & 0x40000) || !(parts->m_Attribute & 0xb) ||
              (!(tflags & 0x400000) && (parts->m_Attribute & 0xb) == 8))) ||
            ((tflags & 0x200000) && (!(parts->m_Attribute & 0x7) || (parts->m_Attribute & 0x40010)))) {
            RemoveTargetAt(work, count, i);
        }
    }

    for (s32 i = 0; i < count; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[work->m_Targets[i].m_UnitId];
        unit::UNITPARTS* parts = FindPartsById(unit, work->m_Targets[i].m_PartsId);
        u32 aflags = work->m_AttackFlags;
        if (((aflags & 0x1) && ((parts->m_Attribute & 0x80000) ||
                                ::ui::hud::GetMonosiriData(unit->m_FixData->m_BasicParam) == nullptr ||
                                ::ui::hud::GetMonosiriData(unit->m_FixData->m_BasicParam)->tattle == nullptr)) ||
            ((work->m_AttackFlags & 0x2) && (unit->m_Attribute & unit::UNITATTR_Fly)) ||
            ((work->m_AttackFlags & 0x4) && (unit->m_Attribute & unit::UNITATTR_Ceil)) ||
            ((work->m_AttackFlags & 0x8) && (unit->m_Attribute & unit::UNITATTR_Fly)) ||
            ((work->m_AttackFlags & 0x10) && !(unit->m_Attribute & (unit::UNITATTR_Ceil | unit::UNITATTR_Fly)) &&
             !(parts->m_Attribute & 0x400000)) ||
            ((work->m_AttackFlags & 0x1000) && (parts->m_Attribute & 0x100000)) ||
            ((work->m_AttackFlags & 0x2000) && (parts->m_Attribute & 0x200000) &&
             (!(work->m_AttackFlags & 0x100000) || work->m_AttackUnitId != unit->m_Id)) ||
            ((work->m_AttackFlags & 0x1000000) && (unit->m_Attribute & unit::UNITATTR_Corpse)) ||
            ((work->m_AttackFlags & 0x4000) && (parts->m_Attribute & 0x400000)) ||
            ((work->m_AttackFlags & 0x8000) && !(parts->m_Attribute & 0x400000)) ||
            ((work->m_AttackFlags & 0x10000) && (parts->m_Attribute & 0x20)) ||
            ((work->m_AttackFlags & 0x2000000) && (unit->m_Attribute & unit::UNITATTR_KouraGuard)) ||
            ((work->m_AttackFlags & 0x4000000) && (parts->m_Attribute & 0x2000000))) {
            RemoveTargetAt(work, count, i);
        }
    }

    if (work->m_TargetFlags & 0x100000) {
        for (s32 i = 0; i < count; i++) {
            unit::BTLUNIT* unit = g_BattleWork->m_Units[work->m_Targets[i].m_UnitId];
            unit::UNITPARTS* parts = FindPartsById(unit, work->m_Targets[i].m_PartsId);
            u32 mask = (work->m_TargetFlags & 0x400000) ? 0xa : 0x2;
            bool blocked = (work->m_TargetFlags & 0x400000) ? ((parts->m_Attribute & 0xa) == 2)
                                                            : ((parts->m_Attribute & 0x2) != 0);
            (void)mask;
            if (blocked) {
                bool otherVisible = false;
                for (s32 j = 0; j < count; j++) {
                    if (j != i && work->m_Targets[j].m_UnitId == work->m_Targets[i].m_UnitId) {
                        unit::UNITPARTS* other = FindPartsById(unit, work->m_Targets[j].m_PartsId);
                        if (other->m_Attribute & 0x1) {
                            otherVisible = true;
                            break;
                        }
                    }
                }
                if (otherVisible) {
                    RemoveTargetAt(work, count, i);
                }
            }
        }
    }

    for (s32 i = 0; i < count; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[work->m_Targets[i].m_UnitId];
        unit::UNITPARTS* parts = FindPartsById(unit, work->m_Targets[i].m_PartsId);
        (void)parts;
        if (!(work->m_AttackFlags & 0x01000000)) {
            continue;
        }
        // A part is dropped for a nearer one (by the weapon's side) of the same depth class,
        // unless that one is a confused attacker itself.
        for (s32 j = 0; j < count; j++) {
            if (j == i || work->m_Targets[j].m_InFront != work->m_Targets[i].m_InFront) {
                continue;
            }
            f32 a = work->m_Targets[i].m_AimPosition[0];
            f32 b = work->m_Targets[j].m_AimPosition[0];
            if (work->m_Dir < 0) {
                a = -a;
                b = -b;
            }
            if (a > b) {
                unit::BTLUNIT* other = g_BattleWork->m_Units[work->m_Targets[j].m_UnitId];
                if (FindPartsById(other, work->m_Targets[j].m_PartsId)->m_Attribute & 0x400000) {
                    continue;
                }
                unit::BTLUNIT* atk = g_BattleWork->m_Units[work->m_AttackUnitId];
                if ((atk->m_Token & unit::UNITTOKEN_CONFUSE_ACT) && atk == g_BattleWork->getUnit(work->m_Targets[j].m_UnitId)) {
                    continue;
                }
                RemoveTargetAt(work, count, i);
                break;
            }
        }
    }

    work->m_TargetCount = count;
    for (s32 i = 0; i < count; i++) {
        work->m_Order[i] = i;
    }
    // The order runs by the aim x (and the first-row offset) the way the weapon faces.
    if (work->m_Dir >= 1) {
        for (s32 i = 0; i < count - 1; i++) {
            for (s32 j = i + 1; j < count; j++) {
                WeaponTarget& a = work->m_Targets[work->m_Order[i]];
                WeaponTarget& b = work->m_Targets[work->m_Order[j]];
                if (a.m_Position[0] + static_cast<f32>(a.m_OffsetX * 10) >
                    b.m_Position[0] + static_cast<f32>(b.m_OffsetX * 10)) {
                    std::swap(work->m_Order[i], work->m_Order[j]);
                }
            }
        }
    } else {
        for (s32 i = 0; i < count - 1; i++) {
            for (s32 j = i + 1; j < count; j++) {
                WeaponTarget& a = work->m_Targets[work->m_Order[i]];
                WeaponTarget& b = work->m_Targets[work->m_Order[j]];
                if (a.m_Position[0] + static_cast<f32>(a.m_OffsetX * 10) <=
                    b.m_Position[0] + static_cast<f32>(b.m_OffsetX * 10)) {
                    std::swap(work->m_Order[i], work->m_Order[j]);
                }
            }
        }
    }
}

// 0x71004567f0
void ChoiceSamplingEnemy(WeaponTargetWork* work, u32 flags, s32* unitId, s32* partsId) {
    *unitId = -1;
    *partsId = 0;
    if (work->m_TargetCount <= 0) {
        return;
    }
    unit::BTLUNIT* attacker = g_BattleWork->getUnit(work->m_AttackUnitId);
    // The first in the order is the default.
    s32 first = work->m_Order[0];
    *unitId = work->m_Targets[first].m_UnitId;
    *partsId = work->m_Targets[first].m_PartsId;

    s32 weights[WEAPON_TARGET_MAX] = {};
    weights[first] += 10;
    for (s32 i = 0; i < work->m_TargetCount; i++) {
        s32 index = work->m_Order[i];
        unit::BTLUNIT* unit = g_BattleWork->getUnit(work->m_Targets[index].m_UnitId);
        weights[index] += 100;
        if ((flags & 1) && unit->m_KindId == unit::KIND_ID_MARIO) {
            weights[index] = weights[index] * 1.5f;
        }
        if ((flags & 2) && unit->m_KindId == unit::KIND_ID_PARTY) {
            weights[index] = weights[index] * 1.5f;
        }
        if (flags & 4) {
            weights[index] = ((work->m_TargetCount - i) * 0.4f + 0.1f) * weights[index];
        }
        if (flags & 8) {
            weights[index] = (i * 0.4f + 0.5f) * weights[index];
        }
        if ((flags & 0x10) && attacker->m_Belong == unit->m_Belong) {
            weights[index] = weights[index] * 1.5f;
        }
        if ((flags & 0x20) && attacker->m_Belong != unit->m_Belong && unit->m_Belong != 2) {
            weights[index] = weights[index] * 1.5f;
        }
        if (flags & 0x100) {
            weights[index] = (2.0f - static_cast<f32>(unit->m_Hp) / static_cast<f32>(unit->m_MaxHp)) * weights[index];
        }
        if (flags & 0x200) {
            weights[index] = (static_cast<f32>(unit->m_Hp) / static_cast<f32>(unit->m_MaxHp) + 1.0f) * weights[index];
        }
        if (flags & 0x400) {
            f32 factor = static_cast<f32>(unit->m_Hp) * -0.05f + 1.5f;
            if (factor < 0.0f) {
                factor = 0.0f;
            }
            weights[index] = factor * weights[index];
        }
        if (flags & 0x800) {
            weights[index] = (static_cast<f32>(unit->m_Hp) * 0.05f + 1.0f) * weights[index];
        }
        if ((flags & 0x1000) && unit->m_Hp <= unit->m_UnitData->m_PinchHp) {
            weights[index] = weights[index] * 1.5f;
        }

        if (data::WEAPON* weapon = work->m_Weapon) {
            if (unit->m_Attribute & 0x20000) {
                weights[index] = 1;
            }
            const char* item = weapon->m_ItemId;
            if (std::strcmp(item, "ITEM_USE_DEKADEKA_DRINK") == 0) {
                if (unit->m_Status.m_SleepTurn == 0 && unit->m_Status.m_StopTurn == 0 &&
                    unit->m_Status.m_FreezeTurn == 0 && unit->m_Status.m_KoTurn == 0 &&
                    !(unit->m_StatusFlags & 1)) {
                    s32 turn, power;
                    unit->getStatus(STATUS_BIG, &turn, &power);
                    if (turn != 0) {
                        weights[index] = 1;
                    }
                } else {
                    weights[index] = 1;
                }
            } else if (std::strcmp(item, "ITEM_USE_MINIMINI_KUN") == 0) {
                s32 turn, power;
                unit->getStatus(STATUS_SMALL, &turn, &power);
                if (turn != 0) {
                    weights[index] = 1;
                }
            } else if (std::strcmp(item, "ITEM_USE_FUNYAFUNYA_KUN") == 0) {
                s32 turn, power;
                unit->getStatus(STATUS_SOFT, &turn, &power);
                if (turn != 0) {
                    weights[index] = 1;
                }
            } else if (std::strcmp(item, "ITEM_USE_KATIKATI_KOURA") == 0) {
                s32 turn, power;
                unit->getStatus(STATUS_HARD, &turn, &power);
                if (turn != 0) {
                    weights[index] = 1;
                }
            } else if (std::strcmp(item, "ITEM_USE_TERESANO_FUKU") == 0) {
                s32 turn, power;
                unit->getStatus(STATUS_TRANS, &turn, &power);
                if (turn != 0) {
                    weights[index] = 1;
                }
            } else if (std::strcmp(item, "ITEM_USE_BIRIBIRI_KINOKO") == 0) {
                s32 turn, power;
                unit->getStatus(STATUS_BIRIBIRI, &turn, &power);
                if (turn != 0 || unit->m_BadgeBiribiri != 0) {
                    weights[index] = 1;
                }
            } else if (std::strcmp(item, "ITEM_USE_TEKI_YOKEERU") == 0) {
                s32 turn, power;
                unit->getStatus(STATUS_COUNTER, &turn, &power);
                if (turn != 0) {
                    weights[index] = 1;
                }
            } else if (std::strcmp(item, "ITEM_USE_MADOWASENO_KONA") == 0) {
                s32 turn, power;
                unit->getStatus(STATUS_CONFUSION, &turn, &power);
                if (turn != 0) {
                    weights[index] = 1;
                }
            } else if (std::strcmp(item, "ITEM_USE_SUKKIRI_DRINK") == 0) {
                static const s32 statuses[] = {1, 2, 3, 4, 5, 8, 9, 11, 15, 20};
                bool hasAny = false;
                for (s32 s : statuses) {
                    s32 turn, power;
                    unit->getStatus(s, &turn, &power);
                    if (turn != 0) {
                        hasAny = true;
                        break;
                    }
                }
                if (!hasAny) {
                    weights[index] = 1;
                }
            } else if (std::strcmp(item, "ITEM_NULL") != 0) {
                const fld::item::ItemData* itemData = fld::data::GetItemData(item);
                if (itemData->fpGain != 0) {
                    if (unit->m_KindId == unit::KIND_ID_PARTY) {
                        s32 marioFp = 0;
                        for (s32 u = 0;; u++) {
                            unit::BTLUNIT* m = g_BattleWork->m_Units[u];
                            if (m != nullptr && m->m_KindId == unit::KIND_ID_MARIO && m->m_Belong == 0) {
                                marioFp = m->m_Fp;
                                break;
                            }
                        }
                        s32 marioMaxFp = 0;
                        for (s32 u = 0;; u++) {
                            unit::BTLUNIT* m = g_BattleWork->m_Units[u];
                            if (m != nullptr && m->m_KindId == unit::KIND_ID_MARIO && m->m_Belong == 0) {
                                marioMaxFp = m->m_MaxFp;
                                break;
                            }
                        }
                        if (marioFp < marioMaxFp) {
                            unit::BTLUNIT* mario = nullptr;
                            for (s32 u = 0;; u++) {
                                unit::BTLUNIT* m = g_BattleWork->m_Units[u];
                                if (m != nullptr && m->m_KindId == unit::KIND_ID_MARIO && m->m_Belong == 0) {
                                    mario = m;
                                    break;
                                }
                            }
                            weights[index] = ((mario->m_MaxFp - mario->m_Fp) * 0.1f + 1.0f) * weights[index];
                        } else {
                            const char* id = work->m_Weapon->m_ItemId;
                            u32 hash = snd::fnd::CalcCrc32(id, 0);
                            const fld::item::ItemData* id2 =
                                (*fld::data::g_ItemFind.Search(fld::data::g_ItemFind.m_Sorted,
                                                               fld::data::g_ItemFind.m_Count, hash, id, 0))
                                    ->m_Data;
                            if (id2->hpGain == 0 && fld::data::GetItemData(work->m_Weapon->m_ItemId)->spGain == 0) {
                                weights[index] = 1;
                            }
                        }
                    } else if (unit->m_Fp < unit->m_MaxFp) {
                        weights[index] = ((unit->m_MaxFp - unit->m_Fp) * 0.1f + 1.0f) * weights[index];
                    } else {
                        // The first lookup is main's unchecked one (as GetItemRecoverParam's).
                        const char* id = work->m_Weapon->m_ItemId;
                        u32 hash = snd::fnd::CalcCrc32(id, 0);
                        const fld::item::ItemData* id2 =
                            (*fld::data::g_ItemFind.Search(fld::data::g_ItemFind.m_Sorted, fld::data::g_ItemFind.m_Count,
                                                           hash, id, 0))
                                ->m_Data;
                        if (id2->hpGain == 0 && fld::data::GetItemData(work->m_Weapon->m_ItemId)->spGain == 0) {
                            weights[index] = 1;
                        }
                    }
                }
            }
        }
    }

    if ((flags & 0x80000000) == 0) {
        s32 bestWeight = 0;
        s32 bestIdx = 0;
        for (s32 i = 0; i < WEAPON_TARGET_MAX; i++) {
            if (weights[i] > bestWeight) {
                bestWeight = weights[i];
                bestIdx = i;
            }
        }
        *unitId = work->m_Targets[bestIdx].m_UnitId;
        *partsId = work->m_Targets[bestIdx].m_PartsId;
    } else {
        s32 sum = 0;
        for (s32 i = 0; i < WEAPON_TARGET_MAX; i++) {
            sum += weights[i];
        }
        s32 r = 0;
        if (sum != 0) {
            std::uniform_int_distribution<s32> dist(0, std::abs(sum) - 1);
            r = dist(math::g_RandomEngine);
        }
        s32 picked = WEAPON_TARGET_MAX;
        for (s32 i = 0; i < WEAPON_TARGET_MAX; i++) {
            r -= weights[i];
            if (r <= 0) {
                picked = i;
                break;
            }
        }
        *unitId = work->m_Targets[picked].m_UnitId;
        *partsId = work->m_Targets[picked].m_PartsId;
    }
}

}  // namespace btl
}  // namespace wld
