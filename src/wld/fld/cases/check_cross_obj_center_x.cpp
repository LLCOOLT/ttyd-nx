// The check of the cases cases::EntryCrossObjCenterX sets up: wld::fld::cases::Check_CrossObjCenterX
// (a character crosses the centre plane of a hit object's box along its X axis).

#include <string>

#include "collision/hit/check_c_tree.h"
#include "collision/hit/relay_point.h"
#include "collision/mesh/mesh_data.h"
#include "collision/object/obj_root.h"
#include "global/c_collision_scene.h"
#include "math/matrix.h"
#include "math/quat.h"
#include "script/game.h"
#include "wld/chr/chr.h"
#include "wld/fld/cases/check_hit.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"

namespace wld {
namespace fld {
namespace cases {

// Which side of the centre plane of the box `locator` names the character of `point` is on:
// true on the negative side of the box's X axis. The box is the map's OBB of that name, or else
// the OBB shape of that name of the field map's object (whose bounds are then marked changed).
static bool IsOnNegativeSide(const std::string& locator, const collision::hit::RelayPoint* point) {
    chr::Chr* chr = reinterpret_cast<chr::Chr*>(point->m_Shape);
    std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
    if (tree != nullptr) {
        const CBShapeData& shapes = tree->m_MeshData->m_Scene->m_ShapeData;
        for (u64 i = 0; i < shapes.CountObbs(); i++) {
            if (std::string(shapes.GetObb(i).m_Name) == locator) {
                const CBShapeData::Obb& obb = *shapes.GetObb(i).m_Obb;
                math::Vec3 a0(obb.m_Axes[0]._v);
                math::Vec3 a1(obb.m_Axes[1]._v);
                math::Vec3 a2(obb.m_Axes[2]._v);
                math::Vec3 c(obb.m_Center._v);
                math::Mtx44 mtx(math::Vec4(a0.get_x(), a0.get_y(), a0.get_z(), 0.0f),
                                math::Vec4(a1.get_x(), a1.get_y(), a1.get_z(), 0.0f),
                                math::Vec4(a2.get_x(), a2.get_y(), a2.get_z(), 0.0f),
                                math::Vec4(c.get_x(), c.get_y(), c.get_z(), 1.0f));
                mtx.Inverse();
                math::Vec3 local = mtx.TransformCoord(chr->m_Position);
                return local.get_x() < 0.0f;
            }
        }
    }
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (manager->m_ChrList.size() != 0) {
        gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            collision::object::ObjRoot* obj = reinterpret_cast<collision::object::ObjRoot*>(gmap->m_HitShape);
            collision::hit::ShapeObj* shape = obj->FindShape(locator);
            if (shape->m_Active && shape->m_ShapeKind == collision::hit::SHAPE_KIND_OBB) {
                shape->MarkChanged();
                const collision::shape::OBB& box = shape->GetShape<collision::shape::OBB>();
                math::Vec3 ax0(box.matrix._m.val[0]);
                math::Vec3 ax1(box.matrix._m.val[1]);
                math::Vec3 ax2(box.matrix._m.val[2]);
                math::Vec3 c = box.GetCenter();
                math::Mtx44 mtx(math::Vec4(ax0.get_x(), ax0.get_y(), ax0.get_z(), 0.0f),
                                math::Vec4(ax1.get_x(), ax1.get_y(), ax1.get_z(), 0.0f),
                                math::Vec4(ax2.get_x(), ax2.get_y(), ax2.get_z(), 0.0f),
                                math::Vec4(c.get_x(), c.get_y(), c.get_z(), 1.0f));
                mtx.Inverse();
                math::Vec3 local = mtx.TransformCoord(chr->m_Position);
                return local.get_x() < 0.0f;
            }
        }
    }
    return false;
}

// True from the frame the touching character is first seen on the other side of the centre
// until the case has run; the sides are remembered while the touch lasts.
// 0x71008b7088
bool Check_CrossObjCenterX::check(Obj* obj, chr::Chr* chr) {
    Param* param = obj->m_Param.get<Param>();
    collision::hit::RelayPoint* point = _isHit(obj, chr);
    if (point == nullptr || !ContactHasAll(point->m_Flags, ContactStayMask(obj, point))) {
        param->m_Left = false;
        param->m_Right = false;
        param->m_Side = 0;
        return false;
    }
    KeepContactChr(obj, point);
    std::string locator(obj->m_Locate);
    bool negative = IsOnNegativeSide(locator, point);
    if (param->m_Left && param->m_Right == !negative) {
        param->m_Side = 1;
    }
    param->m_Left = true;
    param->m_Right = negative;
    return param->m_Side != 0;
}

// 0x71008b7b5c
void Check_CrossObjCenterX::run(Obj* obj, chr::Chr* chr) {
    obj->m_Param.get<Param>()->m_Side = 0;
    // FAKE: main passes no character (x2 is whatever the vtable call left); ObjCheck::run ignores it
    chr::Chr* unspecified;
    ObjCheck::run(obj, unspecified);
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
