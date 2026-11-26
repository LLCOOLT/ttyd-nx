// The script namespace `jin_07`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include <cmath>

#include "script/game.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/npc/npc.h"

#define HIDDEN __attribute__((visibility("hidden")))

namespace jin_07 {

// The state of the event. Hidden: the event, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) s32 g_OutBoxNum;   // 0x7102610378
extern __attribute__((visibility("hidden"))) s32 g_EndProcNum;  // 0x710261037c

// The crowd's set-up and update (0x7100a5eac0, 0x7100a5ef50; not decompiled yet).
HIDDEN void initTeresa();
HIDDEN void updateTeresa();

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
static math::Vec3 s_OkureCenter(-24.0f, 0.0f, -5.5f);
static math::Vec3 s_OkureStart;
static math::Vec3 s_OkureGoal;

static void ExtEntry() {
    wld::fld::nannpc::SetupWithCount(200, s_Entries, jin_07::initTeresa, jin_07::updateTeresa, nullptr);
    as::Context::current()->done();
}

static s32 GetEndProcNum() {
    as::Context::current()->done();
    return jin_07::g_EndProcNum;
}

static s32 GetOutBoxNum() {
    as::Context::current()->done();
    return jin_07::g_OutBoxNum;
}

static void OkureMoveInit(const math::Vec3& start, const math::Vec3& goal) {
    s_OkureStart = start;
    s_OkureGoal = goal;
    as::Context::current()->done();
}

// Moves the late Boo along a Hermite curve from the start to the goal; `step` runs from 0 to 1.
// The point at `t` of the Hermite curve from p0 (tangent m0) to p1 (tangent m1).
static math::Vec3 Hermite(math::Vec3 p0, math::Vec3 m0, math::Vec3 p1, math::Vec3 m1, f32 t) {
    f32 h00 = (1.0f - t) * ((1.0f - t) * (2.0f * t + 1.0f));
    f32 h10 = (1.0f - t) * ((1.0f - t) * t);
    f32 h11 = t * t * (t - 1.0f);
    f32 h01 = t * t * (3.0f - 2.0f * t);
    return math::Vec3(h00 * p0.get_x() + h10 * m0.get_x() + h11 * m1.get_x() + h01 * p1.get_x(),
                      h00 * p0.get_y() + h10 * m0.get_y() + h11 * m1.get_y() + h01 * p1.get_y(),
                      h00 * p0.get_z() + h10 * m0.get_z() + h11 * m1.get_z() + h01 * p1.get_z());
}

static void OkureMove(f32 step) {
    wld::fld::npc::Npc* npc = wld::fld::npc::GetHandle("テレサ", wld::fld::npc::NpcHandle()).operator->();
    math::Vec3 start = s_OkureStart;
    math::Vec3 goal = s_OkureGoal;
    math::Vec3 tanStart = s_OkureCenter + math::Vec3(10.0f, 25.0f, 0.0f);
    math::Vec3 tanGoal = s_OkureCenter + math::Vec3(0.1f, 0.0f, 0.0f);
    f32 h00 = (1.0f - step) * ((1.0f - step) * (2.0f * step + 1.0f));
    f32 h10 = (1.0f - step) * ((1.0f - step) * step);
    f32 h11 = step * step * (step - 1.0f);
    f32 h01 = step * step * (3.0f - 2.0f * step);
    f32 x = h00 * start.get_x() + h10 * tanStart.get_x() + h11 * tanGoal.get_x() + h01 * goal.get_x();
    f32 y = h00 * start.get_y() + h10 * tanStart.get_y() + h11 * tanGoal.get_y() + h01 * goal.get_y();
    f32 z = h00 * start.get_z() + h10 * tanStart.get_z() + h11 * tanGoal.get_z() + h01 * goal.get_z();
    npc->m_Position = math::Vec3(x, y, z);
    f32 scale = std::fmax(y * y * 0.25f, 0.5f);
    if (scale < 1.0f) {
        npc->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f) * scale;
    } else {
        npc->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    }
    as::Context::current()->done();
}

const s32 NUM_TERESA = 200;  // 0x7100d5058c

// The script API of namespace `jin_07`.
static as::RegisterGlobalProperty s_NUM_TERESA("jin_07", "as_s32 NUM_TERESA", &NUM_TERESA);
static as::RegisterGlobalFunction s_ExtEntry("jin_07", asFUNCTION(ExtEntry), "void ExtEntry(void)");
static as::RegisterGlobalFunction s_GetEndProcNum("jin_07", asFUNCTION(GetEndProcNum), "int GetEndProcNum(void)");
static as::RegisterGlobalFunction s_GetOutBoxNum("jin_07", asFUNCTION(GetOutBoxNum), "int GetOutBoxNum(void)");
static as::RegisterGlobalFunction s_OkureMoveInit("jin_07", asFUNCTION(OkureMoveInit), "void OkureMoveInit(const math::Vec3& start, const math::Vec3& goal)");
static as::RegisterGlobalFunction s_OkureMove("jin_07", asFUNCTION(OkureMove), "void OkureMove(float step)");
