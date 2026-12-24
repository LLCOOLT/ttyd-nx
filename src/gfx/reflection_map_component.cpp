// gfx::ReflectionMapComponent: the shapes of a model that reflect a picture of their own.

#include "gfx/reflection_map_component.h"

#include <cmath>
#include <cstring>
#include <new>
#include <string>

#include "gfx/camera.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "global/c_model_wii_u.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"

namespace nn {
namespace g3d {

/** The bone's user data called `name`, null when it has none. */
inline const ResUserData* ResBone::FindUserDataInline(const char* name) const {
    if (m_pUserDataDic == nullptr) {
        return nullptr;
    }
    int index = m_pUserDataDic->FindIndex(name);
    // FAKE: an atomic load, which is the same instruction as a plain one; it is not moved before the test.
    return index == -1 ? nullptr : &__atomic_load_n(&m_pUserDataArray, __ATOMIC_RELAXED)[index];
}

}  // namespace g3d
}  // namespace nn

namespace gfx {

ReflectionMapComponent::~ReflectionMapComponent() {}

/** Culls the shapes with OPTION_VIEW_CULLING outside the scene camera's view. */
void ReflectionMapComponent::calc() {
    for (Shape& shape : m_Shapes) {
        shape.m_IsCulled = false;
    }
    if (m_Model->isHidden()) {
        return;
    }
    const cam::RenderView& view = m_Model->m_Scene->m_Camera->m_RenderView;
    for (Shape& shape : m_Shapes) {
        if (!(shape.m_Options & OPTION_VIEW_CULLING)) {
            continue;
        }
        nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
        const nn::g3d::Sphere* bounding = g3d->GetShape(shape.m_ShapeIndex)->GetBounding();
        if (bounding != nullptr) {
            shape.m_IsCulled = !view.TestIntersection(*bounding);
        }
    }
}

/** The value after "key=" in `entry`, split as the bone's "ReflectionMap" user data values are. */
static inline void SplitValue(const std::string& entry, std::string& key, std::string& value) {
    std::string* part = &key;
    size_t length = entry.size();
    const char* text = entry.data();
    for (size_t i = 0; i < length; i++) {
        char c = text[i];
        if (c == '=') {
            part = &value;
        } else {
            part->push_back(c);
        }
    }
}

/**
 * Adds shape `shapeIndex` of `model` with the "ReflectionMap" user data of the shape's bone (only the
 * TYPE_PLANE "_a0" sampler is looked up in its material).
 */
void ReflectionMapComponent::addShape(models::DefaultObj* model, s32 shapeIndex) {
    if (m_Model == nullptr) {
        m_Model = model;
    }
    nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    const nn::g3d::ShapeObj* shapeObj = g3d->GetShape(shapeIndex);
    const nn::g3d::ResModel* resModel = static_cast<const nn::g3d::ResModel*>(m_Model->getResFile());
    const nn::g3d::ResSkeleton* skeleton = resModel->GetSkeleton();
    // The reflection map's values are the user data of the shape's bone.
    s32 boneIndex = shapeObj->GetResource()->GetBoneIndex();
    const nn::g3d::ResBone* bone = skeleton->GetBone(boneIndex);
    const nn::g3d::ResUserData* data = bone->FindUserDataInline("ReflectionMap");

    Shape shape;
    shape.m_ShapeIndex = shapeIndex;
    shape.m_Targets = TARGET_BASE | TARGET_COATING;
    // FAKE: the names and the flag are already empty and false here; clearing them again changes nothing.
    for (std::string& name : shape.m_TextureNames) {
        new (&name) std::string();
    }
    shape.m_IsCulled = false;

    bool targetSet = false;
    // BUG: no test for a bone without the data: the count is read through the null pointer.
    for (s32 i = 0; i < data->GetCount(); i++) {
        std::string entry(data->GetString()[i]->chars);
        std::string key;
        std::string value;
        SplitValue(entry, key, value);
        if (key == "Type") {
            if (value == "Cube") {
                shape.m_Type = TYPE_CUBE;
            } else if (value == "Plane") {
                shape.m_Type = TYPE_PLANE;
            }
        } else if (key == "Target") {
            // The first Target replaces the defaults; later ones add to them.
            if (!targetSet) {
                shape.m_Targets = 0;
            }
            if (value == "Base") {
                shape.m_Targets |= TARGET_BASE;
            } else if (value == "Coating") {
                shape.m_Targets |= TARGET_COATING;
            } else if (value == "ReflectionFace") {
                shape.m_Targets |= TARGET_REFLECTION_FACE;
            } else if (value == "SSR_Stop") {
                shape.m_Targets |= TARGET_SSR_STOP;
            } else if (value == "SSR_End") {
                shape.m_Targets |= TARGET_SSR_END;
            } else if (value == "SSR_Image") {
                shape.m_Targets |= TARGET_SSR_IMAGE;
            } else if (value == "SSR_AddImage") {
                shape.m_Targets |= TARGET_SSR_IMAGE;
                shape.m_Options |= OPTION_SSR_ADD_IMAGE;
            }
            targetSet = true;
        } else if (key == "BakeShadow") {
            if (value == "True") {
                shape.m_Options |= OPTION_BAKE_SHADOW;
            }
        } else if (key == "DynamicShadow") {
            if (value == "True") {
                shape.m_Options |= OPTION_DYNAMIC_SHADOW;
            }
        } else if (key == "Specular") {
            shape.m_TextureNames[0] = value;
        } else if (key == "Diffuse") {
            shape.m_TextureNames[1] = value;
        } else if (key == "Metal") {
            shape.m_TextureNames[2] = value;
        } else if (key == "Culling") {
            if (value == "ViewCulling") {
                shape.m_Options |= OPTION_VIEW_CULLING;
            }
        } else if (key == "Face") {
            if (value == "Back") {
                shape.m_Face = FACE_BACK;
            } else if (value == "Both") {
                shape.m_Face = FACE_BOTH;
            }
        } else if (key == "Range") {
            if (value == "Short") {
                shape.m_Range = RANGE_SHORT;
            } else if (value == "NoFade") {
                shape.m_Range = RANGE_NO_FADE;
            }
        }
    }

    if (shape.m_Type == TYPE_PLANE) {
        // The plane map is drawn into the material's "_a0" sampler.
        shape.m_SamplerIndex = -1;
        const nn::g3d::MaterialObj* material = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())
                                                   ->GetMaterial(shapeObj->GetResource()->GetMaterialIndex());
        for (s32 j = 0; j < material->GetResource()->GetSamplerCount(); j++) {
            if (std::strcmp(material->GetResource()->GetSamplerName(j), "_a0") == 0) {
                shape.m_SamplerIndex = j;
            }
        }
    }

    if (shape.m_Type == TYPE_CUBE) {
        // The cube map is captured at the sibling bone whose name has "CapturePoint" in it.
        s32 parent = bone->GetParentIndex();
        shape.m_ParentBone = parent;
        s32 boneCount = skeleton->GetBoneCount();
        for (s32 j = 0; j < boneCount; j++) {
            const nn::g3d::ResBone* sibling = skeleton->GetBone(j);
            if (sibling == bone || sibling->GetParentIndex() != parent) {
                continue;
            }
            std::string name(sibling->GetName());
            if (name.find("CapturePoint") != std::string::npos) {
                shape.m_CaptureBone = j;
                break;
            }
        }
    }

    m_Shapes.emplace_back(shape);
}

/** The correction of the octant approximation per half degree. */
static const f32 angleABTBL[] = {
    1.0f,
    1.273187f,
    1.27303f,
    1.272768f,
    1.272402f,
    1.271932f,
    1.271358f,
    1.270681f,
    1.269902f,
    1.269021f,
    1.268038f,
    1.266956f,
    1.265774f,
    1.2644939f,
    1.263116f,
    1.2616431f,
    1.260075f,
    1.258413f,
    1.256659f,
    1.254815f,
    1.2528811f,
    1.250859f,
    1.248752f,
    1.24656f,
    1.244285f,
    1.2419291f,
    1.239494f,
    1.236981f,
    1.234393f,
    1.2317311f,
    1.228997f,
    1.226192f,
    1.22332f,
    1.220382f,
    1.217379f,
    1.2143151f,
    1.211189f,
    1.208006f,
    1.204766f,
    1.201471f,
    1.1981241f,
    1.1947269f,
    1.191281f,
    1.1877871f,
    1.18425f,
    1.180669f,
    1.177047f,
    1.173386f,
    1.169687f,
    1.165952f,
    1.162184f,
    1.158384f,
    1.1545531f,
    1.1506931f,
    1.146806f,
    1.142893f,
    1.138957f,
    1.134998f,
    1.131018f,
    1.127019f,
    1.1230021f,
    1.118969f,
    1.11492f,
    1.110858f,
    1.106783f,
    1.102697f,
    1.098601f,
    1.094496f,
    1.090384f,
    1.086266f,
    1.082142f,
    1.078014f,
    1.0738831f,
    1.06975f,
    1.065616f,
    1.061482f,
    1.057348f,
    1.053216f,
    1.049087f,
    1.04496f,
    1.040838f,
    1.036721f,
    1.0326101f,
    1.028504f,
    1.024406f,
    1.020316f,
    1.016234f,
    1.0121599f,
    1.0080971f,
    1.004043f,
    1.0f,
};

/** Rounds half away from zero. */
static inline s32 RoundHalfAway(f32 x) {
    if (x >= 0.0f) {
        return (s32)(x + 0.5f);
    }
    return -(s32)(0.5f - x);
}

/** The direction of (x, z) in degrees, 0 to 360, from a table as angleABf does it. */
static inline f32 DirectionAngle(f32 x, f32 z) {
    f32 xabs = std::fabs(x);
    f32 zabs = std::fabs(z);
    f32 corrected;
    if (!(xabs > zabs)) {
        if (z == 0.0f) {
            return 0.0f;
        }
        f32 approx = (xabs / zabs) * 45.0f;
        corrected = approx * angleABTBL[RoundHalfAway(approx + approx)];
        if (z >= 0.0f) {
            if (x >= 0.0f) {
                return 180.0f - corrected;
            }
            return corrected + 180.0f;
        }
        if (x >= 0.0f) {
            return corrected;
        }
        return 360.0f - corrected;
    }
    f32 approx = (zabs / xabs) * 45.0f;
    corrected = approx * angleABTBL[RoundHalfAway(approx + approx)];
    if (x >= 0.0f) {
        if (z >= 0.0f) {
            return corrected + 90.0f;
        }
        return 90.0f - corrected;
    }
    if (z >= 0.0f) {
        return 270.0f - corrected;
    }
    return corrected + 270.0f;
}

/** The angle about y of the matrix's -z axis. */
static inline f32 GetForwardAngle(const nn::util::MatrixRowMajor4x3fType& mtx) {
    float32x4x4_t rows = mtx._m;
    float32x4_t forward = nn::util::neon::VectorNegate(nn::util::Vector3f::ConstantUnitZ._v);
    float32x4_t direction = nn::util::neon::VectorTransformNormal(forward, rows);
    return DirectionAngle(vgetq_lane_f32(direction, 0), vgetq_lane_f32(direction, 2));
}

/** The angle about y of the -z axis of a bone's local matrix. */
static inline f32 GetLocalForwardAngle(const nn::util::MatrixRowMajor4x3fType& mtx) {
    float32x4_t forward = nn::util::neon::VectorNegate(nn::util::Vector3f::ConstantUnitZ._v);
    float32x4_t direction = nn::util::neon::VectorTransformNormal(forward, mtx._m);
    return DirectionAngle(vgetq_lane_f32(direction, 0), vgetq_lane_f32(direction, 2));
}

/**
 * The position of the shape's capture bone (xyz) and the angle between it and its parent bone about y (w).
 */
float32x4_t ReflectionMapComponent::getCapturePoint(const Shape& shape) const {
    const s32 capture = shape.m_CaptureBone;
    const nn::g3d::SkeletonObj* skeleton =
        static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetSkeleton();
    float32x4_t pos = skeleton->GetWorldMtxArray()[capture]._m.val[3];
    f32 parentAngle = GetForwardAngle(
        static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetSkeleton()->GetWorldMtxArray()[shape.m_ParentBone]);
    f32 boneAngle = GetLocalForwardAngle(
        static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetSkeleton()->GetLocalMtxArray()[capture].mtx);
    f32 angle = std::fmod((parentAngle + 0.0f) - boneAngle, 360.0f);
    angle = std::fmod(angle + 360.0f, 360.0f);
    float32x2_t high = {vgetq_lane_f32(pos, 2), angle + 0.0f};
    return vcombine_f32(vget_low_f32(pos), high);
}

}  // namespace gfx
