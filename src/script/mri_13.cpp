// The script namespace `mri_13`: the Great Tree's map 13 (punis on a falling floor).

#include "as/context.h"
#include "as/register.h"
#include "math/vector.h"
#include "script/game.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"

// Stops puni `num` where it stands: no roll, no movement.
static void evt_puni_force_pose(s32 num) {
    mri::Puni& puni = mri::g_Punis[num];
    puni.m_Roll = 0.0f;
    puni.m_RollScale = 0.0f;
    puni.m_RollSpeed = 0.0f;
    puni.m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
    as::Context::current()->done();
}

// Puts every active puni on the floor below the first one.
// 0x7100a54b00
static void yuka_fall_check(f32 move_y) {
    wld::fld::g_Manager->m_GmapManager->getGmap();
    math::Vec3 pos = mri::g_Punis[1].m_Pos;
    f32 height = 0.0f;
    f32 length = math::Vec3Static::Distance(math::Vec3Static::Zero(), math::Vec3(0.0f, -1.0f, 0.0f));
    if (length * length != 0.0f) {
        CollisionSegment segment(pos, pos + math::Vec3(0.0f, -0.3f, 0.0f));
        CollisionResult result;
        if (g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
            height = result.m_Hit.m_Pos.get_y();
        }
    }
    mri::Puni* punis = mri::g_Punis;
    for (s32 i = 1; i <= mri::MIKATA_END; i++) {
        if (punis[i].m_Flags & mri::PUNI_FLAG_Active) {
            punis[i].m_Pos.set_y(height);
        }
    }
    as::Context::current()->done();
}

// The script API of namespace `mri_13`.
static as::RegisterGlobalFunction s_evt_puni_force_pose("mri_13", asFUNCTION(evt_puni_force_pose), "void evt_puni_force_pose(int num)");
static as::RegisterGlobalFunction s_yuka_fall_check("mri_13", asFUNCTION(yuka_fall_check), "void yuka_fall_check(float move_y)");
