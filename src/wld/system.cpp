// The world's small helpers (after GameCube TTYD's system.c and
// countdown.c). qqsort and qqsortPointers of the same unit are in src/sys/qqsort.cpp.

#include "wld/system.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <random>

#include "fade/fade.h"
#include "gfx/anim/anim_set.h"
#include "gfx/models/default_obj.h"
#include "math/angle.h"
#include "math/interp.h"
#include "math/matrix.h"
#include "math/random.h"
#include "mem/manager.h"
#include "nn/mem/mem_StandardAllocator.h"
#include "nn/os/os_Tick.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "scene/manager.h"
#include "scene/scene.h"
#include "script/game.h"
#include "snd/data/data.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "sys/system.h"
#include "ui/hud/items.h"
#include "ui/manager.h"
#include "wld/angle.h"
#include "wld/fld/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

// The allocator the script functions of the maps take their work from and the second node heap after it. The
// static initialiser constructs both.
nn::mem::StandardAllocator g_ScriptAllocator;

namespace wld {

namespace {

// The count-down's ticking sound.
snd::Handle g_CountDownSe;

// The second node heap.
nn::mem::StandardAllocator s_NodeAllocator;

}  // namespace

// The buffer of g_ScriptAllocator.
void* g_ScriptHeap;

namespace {

// The buffer of the second heap.
void* s_NodeHeap;

}  // namespace

WorkBlock g_WorkBlocks[WORK_BLOCK_NUM];

/** Stops the count-down's ticking sound. */
void StopCountDownSe() {
    snd::se::Stop(g_CountDownSe, snd::Fade(0.0f));
}

namespace {

/** The beat for the seconds left: faster below 60, 30 and 10 seconds; `half` is the half-second beat. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void PlayCountDownSe(s32 sec, bool half, f32 volume) {
    if (sec >= 60) {
        if (!half) {
            snd::se::Play("", "SE_EVT_mri_Count_A_1", snd::Fade(0.0f), 0.0f, volume);
        } else {
            snd::se::Play("", "SE_EVT_mri_Count_A_2", snd::Fade(0.0f), 0.0f, volume);
        }
    } else if (sec >= 30) {
        if (!half) {
            snd::se::Play("", "SE_EVT_mri_Count_B_1", snd::Fade(0.0f), 0.0f, volume);
        } else {
            snd::se::Play("", "SE_EVT_mri_Count_B_2", snd::Fade(0.0f), 0.0f, volume);
        }
    } else if (sec >= 10) {
        if (!half) {
            snd::se::Play("", "SE_EVT_mri_Count_C_1", snd::Fade(0.0f), 0.0f, volume);
        } else {
            snd::se::Play("", "SE_EVT_mri_Count_C_2", snd::Fade(0.0f), 0.0f, volume);
        }
    } else if (sec >= 0) {
        if (!half) {
            snd::se::Play("", "SE_EVT_mri_Count_D_1", snd::Fade(0.0f), 0.0f, volume);
            snd::se::Play("", "SE_EVT_mri_CountDown", snd::Fade(0.0f), 0.0f, 1.0f);
        } else {
            snd::se::Play("", "SE_EVT_mri_Count_D_2", snd::Fade(0.0f), 0.0f, volume);
        }
    }
}

/** Whether the timer shows: not paused, no fade on screen and the clock running. */
inline bool IsTimerVisible(bool shown, bool fading, bool active) {
    return shown && !fading && active;
}

/** Always 1, but worked out in a way the compiler does not see through: a division by it stays in the code. */
inline s32 GetHiddenOne(s64 value) {
    u64 bits = static_cast<u64>(value);
    u64 turned = (bits << 16) | (bits >> 48);
    turned = (turned << 48) | (turned >> 16);
    return turned == bits ? 1 : 1 << 20;
}

}  // namespace

// pouch::CountDown::state.
const s32 COUNTDOWN_STATE_IN = 0;   // slides in
const s32 COUNTDOWN_STATE_RUN = 1;
const s32 COUNTDOWN_STATE_OUT = 2;  // asked to end: slides out
const s32 COUNTDOWN_STATE_DONE = 3;

// pouch::CountDown::flags: the clock is not shown and does not count (sub::COUNTDOWN_FLAG_DispOff).
const s32 COUNTDOWN_DISP_OFF = 4;

/**
 * Steps the count-down that the script functions of namespace sub start: its slide in and out, its clock and
 * display, and in the Great Tree (the maps "mri") the count's sounds.
 */
void CountDownMain() {
    pouch::CountDown& work = pouch::g_PouchData->countDown;
    if ((work.flags & pouch::COUNTDOWN_RUNNING) == 0) {
        return;
    }
    switch (work.state) {
    case COUNTDOWN_STATE_IN:
        // After 30 frames it runs.
        work.cnt += static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
        if (work.cnt >= 30) {
            work.state = COUNTDOWN_STATE_RUN;
            work.cnt = 0;
        }
        break;
    case COUNTDOWN_STATE_RUN:
        // Once it has ended, its ticking sound stops.
        if ((work.flags & pouch::COUNTDOWN_ENDED) != 0) {
            snd::se::Stop(g_CountDownSe, snd::Fade(0.0f));
            g_CountDownSe = snd::Handle();
        }
        break;
    case COUNTDOWN_STATE_OUT:
        // After 30 frames it stops.
        work.cnt += static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
        if (work.cnt >= 30) {
            work.state = COUNTDOWN_STATE_DONE;
            work.cnt = 0;
            work.flags &= ~pouch::COUNTDOWN_RUNNING;
            snd::se::Stop(g_CountDownSe, snd::Fade(0.0f));
        }
        break;
    }
    // The clock: counts the field time since the last frame unless stopped or paused.
    u16 flags = work.flags;
    bool active = true;
    if ((flags & (pouch::COUNTDOWN_STOPPED | COUNTDOWN_DISP_OFF)) == 0) {
        s64 step = pouch::g_PouchData->fieldTime - work.startTime;
        active = step != 0;
        if ((sys::GetActiveSystemFlags() & (sys::SYSTEM_FLAG_ITEMGET | sys::SYSTEM_FLAG_MENU)) != 0) {
            step = 0;
        }
        work.elapsed += step;
    }
    fade::Fade* fade = fade::g_Manager->getFade(0);
    bool fading = fade != nullptr ? !fade->isEnd() : false;
    bool shown = (flags & pouch::COUNTDOWN_PAUSED) == 0;
    bool visible = IsTimerVisible(shown, fading, active);
    work.startTime = pouch::g_PouchData->fieldTime;
    if (work.msec <= static_cast<u32>(static_cast<s32>(nn::os::ConvertToTimeSpan(nn::os::Tick(work.elapsed)).GetMilliSeconds()))) {
        work.flags |= pouch::COUNTDOWN_ENDED;
    }
    pouch::CountDown& cd = pouch::g_PouchData->countDown;
    s32 remain = static_cast<s32>(cd.msec) + static_cast<s32>(-nn::os::ConvertToTimeSpan(nn::os::Tick(cd.elapsed)).GetMilliSeconds());
    if ((cd.flags & pouch::COUNTDOWN_ENDED) != 0) {
        remain = 0;
    }
    s32 sec = remain / 1000;
    s32 msec = remain % 1000;
    if (ui::g_Manager != nullptr && ui::g_Manager->m_Timer != nullptr) {
        ui::g_Manager->m_Timer->setTime(sec, msec / 10, visible && (cd.flags & COUNTDOWN_DISP_OFF) == 0);
    }
    if ((cd.flags & (pouch::COUNTDOWN_RUNNING | COUNTDOWN_DISP_OFF)) != pouch::COUNTDOWN_RUNNING) {
        return;
    }
    static_cast<void>(math::Mtx43::Identity());
    static_cast<void>(math::Mtx43::Identity());
    static_cast<void>(math::Mtx43::Identity());
    static_cast<void>(math::Mtx43::Identity());
    static_cast<void>(math::Mtx43::Identity());
    static_cast<void>(math::Mtx43::Identity());
    static_cast<void>(math::Mtx43::Identity());
    static_cast<void>(math::Mtx43::Identity());
    static_cast<void>(math::Mtx43::Identity());
    static_cast<void>(math::Mtx43::Identity());
    if (std::strcmp(pouch::g_PouchData->courseName.c_str(), "mri") != 0) {
        return;
    }
    // FAKE: `one` is always 1. The division by it, and the remainder added below, which is always 0, keep the
    // compiler from joining the remainders by 100 and by 10.
    s32 one = GetHiddenOne(remain);
    s32 hundredths = msec % 100;
    s32 rest = sec % 100;
    sec = (remain / 100000) * 100 + rest;
    msec -= static_cast<s8>(hundredths / one) % 10;
    msec += hundredths % one;
    f32 volume = intplGetValue(0, 0.35f, 1.0f - cd.angle, cd.scale, 1.0f);
    f32 cinemaFrames = snd::data::GetDefineData("SND_FADE_CINEMA")->value.f;
    static s32 s_PrevSec = 0;
    static s32 s_PrevMsec = 0;
    bool half = s_PrevMsec > 500 && msec < 501;
    if (s_PrevSec != sec || half) {
        ui::hud::Timer* timer = ui::g_Manager->m_Timer;
        if (!timer->m_Layer.m_Parts.empty()) {
            gfx::ModelAnim* anim = timer->m_Layer.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
            if (std::strcmp(anim != nullptr ? anim->m_Name : "", "Info_Timer_In") == 0) {
                if (anim == nullptr || anim->m_FrameCtrl == nullptr ||
                    anim->m_FrameCtrl->m_Frame == anim->m_FrameCtrl->m_EndFrame) {
                    PlayCountDownSe(sec, half, volume);
                }
            }
        }
    }
    s_PrevSec = sec;
    s_PrevMsec = msec;
    cd.angle += pouch::g_PouchData->fieldTimeStep * 1000.0f / 60.0f * 0.001f / 100.0f;
    cd.angle = std::fmin(cd.angle, 0.3f);
    if (std::strcmp(pouch::g_PouchData->mapName.c_str(), "mri_01") == 0 && wld::fld::g_Manager->m_CinemaIsOut) {
        f32 step = pouch::g_PouchData->fieldTimeStep * 1000.0f / 60.0f;
        cd.scale += (-1.0f / cinemaFrames) * step;
        cd.scale = std::fmax(cd.scale, 0.0f);
    }
}

}  // namespace wld

/** The value between `start` and `end` at `time` of `duration`, along the curve `type` (math::MOVE_TYPE_*). */
f32 IntplValue(f32 start, f32 end, s32 type, s32 time, s32 duration, bool loop) {
    if (duration == 0 || (!loop && time >= duration)) {
        return end;
    }
    f32 t = static_cast<f32>(time);
    f32 total = static_cast<f32>(duration);
    switch (type) {
    case math::MOVE_TYPE_LINEAR:
        return start + (end - start) * t / total;
    case math::MOVE_TYPE_ACCEL:
        return start + (t * t) * (end - start) / (total * total);
    case math::MOVE_TYPE_DOUBLE_ACCEL:
        return start + (end - start) * (t * t * t) / (total * total * total);
    case math::MOVE_TYPE_TRIPLE_ACCEL:
        return start + (end - start) * (t * t * t * t) / (total * total * total * total);
    case math::MOVE_TYPE_DECEL: {
        f32 left = total - t;
        return start + (end - start) - (end - start) * (left * left) / (total * total);
    }
    case math::MOVE_TYPE_DOUBLE_DECEL: {
        f32 left = total - t;
        return start + (end - start) - (end - start) * (left * (left * left)) / (total * total * total);
    }
    case math::MOVE_TYPE_TRIPLE_DECEL: {
        f32 left = total - t;
        return start + (end - start) - (end - start) * (left * (left * (left * left))) / (total * total * total * total);
    }
    case math::MOVE_TYPE_GEMINI: {
        f32 range = end - start;
        f32 wave = nn::util::CosEst(t / total * 3.141592f * 4.0f);
        f32 left = total - t;
        return end - left * (left * (range * wave)) / (total * total);
    }
    case math::MOVE_TYPE_BURURUN: {
        f32 range = end - start;
        f32 wave = nn::util::CosEst(t * t / total * 3.141592f * 4.0f / (total * 15.0f / 100.0f));
        f32 left = total - t;
        return end - left * (left * (range * wave)) / (total * total);
    }
    case math::MOVE_TYPE_BURURUN_DECEL: {
        f32 range = end - start;
        f32 wave = nn::util::CosEst(t * t / total * 3.141592f * 4.0f / (total * 15.0f / 100.0f));
        return end - range * wave * t * t / (total * total);
    }
    case math::MOVE_TYPE_BOUND: {
        f32 wave = nn::util::CosEst(t * t / total * 3.141592f * 4.0f / (total * 40.0f / 100.0f));
        f32 left = total - t;
        f32 bounce = left * (left * wave) / (total * total);
        if (bounce < 0.0f) {
            bounce = -bounce;
        }
        return end - (end - start) * bounce;
    }
    case math::MOVE_TYPE_SIN: {
        f32 range = end - start;
        f32 c = nn::util::CosEst(t * 3.141592f / total);
        return start + range * (1.0f - c) * 0.5f;
    }
    case math::MOVE_TYPE_DOUBLE_SIN: {
        f32 range = end - start;
        f32 c1 = 1.0f - nn::util::CosEst(t * 3.141592f / total);
        f32 c2 = (1.0f - nn::util::CosEst(c1 * 0.5f * 3.141592f)) * 0.5f;
        return start + range * c2;
    }
    case math::MOVE_TYPE_TRIPLE_SIN: {
        f32 range = end - start;
        f32 s = nn::util::SinEst(t * 1.570796f / total);
        return start + range * s;
    }
    case math::MOVE_TYPE_SIN_ACCEL: {
        f32 range = end - start;
        f32 c = nn::util::CosEst(t * 1.570796f / total);
        return start + range * (1.0f - c);
    }
    default:
        return 0.0f;
    }
}

namespace wld {

/** The cosine of `radian` (nn::util::CosEst). */
f32 CosRad(f32 radian) {
    return nn::util::CosEst(radian);
}

f32 g_AtanTable[91] = {
    1.0f,
    1.273187f,
    1.27303f,
    1.272768f,
    1.272402f,
    1.271932f,
    1.271358f,
    1.270681f,
    1.269902f,
    1.269021f,
    1.268038f,
    1.266956f,
    1.265774f,
    1.264494f,
    1.263116f,
    1.261643f,
    1.260075f,
    1.258413f,
    1.256659f,
    1.254815f,
    1.252881f,
    1.250859f,
    1.248752f,
    1.24656f,
    1.244285f,
    1.241929f,
    1.239494f,
    1.236981f,
    1.234393f,
    1.231731f,
    1.228997f,
    1.226192f,
    1.22332f,
    1.220382f,
    1.217379f,
    1.214315f,
    1.211189f,
    1.208006f,
    1.204766f,
    1.201471f,
    1.198124f,
    1.194727f,
    1.191281f,
    1.187787f,
    1.18425f,
    1.180669f,
    1.177047f,
    1.173386f,
    1.169687f,
    1.165952f,
    1.162184f,
    1.158384f,
    1.154553f,
    1.150693f,
    1.146806f,
    1.142893f,
    1.138957f,
    1.134998f,
    1.131018f,
    1.127019f,
    1.123002f,
    1.118969f,
    1.11492f,
    1.110858f,
    1.106783f,
    1.102697f,
    1.098601f,
    1.094496f,
    1.090384f,
    1.086266f,
    1.082142f,
    1.078014f,
    1.073883f,
    1.06975f,
    1.065616f,
    1.061482f,
    1.057348f,
    1.053216f,
    1.049087f,
    1.04496f,
    1.040838f,
    1.036721f,
    1.03261f,
    1.028504f,
    1.024406f,
    1.020316f,
    1.016234f,
    1.01216f,
    1.008097f,
    1.004043f,
    1.0f,
};

namespace {

/**
 * atan(ratio) in degrees, for ratio in [0, 1]; the index is rounded half away from zero in
 * double precision.
 */
inline f32 AtanDeg(f32 ratio) {
    f32 angle = ratio * 45.0f;
    f32 twice = angle + angle;
    s32 index = twice >= 0.0f ? static_cast<s32>(twice + 0.5) : -static_cast<s32>(0.5 - twice);
    return angle * g_AtanTable[index];
}

}  // namespace

/** Direction from (ax, az) to (bx, bz) on the XZ plane, in [0, 360): 0 along -Z, 90 along +X. */
f32 AngleABf(f32 ax, f32 az, f32 bx, f32 bz) {
    f32 x = bx - ax;
    f32 z = bz - az;
    f32 absX = std::fabs(bx - ax);
    f32 absZ = std::fabs(bz - az);
    if (absX > absZ) {
        f32 angle = AtanDeg(absZ / absX);
        if (x >= 0.0f) {
            if (z >= 0.0f) {
                return 90.0f + angle;
            }
            return 90.0f - angle;
        }
        if (z >= 0.0f) {
            return 270.0f - angle;
        }
        return 270.0f + angle;
    }
    if (z == 0.0f) {
        return 0.0f;
    }
    f32 angle = AtanDeg(absX / absZ);
    if (z >= 0.0f) {
        if (x >= 0.0f) {
            return 180.0f - angle;
        }
        return 180.0f + angle;
    }
    if (x >= 0.0f) {
        return angle;
    }
    return 360.0f - angle;
}

/** The sine of `degree` and its cosine with the sign turned. */
void SinCosf(f32 degree, f32* outSin, f32* outCos) {
    f32 rad = degree * 3.1415927f / 180.0f;
    *outSin = nn::util::SinEst(rad);
    *outCos = -nn::util::CosEst(rad);
}

/** The angle of (x, y) in radians, -pi to pi (nn::util::Atan2Est). */
f32 Atan2(f32 y, f32 x) {
    return nn::util::Atan2Est(y, x);
}

/** Moves (`x`, `z`) by `dist` towards `degree` (0 along -Z, 90 along +X). */
void MovePos(f32 dist, f32 degree, f32* x, f32* z) {
    f32 rad = degree * 6.2831855f / 360.0f;
    f32 s = nn::util::SinEst(rad);
    f32 c = nn::util::CosEst(rad);
    *x += s * dist;
    *z -= c * dist;
}

/** A random number from 0 to |max| - 1; 0 for 0. */
s32 Irand(s32 max) {
    s32 top = std::abs(max) - 1;
    if (max == 0) {
        return 0;
    }
    std::uniform_int_distribution<s32> dist(0, top);
    return dist(math::g_RandomEngine);
}

/** The buttons of the pad in the bit order of the GameCube game's battle scripts. */
template <bool ReversePairs>
static inline u32 ConvertPadButtons(u32 pad) {
    u32 b0 = (pad & 0x1) << 8;
    u32 b1 = (pad & 0x2) << 8;
    u32 b2 = (pad & 0x4) << 8;
    u32 b3 = (pad & 0x8) << 8;
    u32 b4, b5, b6, b7, b8, b9;
    if (ReversePairs) {
        b9 = (pad << 4) & 0x8000;
        b8 = (pad << 4) & 0x4000;
        b7 = (pad >> 9) & 0x80;
        b6 = (pad >> 9) & 0x40;
        b5 = (pad >> 13) & 0x20;
        b4 = (pad >> 13) & 0x10;
    } else {
        b4 = (pad >> 13) & 0x10;
        b5 = (pad >> 13) & 0x20;
        b6 = (pad >> 9) & 0x40;
        b7 = (pad >> 9) & 0x80;
        b8 = (pad << 4) & 0x4000;
        b9 = (pad << 4) & 0x8000;
    }
    u32 b10 = ((pad & 0x2c0) != 0) ? 1 : 0;
    u32 out = pad & 0x3000;
    return out | b0 | b1 | b2 | b3 | b4 | b5 | b6 | b7 | b8 | b9 | b10;
}

/**
 * Sets the bits `dirMask` in `dir` when `key` has a button of `keyMask` (the menu's direction buttons
 * counted as stick directions). The name is invented.
 */
void SetKeyDir(u32& dir, u32 key, u32 keyMask, u32 dirMask) {
    if (key & keyMask) {
        dir |= dirMask;
    }
}

/**
 * Copies this frame's buttons and sticks from the hid manager into the pouch's key state, with the
 * repeat counts.
 */
void MakeKey() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    hid::Manager* hid = hid::g_Manager;

    u32 stick = (hid->m_PadHold >> 3) & 0xff0000;
    u32 prevStick = pouch->stickHold[0];
    u32 stickTrig = stick & ~prevStick;
    pouch->stickTriggers[0] = stickTrig;
    pouch->stickRepeat[0] = stickTrig;
    if (stick != 0 && stick == prevStick) {
        if (--pouch->stickRepeatWait[0] == 0) {
            pouch->stickRepeat[0] = stick;
            pouch->stickRepeatWait[0] = 3;
        }
    } else {
        pouch->stickRepeatWait[0] = 12;
    }
    pouch->stickHold[0] = stick;

    u32 btn = ConvertPadButtons<false>(hid->m_PadHold);
    u32 prevBtn = pouch->buttonHold[0];
    u32 padRelease = hid->m_PadRelease;
    u32 btnTrig = btn & ~prevBtn;
    pouch->buttonTriggers[0] = btnTrig;
    pouch->buttonRepeat[0] = btnTrig;
    if (btn != 0 && btn == prevBtn) {
        if (--pouch->buttonRepeatWait[0] == 0) {
            pouch->buttonRepeat[0] = btn;
            pouch->buttonRepeatWait[0] = 3;
        }
    } else {
        pouch->buttonRepeatWait[0] = 12;
    }
    pouch->buttonUp[0] = ConvertPadButtons<true>(padRelease);
    pouch->buttonHold[0] = btn;

    pouch->stickX[0] = static_cast<s8>(static_cast<s32>(vgetq_lane_f32(hid->m_Sticks, 0) * 127.0f));
    pouch->stickY[0] = static_cast<s8>(static_cast<s32>(vgetq_lane_f32(hid->m_Sticks, 1) * 127.0f));
    pouch->substickX[0] = static_cast<s8>(static_cast<s32>(vgetq_lane_f32(hid->m_Sticks, 2) * 127.0f));
    pouch->substickY[0] = static_cast<s8>(static_cast<s32>(vgetq_lane_f32(hid->m_Sticks, 3) * 127.0f));
    pouch->triggerLeft[0] = (hid->m_PadHold & hid::PAD_ZL) ? 0xff : 0;
    pouch->triggerRight[0] = (hid->m_PadHold & hid::PAD_ZR) ? 0xff : 0;
}

namespace base {
/** Allocates the two 2 MB buffers of the node heaps and clears the work block table. */
void InitializeNodeHeaps() {
    g_ScriptHeap = mem::g_Manager->Alloc(NODE_HEAP_SIZE, 0x10, 0);
    s_NodeHeap = mem::g_Manager->Alloc(NODE_HEAP_SIZE, 0x10, 0);
    g_ScriptAllocator.Initialize(g_ScriptHeap, NODE_HEAP_SIZE);
    s_NodeAllocator.Initialize(s_NodeHeap, NODE_HEAP_SIZE);
    for (s32 i = 0; i < WORK_BLOCK_NUM; i++) {
        g_WorkBlocks[i].ptr = nullptr;
        g_WorkBlocks[i].lifetime = WORK_BLOCK_FREE;
    }
}
}  // namespace base

/** The sequence number of the scene running now (SEQ_*). */
s32 GetSeq() {
    const scene::SceneEntry* entry = scene::g_Manager->m_CurrentEntry;
    if (entry == nullptr) {
        return SEQ_LOAD;
    }
    const char* name = entry->name;
    if (std::strcmp(name, "D_Game") == 0) {
        return SEQ_GAME;
    }
    if (std::strcmp(name, "B_Title") == 0) {
        return SEQ_TITLE;
    }
    if (std::strcmp(name, "E_StaffCredit") == 0) {
        return SEQ_MAPCHANGE;
    }
    if (std::strcmp(name, "A_Logo") == 0) {
        return SEQ_LOGO;
    }
    if (std::strcmp(name, "F_GameOver") == 0) {
        return SEQ_GAMEOVER;
    }
    if (std::strcmp(name, "A_Boot") == 0) {
        return SEQ_BOOT;
    }
    if (std::strcmp(name, "D_GamePlay") == 0) {
        return SEQ_GAME;
    }
    return SEQ_LOAD;
}

/**
 * The direction the current scene's 3D camera looks in on the XZ plane, in degrees (AngleABf from the
 * eye to the target).
 */
f32 GetCamDir() {
    const gfx::cam::View* view = g_Wld->m_GfxObj->getCamera3d()->m_View;
    const nn::util::Vector3f eye = view->m_Eye;
    return math::CalcDir(view->m_At.GetX() - eye.GetX(), view->m_At.GetZ() - eye.GetZ());
}

}  // namespace wld
