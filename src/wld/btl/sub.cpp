// The battle's helpers (no RTTI): the key record (BtlPad), the display's frame, the move and
// interpolation maths, the unit id lookup, the splines, the camera, the audience members' status
// events and the target sampling. They follow GameCube TTYD's battle_pad.c, battle_disp.c,
// battle_sub.c, battle_camera.c and battle_detect.c (0x7100450200-0x7100457428).

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "as/context.h"
#include "gfx/cam/viewproj.h"
#include "math/angle.h"
#include "nn/mem/mem_StandardAllocator.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/game.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/target.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"
#include "wld/manager.h"
#include "wld/res/res.h"
#include "wld/gfx_obj.h"
#include "wld/btl/effect.h"

namespace wld {
namespace btl {

namespace {

// The direction keys the sticks add to the system's buttons (BTLPAD_STICK_*, BTLPAD_SUBSTICK_*).
const u32 BTLPAD_STICK_BITS = 0xffff0000;
// The BattleWork::m_BattleFlags bit that shuts the keys out (it has no BATTLEFLAG_* name).
const u32 BATTLEFLAG_PAD_DISABLE = 0x2000000;

// Moves each history of `pad` on by one entry; the newest entry stays where it is.
inline void ShiftHistory(BtlPad* pad) {
    std::memmove(&pad->m_Trigger[1], &pad->m_Trigger[0], sizeof(pad->m_Trigger) - sizeof(u32));
    for (s32 i = BTL_PAD_HISTORY - 1; i > 0; i--) {
        pad->m_Repeat[i] = pad->m_Repeat[i - 1];
        pad->m_Hold[i] = pad->m_Hold[i - 1];
    }
}

}  // namespace

// 0x7100450200
void BtlPad::update(s32 chan) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    m_Data[1] = m_Data[0];
    m_FrameTime += pouch->fieldTimeStep;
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
    u32 now = buttons;
    if (m_Data[0].stickY >= threshold) {
        now |= BTLPAD_STICK_UP;
    }
    if (m_Data[0].stickY <= -threshold) {
        now |= BTLPAD_STICK_DOWN;
    }
    if (m_Data[0].stickX <= -threshold) {
        now |= BTLPAD_STICK_LEFT;
    }
    if (m_Data[0].stickX >= threshold) {
        now |= BTLPAD_STICK_RIGHT;
    }
    if (m_Data[0].substickY >= threshold) {
        now |= BTLPAD_SUBSTICK_UP;
    }
    if (m_Data[0].substickY <= -threshold) {
        now |= BTLPAD_SUBSTICK_DOWN;
    }
    if (m_Data[0].substickX <= -threshold) {
        now |= BTLPAD_SUBSTICK_LEFT;
    }
    if (m_Data[0].substickX >= threshold) {
        now |= BTLPAD_SUBSTICK_RIGHT;
    }
    m_Hold[0] = now;

    // The battle can shut the keys out.
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_PAD_DISABLE) {
        up = 0;
        buttons = 0;
        m_Hold[0] = 0;
        repeat = 0;
        trigger = 0;
        m_Repeat[0] = 0;
        now = 0;
        m_Up[0] = 0;
        m_Data[0] = Data();
    }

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
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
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
    for (s32 i = 0; i < AUDIENCE_MAX + AUDIENCE_GUEST_MAX; i++, member++) {
        if ((member->m_Flags & 5) == 5 && member->m_Timer > 0.0f) {
            member->m_Timer -= pouch::g_PouchData->fieldTimeStep;
        }
    }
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
void MovePos(f32 distance, f32 angle, f32* x, f32* z) {
    f32 s;
    f32 c;
    nn::util::SinCosEst(&s, &c, angle * 6.2831855f / 360.0f);
    *x = s * distance + *x;
    *z = *z - c * distance;
}

// 0x7100450c50
void MovePos(f32 distance, f32 angle, math::Vec3& pos) {
    f32 s;
    f32 c;
    nn::util::SinCosEst(&s, &c, angle * 6.2831855f / 360.0f);
    pos.set_z(pos.get_z() - c * distance);
    pos.set_x(s * distance + pos.get_x());
}

// 0x7100450de0
f32 IntplSub(s32 mode, f32 start, f32 end, s32 cur, s32 steps) {
    if (steps == 0 || steps - cur <= 0) {
        return end;
    }
    s32 rest = steps - cur;
    f32 diff = end - start;
    f32 c;
    switch (mode) {
    case 0:
        return start + (diff * cur) / steps;
    case 1:
        return start + (diff * (cur * cur)) / (steps * steps);
    case 2:
        return start + (diff * (cur * cur * cur)) / (steps * steps * steps);
    case 3:
        return start + (diff * (cur * cur * cur * cur)) / (steps * steps * steps * steps);
    case 4:
        return (diff + start) - (diff * (rest * rest)) / (steps * steps);
    case 5:
        return (diff + start) - (diff * (rest * rest * rest)) / (steps * steps * steps);
    case 6:
        return (diff + start) - (diff * (rest * rest * rest * rest)) / (steps * steps * steps * steps);
    case 7:
        c = nn::util::CosEst(cur / (steps * 3.141592f * 4.0f));
        return end - (diff * c * rest * rest) / (static_cast<f32>(steps) * steps);
    case 8:
        c = nn::util::CosEst((cur * cur) / ((steps * 3.141592f * 4.0f) / 15.0f));
        return end - (diff * c * rest * rest) / (static_cast<f32>(steps) * steps);
    case 10:
        c = nn::util::CosEst((cur * cur) / ((steps * 3.141592f * 4.0f) / 40.0f));
        c = (c * rest * rest) / (static_cast<f32>(steps) * steps);
        if (c < 0.0f) {
            c = -c;
        }
        return end - diff * c;
    case 11:
        c = nn::util::CosEst((cur * 3.141592f) / steps);
        return start + diff * (1.0f - c) * 0.5f;
    case 12:
        // TODO: an ease-in-out from both the cosine and the sine of cur * pi / steps; the second
        // term is not worked out.
        c = nn::util::CosEst((cur * 3.141592f) / steps);
        return start + diff * (1.0f - c) * 0.5f;
    case 13:
        c = nn::util::SinEst((cur * 1.570796f) / steps);
        return start + diff * c;
    case 14:
        c = nn::util::CosEst((cur * 1.570796f) / steps);
        return start + diff * (1.0f - c);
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
    if (n < 2) {
        table[0] = math::Vec3(0.0f, 0.0f, 0.0f);
        table[n - 1] = math::Vec3(0.0f, 0.0f, 0.0f);
    } else {
        f32 length = 0.0f;
        for (s32 i = 1; i < n; i++) {
            math::Vec3 delta = points[i] - points[i - 1];
            length += std::sqrt(delta.get_x() * delta.get_x() + delta.get_y() * delta.get_y() +
                                delta.get_z() * delta.get_z());
            times[i] = length;
        }
        for (s32 i = 1; i < n; i++) {
            times[i] = times[i] / times[n - 1];
        }
        table[0] = math::Vec3(0.0f, 0.0f, 0.0f);
        table[n - 1] = math::Vec3(0.0f, 0.0f, 0.0f);

        // The tridiagonal system of a natural spline, solved forwards then back.
        for (s32 i = 0; i < n - 1; i++) {
            h[i] = times[i + 1] - times[i];
        }
        for (s32 i = 1; i < n - 1; i++) {
            math::Vec3 a = (points[i + 1] - points[i]) / h[i];
            math::Vec3 b = (points[i] - points[i - 1]) / h[i - 1];
            table[i] = a - b;
            d[i] = math::Vec3(2.0f * (times[i + 1] - times[i - 1]), 0.0f, 0.0f);
        }
        for (s32 i = 1; i < n - 2; i++) {
            f32 t = h[i] / d[i].get_x();
            table[i + 1] = table[i + 1] - table[i] * t;
            d[i + 1].set_x(d[i + 1].get_x() - h[i] * t);
        }
        table[n - 2] = table[n - 2] / d[n - 2].get_x();
        for (s32 i = n - 3; i > 0; i--) {
            table[i] = (table[i] - table[i + 1] * h[i]) / d[i].get_x();
        }
    }
    g_BattleAllocator.Free(h);
    g_BattleAllocator.Free(d);
}

// 0x7100451ea0
void SplineGetValue(math::Vec3* out, f32 t, s32 n, math::Vec3* points, f32* times, math::Vec3* table) {
    if (n == 2) {
        *out = points[0] + (points[1] - points[0]) * t;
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
    math::Vec3 a = table[i];
    math::Vec3 b = table[i + 1];
    *out = points[i] + ((points[i + 1] - points[i]) / h - (b + a + a) * h + (a * 3.0f + (b - a) * dt / h) * dt) * dt;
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
    std::string signal(name);
    s32 turn;
    s32 strength;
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
        signal.append(unit->m_SoundSignalAddName.c_str());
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
    if (m_PriLimit < 1) {
        flags &= ~(CAMERA_FLAG_NO_MOVE_X | CAMERA_FLAG_NO_MOVE_Y | CAMERA_FLAG_NO_MOVE_Z | CAMERA_FLAG_POS_OFFSET);
    }
    m_Flags = flags & ~CAMERA_FLAG_POS_OFFSET;
    m_ModeStep = 0;
}

// 0x71004572d0
void GetFirstAttackUnit(unit::BTLUNIT** attacker, unit::BTLUNIT** target) {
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
    s32 firstAttack = work->m_FieldBattleInfo->m_FirstAttack;
    if (firstAttack >= 1 && firstAttack <= 6) {
        // Mario struck first.
        first = work->getMario();
    } else if (firstAttack == 7 || firstAttack == 8) {
        // The partner struck first.
        work->getMario();
        first = work->getParty();
    } else {
        // The monster struck first, at Mario.
        second = work->getMario();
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
    math::Vec3 world = member->m_DispPosition * ui::g_DispScale;
    math::Vec3 screen(0.0f, 0.0f, 0.0f);
    f32 x = 0.0f;
    f32 y = 0.0f;
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        x = screen.get_x() * 1920.0f * 0.5f;
        y = screen.get_y() * 1080.0f * 0.5f;
    }
    // A margin keeps a member at the edge from blinking in and out.
    bool outside = x < -1010.0f || x > 1010.0f || y < -690.0f;
    bool inside = x >= -980.0f && x <= 980.0f && y >= -640.0f;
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
    if (member->m_Status >= AUDIENCE_STATUS_NUM) {
        return;
    }
    // The side of the camera the member faces decides the pose's direction.
    gfx::cam::View* view = g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->m_View;
    math::Vec3 dir = math::Vec3(view->m_At) - math::Vec3(view->m_Eye);
    f32 facing = dir.get_x() * member->m_Front.get_x() + dir.get_y() * member->m_Front.get_y() +
                 dir.get_z() * member->m_Front.get_z();
    bool back = facing < 0.0f;
    bool myFrame = ((m_FrameCount ^ no) & 7) == 0;
    switch (member->m_Status) {
    case 0:
        // Waiting: the member's wait event starts on its frame.
        if (member->m_Seq == 0) {
            if (!myFrame) {
                break;
            }
            runMemberEvent(no, back, "audience_wait", "btl_audience_kinopio_wait");
            member->m_OutOfScreen = false;
            member->m_Seq++;
        } else if (member->m_Seq != 1) {
            break;
        }
        checkMemberOutOfScreen(no);
        break;
    // TODO: statuses 1-27 (0x7100454d90 to the end) start the other "audience_*" events
    // ("audience_wait" with "btl_audience_kinopio_wait_hurimuki", "_kubi_katamuke",
    // "_wait_jump"; "audience_joy" with "_joy_raise_arm", "_joy_jump"; "audience_sing",
    // "audience_eat", "audience_shell", "audience_damage", "audience_in_out" with the enter and
    // escape events, "audience_trans", "audience_event", "audience_small_jump") the same way, the
    // booing ones with a fading sound (snd::Fade), and run checkMemberOutOfScreen after.
    default:
        break;
    }
}

}  // namespace btl
}  // namespace wld

namespace wld {
namespace btl {

namespace unit {
// Creates a unit model of `model` with the animation group `anime` under `manager`
// (0x710079c440; not decompiled yet, named here).
ModelHandle CreateModel(f32 frame, ModelManager* manager, const char* model, const char* anime);
}  // namespace unit

namespace effect {
// Creates the effect `name` of group `group` under `manager` at `pos`, turned by `rot`
// (0x71007ad14c), and fixes `effect` to the locator `locator` of `model` (0x71007ac74c); not
// decompiled yet, named here.
EffectHandle CreateEffect(f32 rate, EffectManager* manager, const char* name, const char* group,
                          const math::Vec3& pos, const math::Vec3& rot);
void AttachToLocator(Effect* effect, unit::Model* model, const char* locator, bool follow, s32 arg);
}  // namespace effect

namespace sac {

// The models of the crystal stars (0x7100ece690) and the effects that sparkle around each
// (0x7100d27a48).
extern __attribute__((visibility("hidden"))) const char* g_StarModelNames[];
extern __attribute__((visibility("hidden"))) const char* const g_StarEffectNames[];

// 0x7100452290
unit::ModelHandle CreateStarModel(f32 x, f32 y, f32 z, f32 scale, s32 star, bool noEffect) {
    const char* name = g_StarModelNames[star];
    unit::ModelHandle handle = unit::CreateModel(0.0f, g_BattleWork->m_ModelManager, name, name);
    unit::Model* model = handle.get();
    model->m_Position = math::Vec3(x, y, z);
    model->m_ModelScale = math::Vec3(0.75f, 0.75f, 0.75f);
    model->m_Scale = math::Vec3(scale, scale, scale);
    if (noEffect) {
        return handle;
    }

    // The sparkles rising from the star, and the star's own around it, follow its locator.
    math::Vec3 pos(0.0f, -1000.0f, 0.0f);
    math::Vec3 rot(0.0f, 0.0f, 0.0f);
    effect::EffectHandle rise = effect::CreateEffect(1.0f, g_BattleWork->m_EffectManager,
                                                     "Eff_CMN_GEN_Starstone_Kirakira_Rise",
                                                     "Eff_CMN_GEN_Starstone_Kirakira_Rise", pos, rot);
    effect::AttachToLocator(rise.get(), handle.get(), "Lct_Eff", true, 0);
    rise.get()->m_LifeTime = 60.0f;
    rise.get()->m_Scale = math::Vec3(scale, scale, scale);

    effect::EffectHandle sparkle = effect::CreateEffect(1.0f, g_BattleWork->m_EffectManager, name,
                                                        g_StarEffectNames[star], pos, rot);
    effect::AttachToLocator(sparkle.get(), handle.get(), "Lct_Eff", true, 0);
    sparkle.get()->m_Scale = math::Vec3(scale, scale, scale);
    // The model keeps its sparkles.
    unit::Model* starModel = handle.get();
    starModel->m_StarEffectIndex = sparkle.m_Index;
    starModel->m_StarEffectSerial = sparkle.m_Serial;
    starModel->m_StarEffectTable = sparkle.m_Type;
    starModel->m_StarEffect = sparkle.get();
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
    if (m_MoveSpeedLv > 9) {
        m_MoveSpeedLv = 1;
    }
    if (m_ZoomSpeedLv > 9) {
        m_ZoomSpeedLv = 1;
    }
    if (applyOffsets != 0) {
        // On the audience's area the camera keeps both of the player's units in view.
        if (work->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) {
            unit::BTLUNIT* party = work->getParty();
            f32 marioZ = mario->m_HomePosition.get_z();
            f32 partyZ = party->m_HomePosition.get_z();
            f32 back = marioZ < partyZ ? partyZ : marioZ;
            f32 front = marioZ < partyZ ? marioZ : partyZ;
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
        if (half <= 0.0f) {
            half = 0.0f;
        }
        x = std::fmax(-100.0f - half, std::fmin(x, 100.0f + half));
        atX = std::fmax(-100.0f - half, std::fmin(atX, 100.0f + half));
    }

    // The steps run once for each frame of the field clock, the last one for what is left.
    f32 time = pouch::g_PouchData->fieldTimeStep;
    if (time <= 0.0f) {
        return;
    }
    do {
        f32 rate = std::fmin(time, 1.0f);
        gfx::cam::View* view = GetView();
        f32 divisor;
        if (GetMoveDivisor(m_MoveSpeedLv, &divisor)) {
            *dX = (x - view->m_Eye.GetX() / ui::g_DispScale) / divisor;
            *dY = (y - view->m_Eye.GetY() / ui::g_DispScale) / divisor;
            *dAtX = (atX - view->m_At.GetX() / ui::g_DispScale) / divisor;
            *dAtY = (atY - view->m_At.GetY() / ui::g_DispScale) / divisor;
            // The full step (level 3) is not scaled by the frame.
            f32 scale = m_MoveSpeedLv == 3 ? ui::g_DispScale : rate * ui::g_DispScale;
            view->m_Eye.SetX(view->m_Eye.GetX() + scale * *dX);
            view->m_Eye.SetY(view->m_Eye.GetY() + scale * *dY);
            if (m_MoveSpeedLv == 1 || m_MoveSpeedLv == 7) {
                // As in the GameCube game, these levels also add the zoom step held in *dZ.
                view->m_Eye.SetZ(view->m_Eye.GetZ() + scale * *dZ);
            }
            view->m_At.SetX(view->m_At.GetX() + scale * *dAtX);
            view->m_At.SetY(view->m_At.GetY() + scale * *dAtY);
            view->m_Up.SetX(0.0f);
            view->m_Up.SetY(1.0f);
            view->m_Up.SetZ(0.0f);
        }
        f32 zoomDivisor;
        bool zoom = true;
        if (m_ZoomSpeedLv == 7) {
            zoomDivisor = 10.0f;
        } else if (!GetMoveDivisor(m_ZoomSpeedLv, &zoomDivisor) || m_ZoomSpeedLv == 6) {
            zoom = false;
        }
        if (zoom) {
            *dZ = (z - view->m_Eye.GetZ() / ui::g_DispScale) / zoomDivisor;
            *dAtZ = (atZ - view->m_At.GetZ() / ui::g_DispScale) / zoomDivisor;
            f32 scale = m_ZoomSpeedLv == 3 ? ui::g_DispScale : rate * ui::g_DispScale;
            view->m_Eye.SetZ(view->m_Eye.GetZ() + scale * *dZ);
            view->m_At.SetZ(view->m_At.GetZ() + scale * *dAtZ);
        }
        time -= rate;
    } while (time > 0.0f);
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
    if (field != nullptr && (field->m_InBattle || !field->m_NpcManager->m_BattleEntries.empty() ||
                             field->m_BattleStarting || pouch::g_PouchData->gameoverNoCheck)) {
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
    if (x > -800.0f) {
        lv = static_cast<s32>((x + 800.0f) / 40.0f);
        if (lv > 47) {
            lv = 48;
        }
    }
    return dir < 0 ? 48 - lv : lv;
}

}  // namespace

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
        if (turn != 0 || (unit->m_UnitFlags & unit::UNITFLAG_Act_ItemNoDisp)) {
            continue;
        }
        // Each part of the unit that can be targeted is a target, at its hit position.
        // TODO: the part's position (its model's position plus its offset, scaled by the unit's
        // size, or its own position for a part placed in the world) and the first-row shift
        // (0x7100455960-0x7100455b80).
        for (unit::UNITPARTS* parts = unit->m_Parts; parts != nullptr; parts = parts->m_Next) {
            math::Vec3 pos = parts->m_Position;  // TODO: the hit position (see above)
            target->m_UnitId = i;
            target->m_PartsId = parts->m_Data->m_Id;
            target->m_Position[0] = pos.get_x();
            target->m_Position[1] = pos.get_y();
            target->m_Position[2] = pos.get_z();
            target->m_AimPosition[0] = pos.get_x();
            target->m_AimPosition[1] = pos.get_y();
            target->m_AimPosition[2] = pos.get_z() + 5.0f;
            target->m_OffsetX = 0;
            target->m_ForwardLv = CompForwardLv(work->m_Dir, pos.get_x());
            target++;
            count++;
        }
    }
    work->m_TargetCount = count;
    // TODO: the filters of the weapon's target class and property flags, the sort by forward
    // level and the order table (0x7100455c60-0x71004567f0), as GameCube TTYD's
    // _btlSamplingEnemy.
}

// 0x71004567f0
void ChoiceSamplingEnemy(WeaponTargetWork* work, u32 flags, s32* unitId, s32* partsId) {
    *unitId = -1;
    *partsId = 0;
    if (work->m_TargetCount <= 0) {
        return;
    }
    // The first in the order is the default.
    s32 first = work->m_Order[0];
    *unitId = work->m_Targets[first].m_UnitId;
    *partsId = work->m_Targets[first].m_PartsId;

    // Each target's weight: 100, half again for Mario (flag 1) or the partner (flag 2), less for
    // the later ones (flag 4), ...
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
        // TODO: flags 8 and on: the attacker's statuses, the target's HP, the items the
        // attacker uses on itself ("ITEM_USE_*"), then the random pick by the weights
        // (0x710045694c-0x71004572d0), as GameCube TTYD's BattleChoiceSamplingEnemy.
    }
}

}  // namespace btl
}  // namespace wld
