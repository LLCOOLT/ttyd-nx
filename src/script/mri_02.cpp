// The script namespace `mri_02`: the Great Tree's map 2 (a floor switch that the Punies weigh down).

#include <string.h>

#include <algorithm>

#include "as/context.h"
#include "as/register.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "wld/chr/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"

using wld::fld::mobj::Mobj;

namespace {

/** The switch's map object. */
inline Mobj* FindSwitch() {
    auto& list = wld::fld::g_Manager->m_MobjManager->m_ChrList;
    for (auto it = list.begin(); it != list.end(); ++it) {
        if (strcmp(it->m_Name, "Mobj_StepPuniCountA") == 0) {
            return wld::chr::DynamicCast<Mobj>(&*it);
        }
    }
    return nullptr;
}

}  // namespace

/** Moves the switch down towards the depth the Punies' weight gives it, a step a frame. */
static void moveSwitch() {
    mri::SwitchWork* work = mri::g_SwitchWork;
    if (as::Context::running()->isFirstCall()) {
        work->m_State = 0;
        work->m_Weight = 0.0f;
        work->m_Target = 0.0f;
        work->m_Depth = 0.0f;
        Mobj* mobj = FindSwitch();
        if (mobj == nullptr) {
            work->m_BaseY = 0.0f;
        } else {
            work->m_BaseY = mobj->m_Position.get_y();
            if (pouch::g_Switch->getGswf("GSWF_MRI_02_BALL")) {
                s32 count = 0;
                mri::Puni* punis = &mri::g_Punis[1];
                // Written `i + 1 <= 0`, not `i < 0`: the compiler then keeps counting up to 0, as in the game.
                for (s64 i = -mri::MIKATA_END; i + 1 <= 0; i++) {
                    if (i == -100) {
                        continue;
                    }
                    u32 flags = punis[i + mri::MIKATA_END].m_Flags;
                    if (flags & mri::PUNI_FLAG_Active) {
                        count += flags & mri::PUNI_FLAG_Mikata;
                        if (count == 10) {
                            break;
                        }
                    }
                }
                work->m_Weight = count;
                work->m_Depth = count * 0.1f;
            }
        }
    }
    work->m_Target = std::max(work->m_Weight * 0.1f, -1.0f);
    f32 move = work->m_Target - work->m_Depth;
    f32 step = pouch::g_PouchData->fieldTimeStep * 0.025f;
    if (move >= step) {
        move = step;
    } else if (move <= -step) {
        move = -step;
    }
    work->m_Depth += move;
    Mobj* mobj = FindSwitch();
    if (mobj != nullptr) {
        mobj->m_Position.set_y(-work->m_Depth + work->m_BaseY);
    }
    as::Context::running()->wait();
}

/** The number of Punies on the switch. */
static void setPuniWeight(f32 y) {
    mri::g_SwitchWork->m_Weight = y;
    as::Context::current()->done();
}

/** Whether the switch is pressed down. */
static bool getSwitch() {
    f32 depth = mri::g_SwitchWork->m_Depth;
    as::Context::current()->done();
    return depth >= 1.0f;
}

/** The script API of namespace `mri_02`. */
static as::RegisterGlobalFunction s_moveSwitch("mri_02", asFUNCTION(moveSwitch), "void moveSwitch(void)");
static as::RegisterGlobalFunction s_setPuniWeight("mri_02", asFUNCTION(setPuniWeight), "void setPuniWeight(f32 y)");
static as::RegisterGlobalFunction s_getSwitch("mri_02", asFUNCTION(getSwitch), "int getSwitch(void)");
