// The field's bounding shapes (wld::fld::col::Manager, 0x71003dae3c-0x71003df358).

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
#include "wld/fld/manager.h"

namespace wld {
namespace fld {
namespace col {

namespace {

static bool ContainsPoint(const BoundingShape& shape, const math::Vec3& pos) {
    if (shape.m_Type == BOUNDING_SHAPE_SPHERE) {
        const collision::shape::Sphere& sphere = shape.m_Sphere;
        return (pos - sphere.center).LengthSquared() < sphere.radius * sphere.radius;
    }
    if (shape.m_Type == BOUNDING_SHAPE_BOX) {
        const collision::shape::OBB& box = shape.m_Box;
        math::Mtx43 rotation = math::Mtx43::MakeTranspose(box.matrix);
        math::Vec3 local = rotation.TransformNormal(pos - box.GetCenter());
        const math::Vec3& extent = box.extent;
        return -extent.get_x() < local.get_x() && local.get_x() < extent.get_x() &&
               -extent.get_y() < local.get_y() && local.get_y() < extent.get_y() &&
               -extent.get_z() < local.get_z() && local.get_z() < extent.get_z();
    }
    return false;
}

// The boxes of the map's collision file. The tree is held while the shapes are read.
inline std::shared_ptr<collision::hit::CheckCTree> GetMapTree() {
    return g_CollisionScene->m_Scene->m_Tree;
}
inline const CBShapeData& GetMapShapes(const std::shared_ptr<collision::hit::CheckCTree>& tree) {
    return tree->m_MeshData->m_Scene->m_ShapeData;
}
inline CBShapeData::Shape GetObb(const CBShapeData& shapes, u64 i) {
    const CBShapeData::Shape& s = shapes.GetObb(i);
    return s;
}
inline CBShapeData::Shape GetAabb(const CBShapeData& shapes, u64 i) {
    const CBShapeData::Shape& s = shapes.GetAabb(i);
    return s;
}

// `pos` is inside the box `obb` grown by `expand` on each side.
inline bool ObbContains(const CBShapeData::Obb& obb, const math::Vec3& pos, f32 expand) {
    math::Vec3 d = pos - math::Vec3(obb.m_Center._v);
    math::Vec3 half = math::Vec3(obb.m_HalfSize._v) + math::Vec3(expand, expand, expand);
    f32 x = math::Vec3(obb.m_Axes[0]._v).Dot(d);
    f32 y = math::Vec3(obb.m_Axes[1]._v).Dot(d);
    f32 z = math::Vec3(obb.m_Axes[2]._v).Dot(d);
    return -half.get_x() < x && x < half.get_x() && -half.get_y() < y && y < half.get_y() &&
           -half.get_z() < z && z < half.get_z();
}

// `pos` is within the radius of `aabb` grown by `expand`.
inline bool AabbContains(const CBShapeData::Aabb& aabb, const math::Vec3& pos, f32 expand) {
    f32 radius = aabb.m_Radius + expand;
    return (pos - math::Vec3(aabb.m_Center.x, aabb.m_Center.y, aabb.m_Center.z)).LengthSquared() < radius * radius;
}

// The number the name of a shape holds (-1 without one): the highest wins in findAttribute.
inline s32 GetPriority(const std::string& name, const std::regex& number) {
    std::smatch match;
    return std::regex_search(name, match, number) ? std::stoi(match.str()) : -1;
}

}  // namespace

// 0x71003dae3c
Manager::~Manager() { finalize(); }

// 0x71003db030
void Manager::finalize() {
    if (m_Initialized) {
        m_Entries.clear();
        g_CollisionScene->unload();
        m_Initialized = false;
    }
}

// 0x71003db170
void Manager::clear() { m_Entries.clear(); }

// 0x71003db250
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
    if (manager->m_ChrList.size() != 0) {
        gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            BoundingShape* part = reinterpret_cast<BoundingShape*>(gmap->m_HitShape->findPart(name));
            if (part->m_Active) {
                return part->m_Group == SHAPE_GROUP_MAP;
            }
        }
    }
    return false;
}

// 0x71003db6d4
math::Vec3 Manager::getBoundingShapePos(const std::string& name) {
    std::shared_ptr<collision::hit::CheckCTree> tree = GetMapTree();
    if (tree != nullptr) {
        const CBShapeData& shapes = GetMapShapes(tree);
        for (u64 i = 0; i < shapes.CountObbs(); i++) {
            if (GetObb(shapes, i).m_Name == name) {
                return math::Vec3(GetObb(shapes, i).m_Obb->m_Center._v);
            }
        }
        for (u64 i = 0; i < shapes.CountAabbs(); i++) {
            if (GetAabb(shapes, i).m_Name == name) {
                return *reinterpret_cast<const math::Vec3*>(&GetAabb(shapes, i).m_Aabb->m_Center);
            }
        }
    }
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (manager->m_ChrList.size() != 0) {
        gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            BoundingShape* part = reinterpret_cast<BoundingShape*>(gmap->m_HitShape->findPart(name));
            if (part->m_Active) {
                if (part->m_Type == BOUNDING_SHAPE_SPHERE) {
                    part->markRead();
                    return part->m_Sphere.center;
                }
                if (part->m_Type == BOUNDING_SHAPE_BOX) {
                    part->markRead();
                    return part->m_Box.GetCenter();
                }
            }
        }
    }
    return math::Vec3(__builtin_nanf(""), __builtin_nanf(""), __builtin_nanf(""));
}

// 0x71003dbd1c
math::Vec3 Manager::getBoundingShapeSize(const std::string& name) {
    std::shared_ptr<collision::hit::CheckCTree> tree = GetMapTree();
    if (tree != nullptr) {
        const CBShapeData& shapes = GetMapShapes(tree);
        for (u64 i = 0; i < shapes.CountObbs(); i++) {
            if (GetObb(shapes, i).m_Name == name) {
                return math::Vec3(GetObb(shapes, i).m_Obb->m_HalfSize._v);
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
    if (manager->m_ChrList.size() != 0) {
        gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            BoundingShape* part = reinterpret_cast<BoundingShape*>(gmap->m_HitShape->findPart(name));
            if (part->m_Active) {
                if (part->m_Type == BOUNDING_SHAPE_SPHERE) {
                    part->markRead();
                    f32 radius = part->m_Sphere.radius;
                    return math::Vec3(radius, radius, radius);
                }
                if (part->m_Type == BOUNDING_SHAPE_BOX) {
                    part->markRead();
                    return part->m_Box.extent;
                }
            }
        }
    }
    return math::Vec3(__builtin_nanf(""), __builtin_nanf(""), __builtin_nanf(""));
}

// 0x71003dc3c8
bool Manager::isContainBoundingBox(const std::string& name, const math::Vec3& pos, f32 expand) {
    std::shared_ptr<collision::hit::CheckCTree> tree = GetMapTree();
    if (tree != nullptr) {
        const CBShapeData& shapes = GetMapShapes(tree);
        for (u64 i = 0; i < shapes.CountObbs(); i++) {
            if (GetObb(shapes, i).m_Name == name) {
                if (ObbContains(*GetObb(shapes, i).m_Obb, pos, expand)) {
                    return true;
                }
            }
        }
        for (u64 i = 0; i < shapes.CountAabbs(); i++) {
            if (GetAabb(shapes, i).m_Name == name) {
                if (AabbContains(*GetAabb(shapes, i).m_Aabb, pos, expand)) {
                    return true;
                }
            }
        }
    }
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (manager->m_ChrList.size() != 0) {
        gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            collision::object::ObjRoot* obj = reinterpret_cast<collision::object::ObjRoot*>(gmap->m_HitShape);
            for (const std::unique_ptr<collision::hit::ShapeObj>& shape : obj->m_Shapes) {
                if (shape->m_Name != name) {
                    continue;
                }
                if (shape->m_ShapeKind == collision::hit::SHAPE_KIND_SPHERE) {
                    shape->MarkChanged();
                    const collision::shape::Sphere& sphere = shape->GetShape<collision::shape::Sphere>();
                    f32 radius = sphere.radius + expand;
                    if ((pos - sphere.center).LengthSquared() < radius * radius) {
                        return true;
                    }
                } else if (shape->m_ShapeKind == collision::hit::SHAPE_KIND_OBB) {
                    shape->MarkChanged();
                    const collision::shape::OBB& box = shape->GetShape<collision::shape::OBB>();
                    math::Mtx43 rotation = math::Mtx43::MakeTranspose(box.matrix);
                    math::Vec3 local = rotation.TransformNormal(pos - box.GetCenter());
                    math::Vec3 extent = math::Vec3(expand, expand, expand) + box.extent;
                    if (-extent.get_x() < local.get_x() && local.get_x() < extent.get_x() &&
                        -extent.get_y() < local.get_y() && local.get_y() < extent.get_y() &&
                        -extent.get_z() < local.get_z() && local.get_z() < extent.get_z()) {
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

// 0x71003dcc1c
std::string_view Manager::findHitShape(const std::string& keyword, const math::Vec3& pos, f32 expand) {
    std::shared_ptr<collision::hit::CheckCTree> tree = GetMapTree();
    if (tree != nullptr) {
        const CBShapeData& shapes = GetMapShapes(tree);
        for (u64 i = 0; i < shapes.CountObbs(); i++) {
            if (GetObb(shapes, i).m_Name.find(keyword) == std::string::npos) {
                continue;
            }
            if (ObbContains(*GetObb(shapes, i).m_Obb, pos, expand)) {
                // TODO: the returned view points into the name pool of the shape data; the
                // original reads it from the shape's index (0x71003dcc1c +0x380).
                return std::string_view(GetObb(shapes, i).m_Name);  // TODO: dangles; see above
            }
        }
        for (u64 i = 0; i < shapes.CountAabbs(); i++) {
            if (GetAabb(shapes, i).m_Name.find(keyword) == std::string::npos) {
                continue;
            }
            if (AabbContains(*GetAabb(shapes, i).m_Aabb, pos, expand)) {
                return std::string_view(GetAabb(shapes, i).m_Name);  // TODO: dangles; see above
            }
        }
    }
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (manager->m_ChrList.size() != 0) {
        gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            collision::object::ObjRoot* obj = reinterpret_cast<collision::object::ObjRoot*>(gmap->m_HitShape);
            for (const std::unique_ptr<collision::hit::ShapeObj>& shape : obj->m_Shapes) {
                if (shape->m_Name.find(keyword) == std::string::npos) {
                    continue;
                }
                if (shape->m_ShapeKind == collision::hit::SHAPE_KIND_SPHERE) {
                    shape->MarkChanged();
                    const collision::shape::Sphere& sphere = shape->GetShape<collision::shape::Sphere>();
                    if ((pos - sphere.center).LengthSquared() < sphere.radius * sphere.radius) {
                        return shape->m_Name;
                    }
                } else if (shape->m_ShapeKind == collision::hit::SHAPE_KIND_OBB) {
                    shape->MarkChanged();
                    const collision::shape::OBB& box = shape->GetShape<collision::shape::OBB>();
                    math::Mtx43 rotation = math::Mtx43::MakeTranspose(box.matrix);
                    math::Vec3 local = rotation.TransformNormal(pos - box.GetCenter());
                    math::Vec3 extent = math::Vec3(expand, expand, expand) + box.extent;
                    if (-extent.get_x() < local.get_x() && local.get_x() < extent.get_x() &&
                        -extent.get_y() < local.get_y() && local.get_y() < extent.get_y() &&
                        -extent.get_z() < local.get_z() && local.get_z() < extent.get_z()) {
                        return shape->m_Name;
                    }
                }
            }
        }
    }
    return "";
}

// 0x71003dd5fc
const char* Manager::findAttribute(const math::Vec3& pos) {
    gmap::Gmap* gmap = fld::g_Manager->m_GmapManager->getGmap();
    if (gmap == nullptr || gmap->m_HitShape == nullptr) {
        return nullptr;
    }
    s32 best = -2;
    const std::string* attribute = nullptr;
    static const std::regex s_Number("\\d+");
    // 0x71003dd900
    auto pick = [&best, &attribute](const Entry& entry) {
        s32 priority = GetPriority(entry.m_Name, s_Number);
        if (best < priority) {
            attribute = &entry.m_Attribute;
            best = priority;
        }
    };
    for (Entry& entry : m_Entries) {
        if (entry.m_Attribute.empty() || entry.m_Shape == nullptr) {
            continue;
        }
        if (entry.m_Shape->m_Type == BOUNDING_SHAPE_SPHERE) {
            if (ContainsPoint(*entry.m_Shape, pos)) {
                pick(entry);
            }
        } else if (entry.m_Shape->m_Type == BOUNDING_SHAPE_BOX) {
            if (ContainsPoint(*entry.m_Shape, pos)) {
                pick(entry);
            }
        }
    }
    return attribute != nullptr ? attribute->c_str() : nullptr;
}

// 0x71003ddd0c
bool Manager::setBoundingShapePos(const std::string& name, const math::Vec3& pos) {
    std::shared_ptr<collision::hit::CheckCTree> tree = GetMapTree();
    if (tree != nullptr) {
        const CBShapeData& shapes = GetMapShapes(tree);
        for (u64 i = 0; i < shapes.CountObbs(); i++) {
            if (GetObb(shapes, i).m_Name == name) {
                CBShapeData::Obb* obb = GetObb(shapes, i).m_Obb;
                obb->m_Center._v = pos._v;
                return true;
            }
        }
        for (u64 i = 0; i < shapes.CountAabbs(); i++) {
            if (GetAabb(shapes, i).m_Name == name) {
                CBShapeData::Aabb* aabb = GetAabb(shapes, i).m_Aabb;
                *reinterpret_cast<math::Vec3*>(&aabb->m_Center) = pos;
                return true;
            }
        }
    }
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (manager->m_ChrList.size() != 0) {
        gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            BoundingShape* part = reinterpret_cast<BoundingShape*>(gmap->m_HitShape->findPart(name));
            if (part->m_Active) {
                if (part->m_Type == BOUNDING_SHAPE_SPHERE) {
                    part->markRead();
                    part->m_Sphere.center = pos;
                    return true;
                }
                if (part->m_Type == BOUNDING_SHAPE_BOX) {
                    part->markRead();
                    part->m_Box.matrix.SetTranslate(pos);
                    return true;
                }
            }
        }
    }
    return false;
}

// 0x71003de3e4
bool Manager::addBoundingBox(const std::string& name, const math::Vec3& center, const math::Vec3& bounds,
                             const math::Mtx43& rotmtx, const std::string& group, const std::string& attribute) {
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (manager->m_ChrList.size() == 0) {
        return false;
    }
    gmap::Gmap* gmap = manager->getGmap();
    if (gmap == nullptr || gmap->m_HitShape == nullptr) {
        return false;
    }
    chr::HitShape* hitShape = gmap->m_HitShape;
    std::string partName(name);
    // The box part, built as chr::HitShape::addSphere builds a sphere (inline here).
    // FAKE: HitShape::Part and BoundingShape are one class mapped twice (see col/manager.h).
    std::unique_ptr<BoundingShape> part(new BoundingShape());
    part->m_Enabled = true;
    part->m_Active = true;
    part->m_Box.extent = bounds;
    part->m_Box.matrix = rotmtx;
    part->m_Box.matrix.SetTranslate(center);
    part->m_Type = BOUNDING_SHAPE_BOX;
    // TODO: m_Kind is the box kind's static object (see addSphere).
    BoundingShape* shape = reinterpret_cast<BoundingShape*>(
        hitShape->parts.emplace_back(reinterpret_cast<chr::HitShape::Part*>(part.release())));
    hitShape->sizeRead = true;
    shape->m_Name.assign(partName.c_str());
    shape->m_Owner = hitShape;
    hitShape->dirty = true;
    shape->m_Group = SHAPE_GROUP_MAP;
    if (shape->m_Owner != nullptr) {
        shape->m_Owner->dirty = true;
    }
    shape->m_Mask = SHAPE_MASK_MAP;
    if (group.empty() && attribute.empty()) {
        return true;
    }
    m_Entries.push_back(Entry{name, group, attribute, shape});
    return true;
}

// 0x71003deaac
bool Manager::addBoundingSphere(const std::string& name, const math::Vec3& center, f32 radius,
                                const std::string& group, const std::string& attribute) {
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (manager->m_ChrList.size() == 0) {
        return false;
    }
    gmap::Gmap* gmap = manager->getGmap();
    if (gmap == nullptr || gmap->m_HitShape == nullptr) {
        return false;
    }
    collision::shape::Sphere sphere;
    sphere.center = center;
    sphere.radius = radius;
    // FAKE: HitShape::Part and BoundingShape are one class mapped twice (see col/manager.h).
    BoundingShape* shape = reinterpret_cast<BoundingShape*>(
        gmap->m_HitShape->addSphere(name, sphere, SHAPE_GROUP_MAP, SHAPE_MASK_MAP));
    if (group.empty() && attribute.empty()) {
        return true;
    }
    m_Entries.push_back(Entry{name, group, attribute, shape});
    return true;
}

// 0x71003deec8
void Manager::setEnabledBoundingShape(std::string_view name, bool enabled) {
    std::shared_ptr<collision::hit::CheckCTree> tree = GetMapTree();
    if (tree != nullptr) {
        const CBShapeData& shapes = GetMapShapes(tree);
        for (u64 i = 0; i < shapes.CountObbs(); i++) {
            if (GetObb(shapes, i).m_Name == name) {
                u8* mark = GetObb(shapes, i).m_Mark;
                *mark = (*mark & ~1) | (enabled ? 1 : 0);
                return;
            }
        }
        for (u64 i = 0; i < shapes.CountAabbs(); i++) {
            if (GetAabb(shapes, i).m_Name == name) {
                u8* mark = GetAabb(shapes, i).m_Mark;
                *mark = (*mark & ~1) | (enabled ? 1 : 0);
                return;
            }
        }
    }
    gmap::Manager* manager = fld::g_Manager->m_GmapManager;
    if (manager->m_ChrList.size() != 0) {
        gmap::Gmap* gmap = manager->getGmap();
        if (gmap != nullptr && gmap->m_HitShape != nullptr) {
            BoundingShape* part = reinterpret_cast<BoundingShape*>(gmap->m_HitShape->findPart(name));
            if (part->m_Active &&
                (part->m_Type == BOUNDING_SHAPE_SPHERE || part->m_Type == BOUNDING_SHAPE_BOX)) {
                part->m_Enabled = enabled;
            }
        }
    }
}

}  // namespace col
}  // namespace fld

namespace chr {

// 0x71003dec88
HitShape::Part* HitShape::addSphere(std::string_view name, const collision::shape::Sphere& sphere, u32 group,
                                    u32 mask) {
    std::string partName(name);
    // FAKE: HitShape::Part and BoundingShape are one class mapped twice (see col/manager.h).
    std::unique_ptr<fld::col::BoundingShape> shape(new fld::col::BoundingShape());
    shape->m_Enabled = true;
    shape->m_Active = true;
    shape->m_Sphere = sphere;
    shape->m_Type = fld::col::BOUNDING_SHAPE_SPHERE;
    // TODO: m_Kind is the sphere kind's static object (GOT 0x7100f0bfc8 -> 0x7100eb97f0), and the
    // part's other members get the constructor's defaults (0xff at 0x98-0xa7, FLT_MAX at 0xc0).
    fld::col::BoundingShape& part = *reinterpret_cast<fld::col::BoundingShape*>(
        parts.emplace_back(reinterpret_cast<Part*>(shape.release())));
    sizeRead = true;
    part.m_Name.assign(partName.c_str());
    part.m_Owner = this;
    dirty = true;
    part.m_Group = group;
    if (part.m_Owner != nullptr) {
        part.m_Owner->dirty = true;
    }
    part.m_Mask = mask;
    return reinterpret_cast<Part*>(&part);
}

}  // namespace chr
}  // namespace wld
