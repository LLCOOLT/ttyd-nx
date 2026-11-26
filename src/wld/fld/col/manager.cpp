// The field's bounding shapes (wld::fld::col::Manager, 0x71003dae3c-0x71003df358).

#include "wld/fld/col/manager.h"

#include <regex>
#include <string>

#include "math/matrix.h"
#include "wld/chr/chr.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"

namespace wld {
namespace fld {
namespace col {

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

const char* Manager::findAttribute(const math::Vec3& pos) {
    gmap::Gmap* gmap = g_Manager->m_GmapManager->getGmap();
    if (gmap == nullptr || gmap->m_HitShape == nullptr) {
        return nullptr;
    }
    s32 best = -2;
    const std::string* attribute = nullptr;
    static const std::regex s_Number("\\d+");
    // The number in the shape's name (-1 without one); the highest wins.
    auto pick = [&best, &attribute](const std::string& name, const std::string& value) {
        std::smatch match;
        s32 priority = std::regex_search(name, match, s_Number) ? std::stoi(match.str()) : -1;
        if (best < priority) {
            attribute = &value;
            best = priority;
        }
    };
    for (Entry& entry : m_Entries) {
        if (entry.m_Attribute.empty() || entry.m_Shape == nullptr) {
            continue;
        }
        if (ContainsPoint(*entry.m_Shape, pos)) {
            pick(entry.m_Name, entry.m_Attribute);
        }
    }
    return attribute != nullptr ? attribute->c_str() : nullptr;
}

}  // namespace col
}  // namespace fld
}  // namespace wld
