// The script namespace `jin_07`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include <cmath>
#include <random>

#include "math/math.h"
#include "math/matrix.h"
#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"

#include "script/game.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/npc/npc.h"

#define HIDDEN __attribute__((visibility("hidden")))

namespace jin_07 {

// The state of the event. Hidden: the event, not decompiled yet, is in this file in main.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) s32 g_OutBoxNum;   // 0x7102610378
extern __attribute__((visibility("hidden"))) s32 g_EndProcNum;  // 0x710261037c

// The crowd's set-up and update (0x7100a5eac0, 0x7100a5ef50).
HIDDEN void initTeresa();
HIDDEN void updateTeresa();

// A Boo of the crowd (0x40 bytes): it waits `m_Delay`, comes out of the box, then flies along a
// Hermite curve from `m_Start` to `m_Goal`.
struct Teresa {
    math::Vec3 m_Start;  // 0x00
    math::Vec3 m_Goal;   // 0x10
    f32 m_Step;          // 0x20: 0 to 1 along the curve
    f32 m_Unused24;      // 0x24: cleared by initTeresa, never read
    f32 m_Spin;          // 0x28: from -0.1 to 0.1 (not read by updateTeresa)
    f32 m_TangentX;      // 0x2c: the start tangent's x, from -15 to -2
    f32 m_Delay;         // 0x30: the time before it comes out
    u8 m_State;          // 0x34: TERESA_STATE_*
    u8 pad_35[0x40 - 0x35];
};

const u8 TERESA_STATE_WAIT = 0;  // waiting in the box
const u8 TERESA_STATE_FLY = 1;   // flying along the curve
const u8 TERESA_STATE_END = 99;  // arrived

// The Boos, one per crowd NPC (0x7102610370). Internal to this file: main keeps the pointer in a
// register across updateTeresa's stores (its address never escapes).
static Teresa* g_Teresas;

}  // namespace jin_07

// The Boos of the crowd.
static const wld::fld::nannpc::Entry s_Entries[] = {
    {"TRS_Lot", "N_WalkA1", 1.0f},
    {"TRS_Lot", "N_WalkA1", 2.0f},
    {"TRS_Lot", "N_WalkA1", 3.0f},
    {"TRS_Lot", "N_WalkA1", 4.0f},
    {nullptr, nullptr, 0.0f},
};

// The point the late Boo's path bends around, and where the path starts and ends.
static const math::Vec3 s_OkureCenter(-24.0f, 0.0f, -5.5f);
static math::Vec3 s_OkureStart;
static math::Vec3 s_OkureGoal;

// Sets up the crowd of 200 Boos that come out of the box.
static void ExtEntry() {
    wld::fld::nannpc::SetupWithCount(200, s_Entries, jin_07::initTeresa, jin_07::updateTeresa, nullptr);
    as::Context::current()->done();
}

// How many Boos have arrived.
static s32 GetEndProcNum() {
    as::Context::current()->done();
    return jin_07::g_EndProcNum;
}

// How many Boos have come out of the box.
static s32 GetOutBoxNum() {
    as::Context::current()->done();
    return jin_07::g_OutBoxNum;
}

// Sets where the path of the Boo that comes late starts and ends.
static void OkureMoveInit(const math::Vec3& start, const math::Vec3& goal) {
    s_OkureStart = start;
    s_OkureGoal = goal;
    as::Context::current()->done();
}

// Sets the position of the Boo that comes late.
// FAKE: invented helper: the store through a reference-taking helper gives main's schedule.
static void SetOkurePosition(wld::fld::npc::Npc*& npc, const f32& x, const f32& y, const f32& z) {
    npc->m_Position = math::Vec3(x, y, z);
}

// Moves the Boo that comes late along its path, by a rate from 0 to 1. It grows as it rises.
static void OkureMove(f32 step) {
    wld::fld::npc::Npc* npc = wld::fld::npc::GetHandle("テレサ", wld::fld::npc::NpcHandle()).operator->();
    math::Vec3 tanStart = s_OkureCenter + math::Vec3(10.0f, 25.0f, 0.0f);
    math::Vec3 tanGoal = s_OkureCenter + math::Vec3(0.1f, 0.0f, 0.0f);
    math::Vec3 start = s_OkureStart;
    math::Vec3 goal = s_OkureGoal;
    f32 h00 = (1.0f - step) * ((1.0f - step) * (2.0f * step + 1.0f));
    f32 h10 = (1.0f - step) * ((1.0f - step) * step);
    f32 h11 = step * step * (step - 1.0f);
    f32 h01 = step * step * (3.0f - 2.0f * step);
    f32 x = h00 * start.get_x() + h10 * tanStart.get_x() + h11 * tanGoal.get_x() + h01 * goal.get_x();
    f32 y = h00 * start.get_y() + h10 * tanStart.get_y() + h11 * tanGoal.get_y() + h01 * goal.get_y();
    f32 z = h00 * start.get_z() + h10 * tanStart.get_z() + h11 * tanGoal.get_z() + h01 * goal.get_z();
    SetOkurePosition(npc, x, y, z);
    f32 scale = std::fmax(y * y * 0.25f, 0.5f);
    if (scale < 1.0f) {
        npc->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f) * scale;
    } else {
        npc->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    }
    as::Context::current()->done();
}

// A random number from `min` to `max`.
static inline f32 RandRange(f32 min, f32 max) {
    std::uniform_int_distribution<s32> dist(0, 0x7fff);
    return min + (max - min) * (dist(math::g_RandomEngine) / 32767.0f);
}

// Sets up the Boos: each starts in the box at (-24, 0, 2.5), hidden, and is given a goal past the
// late Boo's centre, a start tangent and the time it waits before it comes out.
// 0x7100a5eac0
void jin_07::initTeresa() {
    wld::fld::nannpc::MassWork& work = wld::fld::nannpc::GetMassWork();
    wld::fld::nannpc::MassNpc* npc = work.table.get();
    s32 num = work.num;
    g_Teresas = static_cast<Teresa*>(g_ScriptAllocator.Allocate(200 * sizeof(Teresa), 0x20));
    for (s32 i = 0; i < num; i++, npc++) {
        npc->flags = 2;
        npc->dir = 270.0f;
        npc->mtx = math::Mtx43::Identity();
        g_Teresas[i].m_Start = math::Vec3(-24.0f, 0.0f, 2.5f);
        npc->pos = g_Teresas[i].m_Start;
        npc->dir = 270.0f;
        npc->scale = math::Vec3(0.0f, 0.0f, 0.0f);
        f32 angle = RandRange(0.0f, 360.0f);
        f32 spread = RandRange(10.0f, 30.0f);
        f32 goalX = s_OkureCenter.get_x() + 25.0f;
        f32 startY = g_Teresas[i].m_Start.get_y();
        g_Teresas[i].m_Goal.set_x(goalX);
        f32 height = RandRange(2.7f, 17.0f);
        g_Teresas[i].m_Goal.set_y(startY + height);
        f32 offset = spread * 0.1f;
        f32 goalZ = g_Teresas[i].m_Start.get_z() + offset * math::CosRad(angle);
        g_Teresas[i].m_Unused24 = 0.0f;
        g_Teresas[i].m_Goal.set_z(goalZ);
        f32 spin = RandRange(-0.1f, 0.1f);
        g_Teresas[i].m_Step = 0.0f;
        g_Teresas[i].m_State = TERESA_STATE_WAIT;
        g_Teresas[i].m_Spin = spin;
        g_Teresas[i].m_Delay = (i + 1) * 1.7f;
        g_Teresas[i].m_TangentX = RandRange(-15.0f, -2.0f);
    }
    g_OutBoxNum = 0;
    g_EndProcNum = 0;
}

// Moves the Boos: each comes out of the box once its time has passed, then flies its curve,
// growing as it rises; the crowd is released once all of them have arrived.
// 0x7100a5ef50
void jin_07::updateTeresa() {
    wld::fld::nannpc::MassWork& work = wld::fld::nannpc::GetMassWork();
    s32 num = work.num;
    wld::fld::nannpc::MassNpc* npc = work.table.get();
    for (s32 i = 0; i < num; i++, npc++) {
        Teresa* teresa = &g_Teresas[i];
        if (teresa->m_State == TERESA_STATE_WAIT) {
            npc->texId = 0;
            teresa->m_Delay -= pouch::g_PouchData->fieldTimeStep;
            if (teresa->m_Delay <= 0.0f) {
                npc->flags |= 1;
                g_OutBoxNum++;
                teresa->m_State++;
            }
        } else if (teresa->m_State == TERESA_STATE_FLY) {
            npc->texId = static_cast<u32>(pouch::g_PouchData->vCount + i * i) % 3 + 1;
            f32 t = teresa->m_Step;
            f32 twoTPlusOne = 2.0f * t + 1.0f;
            f32 oneMinusT = 1.0f - t;
            f32 h00 = oneMinusT * (oneMinusT * twoTPlusOne);
            f32 h10 = oneMinusT * (oneMinusT * t);
            f32 h11 = t * t * (t - 1.0f);
            f32 h01 = t * t * (3.0f - 2.0f * t);
            math::Vec3 m0(teresa->m_TangentX, std::fmax(teresa->m_Goal.get_y() * 3.4f, 20.0f), 0.0f);
            math::Vec3 m1(1.0f, 0.0f, 0.0f);
            math::Vec3 start = teresa->m_Start;
            math::Vec3 goal = teresa->m_Goal;
            math::Vec3 pos(h00 * start.get_x() + h10 * m0.get_x() + h11 * m1.get_x() + h01 * goal.get_x(),
                           h00 * start.get_y() + h10 * m0.get_y() + h11 * m1.get_y() + h01 * goal.get_y(),
                           h00 * start.get_z() + h10 * m0.get_z() + h11 * m1.get_z() + h01 * goal.get_z());
            npc->pos = pos;
            f32 scale = std::fmin(std::fmax(pos.get_y() * pos.get_y() * 0.25f, 0.5f), 1.0f);
            npc->scale = math::Vec3(nn::util::neon::VectorSetLanes(scale, scale, scale));
            teresa->m_Step = pouch::g_PouchData->fieldTimeStep * 0.015f + teresa->m_Step;
            if (teresa->m_Step >= 1.0f) {
                teresa->m_Start = npc->pos;
                teresa->m_Goal.set_x(s_OkureCenter.get_x() + 20.0f);
                teresa->m_Goal.set_y(npc->pos.get_y());
                teresa->m_Goal.set_z(s_OkureCenter.get_z() + 5.0f);
                teresa->m_Step = 0.01f;
                teresa->m_State = TERESA_STATE_END;
                g_EndProcNum++;
            }
        }
    }
    if (g_EndProcNum == 200) {
        wld::fld::nannpc::ReleaseWithCount();
    }
}

const s32 NUM_TERESA = 200;  // 0x7100d5058c

// The script API of namespace `jin_07`.
static as::RegisterGlobalProperty s_NUM_TERESA("jin_07", "as_s32 NUM_TERESA", &NUM_TERESA);
static as::RegisterGlobalFunction s_ExtEntry("jin_07", asFUNCTION(ExtEntry), "void ExtEntry(void)");
static as::RegisterGlobalFunction s_GetEndProcNum("jin_07", asFUNCTION(GetEndProcNum), "int GetEndProcNum(void)");
static as::RegisterGlobalFunction s_GetOutBoxNum("jin_07", asFUNCTION(GetOutBoxNum), "int GetOutBoxNum(void)");
static as::RegisterGlobalFunction s_OkureMoveInit("jin_07", asFUNCTION(OkureMoveInit), "void OkureMoveInit(const math::Vec3& start, const math::Vec3& goal)");
static as::RegisterGlobalFunction s_OkureMove("jin_07", asFUNCTION(OkureMove), "void OkureMove(float step)");
