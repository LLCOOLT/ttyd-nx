// The world's small helpers (unit unknown/71003fd520, after GameCube TTYD's system.c and
// countdown.c). wld::AngleABf of the same unit is in src/wld/angle.cpp, qqsort and
// qqsortPointers in src/sys/qqsort.cpp.

#include "wld/system.h"

#include <cstdlib>
#include <cstring>
#include <random>

#include "math/angle.h"
#include "math/interp.h"
#include "math/random.h"
#include "mem/manager.h"
#include "nn/mem/mem_StandardAllocator.h"
#include "nn/os/os_Tick.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "scene/manager.h"
#include "scene/scene.h"
#include "script/game.h"
#include "wld/angle.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

// The allocator the map scripts' natives take their work from (0x710254cb90) and the second
// node heap after it (0x710254cbd8). The static initialiser (0x71003ffd80) constructs both.
nn::mem::StandardAllocator g_ScriptAllocator;

namespace wld {

namespace {

// The second node heap (0x710254cbd8).
nn::mem::StandardAllocator s_NodeAllocator;

}  // namespace

// The buffer of g_ScriptAllocator (0x710254cc20).
void* g_ScriptHeap;

namespace {

// The buffer of the second heap (0x710254cc28).
void* s_NodeHeap;

}  // namespace

WorkBlock g_WorkBlocks[WORK_BLOCK_NUM];

// 0x71003fd520
void CountDownMain() {
    pouch::CountDown& work = pouch::g_PouchData->countDown;
    if ((work.flags & pouch::COUNTDOWN_RUNNING) == 0) {
        return;
    }
    switch (work.state) {
    case 0:
        // Sliding in: after 30 frames it runs.
        work.result += static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
        if (work.result >= 30) {
            work.state = 1;
        }
        break;
    case 1:
        // Running: once it has ended, its ticking sound stops.
        if ((work.flags & pouch::COUNTDOWN_ENDED) != 0) {
            // TODO: stops the count's sound (0x7100ecbc58) with a fade of 0 (0x71000260e0) and
            // forgets its handle.
        }
        break;
    case 2:
        // Asked to end: slides out over 30 frames, then stops.
        work.result += static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
        if (work.result >= 30) {
            work.state = 3;
            work.result = 0;
            work.flags &= ~pouch::COUNTDOWN_RUNNING;
            // TODO: stops the count's sound (0x7100ecbc58) with a fade of 0.
        }
        break;
    }
    // The clock: counts the field time since the last frame unless stopped or paused.
    if ((work.flags & (pouch::COUNTDOWN_STOPPED | 4)) == 0) {
        s64 step = pouch::g_PouchData->fieldTime - work.startTime;
        // TODO: the step is not counted while the pause bits 0x18 of the game's key trigger
        // (0x710252081c & ~0x7102520818) are set.
        work.elapsed += step;
    }
    work.startTime = pouch::g_PouchData->fieldTime;
    s32 elapsedMsec = static_cast<s32>(nn::os::ConvertToTimeSpan(nn::os::Tick(work.elapsed)).GetMilliSeconds());
    if (work.msec <= static_cast<u32>(elapsedMsec)) {
        work.flags |= pouch::COUNTDOWN_ENDED;
    }
    s32 remain = static_cast<s32>(work.msec) - elapsedMsec;
    if ((work.flags & pouch::COUNTDOWN_ENDED) != 0) {
        remain = 0;
    }
    // TODO: hands the seconds and centiseconds to the HUD's timer (0x71009a272c on the object at
    // +0x98 of 0x7100f0c3d8), shown unless paused, hidden or the game's event runs; then, in the
    // "mri" area only, plays "SE_EVT_mri_Count_A/B/C/D_1/_2" and "SE_EVT_mri_CountDown" each new
    // second while the HUD's "Info_Timer_In" animation is done, with the volume intplGetValue(0,
    // 0.35, 1 - angle, scale, 1) under the "SND_FADE_CINEMA" fade.
    (void)remain;
}

}  // namespace wld

// 0x71003fdf70 (declared in script/game.h)
f32 IntplValue(f32 start, f32 end, s32 type, s32 time, s32 duration, bool loop) {
    if (duration == 0 || (!loop && time >= duration)) {
        return end;
    }
    if (static_cast<u32>(type) > 14) {
        return 0.0f;
    }
    f32 t = static_cast<f32>(time);
    f32 total = static_cast<f32>(duration);
    f32 range = end - start;
    switch (type) {
    case 0:
        return start + range * t / total;
    case 1:
        return start + range * (t * t) / (total * total);
    case 2:
        return start + range * t * t * t / (total * total * total);
    case 3:
        return start + range * t * t * t * t / (total * total * total * total);
    case 4: {
        f32 left = total - t;
        return start + range - range * left * left / (total * total);
    }
    case 5: {
        f32 left = total - t;
        return start + range - range * left * left * left / (total * total * total);
    }
    case 6: {
        f32 left = total - t;
        return start + range - range * left * left * left * left / (total * total * total * total);
    }
    case 7: {
        f32 wave = nn::util::CosEst(t / total * 3.141592f * 4.0f);
        f32 left = total - t;
        return end - left * left * range * wave / (total * total);
    }
    case 8: {
        f32 wave = nn::util::CosEst(t * t / total * 3.141592f * 4.0f / (total * 15.0f / 100.0f));
        f32 left = total - t;
        return end - left * left * range * wave / (total * total);
    }
    case 9: {
        f32 wave = nn::util::CosEst(t * t / total * 3.141592f * 4.0f / (total * 15.0f / 100.0f));
        return end - range * wave * t * t / (total * total);
    }
    case 10: {
        f32 wave = nn::util::CosEst(t * t / total * 3.141592f * 4.0f / (total * 40.0f / 100.0f));
        f32 left = total - t;
        f32 bounce = left * left * wave / (total * total);
        if (bounce < 0.0f) {
            bounce = -bounce;
        }
        return end - range * bounce;
    }
    case 11: {
        f32 c = nn::util::CosEst(t * 3.141592f / total);
        return start + range * (1.0f - c) * 0.5f;
    }
    case 12: {
        // TODO: a second half-wave on top of type 11 (0.5 * pi); the exact blend is not traced.
        f32 c = nn::util::CosEst(t * 3.141592f / total);
        return start + range * (1.0f - c) * 0.5f;
    }
    case 13: {
        f32 s = nn::util::SinEst(t * 1.570796f / total);
        return start + range * s;
    }
    default: {
        f32 c = nn::util::CosEst(t * 1.570796f / total);
        return start + range * (1.0f - c);
    }
    }
}

namespace wld {

// 0x71003fe8f0
f32 CosRad(f32 radian) {
    return nn::util::CosEst(radian);
}

// 0x71003feaf0
void SinCosf(f32 degree, f32* outSin, f32* outCos) {
    f32 rad = degree * 3.1415927f / 180.0f;
    *outSin = nn::util::SinEst(rad);
    *outCos = -nn::util::CosEst(rad);
}

// 0x71003fec70
f32 Atan2(f32 y, f32 x) {
    return nn::util::Atan2Est(y, x);
}

// 0x71003ff030
void MovePos(f32 dist, f32 degree, f32* x, f32* z) {
    f32 rad = degree * 6.2831855f / 360.0f;
    f32 c = nn::util::CosEst(rad);
    f32 s = nn::util::SinEst(rad);
    *x += s * dist;
    *z -= c * dist;
}

// 0x71003ff1b0
s32 Irand(s32 max) {
    if (max == 0) {
        return 0;
    }
    std::uniform_int_distribution<s32> dist(0, std::abs(max) - 1);
    return dist(math::g_RandomEngine);
}

// 0x71003ff880
void MakeKey() {
    // TODO: the hid manager (0x7100f0c3e0) and the pouch's key state (0x4a7c-0x4b20) are not
    // mapped. What the function does:
    // - the stick directions (hid buttons >> 3 & 0xff0000): trigger = held & ~previous; the
    //   repeat starts after 12 frames and repeats every 3 (0x4acc held, 0x4adc trigger,
    //   0x4aec repeat, 0x4afc counter);
    // - the buttons, converted to the GameCube layout (A B X Y to 0x100-0x800, the
    //   triggers to 0x10-0x80, + and - to 0x4000/0x8000, the d-pad bits 0x2c0 to 1), the same
    //   way (0x4a7c held, 0x4a8c trigger, 0x4a9c repeat, 0x4aac counter), and the second
    //   pad's buttons converted alike (0x4abc);
    // - the four stick axes times 127 as bytes (0x4b0c-0x4b18) and two trigger bits as
    //   0 / -1 (0x4b1c, 0x4b20).
}

// 0x71003ffa90
namespace base {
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

// 0x71003ffb40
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

// 0x71003ffc40
f32 GetCamDir() {
    const gfx::cam::View* view = g_Wld->m_GfxObj->getCamera3d()->m_View;
    return math::AngleABf(view->m_Eye.GetX(), view->m_Eye.GetZ(), view->m_At.GetX(), view->m_At.GetZ());
}

}  // namespace wld
