#pragma once

// The objects a character and its models hold that this source declares twice, each seen as its other class.

#include <typeinfo>

#include "collision/hit/shape_obj.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/shape_obj_ctrl.h"
#include "collision/object/obj_root.h"
#include "math/vector.h"
#include "nn/util/util_MathTypes.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"
#include "wld/chr/manager.h"
#include "wld/fld/data.h"

namespace wld {
namespace fld {

// FAKE: these pairs are one class each, declared twice: chr::HitObject and collision::hit::ShapeObjCtrl, chr::Owner
// and chr::Manager, and gfx::RuntimeTypeInfo and std::type_info. The functions
// below give the other view of an object.

/** The shape controller `ctrl` as a character holds it (Chr::m_HitObject). */
inline chr::HitObject* GetHitObject(collision::hit::ShapeObjCtrl* ctrl) {
    return reinterpret_cast<chr::HitObject*>(ctrl);
}

/** The character manager `manager` as what its characters belong to (Chr::m_Owner). */
inline chr::Owner* GetOwner(chr::Manager* manager) {
    return reinterpret_cast<chr::Owner*>(manager);
}

/** The access shape in the model record `model`: its type, size and offset. */
inline const chr::AccessShape* GetAccessShape(const data::ModelSet* model) {
    return reinterpret_cast<const chr::AccessShape*>(&model->m_AccessType);
}

/** `v` as the graphics code takes a point. */
// FAKE: the grass takes its points as three floats, of which a math::Vec3 is the first twelve bytes.
inline const nn::util::Float3& AsFloat3(const math::Vec3& v) {
    return reinterpret_cast<const nn::util::Float3&>(v);
}

/** What tells which kind of model `unit` holds (gfx::models::PeraChara or another). */
inline const std::type_info& GetTypeInfo(const base::ModelUnit* unit) {
    return *reinterpret_cast<const std::type_info*>(unit->m_TypeInfo);
}

}  // namespace fld
}  // namespace wld
