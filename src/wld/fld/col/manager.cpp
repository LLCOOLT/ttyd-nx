// The field's bounding shapes (wld::fld::col::Manager).

#include "wld/fld/col/manager.h"

#include <memory>
#include <regex>
#include <string>
#include <string_view>

#include "collision/hit/check_c_tree.h"
#include "collision/mesh/mesh_data.h"
#include "collision/object/obj_root.h"
#include "global/c_collision_scene.h"
#include "math/matrix.h"
#include "script/game.h"
#include "wld/chr/chr.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/chr_views.h"
#include "wld/fld/manager.h"

namespace wld {
namespace fld {
namespace col {

namespace {

/** Whether `pos` is inside the sphere or the turned box `shape`. Other shapes hold nothing. */
static bool ContainsPoint(const collision::hit::ShapeObj& shape, const math::Vec3& pos) {
    if (shape.m_ShapeKind == collision::hit::SHAPE_KIND_SPHERE) {
        const collision::shape::Sphere& sphere = shape.GetShape<collision::shape::Sphere>();
        return (pos - sphere.center).LengthSquared() < sphere.radius * sphere.radius;
    }
    if (shape.m_ShapeKind == collision::hit::SHAPE_KIND_OBB) {
        const collision::shape::OBB& box = shape.GetShape<collision::shape::OBB>();
        math::Vec3 offset = pos - box.GetCenter();
        math::Mtx43 rotation = box.matrix;
        rotation.SetTranslate(math::Vec3Static::Zero());
        math::Vec3 local = math::Mtx43::MakeTranspose(rotation).TransformNormal(offset);
        const math::Vec3& extent = box.extent;
        return -extent.get_x() < local.get_x() && local.get_x() < extent.get_x() &&
               -extent.get_y() < local.get_y() && local.get_y() < extent.get_y() &&
               -extent.get_z() < local.get_z() && local.get_z() < extent.get_z();
    }
    return false;
}

/**
 * The number of field maps (the SDK's IntrusiveList::size, a walk of the list; as in
 * gmap::Manager::getGmap).
 */
inline int GmapCount(gmap::Manager* manager) {
    int count = 0;
    for (auto it = manager->m_ChrList.begin(); it != manager->m_ChrList.end(); ++it) {
        count++;
    }
    return count;
}

/** Sets `out` to `pos`, its fourth number to 0. */
inline void LoadVector(nn::util::Vector3fType* out, const math::Vec3& pos) {
    out->_v = vsetq_lane_f32(pos.get_x(), out->_v, 0);
    out->_v = vsetq_lane_f32(pos.get_y(), out->_v, 1);
    out->_v = vsetq_lane_f32(pos.get_z(), out->_v, 2);
    out->_v = vsetq_lane_f32(0.0f, out->_v, 3);
}

/** The boxes of the map's collision file. The tree is held while the shapes are read. */
inline std::shared_ptr<collision::hit::CheckCTree> GetMapTree() {
    return g_CollisionScene->m_Scene->m_Tree;
}

/** The bounding shapes of the map's collision file. */
inline const CBShapeData& GetMapShapes(const std::shared_ptr<collision::hit::CheckCTree>& tree) {
    return tree->m_MeshData->m_Scene->m_ShapeData;
}
/** A copy of a shape of the data. */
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
/** The map's turned box number `i`, copied without its index. */
inline ShapeCopy GetObb(const CBShapeData& shapes, u64 i) {
    const CBShapeData::Shape& s = shapes.GetObb(i);
    return s;
}

/** The map's upright box or sphere number `i`, copied without its index. */
inline ShapeCopy GetAabb(const CBShapeData& shapes, u64 i) {
    const CBShapeData::Shape& s = shapes.GetAabb(i);
    return s;
}

/** Whether `name` holds `keyword`. */
inline bool HasKeyword(const std::string& name, const std::string& keyword) {
    return name.find(keyword) != std::string::npos;
}

/** `pos` is inside the box `obb` grown by `expand` on each side. */
inline bool ObbContains(const CBShapeData::Obb& obb, const math::Vec3& pos, f32 expand) {
    math::Vec3 offset = pos - math::Vec3(obb.m_Center._v);
    math::Mtx43 axes(math::Vec3(obb.m_Axes[0]._v), math::Vec3(obb.m_Axes[1]._v), math::Vec3(obb.m_Axes[2]._v),
                     math::Vec3());
    math::Vec3 local = math::Mtx43::MakeTranspose(axes).TransformNormal(offset);
    math::Vec3 extent = math::Vec3(expand, expand, expand) + math::Vec3(obb.m_HalfSize._v);
    return -extent.get_x() < local.get_x() && local.get_x() < extent.get_x() && -extent.get_y() < local.get_y() &&
           local.get_y() < extent.get_y() && -extent.get_z() < local.get_z() && local.get_z() < extent.get_z();
}

/** `pos` is within the radius of `aabb` grown by `expand`. */
inline bool AabbContains(const CBShapeData::Aabb& aabb, const math::Vec3& pos, f32 expand) {
    f32 radius = aabb.m_Radius + expand;
    return (pos - static_cast<const math::Vec3&>(aabb.m_CenterVec)).LengthSquared() < radius * radius;
}

/** The number the name of a shape holds (-1 without one): the highest wins in findAttribute. */
inline s32 GetPriority(const std::string& name, const std::regex& number) {
    std::smatch match;
    return std::regex_search(name, match, number) ? std::stoi(match.str()) : -1;
}

/** Turns the shape's collision on or off. */
inline void SetEnabled(collision::hit::ShapeObj* shape, bool enabled) { shape->m_Enabled = enabled; }

/** Sets the first bit of a shape's mark.  */
inline void SetMark(u8* mark, bool enabled) { *mark = (*mark & ~1) | (enabled ? 1 : 0); }

}  // namespace

Manager::Manager() : m_Initialized(false) {}

Manager::~Manager() { finalize(); }

void Manager::finalize() {
    if (m_Initialized) {
        m_Entries.clear();
        g_CollisionScene->unload();
        m_Initialized = false;
    }
}

void Manager::clear() { m_Entries.clear(); }

bool Manager::isExistBoundingShape(const std::string& name) {
    std::shared_ptr<collision::hit::CheckCTree> tree = GetMapTree();
    const CBShapeData& shapes = GetMapShapes(tree);
    for (u64 i = 0; i < shapes.CountObbs(); i++) {
        if (GetObb(shapes, i).m_Name == name) {
            return true;
        }
    }
    for (u64 i = 0; i < shapes.CountAabbs(); i++) {
        if (GetAabb(shapes, i).m_Name == name) {
            return true;
        }
    }
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (GmapCount(manager) != 0) {
        gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            collision::hit::ShapeObj* part = gmap->m_HitShape->FindShape(name);
            if (part->m_Active) {
                return part->m_Group == collision::hit::SHAPE_GROUP_AREA;
            }
        }
    }
    return false;
}

/** The centre of the bounding shape `name`: the map file's boxes first, then the map object's own hit shapes. */
math::Vec3 Manager::getBoundingShapePos(const std::string& name) {
    if (std::shared_ptr<collision::hit::CheckCTree> tree = GetMapTree()) {
        const CBShapeData& shapes = GetMapShapes(tree);
        for (u64 i = 0; i < shapes.CountObbs(); i++) {
            if (GetObb(shapes, i).m_Name == name) {
                return static_cast<const math::Vec3&>(GetObb(shapes, i).m_Obb->m_Center);
            }
        }
        for (u64 i = 0; i < shapes.CountAabbs(); i++) {
            if (GetAabb(shapes, i).m_Name == name) {
                return static_cast<const math::Vec3&>(GetAabb(shapes, i).m_Aabb->m_CenterVec);
            }
        }
    }
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (GmapCount(manager) != 0) {
        gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            collision::hit::ShapeObj* part = gmap->m_HitShape->FindShape(name);
            if (part->m_Active) {
                if (part->m_ShapeKind == collision::hit::SHAPE_KIND_OBB) {
                    part->MarkChanged();
                    return part->GetShape<collision::shape::OBB>().GetCenter();
                } else if (part->m_ShapeKind == collision::hit::SHAPE_KIND_SPHERE) {
                    part->MarkChanged();
                    return part->GetShape<collision::shape::Sphere>().center;
                }
            }
        }
    }
    return math::Vec3(__builtin_nanf(""), __builtin_nanf(""), __builtin_nanf(""));
}

/** The half size of the bounding shape `name` on each axis (the radius three times for a sphere). */
math::Vec3 Manager::getBoundingShapeSize(const std::string& name) {
    if (std::shared_ptr<collision::hit::CheckCTree> tree = GetMapTree()) {
        const CBShapeData& shapes = GetMapShapes(tree);
        for (u64 i = 0; i < shapes.CountObbs(); i++) {
            if (GetObb(shapes, i).m_Name == name) {
                return static_cast<const math::Vec3&>(GetObb(shapes, i).m_Obb->m_HalfSize);
            }
        }
        for (u64 i = 0; i < shapes.CountAabbs(); i++) {
            if (GetAabb(shapes, i).m_Name == name) {
                f32 radius = GetAabb(shapes, i).m_Aabb->m_Radius;
                return math::Vec3(radius, radius, radius);
            }
        }
    }
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (GmapCount(manager) != 0) {
        gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            collision::hit::ShapeObj* part = gmap->m_HitShape->FindShape(name);
            if (part->m_Active) {
                if (part->m_ShapeKind == collision::hit::SHAPE_KIND_OBB) {
                    part->MarkChanged();
                    return part->GetShape<collision::shape::OBB>().extent;
                } else if (part->m_ShapeKind == collision::hit::SHAPE_KIND_SPHERE) {
                    part->MarkChanged();
                    f32 radius = part->GetShape<collision::shape::Sphere>().radius;
                    return math::Vec3(radius, radius, radius);
                }
            }
        }
    }
    return math::Vec3(__builtin_nanf(""), __builtin_nanf(""), __builtin_nanf(""));
}

/** Whether `pos` is inside the bounding shape `name` made larger by `expand` on every side. */
bool Manager::isContainBoundingBox(const std::string& name, const math::Vec3& pos, f32 expand) {
    if (std::shared_ptr<collision::hit::CheckCTree> tree = GetMapTree()) {
        const CBShapeData& shapes = GetMapShapes(tree);
        for (u64 i = 0; i < shapes.CountObbs(); i++) {
            if (GetObb(shapes, i).m_Name == name) {
                const CBShapeData::Obb* obb = GetObb(shapes, i).m_Obb;
                if (ObbContains(*obb, pos, expand)) {
                    return true;
                }
            }
        }
        for (u64 i = 0; i < shapes.CountAabbs(); i++) {
            if (GetAabb(shapes, i).m_Name == name) {
                const CBShapeData::Aabb* aabb = GetAabb(shapes, i).m_Aabb;
                if (AabbContains(*aabb, pos, expand)) {
                    return true;
                }
            }
        }
    }
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (GmapCount(manager) != 0) {
        gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            collision::object::ObjRoot* obj = gmap->m_HitShape;
            for (const std::unique_ptr<collision::hit::ShapeObj>& entry : obj->m_Shapes) {
                std::string_view key(name);
                collision::hit::ShapeObj* shape = entry.get();
                if (shape->m_Name != key) {
                    continue;
                }
                if (shape->m_ShapeKind == collision::hit::SHAPE_KIND_OBB) {
                    shape->MarkChanged();
                    const collision::shape::OBB& box = shape->GetShape<collision::shape::OBB>();
                    math::Vec3 offset = pos - box.GetCenter();
                    math::Mtx43 rotation = box.matrix;
                    rotation.SetTranslate(math::Vec3Static::Zero());
                    math::Vec3 local = math::Mtx43::MakeTranspose(rotation).TransformNormal(offset);
                    math::Vec3 extent = math::Vec3(expand, expand, expand) + box.extent;
                    if (-extent.get_x() < local.get_x() && local.get_x() < extent.get_x() &&
                        -extent.get_y() < local.get_y() && local.get_y() < extent.get_y() &&
                        -extent.get_z() < local.get_z() && local.get_z() < extent.get_z()) {
                        return true;
                    }
                } else if (shape->m_ShapeKind == collision::hit::SHAPE_KIND_SPHERE) {
                    shape->MarkChanged();
                    const collision::shape::Sphere& sphere = shape->GetShape<collision::shape::Sphere>();
                    f32 radius = sphere.radius + expand;
                    if ((pos - sphere.center).LengthSquared() < radius * radius) {
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

std::string_view Manager::findHitShape(const std::string& keyword, const math::Vec3& pos, f32 expand) {
    if (std::shared_ptr<collision::hit::CheckCTree> tree = GetMapTree()) {
        const CBShapeData& shapes = GetMapShapes(tree);
        for (u64 i = 0; i < shapes.CountObbs(); i++) {
            if (!HasKeyword(GetObb(shapes, i).m_Name, keyword)) {
                continue;
            }
            const CBShapeData::Obb* obb = GetObb(shapes, i).m_Obb;
            if (ObbContains(*obb, pos, expand)) {
                // BUG: the view is of a copy of the name that is freed here.
                return std::string_view(GetObb(shapes, i).m_Name);
            }
        }
        for (u64 i = 0; i < shapes.CountAabbs(); i++) {
            if (!HasKeyword(GetAabb(shapes, i).m_Name, keyword)) {
                continue;
            }
            const CBShapeData::Aabb* aabb = GetAabb(shapes, i).m_Aabb;
            if (AabbContains(*aabb, pos, expand)) {
                return std::string_view(GetAabb(shapes, i).m_Name);  // BUG: freed, see above
            }
        }
    }
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (GmapCount(manager) != 0) {
        gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            collision::object::ObjRoot* obj = gmap->m_HitShape;
            for (const std::unique_ptr<collision::hit::ShapeObj>& entry : obj->m_Shapes) {
                collision::hit::ShapeObj* shape = entry.get();
                if (!HasKeyword(shape->m_Name, keyword)) {
                    continue;
                }
                if (shape->m_ShapeKind == collision::hit::SHAPE_KIND_OBB) {
                    shape->MarkChanged();
                    const collision::shape::OBB& box = shape->GetShape<collision::shape::OBB>();
                    math::Vec3 offset = pos - box.GetCenter();
                    math::Mtx43 rotation = box.matrix;
                    rotation.SetTranslate(math::Vec3Static::Zero());
                    math::Vec3 local = math::Mtx43::MakeTranspose(rotation).TransformNormal(offset);
                    math::Vec3 extent = math::Vec3(expand, expand, expand) + box.extent;
                    if (-extent.get_x() < local.get_x() && local.get_x() < extent.get_x() &&
                        -extent.get_y() < local.get_y() && local.get_y() < extent.get_y() &&
                        -extent.get_z() < local.get_z() && local.get_z() < extent.get_z()) {
                        return shape->m_Name;
                    }
                } else if (shape->m_ShapeKind == collision::hit::SHAPE_KIND_SPHERE) {
                    shape->MarkChanged();
                    const collision::shape::Sphere& sphere = shape->GetShape<collision::shape::Sphere>();
                    f32 radius = sphere.radius;
                    if ((pos - sphere.center).LengthSquared() < radius * radius) {
                        return shape->m_Name;
                    }
                }
            }
        }
    }
    return "";
}

/** findHitShape of the field's manager, for the callers in other files. */
std::string_view FindHitShape(const std::string& keyword, const math::Vec3& pos, f32 expand) {
    return g_Manager->findHitShape(keyword, pos, expand);
}

const char* Manager::findAttribute(const math::Vec3& pos) {
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    gmap::Gmap* gmap = GmapCount(manager) != 0 ? manager->getGmap() : nullptr;
    if (gmap == nullptr || gmap->m_HitShape == nullptr) {
        return nullptr;
    }
    const std::string* attribute = nullptr;
    s32 best = -2;
    static const std::regex s_Number("\\d+");
    auto pick = [&best, &attribute](const std::string& name, const std::string& attr) {
        std::smatch match;
        s32 priority = std::regex_search(name, match, s_Number) ? static_cast<s32>(std::stoul(match.str())) : -1;
        if (best < priority) {
            attribute = &attr;
            best = priority;
        }
    };
    for (Entry& entry : m_Entries) {
        if (entry.m_Attribute.empty() || entry.m_Shape == nullptr) {
            continue;
        }
        if (entry.m_Shape->m_ShapeKind == collision::hit::SHAPE_KIND_OBB) {
            if (ContainsPoint(*entry.m_Shape, pos)) {
                pick(entry.m_Name, entry.m_Attribute);
            }
        } else if (entry.m_Shape->m_ShapeKind == collision::hit::SHAPE_KIND_SPHERE) {
            if (ContainsPoint(*entry.m_Shape, pos)) {
                pick(entry.m_Name, entry.m_Attribute);
            }
        }
    }
    return attribute != nullptr ? attribute->c_str() : nullptr;
}

/** Moves every bounding shape of the name `name` to `pos`; false when there is none. */
bool Manager::setBoundingShapePos(const std::string& name, const math::Vec3& pos) {
    // Every shape of the name is moved.
    bool found = false;
    if (std::shared_ptr<collision::hit::CheckCTree> tree = GetMapTree()) {
        const CBShapeData& shapes = GetMapShapes(tree);
        for (u64 i = 0; i < shapes.CountObbs(); i++) {
            if (GetObb(shapes, i).m_Name == name) {
                LoadVector(&GetObb(shapes, i).m_Obb->m_Center, pos);
                found = true;
            }
        }
        for (u64 i = 0; i < shapes.CountAabbs(); i++) {
            if (GetAabb(shapes, i).m_Name == name) {
                LoadVector(&GetAabb(shapes, i).m_Aabb->m_CenterVec, pos);
                found = true;
            }
        }
    }
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (GmapCount(manager) != 0) {
        gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            collision::hit::ShapeObj* part = gmap->m_HitShape->FindShape(name);
            if (part->m_Active) {
                if (part->m_ShapeKind == collision::hit::SHAPE_KIND_OBB) {
                    part->MarkChanged();
                    part->GetShape<collision::shape::OBB>().matrix.SetTranslate(pos);
                    found = true;
                } else if (part->m_ShapeKind == collision::hit::SHAPE_KIND_SPHERE) {
                    part->MarkChanged();
                    LoadVector(&part->GetShape<collision::shape::Sphere>().center, pos);
                    found = true;
                }
            }
        }
    }
    return found;
}

bool Manager::addBoundingBox(const std::string& name, const math::Vec3& center, const math::Vec3& bounds,
                             const math::Mtx43& rotmtx, const std::string& group, const std::string& attribute) {
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (GmapCount(manager) == 0) {
        return false;
    }
    gmap::Gmap* gmap = manager->getGmap();
    if (gmap == nullptr || gmap->m_HitShape == nullptr) {
        return false;
    }
    collision::object::ObjRoot* hitShape = gmap->m_HitShape;
    collision::shape::OBB box;
    box.extent = bounds;
    box.matrix = rotmtx;
    box.matrix.SetTranslate(center);
    collision::hit::ShapeObj* shape = nullptr;
    {
        std::string_view nameView(name);
        std::string partName(nameView);
        std::string_view sv(partName);
        collision::hit::ShapeObj* raw = new collision::hit::ShapeObj();
        new (&raw->GetShape<collision::shape::OBB>()) collision::shape::OBB(box);
        raw->m_ShapeKind = collision::hit::SHAPE_KIND_OBB;
        raw->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<collision::shape::OBB>::s_Instance;
        std::unique_ptr<collision::hit::ShapeObj> boxShape(raw);
        collision::object::ObjRoot* root = hitShape;
        collision::hit::ShapeObj* part = root->m_Shapes.AddShape(std::move(boxShape));
        root->m_Changed = true;
        part->m_Name.assign(sv.data(), sv.size());
        part->m_Owner = root;
        root->m_Dirty = true;
        part->SetGroup(collision::hit::SHAPE_GROUP_AREA);
        part->m_CollideMask = AREA_COLLIDE_MASK;
        shape = part;
    }
    if (group.empty() && attribute.empty()) {
        return true;
    }
    m_Entries.push_back(Entry{name, group, attribute, shape});
    return true;
}

bool Manager::addBoundingSphere(const std::string& name, const math::Vec3& center, f32 radius,
                                const std::string& group, const std::string& attribute) {
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (GmapCount(manager) == 0) {
        return false;
    }
    gmap::Gmap* gmap = manager->getGmap();
    if (gmap == nullptr || gmap->m_HitShape == nullptr) {
        return false;
    }
    collision::shape::Sphere sphere;
    sphere.center = center;
    sphere.radius = radius;
    collision::hit::ShapeObj* shape = gmap->m_HitShape->addSphere(name, sphere, collision::hit::SHAPE_GROUP_AREA, AREA_COLLIDE_MASK);
    if (group.empty() && attribute.empty()) {
        return true;
    }
    m_Entries.push_back(Entry{name, group, attribute, shape});
    return true;
}

/** Turns the first bounding shape of the name `name` on or off. */
void Manager::setEnabledBoundingShape(std::string_view name, bool enabled) {
    if (std::shared_ptr<collision::hit::CheckCTree> tree = GetMapTree()) {
        const CBShapeData& shapes = GetMapShapes(tree);
        for (u64 i = 0; i < shapes.CountObbs(); i++) {
            if (GetObb(shapes, i).m_Name == name) {
                SetMark(GetObb(shapes, i).m_Mark, enabled);
                return;
            }
        }
        for (u64 i = 0; i < shapes.CountAabbs(); i++) {
            if (GetAabb(shapes, i).m_Name == name) {
                SetMark(GetAabb(shapes, i).m_Mark, enabled);
                return;
            }
        }
    }
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (GmapCount(manager) != 0) {
        gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            collision::hit::ShapeObj* part = gmap->m_HitShape->FindShape(name);
            if (part->m_Active &&
                (part->m_ShapeKind == collision::hit::SHAPE_KIND_SPHERE || part->m_ShapeKind == collision::hit::SHAPE_KIND_OBB)) {
                part->SetEnabled(enabled);
            }
        }
    }
}

}  // namespace col
}  // namespace fld
}  // namespace wld

namespace collision {
namespace object {

hit::ShapeObj* ObjRoot::addSphere(std::string_view name, const shape::Sphere& sphere, u32 group, u32 mask) {
    std::string partName(name);
    std::string_view sv(partName);
    hit::ShapeObj* raw = new hit::ShapeObj();
    new (&raw->GetShape<shape::Sphere>()) shape::Sphere(sphere);
    raw->m_ShapeKind = hit::SHAPE_KIND_SPHERE;
    raw->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<shape::Sphere>::s_Instance;
    std::unique_ptr<hit::ShapeObj> shape(raw);
    hit::ShapeObj* part = m_Shapes.AddShape(std::move(shape));
    m_Changed = true;
    part->m_Name.assign(sv.data(), sv.size());
    part->m_Owner = this;
    m_Dirty = true;
    part->SetGroup(group);
    part->m_CollideMask = mask;
    return part;
}

}  // namespace object
}  // namespace collision

// FAKE: explicit instantiations: the game keeps these pieces of libc++'s regex parser out of line, beside the
// regex nodes. Without __parse_assertion's the compiler makes a copy of it for the one literal pattern.
namespace {
using Regex = std::basic_regex<char>;
}  // namespace
template const char* Regex::__parse_grep<const char*>(const char*, const char*);
template const char* Regex::__parse_egrep<const char*>(const char*, const char*);
template const char* Regex::__parse_pattern_character<const char*>(const char*, const char*);
// Kept (possibly original): instantiated here, the file that has the code in main.
template const char* Regex::__parse_assertion<const char*>(const char*, const char*);
template const char* Regex::__parse_character_class_escape<const char*>(const char*, const char*);
template const char* Regex::__parse_expression_term<const char*>(const char*, const char*,
                                                                 std::__bracket_expression<char, std::regex_traits<char>>*);
template const char* Regex::__parse_equivalence_class<const char*>(const char*, const char*,
                                                                   std::__bracket_expression<char, std::regex_traits<char>>*);
template const char* Regex::__parse_collating_symbol<const char*>(const char*, const char*, std::string&);
template const char* Regex::__parse_one_char_or_coll_elem_RE<const char*>(const char*, const char*);
template const char* Regex::__parse_ORD_CHAR_ERE<const char*>(const char*, const char*);
template const char* Regex::__parse_QUOTED_CHAR_ERE<const char*>(const char*, const char*);
template std::regex_traits<char>::char_class_type std::regex_traits<char>::__lookup_classname<const char*>(
    const char*, const char*, bool, char) const;
template void std::__bracket_expression<char, std::regex_traits<char>>::__add_range(std::string, std::string);
