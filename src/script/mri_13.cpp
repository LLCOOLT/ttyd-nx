// The script namespace `mri_13`: the Great Tree's map 13 (punis on a falling floor).

#include "as/context.h"
#include "as/register.h"
#include "math/vector.h"
#include "nn/util/util_VectorZeroW.h"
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

namespace {

// The height of the floor 0.3 below `pos` in `height`; false when the segment hits nothing. Inline,
// it keeps the hit test as a branch after the call (main loads the height only when it hit).
inline bool FloorHeight(const math::Vec3& pos, f32* height) {
    f32 length = math::Vec3Static::Distance(math::Vec3Static::Zero(), math::Vec3(0.0f, -1.0f, 0.0f));
    if (length * length == 0.0f) {
        return false;
    }
    CollisionSegment segment;
    CollisionResult result;
    math::Vec3 end = pos + math::Vec3(0.0f, -0.3f, 0.0f);
    segment.m_Start = pos;
    // w cleared twice in main (VectorZeroW, then operator=), the end read before the start's clear.
    segment.m_End = math::Vec3(nn::util::neon::VectorZeroW(end._v));
    if (!g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR)) {
        return false;
    }
    *height = result.m_Hit.m_Pos.get_y();
    return true;
}
}  // namespace

// Puts every active puni on the floor below the first one.
// 0x7100a54b00
static void yuka_fall_check(f32 move_y) {
    wld::fld::g_Manager->m_GmapManager->getGmap();
    // Rebuilt from its components: main sets the copy's w to 0 (VectorSet's high half).
    const math::Vec3& punipos = mri::g_Punis[1].m_Pos;
    math::Vec3 pos(punipos.get_x(), punipos.get_y(), punipos.get_z());
    f32 height = 0.0f;
    f32 floor;
    if (FloorHeight(pos, &floor)) {
        height = floor;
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
