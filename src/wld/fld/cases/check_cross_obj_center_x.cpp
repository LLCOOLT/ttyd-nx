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
#include "wld/fld/chr_views.h"
#include "wld/fld/manager.h"

namespace wld {
namespace fld {
namespace cases {

/** A copy of a shape of the map's data. */
// FAKE: stands for CBShapeData::Shape's copy constructor: main copies every member but the index,
// which the implicit copy does not do.
struct ShapeCopy {
    ShapeCopy(const CBShapeData::Shape& o)
        : m_Aabb(o.m_Aabb), m_Obb(o.m_Obb), m_Hull(o.m_Hull), m_Mark(o.m_Mark), m_Attribute(o.m_Attribute),
          m_Group(o.m_Group), m_Name(o.m_Name) {}
    CBShapeData::Aabb* m_Aabb;
    CBShapeData::Obb* m_Obb;
    ConvexHull* m_Hull;
    u32 m_Index;
    u8* m_Mark;
    u64* m_Attribute;
    u16* m_Group;
    std::string m_Name;
};
/** The map box number `i`, copied without its index. */
static inline ShapeCopy GetObb(const CBShapeData& shapes, u64 i) {
    const CBShapeData::Shape& s = shapes.GetObb(i);
    return s;
}

/**
 * Whether `pos` is on the negative side of the plane through `center` across the X axis of the
 * box whose axes are `axes`.
 */
static inline bool IsNegativeX(const float32x4x4_t& axes, const math::Vec3& center, const math::Vec3& pos) {
    math::Quat rot(nn::util::neon::QuaternionFromMatrix(axes));
    math::Quat inv = math::Quat::Inverse(rot);
    math::Vec3 local(nn::util::neon::VectorRotate((pos - center)._v, inv._v));
    return local.get_x() < 0.0f;
}

/** The same for a box of the map's data. */
static inline bool IsNegativeX(const CBShapeData::Obb& obb, const math::Vec3& pos) {
    float32x4x4_t axes = {{obb.m_Axes[0]._v, obb.m_Axes[1]._v, obb.m_Axes[2]._v, obb.m_Translate._v}};
    math::Quat rot(nn::util::neon::QuaternionFromMatrix(axes));
    math::Quat inv = math::Quat::Inverse(rot);
    math::Vec3 local(nn::util::neon::VectorRotate(vsubq_f32(pos._v, obb.m_Center._v), inv._v));
    return local.get_x() < 0.0f;
}

/** Whether the field map's object list has any entry. */
static inline int GmapCount(gmap::Manager* manager) {
    int count = 0;
    for (auto it = manager->m_ChrList.begin(); it != manager->m_ChrList.end(); ++it) {
        count++;
    }
    return count;
}

/**
 * Which side of the centre plane of the box `locator` names `chr` is on:
 * true on the negative side of the box's X axis. The box is the map's OBB of that name, or else
 * the OBB shape of that name of the field map's object (whose bounds are then marked changed).
 */
static bool IsOnNegativeSide(const char* locate, const chr::Chr* chr) {
    std::string locator(locate);
    if (std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree) {
        const CBShapeData& shapes = tree->m_MeshData->m_Scene->m_ShapeData;
        for (u64 i = 0; i < shapes.CountObbs(); i++) {
            if (GetObb(shapes, i).m_Name == locator) {
                const CBShapeData::Obb& obb = *GetObb(shapes, i).m_Obb;
                return IsNegativeX(obb, chr->m_Position);
            }
        }
    }
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (GmapCount(manager) != 0) {
        gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            collision::object::ObjRoot* obj = gmap->m_HitShape;
            collision::hit::ShapeObj* shape = obj->FindShape(locator);
            if (shape->m_Active && shape->m_ShapeKind == collision::hit::SHAPE_KIND_OBB) {
                shape->MarkChanged();
                const collision::shape::OBB& box = shape->GetShape<collision::shape::OBB>();
                return IsNegativeX(box.matrix._m, box.GetCenter(), chr->m_Position);
            }
        }
    }
    return false;
}

/**
 * True from the frame the touching character is first seen on the other side of the centre
 * until the case has run; the sides are remembered while the touch lasts.
 */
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
    bool negative = IsOnNegativeSide(obj->m_Locate, chr);
    if (param->m_Left && param->m_Right == !negative) {
        param->m_Side = 1;
    }
    param->m_Left = true;
    if (negative) {
        param->m_Right = true;
    } else {
        param->m_Right = false;
    }
    return param->m_Side != 0;
}

/** Runs the case and forgets the side Mario was on. */
void Check_CrossObjCenterX::run(Obj* obj, chr::Chr* chr) {
    obj->m_Param.get<Param>()->m_Side = 0;
    // FAKE: main passes no character (x2 is whatever the vtable call left); ObjCheck::run ignores it
    chr::Chr* unspecified;
    ObjCheck::run(obj, unspecified);
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
