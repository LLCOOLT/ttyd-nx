// The battle's helpers (no RTTI): the key record (BtlPad), the display's frame, the move and interpolation
// maths, the unit id lookup, the splines, the camera, the audience members' status events and the target
// sampling. They follow GameCube TTYD's battle_pad.c, battle_disp.c, battle_sub.c, battle_camera.c and
// battle_detect.c.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>

#include "fake.h"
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
#include "snd/gogo_s.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "ui/hud/monosiri.h"
#include "wld/angle.h"
#include "wld/btl/audience.h"
#include "wld/btl/audience/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
#include "wld/btl/command.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/seq/constants.h"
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
#include "wld/system.h"
#include "wld/res/res.h"
#include "wld/gfx_obj.h"
#include "wld/btl/effect.h"
#include "wld/btl/event.h"
#include "wld/btl/item/item.h"
#include "wld/btl/item/manager.h"

namespace wld {
namespace btl {

namespace ui {
// The scale from battle units to display units.
f32 g_DispScale = 1.0f;
}  // namespace ui

namespace {

// The direction keys the sticks add to the system's buttons (BTLPAD_STICK_*, BTLPAD_SUBSTICK_*).
const u32 BTLPAD_STICK_BITS = 0xffff0000;
// The BattleWork::m_BattleFlags bit that shuts the keys out (it has no BATTLEFLAG_* name).
const u32 BATTLEFLAG_PAD_DISABLE = 0x2000000;

/** Moves each history of `pad` on by one entry; the newest entry stays where it is. */
inline void ShiftHistory(BtlPad* pad) {
    for (s32 i = BTL_PAD_HISTORY - 2; i >= 0; i--) {
        pad->m_Trigger[i + 1] = pad->m_Trigger[i];
        pad->m_Repeat[i + 1] = pad->m_Repeat[i];
        pad->m_Hold[i + 1] = pad->m_Hold[i];
    }
}

}  // namespace

// FAKE: defined here, out of the battle menus' unit, so that it is only inlined at the link.
/** The keys pressed this frame on pad `pad`. */
u32 BtlPadGetTrigger(s32 pad) {
    return g_BtlPads[pad].m_Trigger[0];
}

// FAKE: defined here for the same reason: the action commands' step loops call it until the link.
/** Which of `keys` are held. */
u32 BtlPadCheckNow(u32 keys) {
    return g_BtlPads[0].m_Hold[0] & keys;
}

// FAKE: defined here for the same reason: CommandWork::mainRing calls it until the link.
bool BtlIsCommandInputReady() {
    CommandWork* command = g_BattleWork->m_Command;
    return command->m_EventStarted != 0 || command->m_RingTurning;
}

/**
 * Reads a pad for the frame: the held, pressed, released and repeated keys, the stick as directions, and
 * their history a frame each.
 */
void BtlPadUpdate(BtlPad* pad, s32 chan) {
    f32 step = pouch::g_PouchData->fieldTimeStep;
    pad->m_Data[1] = pad->m_Data[0];
    pad->m_FrameTime += step;
    if (pad->m_FrameTime >= 1.0f) {
        ShiftHistory(pad);
    }

    pad->m_Data[0].buttons = pouch::g_PouchData->buttonHold[chan];
    pad->m_Data[0].stickX = pouch::g_PouchData->stickX[chan];
    pad->m_Data[0].stickY = pouch::g_PouchData->stickY[chan];
    pad->m_Data[0].substickX = pouch::g_PouchData->substickX[chan];
    pad->m_Data[0].substickY = pouch::g_PouchData->substickY[chan];
    pad->m_Data[0].triggerLeft = pouch::g_PouchData->triggerLeft[chan];
    pad->m_Data[0].triggerRight = pouch::g_PouchData->triggerRight[chan];
    pad->m_Data[0].analogA = 0;
    pad->m_Data[0].analogB = 0;
    pad->m_Hold[0] = pad->m_Data[0].buttons;
    pad->m_Repeat[0] = pouch::g_PouchData->buttonRepeat[chan];
    pad->m_Trigger[0] = pouch::g_PouchData->buttonTriggers[chan];
    pad->m_Up[0] = pouch::g_PouchData->buttonUp[chan];

    // The sticks' tilts past the threshold count as direction keys.
    if (pad->m_Data[0].stickY >= g_BtlPadStickThreshold) {
        pad->m_Hold[0] |= BTLPAD_STICK_UP;
    }
    if (pad->m_Data[0].stickY <= -g_BtlPadStickThreshold) {
        pad->m_Hold[0] |= BTLPAD_STICK_DOWN;
    }
    if (pad->m_Data[0].stickX <= -g_BtlPadStickThreshold) {
        pad->m_Hold[0] |= BTLPAD_STICK_LEFT;
    }
    if (pad->m_Data[0].stickX >= g_BtlPadStickThreshold) {
        pad->m_Hold[0] |= BTLPAD_STICK_RIGHT;
    }
    if (pad->m_Data[0].substickY >= g_BtlPadStickThreshold) {
        pad->m_Hold[0] |= BTLPAD_SUBSTICK_UP;
    }
    if (pad->m_Data[0].substickY <= -g_BtlPadStickThreshold) {
        pad->m_Hold[0] |= BTLPAD_SUBSTICK_DOWN;
    }
    if (pad->m_Data[0].substickX <= -g_BtlPadStickThreshold) {
        pad->m_Hold[0] |= BTLPAD_SUBSTICK_LEFT;
    }
    if (pad->m_Data[0].substickX >= g_BtlPadStickThreshold) {
        pad->m_Hold[0] |= BTLPAD_SUBSTICK_RIGHT;
    }

    // The battle can shut the keys out.
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_PAD_DISABLE) {
        pad->m_Hold[0] = 0;
        pad->m_Trigger[0] = 0;
        pad->m_Repeat[0] = 0;
        pad->m_Up[0] = 0;
        pad->m_Data[0] = BtlPad::Data();
    }

    pad->m_Trigger[0] |= pad->m_Hold[0] & ~pad->m_Hold[1] & BTLPAD_STICK_BITS;
    if (pad->m_Hold[0] == 0) {
        pad->m_Repeat[0] = 0;
        pad->m_RepeatState = 0;
        pad->m_RepeatTime = 0.0f;
    } else if (pad->m_Hold[0] != pad->m_Hold[1]) {
        pad->m_Repeat[0] |= pad->m_Hold[0] & BTLPAD_STICK_BITS;
        pad->m_Repeat[0] &= pad->m_Trigger[0] | 0xffff;
        pad->m_RepeatState = 1;
        pad->m_RepeatTime = 0.0f;
    } else {
        pad->m_RepeatTime += GetFieldTimeStep();
        f32 limit = pad->m_RepeatState == 1 ? 16.0f : 8.0f;
        if (pad->m_RepeatTime >= limit) {
            pad->m_Repeat[0] |= pad->m_Hold[0] & BTLPAD_STICK_BITS;
            pad->m_RepeatState = 2;
            pad->m_RepeatTime = 0.0f;
        }
    }
    pad->m_Up[0] |= pad->m_Hold[1] & ~pad->m_Hold[0] & BTLPAD_STICK_BITS;

    // A slow frame moves the histories on once more for each whole frame beyond the first.
    if (pad->m_FrameTime >= 1.0f) {
        pad->m_FrameTime -= 1.0f;
        while (pad->m_FrameTime >= 1.0f) {
            ShiftHistory(pad);
            pad->m_Trigger[1] = 0;
            pad->m_FrameTime -= 1.0f;
        }
    }
}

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

// The colour the units' rainbow cycles through, a step of 6.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) u8 g_RainbowStep;
extern __attribute__((visibility("hidden"))) u8 g_RainbowR;
extern __attribute__((visibility("hidden"))) u8 g_RainbowG;
extern __attribute__((visibility("hidden"))) u8 g_RainbowB;

void DispMain() {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        // FAKE: a volatile read of g_BattleWork, which keeps the read at the top of each iteration.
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
        if ((member->m_Flags & (audience::BATTLE_AUDIENCE_FLAG_ENABLE |
                                audience::BATTLE_AUDIENCE_FLAG_DRAW)) == (audience::BATTLE_AUDIENCE_FLAG_ENABLE |
                                                                          audience::BATTLE_AUDIENCE_FLAG_DRAW) &&
                                                                          member->m_Timer > 0.0f) {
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

/** Moves (x, z) by `distance` in direction `angle` (degrees, 0 along -Z, 90 along +X). */
void MovePos(f32 distance, f32 angle, f32* x, f32* z) {
    f32 rad = angle * 6.2831855f / 360.0f;
    f32 s = math::SinRad(rad);
    f32 c = math::CosRad(rad);
    *x = s * distance + *x;
    *z = *z - c * distance;
}

void MovePos(f32 distance, f32 angle, math::Vec3& pos) {
    f32 rad = angle * 6.2831855f / 360.0f;
    f32 s = math::SinRad(rad);
    f32 c = math::CosRad(rad);
    f32 x = s * distance + pos.get_x();
    pos.set_z(pos.get_z() - c * distance);
    pos.set_x(x);
}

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

// FAKE: invented helper, not in main. False when the partner attacks and stands left of Mario: the
// layouts then go behind (UIShot::start; inlined at the link).
/** Whether the acting one of Mario and his partner stands in front (Mario always does). */
bool IsLayoutFront() {
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    unit::BTLUNIT* party = g_BattleWork->getParty();
    if (party != nullptr && mario != nullptr) {
        f32 partyX = party->m_Position.get_x();
        f32 marioX = mario->m_Position.get_x();
        return g_BattleWork->m_Units[static_cast<u32>(g_BattleWork->m_AttackUnitId)]->m_KindId == UNITKIND_MARIO ||
               !(partyX < marioX);
    }
    return true;
}

// The heap the battle allocates its work from.
extern __attribute__((visibility("hidden"))) nn::mem::StandardAllocator g_BattleAllocator;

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
        const auto next2 = i + 2;
        table[i + 1].set_x((d[next2].get_x() - d[i + 1].get_x()) - rx * table[i].get_x());
        table[i + 1].set_y((d[next2].get_y() - d[i + 1].get_y()) - ry * table[i].get_y());
        table[i + 1].set_z((d[next2].get_z() - d[i + 1].get_z()) - rz * table[i].get_z());
        d[i + 1].set_x(2.0f * (times[next2] - times[i]) - rx * h[i]);
        d[i + 1].set_y(2.0f * (times[next2] - times[i]) - ry * h[i]);
        d[i + 1].set_z(2.0f * (times[next2] - times[i]) - rz * h[i]);
    }
    table[n - 2].set_x(table[n - 2].get_x() - h[n - 2] * table[n - 1].get_x());
    table[n - 2].set_y(table[n - 2].get_y() - h[n - 2] * table[n - 1].get_y());
    table[n - 2].set_z(table[n - 2].get_z() - h[n - 2] * table[n - 1].get_z());
    for (s32 i = n - 2; i > 0; i--) {
        // FAKE: named locals: the optimizer then keeps x a whole vector store.
        f32 cx = table[i].get_x();
        const f32& step = h[i];
        f32 nx = table[i + 1].get_x();
        f32 x = (cx - step * nx) / d[i].get_x();
        table[i].set_x(x);
        table[i].set_y((table[i].get_y() - h[i] * table[i + 1].get_y()) / d[i].get_y());
        table[i].set_z((table[i].get_z() - h[i] * table[i + 1].get_z()) / d[i].get_z());
    }
    g_BattleAllocator.Free(d);
    g_BattleAllocator.Free(h);
}

// FAKE: noinline: the original calls it out of line from BarriernSatelliteToMain and
// UpdateSatelliteMove.
/** The point at `t` on the spline through `n` points, whose times and table SplineMakeTable made. */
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
    f32 h = times[i + 1] - times[i];
    f32 dt = t - times[i];
    // One coordinate at a time.
    f32 cx = dt * (table[i + 1].get_x() - table[i].get_x()) / h;
    f32 ax = dt * (3.0f * table[i].get_x() + cx);
    f32 bx = (points[i + 1].get_x() - points[i].get_x()) / h - h * (table[i + 1].get_x() + 2.0f * table[i].get_x());
    out->set_x(points[i].get_x() + dt * (ax + bx));
    f32 cy = dt * (table[i + 1].get_y() - table[i].get_y()) / h;
    f32 ay = dt * (3.0f * table[i].get_y() + cy);
    f32 by = (points[i + 1].get_y() - points[i].get_y()) / h - h * (table[i + 1].get_y() + 2.0f * table[i].get_y());
    out->set_y(points[i].get_y() + dt * (ay + by));
    f32 cz = dt * (table[i + 1].get_z() - table[i].get_z()) / h;
    f32 az = dt * (3.0f * table[i].get_z() + cz);
    f32 bz = (points[i + 1].get_z() - points[i].get_z()) / h - h * (table[i + 1].get_z() + 2.0f * table[i].get_z());
    out->set_z(points[i].get_z() + dt * (az + bz));
}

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

// The common battle script the recovery events run in.
extern __attribute__((visibility("hidden"))) res::ResHandle g_CommonScript;

namespace {

/**
 * Runs `func` of the common battle script as event `name` for `unit`, with `amount` in its
 * first local work variable.
 */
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

void RunRecoverHpEvent(BTLUNIT* unit, s32 amount) {
    RunRecoverEvent(unit, amount, "heal_hp", "btl_recover_hp");
}

/** Runs the event of `unit` winning back `amount` FP. */
void RunRecoverFpEvent(BTLUNIT* unit, s32 amount) {
    RunRecoverEvent(unit, amount, "heal_fp", "btl_recover_fp");
}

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

void BattleCamera::setMode(s32 pri, s32 mode) {
    if (m_PriLimit > pri) {
        return;
    }
    m_Mode = mode;
    m_Zoom = 0.0f;
    m_MoveSpeedLv = 1;
    m_PosOffset = math::Vec3(0.0f, 0.0f, 0.0f);
    m_ModeCount = 0;
    m_ZoomSpeedLv = 1;
    m_ModeReset = true;
    m_Limit = false;
    // A request above the lowest priority keeps the axis locks.
    u32 flags = m_Flags;
    if (!(m_PriLimit > 0)) {
        flags &= ~(CAMERA_FLAG_NO_MOVE_X | CAMERA_FLAG_NO_MOVE_Y | CAMERA_FLAG_NO_MOVE_Z | CAMERA_FLAG_POS_OFFSET);
    }
    m_Flags = flags & ~CAMERA_FLAG_POS_OFFSET;
    m_ModeStep = 0;
}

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
        first = mario->m_KindId == UNITKIND_MARIO ? work->getParty() : work->getMario();
        break;
    }
    default:
        // The monster struck first, at Mario.
        second = work->getMario();
        // FAKE: keeps the inlined getMario's result in its own block before the stores.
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

namespace sac {

/** The models of the crystal stars. */
extern __attribute__((visibility("hidden"))) const char* const g_StarModelNames[];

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
        effect::EffectHandle rise = effect::Entry(g_BattleWork->m_EffectManager,
                                                  "Eff_CMN_GEN_Starstone_Kirakira_Rise",
                                                  "Eff_CMN_GEN_Starstone_Kirakira_Rise",
                                                  math::Vec3(0.0f, -1000.0f, 0.0f), 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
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
        effect::EffectHandle sparkle = effect::Entry(g_BattleWork->m_EffectManager, name, s_EffectNames[star],
                                                     math::Vec3(0.0f, -1000.0f, 0.0f), 1.0f,
                                                     math::Vec3(0.0f, 0.0f, 0.0f));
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

/** The way to the 3D camera's view, which the battle camera moves. */
// FAKE: the named locals here and in the Set/Move helpers below keep moveTo's whole vector stores.
inline GfxObj* GetGfxObj(Manager* wld) {
    GfxObj* gfxObj = wld->m_GfxObj;
    return gfxObj;
}
/** Scene `index` of the graphics object. */
inline GfxObj::Scene* GetScene(GfxObj* gfxObj, s32 index) {
    GfxObj::Scene* scene = &gfxObj->m_Scenes[index];
    return scene;
}
inline gfx::Camera* GetCamera3d(GfxObj* gfxObj, s32 index) {
    GfxObj::Scene* scene = GetScene(gfxObj, index);
    gfx::Camera* camera = scene->m_Camera3d;
    return camera;
}
/** The 3D camera's view and projection. */
inline gfx::cam::Viewproj* GetViewproj() {
    Manager* wld = g_Wld;
    GfxObj* gfxObj = GetGfxObj(wld);
    gfx::Camera* camera = GetCamera3d(gfxObj, 1);
    gfx::cam::Viewproj* viewproj = camera;
    return viewproj;
}
/** The 3D camera's view. */
inline gfx::cam::View* GetView() {
    gfx::cam::Viewproj* viewproj = GetViewproj();
    gfx::cam::View* view = viewproj->m_View;
    return view;
}

}  // namespace

/** Its eye. */
// FAKE: from here to MoveAtZ the helpers have external linkage: with internal linkage `delta` would be loaded
// before the view.
inline math::Vec3& GetEye() {
    gfx::cam::View* view = GetView();
    math::Vec3& eye = static_cast<math::Vec3&>(view->m_Eye);
    return eye;
}
/** The point the camera looks at. */
inline math::Vec3& GetAt() {
    gfx::cam::View* view = GetView();
    math::Vec3& at = static_cast<math::Vec3&>(view->m_At);
    return at;
}
/** The camera's up direction. */
inline math::Vec3& GetUp() {
    gfx::cam::View* view = GetView();
    math::Vec3& up = static_cast<math::Vec3&>(view->m_Up);
    return up;
}

/** How far a step moves the view: `delta` in the battle's units, times the frame's rate. */
inline f32 GetMove(const f32* delta, f32 rate) {
    f32 d = *delta;
    f32 scale = ui::g_DispScale;
    return rate * (d * scale);
}

/** Set and move the components of the eye and of the point looked at; a move takes `rate` of `delta`. */
inline void SetEyeX(f32 x) {
    math::Vec3& eye = GetEye();
    eye.set_x(x);
}
inline void MoveEyeX(const f32* delta, f32 rate) {
    f32 cur = GetEye().get_x();
    f32 next = cur + GetMove(delta, rate);
    SetEyeX(next);
}
inline void SetEyeY(f32 y) {
    math::Vec3& eye = GetEye();
    eye.set_y(y);
}
inline void MoveEyeY(const f32* delta, f32 rate) {
    f32 cur = GetEye().get_y();
    f32 next = cur + GetMove(delta, rate);
    SetEyeY(next);
}
inline void SetEyeZ(f32 z) {
    math::Vec3& eye = GetEye();
    eye.set_z(z);
}
inline void MoveEyeZ(const f32* delta, f32 rate) {
    f32 cur = GetEye().get_z();
    f32 next = cur + GetMove(delta, rate);
    SetEyeZ(next);
}
inline void SetAtX(f32 x) {
    math::Vec3& at = GetAt();
    at.set_x(x);
}
inline void MoveAtX(const f32* delta, f32 rate) {
    f32 cur = GetAt().get_x();
    f32 next = cur + GetMove(delta, rate);
    SetAtX(next);
}
inline void SetAtY(f32 y) {
    math::Vec3& at = GetAt();
    at.set_y(y);
}
inline void MoveAtY(const f32* delta, f32 rate) {
    f32 cur = GetAt().get_y();
    f32 next = cur + GetMove(delta, rate);
    SetAtY(next);
}
inline void SetAtZ(f32 z) {
    math::Vec3& at = GetAt();
    at.set_z(z);
}
inline void MoveAtZ(const f32* delta, f32 rate) {
    f32 cur = GetAt().get_z();
    f32 next = cur + GetMove(delta, rate);
    SetAtZ(next);
}

namespace {

/**
 * The fraction of the distance a speed level steps each frame: 1 / 1.5, 1 / 15, 1 / 5, all of it,
 * 1 / 200, 1 / 100, 1 / 400, 1 / 8; levels 8 and up are 1 / 10 for the zoom and none for the
 * move.
 */
inline bool GetMoveDivisor(s32 lv, f32* divisor) {
    static const f32 s_Divisors[] = {1.5f, 15.0f, 5.0f, 1.0f, 200.0f, 100.0f, 400.0f, 8.0f};
    if (lv < 0 || lv > 7) {
        return false;
    }
    *divisor = s_Divisors[lv];
    return true;
}

}  // namespace

void BattleCamera::moveTo(s32 applyOffsets, s32 clampX, f32 x, f32 y, f32 z, f32 atX, f32 atY, f32 atZ,
                          f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    // Declared here, not in the clamp: a scope's end there would let its last test fold to an fcsel.
    f32 half;
    f32 right;
    f32 left;
    BattleWork* work = g_BattleWork;
    unit::BTLUNIT* mario = work->getMario();
    if (static_cast<u32>(m_MoveSpeedLv) > 9) {
        m_MoveSpeedLv = 1;
    }
    if (static_cast<u32>(m_ZoomSpeedLv) > 9) {
        m_ZoomSpeedLv = 1;
    }
    if (applyOffsets != 0) {
        // On the audience's area the camera follows the player's unit with the lower z.
        if (work->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) {
            unit::BTLUNIT* party = work->getParty();
            math::Vec3 marioPos = mario->m_HomePosition;
            f32 marioZ = marioPos.get_z();
            math::Vec3 partyPos = party->m_HomePosition;
            f32 partyZ = partyPos.get_z();
            f32 offsetX = 0.0f;
            f32 offsetY = (marioZ < partyZ ? marioZ : partyZ) * -0.1f;
            f32 offsetZ = (marioZ < partyZ ? marioPos : partyPos).get_z();
            x += offsetX;
            atX += offsetX;
            y += offsetY;
            atY += offsetY;
            z += offsetZ;
            atZ += offsetZ;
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
        half = (600.0f - z) * 0.5f;
        if (half < 0.0f) {
            half = 0.0f;
        }
        right = 100.0f + half;
        left = -100.0f - half;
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
                *dX = (x - GetEye().get_x() / ui::g_DispScale) / 1.5f;
                *dY = (y - GetEye().get_y() / ui::g_DispScale) / 1.5f;
                *dAtX = (atX - GetAt().get_x() / ui::g_DispScale) / 1.5f;
                *dAtY = (atY - GetAt().get_y() / ui::g_DispScale) / 1.5f;
                MoveEyeX(dX, rate);
                MoveEyeY(dY, rate);
                MoveAtX(dAtX, rate);
                MoveAtY(dAtY, rate);
                GetUp().set_x(0.0f);
                GetUp().set_y(1.0f);
                GetUp().set_z(0.0f);
                break;
            case 1:
                *dX = (x - GetEye().get_x() / ui::g_DispScale) / 15.0f;
                *dY = (y - GetEye().get_y() / ui::g_DispScale) / 15.0f;
                *dAtX = (atX - GetAt().get_x() / ui::g_DispScale) / 15.0f;
                *dAtY = (atY - GetAt().get_y() / ui::g_DispScale) / 15.0f;
                MoveEyeX(dX, rate);
                MoveEyeY(dY, rate);
                // BUG: *dZ is still the step of the frame before; the zoom part below moves z again.
                MoveEyeZ(dZ, rate);
                MoveAtX(dAtX, rate);
                MoveAtY(dAtY, rate);
                GetUp().set_x(0.0f);
                GetUp().set_y(1.0f);
                GetUp().set_z(0.0f);
                break;
            case 2:
                *dX = (x - GetEye().get_x() / ui::g_DispScale) / 5.0f;
                *dY = (y - GetEye().get_y() / ui::g_DispScale) / 5.0f;
                *dAtX = (atX - GetAt().get_x() / ui::g_DispScale) / 5.0f;
                *dAtY = (atY - GetAt().get_y() / ui::g_DispScale) / 5.0f;
                MoveEyeX(dX, rate);
                MoveEyeY(dY, rate);
                MoveAtX(dAtX, rate);
                MoveAtY(dAtY, rate);
                GetUp().set_x(0.0f);
                GetUp().set_y(1.0f);
                GetUp().set_z(0.0f);
                break;
            case 3:
                *dX = x - GetEye().get_x() / ui::g_DispScale;
                *dY = y - GetEye().get_y() / ui::g_DispScale;
                *dAtX = atX - GetAt().get_x() / ui::g_DispScale;
                *dAtY = atY - GetAt().get_y() / ui::g_DispScale;
                MoveEyeX(dX, 1.0f);
                MoveEyeY(dY, 1.0f);
                MoveAtX(dAtX, 1.0f);
                MoveAtY(dAtY, 1.0f);
                GetUp().set_x(0.0f);
                GetUp().set_y(1.0f);
                GetUp().set_z(0.0f);
                break;
            case 4:
                *dX = (x - GetEye().get_x() / ui::g_DispScale) / 200.0f;
                *dY = (y - GetEye().get_y() / ui::g_DispScale) / 200.0f;
                *dAtX = (atX - GetAt().get_x() / ui::g_DispScale) / 200.0f;
                *dAtY = (atY - GetAt().get_y() / ui::g_DispScale) / 200.0f;
                MoveEyeX(dX, rate);
                MoveEyeY(dY, rate);
                MoveAtX(dAtX, rate);
                MoveAtY(dAtY, rate);
                GetUp().set_x(0.0f);
                GetUp().set_y(1.0f);
                GetUp().set_z(0.0f);
                break;
            case 5:
                *dX = (x - GetEye().get_x() / ui::g_DispScale) / 100.0f;
                *dY = (y - GetEye().get_y() / ui::g_DispScale) / 100.0f;
                *dAtX = (atX - GetAt().get_x() / ui::g_DispScale) / 100.0f;
                *dAtY = (atY - GetAt().get_y() / ui::g_DispScale) / 100.0f;
                MoveEyeX(dX, rate);
                MoveEyeY(dY, rate);
                MoveAtX(dAtX, rate);
                MoveAtY(dAtY, rate);
                GetUp().set_x(0.0f);
                GetUp().set_y(1.0f);
                GetUp().set_z(0.0f);
                break;
            case 6:
                *dX = (x - GetEye().get_x() / ui::g_DispScale) / 400.0f;
                *dY = (y - GetEye().get_y() / ui::g_DispScale) / 400.0f;
                *dAtX = (atX - GetAt().get_x() / ui::g_DispScale) / 400.0f;
                *dAtY = (atY - GetAt().get_y() / ui::g_DispScale) / 400.0f;
                MoveEyeX(dX, rate);
                MoveEyeY(dY, rate);
                MoveAtX(dAtX, rate);
                MoveAtY(dAtY, rate);
                GetUp().set_x(0.0f);
                GetUp().set_y(1.0f);
                GetUp().set_z(0.0f);
                break;
            case 7:
                *dX = (x - GetEye().get_x() / ui::g_DispScale) / 8.0f;
                *dY = (y - GetEye().get_y() / ui::g_DispScale) / 8.0f;
                *dAtX = (atX - GetAt().get_x() / ui::g_DispScale) / 8.0f;
                *dAtY = (atY - GetAt().get_y() / ui::g_DispScale) / 8.0f;
                MoveEyeX(dX, rate);
                MoveEyeY(dY, rate);
                // BUG: *dZ is still the step of the frame before; the zoom part below moves z again.
                MoveEyeZ(dZ, rate);
                MoveAtX(dAtX, rate);
                MoveAtY(dAtY, rate);
                GetUp().set_x(0.0f);
                GetUp().set_y(1.0f);
                GetUp().set_z(0.0f);
                break;
            }
            switch (m_ZoomSpeedLv) {
            case 0:
                *dZ = (z - GetEye().get_z() / ui::g_DispScale) / 1.5f;
                *dAtZ = (atZ - GetAt().get_z() / ui::g_DispScale) / 1.5f;
                MoveEyeZ(dZ, rate);
                MoveAtZ(dAtZ, rate);
                break;
            case 1:
                *dZ = (z - GetEye().get_z() / ui::g_DispScale) / 15.0f;
                *dAtZ = (atZ - GetAt().get_z() / ui::g_DispScale) / 15.0f;
                MoveEyeZ(dZ, rate);
                MoveAtZ(dAtZ, rate);
                break;
            case 2:
                *dZ = (z - GetEye().get_z() / ui::g_DispScale) / 5.0f;
                *dAtZ = (atZ - GetAt().get_z() / ui::g_DispScale) / 5.0f;
                MoveEyeZ(dZ, rate);
                MoveAtZ(dAtZ, rate);
                break;
            case 3:
                *dZ = z - GetEye().get_z() / ui::g_DispScale;
                *dAtZ = atZ - GetAt().get_z() / ui::g_DispScale;
                MoveEyeZ(dZ, 1.0f);
                MoveAtZ(dAtZ, 1.0f);
                break;
            case 4:
                *dZ = (z - GetEye().get_z() / ui::g_DispScale) / 200.0f;
                *dAtZ = (atZ - GetAt().get_z() / ui::g_DispScale) / 200.0f;
                MoveEyeZ(dZ, rate);
                MoveAtZ(dAtZ, rate);
                break;
            case 5:
                *dZ = (z - GetEye().get_z() / ui::g_DispScale) / 100.0f;
                *dAtZ = (atZ - GetAt().get_z() / ui::g_DispScale) / 100.0f;
                MoveEyeZ(dZ, rate);
                MoveAtZ(dAtZ, rate);
                break;
            case 7:
                *dZ = (z - GetEye().get_z() / ui::g_DispScale) / 10.0f;
                *dAtZ = (atZ - GetAt().get_z() / ui::g_DispScale) / 10.0f;
                MoveEyeZ(dZ, rate);
                MoveAtZ(dAtZ, rate);
                break;
            }
            time -= rate;
        } while (time > 0.0f);
    }
}

/** The 3D camera's projection. */
inline gfx::cam::Projection* GetProj() {
    gfx::cam::Viewproj* viewproj = GetViewproj();
    gfx::cam::Projection* proj = viewproj->m_Projection;
    return proj;
}


/** The small modes (camera.cpp). */
void CameraModeDefault(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
void CameraModeDefaultZoom(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
void CameraModeCursor(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
void CameraModeFix(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
void CameraModeStageBack(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
void CameraModeStageBack2(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
void CameraModeAudience(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
void CameraModeAudienceZoom(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
void CameraModeHomingAudience(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
void CameraModeAudienceThrow(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
void CameraModeEntryGood(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
void CameraModeEntryBad(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
void CameraModeWin(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
void CameraModeLose(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);
void CameraModeEscape(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ);

/** Gives the sound its listener: the field's only in a battle, the battle's always. */
// FAKE: x, y, z and the game are read again in the arm of the calls only; the original keeps the values
// it has on the other path.
static inline void SetListener(const math::Vec3& pos, f32 x, f32 y, f32 z, f32 dir) {
    snd::Game* game = snd::g_GogoS;
    wld::fld::Manager* field = wld::fld::g_Manager;
    if (field != nullptr && field->isBattle()) {
        game->snd::Game::SetListener(x, y, z, dir);
        snd::SetPlayerPos(x, y, z);
        x = pos.get_x();
        y = pos.get_y();
        z = pos.get_z();
        game = snd::g_GogoS;
    }
    game->SetSurroundCenter(x, y, z, dir);
}

void BattleCamera::main() {
    unit::BTLUNIT* units[2];
    unit::UNITPARTS* parts[2];
    f32 dX = 0.0f;
    f32 dY = 0.0f;
    f32 dZ = 0.0f;
    f32 dAtX = 0.0f;
    f32 dAtY = 0.0f;
    f32 dAtZ = 0.0f;
    if (m_Mode != 3) {
        m_MoveToCount = 0.0f;
    }
    GetView()->m_Eye = m_Pos * ui::g_DispScale;
    GetView()->m_At = m_At * ui::g_DispScale;
    GetProj()->m_FovyDeg = 25.0f;
    gfx::cam::Projection* proj = GetProj();
    proj->m_FovyRad = nn::util::DegreeToRadian(proj->m_FovyDeg);
    proj->setTypeToPerspective(false);

    m_PrevPos = math::Vec3(GetView()->m_Eye) / ui::g_DispScale;
    m_PrevAt = math::Vec3(GetView()->m_At) / ui::g_DispScale;
    switch (m_Mode) {
    case 0:
        CameraModeDefault(this, this, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 1:
        CameraModeDefaultZoom(this, this, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 2:
        CameraModeCursor(this, this, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 3:
        modeMoveTo(this, units, parts, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 4:
        CameraModeFix(this, this, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 5:
        CameraModeStageBack(this, this, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 6:
        CameraModeStageBack2(this, this, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 7:
        CameraModeAudience(this, this, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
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
    case 13:
        CameraModeAudienceZoom(this, this, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 14:
        CameraModeHomingAudience(this, this, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 15:
        CameraModeAudienceThrow(this, this, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 16:
        modeHomingUnitAudience(this, units, parts, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 17:
        modeEntry(this, units, parts, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 18:
        CameraModeEntryGood(this, this, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 19:
        CameraModeEntryBad(this, this, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 20:
    case 21:
        CameraModeWin(this, this, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 22:
        CameraModeLose(this, this, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    case 23:
        CameraModeEscape(this, this, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
        break;
    default:
        std::strcpy(m_ModeName, "かめら　おかしい");
        break;
    }

    if (GetView()->m_Eye.GetZ() >= ui::g_DispScale * 1000.0f) {
        GetEye().set_z(ui::g_DispScale * 1000.0f);
    }
    if (m_Flags & CAMERA_FLAG_NO_MOVE_X) {
        GetView()->m_Eye.SetX(ui::g_DispScale * m_PrevPos.get_x());
        GetView()->m_At.SetX(ui::g_DispScale * m_PrevAt.get_x());
        dX = 0.0f;
        dAtX = 0.0f;
    }
    if (m_Flags & CAMERA_FLAG_NO_MOVE_Y) {
        GetView()->m_Eye.SetY(ui::g_DispScale * m_PrevPos.get_y());
        GetView()->m_At.SetY(ui::g_DispScale * m_PrevAt.get_y());
        dY = 0.0f;
        dAtY = 0.0f;
    }
    if (m_Flags & CAMERA_FLAG_NO_MOVE_Z) {
        GetEye().set_z(ui::g_DispScale * m_PrevPos.get_z());
        GetAt().set_z(ui::g_DispScale * m_PrevAt.get_z());
        dZ = 0.0f;
        dAtZ = 0.0f;
    }

    m_Pos.set_x(GetView()->m_Eye.GetX() / ui::g_DispScale);
    m_Pos.set_y(GetView()->m_Eye.GetY() / ui::g_DispScale);
    m_Pos.set_z(GetView()->m_Eye.GetZ() / ui::g_DispScale);
    m_At.set_x(GetView()->m_At.GetX() / ui::g_DispScale);
    m_At.set_y(GetView()->m_At.GetY() / ui::g_DispScale);
    m_At.set_z(GetView()->m_At.GetZ() / ui::g_DispScale);
    m_MoveSpeed = math::Vec3(dX, dY, dZ);
    m_AtMoveSpeed = math::Vec3(dAtX, dAtY, dAtZ);

    if (!m_DirectListener) {
        // Only x and y follow the target; mode 3 keeps the last z.
        math::Vec3 target = m_At * ui::g_DispScale;
        m_ListenerPos._v = vcombine_f32(vget_low_f32(target._v), vget_high_f32(m_ListenerPos._v));
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) {
            f32 offset = ui::g_DispScale * -50.0f;
            m_ListenerPos.set_y(m_ListenerPos.get_y() + offset);
            m_ListenerPos.set_z(ui::g_DispScale * 180.0f);
        } else {
            switch (m_Mode) {
            case 3:
                break;
            case 7:
            case 16:
                m_ListenerPos.set_z(m_ListenerPos.get_z() + (ui::g_DispScale * 120.0f - m_ListenerPos.get_z()) / 3.0f);
                break;
            // The same as the default.
            case 0:
            case 1:
            case 2:
            case 4:
            case 5:
            case 6:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
            case 13:
            case 17:
            case 18:
            case 19:
            case 20:
            case 21:
            case 22:
            case 23:
                m_ListenerPos.set_z(0.0f);
                break;
            default:
                m_ListenerPos.set_z(0.0f);
                break;
            }
        }
        math::Vec3 pos = m_ListenerPos;
        f32 listenerDir = math::AngleABf(m_Pos, m_ListenerPos);
        SetListener(m_ListenerPos, pos.get_x(), pos.get_y(), pos.get_z(), listenerDir);
    } else {
        f32 listenerDir = math::AngleABf(m_Pos, m_ListenerPos);
        SetListener(m_DirectListenerPos, m_DirectListenerPos.get_x(), m_DirectListenerPos.get_y(), m_DirectListenerPos.get_z(), listenerDir);
    }

    if (m_Flags & CAMERA_FLAG_SHAKE_W) {
        s32 prevMove = m_MoveSpeedLv;
        s32 prevZoom = m_ZoomSpeedLv;
        s32 step = m_ShakeFrameW - static_cast<s32>(m_ShakeCountW);
        m_MoveSpeedLv = 3;
        m_ZoomSpeedLv = 3;
        s32 type = m_ShakeTypeW;
        f32 frame = static_cast<f32>(m_ShakeFrameW);
        if (step & 4) {
            m_ShakePosX = IntplValue(m_ShakeW0, m_ShakeW1, type, static_cast<s32>((frame * 100.0f - m_ShakeCountW * 100.0f) * 0.25f),
                                     static_cast<s32>(frame * 100.0f * 0.25f), false);
        } else {
            m_ShakePosX = IntplValue(m_ShakeW1, m_ShakeW0, type, static_cast<s32>((frame * 100.0f - m_ShakeCountW * 100.0f) * 0.25f),
                                     static_cast<s32>(frame * 100.0f * 0.25f), false);
        }
        if (m_ShakeCountW > 0.0f) {
            if (step & 2) {
                moveTo(0, 0, GetEye().get_x() / ui::g_DispScale - m_ShakePosX, GetEye().get_y() / ui::g_DispScale, GetEye().get_z() / ui::g_DispScale, GetAt().get_x() / ui::g_DispScale - m_ShakePosX, GetAt().get_y() / ui::g_DispScale, GetAt().get_z() / ui::g_DispScale, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
            } else {
                moveTo(0, 0, m_ShakePosX + GetEye().get_x() / ui::g_DispScale, GetEye().get_y() / ui::g_DispScale, GetEye().get_z() / ui::g_DispScale, m_ShakePosX + GetAt().get_x() / ui::g_DispScale, GetAt().get_y() / ui::g_DispScale, GetAt().get_z() / ui::g_DispScale, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
            }
        } else if (m_ShakeCountW <= 0.0f) {
            m_Flags &= ~CAMERA_FLAG_SHAKE_W;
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
        s32 type = m_ShakeTypeH;
        if (step & 1) {
            m_ShakePosY = IntplValue(m_ShakeH0, m_ShakeH1, type, static_cast<s32>((static_cast<f32>(m_ShakeFrameH) * 100.0f - m_ShakeCountH * 100.0f) * 0.25f),
                                     static_cast<s32>(static_cast<f32>(m_ShakeFrameH) * 100.0f * 0.25f), false);
        } else {
            m_ShakePosY = IntplValue(m_ShakeH1, m_ShakeH0, type, static_cast<s32>((static_cast<f32>(m_ShakeFrameH) * 100.0f - m_ShakeCountH * 100.0f) * 0.25f),
                                     static_cast<s32>(static_cast<f32>(m_ShakeFrameH) * 100.0f * 0.25f), false);
        }
        if (m_ShakeCountH > 0.0f) {
            if (step & 2) {
                moveTo(0, 0, GetEye().get_x() / ui::g_DispScale, GetEye().get_y() / ui::g_DispScale - m_ShakePosY, GetEye().get_z() / ui::g_DispScale, GetAt().get_x() / ui::g_DispScale, GetAt().get_y() / ui::g_DispScale - m_ShakePosY, GetAt().get_z() / ui::g_DispScale, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
            } else {
                moveTo(0, 0, GetEye().get_x() / ui::g_DispScale, m_ShakePosY + GetEye().get_y() / ui::g_DispScale, GetEye().get_z() / ui::g_DispScale, GetAt().get_x() / ui::g_DispScale, m_ShakePosY + GetAt().get_y() / ui::g_DispScale, GetAt().get_z() / ui::g_DispScale, &dX, &dY, &dZ, &dAtX, &dAtY, &dAtZ);
            }
        } else if (m_ShakeCountH <= 0.0f) {
            m_Flags &= ~CAMERA_FLAG_SHAKE_H;
        }
        m_MoveSpeedLv = prevMove;
        m_ZoomSpeedLv = prevZoom;
        m_ShakeCountH -= pouch::g_PouchData->fieldTimeStep;
    }

    f32 rad = nn::util::DegreeToRadian(m_ViewR);
    f32 s = std::sin(rad);
    f32 c = std::cos(rad);
    GetView()->m_Up = math::Vec3(nn::util::neon::VectorSetLanes(c * 0.0f - s, s * 0.0f + c, 0.0f));
    GetView()->calcLookAt(false);
    m_ViewAngle = AngleABf(GetEye().get_x(), GetEye().get_z(), GetAt().get_x(), GetAt().get_z());
}

}  // namespace btl
}  // namespace wld

namespace wld {
namespace btl {

namespace {

/**
 * The forward level of a position: 40-unit bands from x = -800, 0 to 48, turned round for a
 * negative `dir` (GameCube TTYD's BtlCompForwardLv).
 */
inline s32 CompForwardLv(s32 dir, f32 x) {
    s32 lv = 0;
    if (x > -800.0f) {
        lv = static_cast<s32>((x + 800.0f) / 40.0f);
        if (lv > 47) {
            lv = 48;
        }
    }
    return dir >= 0 ? lv : 48 - lv;
}

}  // namespace

/** The part `id` of `unit`; its first part when it has only one or `id` is negative. */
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

/** Takes target `idx` out of the list and steps both counts back. */
static void RemoveTargetAt(WeaponTargetWork* work, s32& count, s32& idx) {
    for (s32 k = idx; k < count - 1; k++) {
        work->m_Targets[k] = work->m_Targets[k + 1];
    }
    count--;
    idx--;
}

/**
 * Whether a part cannot be a target of a weapon with target flag 0x100000: only a part with attribute bits 0, 1 or
 * (with flag 0x400000) 3 can.
 */
static inline bool IsUntargetable(const unit::UNITPARTS* parts, u32 flags) {
    u32 kind = parts->m_Attribute & (unit::PARTSATTR_Body | unit::PARTSATTR_SecondBody |
                                     unit::PARTSATTR_SOUND_SOURCE);
    return (parts->m_Attribute & unit::PARTSATTR_BodyScopeOff) || kind == 0 ||
        (!(flags & data::WEAPON_TARGET_FLAG_SOUND_SOURCE) && kind == unit::PARTSATTR_SOUND_SOURCE);
}

/** Whether a part whose attribute bits under `mask` are just 2 gives way to a targetable part (PARTSATTR bit 0) of its unit. */
static inline bool IsHiddenPart(WeaponTargetWork* work, s32 count, const WeaponTarget* self, unit::BTLUNIT* unit,
                                const unit::UNITPARTS* parts, u32 mask) {
    if ((parts->m_Attribute & mask) != unit::PARTSATTR_SecondBody) {
        return false;
    }
    for (s32 j = 0; j < count; j++) {
        const WeaponTarget* other = &work->m_Targets[j];
        if (other != self && self->m_UnitId == other->m_UnitId) {
            if (FindPartsById(unit, other->m_PartsId)->m_Attribute & unit::PARTSATTR_Body) {
                return true;
            }
        }
    }
    return false;
}

/** Whether `unit` is the confused attacker itself. */
static inline bool IsConfusedSelf(const unit::BTLUNIT* attacker, const unit::BTLUNIT* unit) {
    return (attacker->m_Token & unit::UNITTOKEN_CONFUSE_ACT) && attacker == unit;
}

/** Drops target `idx` (`self`) when another target of the same depth class is nearer (by the weapon's side). */
static inline void RemoveIfHidden(WeaponTargetWork* work, s32& count, s32& idx, const WeaponTarget* self) {
    for (s32 j = 0; j < count; j++) {
        const WeaponTarget* other = &work->m_Targets[j];
        if (other == self || self->m_InFront != other->m_InFront) {
            continue;
        }
        f32 a = self->m_AimPosition[0];
        f32 b = other->m_AimPosition[0];
        if (work->m_Dir < 0) {
            a = -a;
            b = -b;
        }
        if (a > b) {
            u32 id = other->m_UnitId;
            s32 partsId = other->m_PartsId;
            unit::BTLUNIT* unit = g_BattleWork->m_Units[id];
            if (FindPartsById(unit, partsId)->m_Attribute & unit::PARTSATTR_HighPosition) {
                continue;
            }
            unit::BTLUNIT* attacker = g_BattleWork->m_Units[static_cast<u32>(work->m_AttackUnitId)];
            unit::BTLUNIT* target = id < UNIT_MAX ? unit : nullptr;
            if (IsConfusedSelf(attacker, target)) {
                continue;
            }
            RemoveTargetAt(work, count, idx);
            break;
        }
    }
}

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
        s32 groups = unit->m_FixData->m_Group;
        for (s32 n = 0; n < groups; n++, parts = parts->m_Next) {
            // FAKE: an empty asm, one more instruction on the loop's trace, so that
            // AArch64StorePairSuppress leaves the position and aim stores unpaired.
            FAKE_BARRIER();
            if (parts->m_Attribute & unit::PARTSATTR_NoSelect) {
                continue;
            }
            f32 x, y, z;
            if (parts->m_Attribute & unit::PARTSATTR_Independence) {
                x = parts->m_Position.get_x();
                y = parts->m_Position.get_y();
                z = parts->m_Position.get_z();
            } else {
                unit::BTLUNIT* owner = parts->m_Unit;
                x = owner->m_Position.get_x();
                y = owner->m_Position.get_y();
                z = owner->m_Position.get_z();
                f32 ox = parts->m_OffsetPos.get_x();
                f32 oy = parts->m_OffsetPos.get_y();
                f32 oz = parts->m_OffsetPos.get_z();
                x += ox * static_cast<f32>(owner->m_FaceDirection);
                y += oy;
                z += oz;
            }
            if (!(unit->m_Attribute & unit::UNITATTR_Ceil)) {
                y = y + parts->m_OffsetPos.get_y() * unit->m_StatusMg;
            }
            f32 scale = unit->m_StatusMg;
            math::Vec3 hitOff = parts->m_HitCursorBaseOffset + parts->m_HitCursorOffset;
            s32 face = parts->m_FaceDirection;
            const auto* data = parts->m_Data;
            target->m_UnitId = i;
            target->m_PartsId = data->m_Id;
            target->m_OffsetX = 0;
            target->m_Reserved = -1;
            f32 px = x + scale * hitOff.get_x() * static_cast<f32>(face);
            f32 py = y + scale * hitOff.get_y();
            f32 pz = z + scale * hitOff.get_z();
            target->m_Position[0] = px;
            target->m_Position[1] = py;
            target->m_Position[2] = pz;
            if ((unit->m_Attribute & unit::UNITATTR_MapObj) &&
                !(parts->m_Attribute & unit::PARTSATTR_MapObjScopeOff)) {
                target->m_OffsetX = work->m_Dir * 300;
            }
            target->m_OffsetX += parts->m_HitSortOffset * face;
            target->m_AimPosition[2] = z + 5.0f;
            target->m_AimPosition[1] = y;
            f32 aimX = x + static_cast<f32>(target->m_OffsetX);
            target->m_AimPosition[0] = aimX;
            target->m_ForwardLv = CompForwardLv(work->m_Dir, aimX);
            target->m_InFront = !(target->m_AimPosition[2] < -30.0f);
            target++;
            count++;
        }
    }
    work->m_Current = 0;
    work->m_TargetCount = count;

    for (s32 i = 0; i < count; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[static_cast<u32>(work->m_Targets[i].m_UnitId)];
        unit::UNITPARTS* parts = FindPartsById(unit, work->m_Targets[i].m_PartsId);
        u32 tflags = work->m_TargetFlags;
        if ((tflags & data::WEAPON_TARGET_FLAG_NONE) ||
            ((tflags & data::WEAPON_TARGET_FLAG_ONLY_MARIO) && unit->m_KindId != UNITKIND_MARIO) ||
            ((tflags & data::WEAPON_TARGET_FLAG_ONLY_MAPOBJ) && unit->m_KindId != UNITKIND_MAPOBJ) ||
            ((tflags & data::WEAPON_TARGET_FLAG_NO_MARIO) && (unit->m_KindId & ~1) == UNITKIND_MARIO) ||
            ((tflags & data::WEAPON_TARGET_FLAG_NO_PARTY) && unit->m_KindId == UNITKIND_PARTY) ||
            ((tflags & data::WEAPON_TARGET_FLAG_NO_ENEMY) && unit->m_KindId == UNITKIND_ENEMY) ||
            ((tflags & data::WEAPON_TARGET_FLAG_NO_NPC) && unit->m_KindId == UNITKIND_NPC) ||
            ((tflags & data::WEAPON_TARGET_FLAG_NO_MAPOBJ) && unit->m_KindId == UNITKIND_MAPOBJ) ||
            ((tflags & data::WEAPON_TARGET_FLAG_NO_SELF) && work->m_AttackUnitId == unit->m_Id) ||
            ((tflags & data::WEAPON_TARGET_FLAG_SIDE_OWN) && work->m_TargetBelong == unit->m_Belong) ||
            ((tflags & data::WEAPON_TARGET_FLAG_SIDE_OTHER) && work->m_TargetBelong != unit->m_Belong &&
             unit->m_Belong != unit::BTL_BELONG_NEUTRAL) ||
            ((tflags & data::WEAPON_TARGET_FLAG_NO_SAME_KIND) && work->m_AttackUnitId != unit->m_Id &&
             g_BattleWork->m_Units[static_cast<u32>(work->m_AttackUnitId)]->m_Kind == unit->m_Kind) ||
            ((tflags & data::WEAPON_TARGET_FLAG_ONLY_SELF) && work->m_AttackUnitId != unit->m_Id) ||
            ((tflags & data::WEAPON_TARGET_FLAG_ONLY_BODY) &&
             IsUntargetable(parts, tflags)) ||
            ((tflags & data::WEAPON_TARGET_FLAG_ONLY_BODIES) &&
             (!(parts->m_Attribute & (unit::PARTSATTR_Body | unit::PARTSATTR_SecondBody |
                                      unit::PARTSATTR_BombDamageBody)) ||
              (parts->m_Attribute & (unit::PARTSATTR_AntiBombDamageBody | unit::PARTSATTR_BodyScopeOff))))) {
            RemoveTargetAt(work, count, i);
        }
    }

    for (s32 i = 0; i < count; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[static_cast<u32>(work->m_Targets[i].m_UnitId)];
        unit::UNITPARTS* parts = FindPartsById(unit, work->m_Targets[i].m_PartsId);
        u32 aflags = work->m_AttackFlags;
        if (((aflags & data::WEAPON_ATTACK_FLAG_TATTLE) && ((parts->m_Attribute & unit::PARTSATTR_ResearchScopeOff) ||
                                ::ui::hud::GetMonosiriData(unit->m_FixData->m_BasicParam) == nullptr ||
                                ::ui::hud::GetMonosiriData(unit->m_FixData->m_BasicParam)->tattle == nullptr)) ||
            ((work->m_AttackFlags & data::WEAPON_ATTACK_FLAG_NO_FLY_2) && (unit->m_Attribute & unit::UNITATTR_Fly)) ||
            ((work->m_AttackFlags & data::WEAPON_ATTACK_FLAG_NO_CEIL) && (unit->m_Attribute & unit::UNITATTR_Ceil)) ||
            ((work->m_AttackFlags & data::WEAPON_ATTACK_FLAG_NO_FLY) && (unit->m_Attribute & unit::UNITATTR_Fly)) ||
            ((work->m_AttackFlags & data::WEAPON_ATTACK_FLAG_NO_GROUND) &&
             !(unit->m_Attribute & (unit::UNITATTR_Ceil | unit::UNITATTR_Fly)) &&
             !(parts->m_Attribute & unit::PARTSATTR_HighPosition)) ||
            ((work->m_AttackFlags & data::WEAPON_ATTACK_FLAG_JUMP) &&
             (parts->m_Attribute & unit::PARTSATTR_BootsScopeOff)) ||
            ((work->m_AttackFlags & data::WEAPON_ATTACK_FLAG_HAMMER) &&
             (parts->m_Attribute & unit::PARTSATTR_HammerScopeOff) &&
             (!(work->m_AttackFlags & data::WEAPON_ATTACK_FLAG_HAMMER_SELF) || work->m_AttackUnitId != unit->m_Id)) ||
            ((work->m_AttackFlags & data::WEAPON_ATTACK_FLAG_ONLY_FRONT) &&
             (unit->m_Attribute & unit::UNITATTR_Corpse)) ||
            ((work->m_AttackFlags & data::WEAPON_ATTACK_FLAG_NO_HIGH) &&
             (parts->m_Attribute & unit::PARTSATTR_HighPosition)) ||
            ((work->m_AttackFlags & data::WEAPON_ATTACK_FLAG_ONLY_HIGH) &&
             !(parts->m_Attribute & unit::PARTSATTR_HighPosition)) ||
            ((work->m_AttackFlags & 0x10000) && (parts->m_Attribute & 0x20)) ||
            ((work->m_AttackFlags & data::WEAPON_ATTACK_FLAG_NO_KOURA_GUARD) &&
             (unit->m_Attribute & unit::UNITATTR_KouraGuard)) ||
            ((work->m_AttackFlags & data::WEAPON_ATTACK_FLAG_ONLY_SHADOW) &&
             (parts->m_Attribute & unit::PARTSATTR_ShadowOff))) {
            RemoveTargetAt(work, count, i);
        }
    }

    if (work->m_TargetFlags & data::WEAPON_TARGET_FLAG_ONLY_BODY) {
        for (s32 i = 0; i < count; i++) {
            unit::BTLUNIT* unit = g_BattleWork->m_Units[static_cast<u32>(work->m_Targets[i].m_UnitId)];
            unit::UNITPARTS* parts = FindPartsById(unit, work->m_Targets[i].m_PartsId);
            if (work->m_TargetFlags & data::WEAPON_TARGET_FLAG_SOUND_SOURCE) {
                if (!IsHiddenPart(work, count, &work->m_Targets[i], unit, parts, 0xa)) {
                    continue;
                }
            } else {
                if (!IsHiddenPart(work, count, &work->m_Targets[i], unit, parts, 0x2)) {
                    continue;
                }
            }
            RemoveTargetAt(work, count, i);
        }
    }

    // FAKE: the count is copied into a local declared after the index: the order of the loop's phis, and
    // so its registers, follows the declarations.
    s32 index = 0;
    s32 rest = count;
    for (; index < rest; index++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[static_cast<u32>(work->m_Targets[index].m_UnitId)];
        unit::UNITPARTS* parts = FindPartsById(unit, work->m_Targets[index].m_PartsId);
        (void)parts;
        if (!(work->m_AttackFlags & data::WEAPON_ATTACK_FLAG_ONLY_FRONT)) {
            continue;
        }
        // A part is dropped for a nearer one (by the weapon's side) of the same depth class,
        // unless that one is a confused attacker itself.
        RemoveIfHidden(work, rest, index, &work->m_Targets[index]);
    }
    count = rest;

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

// FAKE: GetUnitFp, GetUnitMaxFp: BTLUNIT::getFp and getMaxFp without the null path that btlunit.cpp's
// copies keep; weak, so that they are inlined at the link only, as the getters are in main.
/** The FP `unit` pays with (a partner uses Mario's). */
__attribute__((weak)) s32 GetUnitFp(unit::BTLUNIT* unit) {
    unit::BTLUNIT* owner = unit->m_KindId == UNITKIND_PARTY ? g_BattleWork->getMario() : unit;
    return owner->m_Fp;
}
/** The most FP of the same. */
__attribute__((weak)) s32 GetUnitMaxFp(unit::BTLUNIT* unit) {
    unit::BTLUNIT* owner = unit->m_KindId == UNITKIND_PARTY ? g_BattleWork->getMario() : unit;
    return owner->m_MaxFp;
}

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
    weights[work->m_Order[0]] += 10;
    for (s64 i = 0; i < work->m_TargetCount; i++) {
        s32 rank = static_cast<s32>(i);
        s32 index = work->m_Order[i];
        unit::BTLUNIT* unit = g_BattleWork->getUnit(work->m_Targets[index].m_UnitId);
        weights[index] += 100;
        if ((flags & data::WEAPON_CHOICE_FLAG_MARIO) && unit->m_KindId == UNITKIND_MARIO) {
            weights[index] = weights[index] * 1.5f;
        }
        if ((flags & data::WEAPON_CHOICE_FLAG_PARTY) && unit->m_KindId == UNITKIND_PARTY) {
            weights[index] = weights[index] * 1.5f;
        }
        if (flags & data::WEAPON_CHOICE_FLAG_FRONT) {
            weights[index] = weights[index] * ((work->m_TargetCount - rank) * 0.4f + 0.1f);
        }
        if (flags & data::WEAPON_CHOICE_FLAG_BACK) {
            weights[index] = weights[index] * (rank * 0.4f + 0.5f);
        }
        if ((flags & data::WEAPON_CHOICE_FLAG_SIDE_OWN) && attacker->m_Belong == unit->m_Belong) {
            weights[index] = weights[index] * 1.5f;
        }
        if ((flags & data::WEAPON_CHOICE_FLAG_SIDE_OTHER) && attacker->m_Belong != unit->m_Belong &&
            unit->m_Belong != unit::BTL_BELONG_NEUTRAL) {
            weights[index] = weights[index] * 1.5f;
        }
        if (flags & data::WEAPON_CHOICE_FLAG_LOW_HP_RATE) {
            weights[index] = (2.0f - static_cast<f32>(unit->m_Hp) / static_cast<f32>(unit->m_MaxHp)) * weights[index];
        }
        if (flags & data::WEAPON_CHOICE_FLAG_HIGH_HP_RATE) {
            weights[index] = (static_cast<f32>(unit->m_Hp) / static_cast<f32>(unit->m_MaxHp) + 1.0f) * weights[index];
        }
        if (flags & data::WEAPON_CHOICE_FLAG_LOW_HP) {
            f32 factor = static_cast<f32>(unit->m_Hp) * -0.05f + 1.5f;
            if (factor < 0.0f) {
                factor = 0.0f;
            }
            weights[index] = factor * weights[index];
        }
        if (flags & data::WEAPON_CHOICE_FLAG_HIGH_HP) {
            weights[index] = (static_cast<f32>(unit->m_Hp) * 0.05f + 1.0f) * weights[index];
        }
        if ((flags & data::WEAPON_CHOICE_FLAG_PINCH) && unit->m_Hp <= unit->m_UnitData->m_PinchHp) {
            weights[index] = weights[index] * 1.5f;
        }

        if (data::WEAPON* weapon = work->m_Weapon) {
            if (unit->m_Attribute & unit::UNITATTR_Corpse) {
                weights[index] = 1;
            }
            // Whether the item would do nothing for the unit.
            bool useless = false;
            const char* item = weapon->m_ItemId;
            if (std::strcmp(item, "ITEM_USE_DEKADEKA_DRINK") == 0) {
                useless = !unit->canAct() || unit->checkStatus(STATUS_BIG);
            } else if (std::strcmp(item, "ITEM_USE_MINIMINI_KUN") == 0) {
                useless = unit->checkStatus(STATUS_SMALL);
            } else if (std::strcmp(item, "ITEM_USE_FUNYAFUNYA_KUN") == 0) {
                useless = unit->checkStatus(STATUS_SOFT);
            } else if (std::strcmp(item, "ITEM_USE_KATIKATI_KOURA") == 0) {
                useless = unit->checkStatus(STATUS_HARD);
            } else if (std::strcmp(item, "ITEM_USE_TERESANO_FUKU") == 0) {
                useless = unit->checkStatus(STATUS_TRANS);
            } else if (std::strcmp(item, "ITEM_USE_BIRIBIRI_KINOKO") == 0) {
                useless = unit->checkStatus(STATUS_BIRIBIRI);
            } else if (std::strcmp(item, "ITEM_USE_TEKI_YOKEERU") == 0) {
                useless = unit->checkStatus(STATUS_DODGE);
            } else if (std::strcmp(item, "ITEM_USE_MADOWASENO_KONA") == 0) {
                useless = unit->checkStatus(STATUS_CONFUSION);
            } else if (std::strcmp(item, "ITEM_USE_SUKKIRI_DRINK") == 0) {
                useless = !unit->checkStatus(STATUS_SLEEP) && !unit->checkStatus(STATUS_STAN) &&
                          !unit->checkStatus(STATUS_GURUGURU) && !unit->checkStatus(STATUS_POISON) &&
                          !unit->checkStatus(STATUS_CONFUSION) && !unit->checkStatus(STATUS_FIRE) &&
                          !unit->checkStatus(STATUS_FREEZE) && !unit->checkStatus(STATUS_SMALL) &&
                          !unit->checkStatus(STATUS_SOFT) && !unit->checkStatus(STATUS_SLOW);
            } else if (std::strcmp(item, "ITEM_NULL") != 0 && fld::data::GetItemData(item)->fpGain != 0) {
                if (GetUnitFp(unit) < GetUnitMaxFp(unit)) {
                    weights[index] = weights[index] * ((GetUnitMaxFp(unit) - GetUnitFp(unit)) * 0.1f + 1.0f);
                } else {
                    useless = fld::data::GetItemData(work->m_Weapon->m_ItemId)->hpGain == 0 &&
                              fld::data::GetItemData(work->m_Weapon->m_ItemId)->spGain == 0;
                }
            }
            if (useless) {
                weights[index] = 1;
            }
        }
    }

    if ((flags & data::WEAPON_CHOICE_FLAG_RANDOM) == 0) {
        s32 bestIdx = 0;
        s32 bestWeight = 0;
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
        s32 r = Irand(sum);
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
