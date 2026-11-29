// gfx::models::BatchObj.

#include "gfx/models/batch_obj.h"

#include <cstring>
#include <functional>
#include <string>

#include "gfx/camera.h"
#include "gfx/command_buffer.h"
#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "nn/g3d/g3d_Bounding.h"
#include "nn/g3d/g3d_ResShader.h"
#include "nn/util/util_MathTypes.h"

namespace gfx {
namespace models {

static_assert(offsetof(BatchObj, m_Memory) == 0x5d8, "");
static_assert(offsetof(BatchObj, m_Model) == 0x5e8, "");
static_assert(offsetof(BatchObj, m_Groups) == 0x5f8, "");
static_assert(offsetof(BatchObj, m_Instances) == 0x610, "");
static_assert(offsetof(BatchObj, m_InstanceCount) == 0x628, "");
static_assert(offsetof(BatchObj, m_Shader) == 0x630, "");
static_assert(offsetof(BatchObj, m_Matrices) == 0x640, "");
static_assert(offsetof(BatchObj, m_Materials) == 0x6e0, "");
static_assert(sizeof(BatchObj::Group) == 0x14, "");
static_assert(sizeof(BatchObj::Instance) == 0xb0, "");

namespace {

// What the vertex and pixel shaders read at slot 9: each instance's world matrix and the matrix
// its normals are turned by (main's RTTI names the type).
struct MatricesBlock {
    nn::util::FloatColumnMajor4x3 m_World[BatchObj::INSTANCE_MAX];   // 0x0000
    nn::util::FloatColumnMajor4x3 m_Normal[BatchObj::INSTANCE_MAX];  // 0x6000
};

// Slot 10: three rows of material constants per instance.
struct MaterialsBlock {
    nn::util::Float4 m_Rows[BatchObj::INSTANCE_MAX][3];  // 0x0000
};

// The m_UpdateFlags bits calcWorld culls by (provisional names).
const u64 UPDATE_CULLS_BY_DISTANCE = 1 << 13;
const u64 UPDATE_CULLS_BY_FRUSTUM = 1 << 14;

// The collect type the batch draws for.
const CollectType COLLECT_BATCH = static_cast<CollectType>(9);

}  // namespace

// 0x7100388aec
BatchObj::BatchObj(Manager& manager, ::util::PtrHolder<SceneObj> scene, const ModelObj::InitArg& arg)
    : ModelObj(&manager, scene.get(), arg.m_Name != nullptr ? arg.m_Name : "<noname>") {
    m_Memory = nullptr;
    m_Source = nullptr;
    m_Model = nullptr;
    m_Radius = 1.0f;
    m_InstanceCount = 0;
    m_TiltsBySway = false;
    m_SwayScale = 0.01f;
    m_Offset._v = vdupq_n_f32(0.0f);
    m_CollectType = 1;

    GpuMemory::InitArg memoryArg;
    memoryArg.m_Name = "Pool_BatchObj";
    memoryArg.m_Property = 0x22;
    memoryArg.m_Size = 0x24000;
    m_Memory = new GpuMemory(m_Manager, memoryArg);
    m_Manager->addGpuMemory(m_Memory);

    m_Matrices.initialize(m_Memory, sizeof(MatricesBlock));
    m_Matrices.fill<MatricesBlock>([](MatricesBlock* block) {
        for (s32 i = 0; i < INSTANCE_MAX; i++) {
            nn::util::MatrixStore(&block->m_World[i], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
            nn::util::MatrixStore(&block->m_Normal[i], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        }
    });
    m_Materials.initialize(m_Memory, sizeof(MaterialsBlock));
    m_Materials.fill<MaterialsBlock>([](MaterialsBlock* block) {
        for (s32 i = 0; i < INSTANCE_MAX; i++) {
            for (s32 row = 0; row < 3; row++) {
                nn::util::VectorStore(&block->m_Rows[i][row], nn::util::Vector4f::ConstantZero);
            }
        }
    });
}

// 0x71003890fc
BatchObj::~BatchObj() {
    m_Matrices.finalize();
    m_Materials.finalize();
    m_Memory->destroy();
}

// 0x71003892f0
void BatchObj::calc() {
    m_InstanceCount = 0;
}

// 0x7100389300
void BatchObj::calcWorld() {
    // Both buffers move on even when nothing is written.
    MatricesBlock* matrices = m_Matrices.map<MatricesBlock>();
    MaterialsBlock* materials = m_Materials.map<MaterialsBlock>();
    // FAKE? main flips the two currents first and maps only when the batch is shown; map() does
    // both at once.
    if (isHidden() || (m_Source != nullptr && m_Source->isHidden())) {
        return;
    }

    Camera* camera = m_Scene != nullptr ? m_Scene->m_Camera : nullptr;
    bool hasCamera = camera != nullptr;
    u64 flags = m_Manager->m_UpdateFlags;
    s32 first = 0;
    for (Group& group : m_Groups) {
        s32 count = group.m_Count;
        if (m_Source != nullptr) {
            if (!m_Source->isShapeVisible(group.m_Shape)) {
                first += count;
                continue;
            }
            if (hasCamera && (flags & UPDATE_CULLS_BY_FRUSTUM) != 0) {
                float32x4_t bounds = m_Source->getShapeBoundingSphere(group.m_Shape);
                nn::g3d::Sphere sphere;
                sphere.center._v = bounds;
                sphere.radius = vgetq_lane_f32(bounds, 3);
                if (!camera->m_RenderView.TestIntersection(sphere)) {
                    first += count;
                    continue;
                }
            }
        }

        bool cullsBehind = false;
        bool cullsByDistance = false;
        if ((flags & UPDATE_CULLS_BY_DISTANCE) != 0) {
            cullsBehind = group.m_CullsBehind && hasCamera;
            cullsByDistance = group.m_CullsByDistance && hasCamera;
        }
        f32 cullDistance = group.m_CullDistance;

        for (s32 i = 0; i < group.m_Count; i++) {
            Instance& instance = m_Instances[first + i];
            if (!instance.m_IsVisible) {
                continue;
            }
            float32x4x4_t bone = m_Source != nullptr ? m_Source->getShapeMatrix(group.m_Shape)._m
                                                     : nn::util::MatrixRowMajor4x3f::ConstantIdentity._m;
            float32x4_t position = nn::util::neon::VectorTransform(instance.m_Matrix._m.val[3], bone);
            position = vmlaq_n_f32(vaddq_f32(position, m_Offset._v), instance.m_Sway._v, m_SwayScale);

            if (cullsBehind || cullsByDistance) {
                float32x4_t view = nn::util::neon::VectorTransform(position, camera->m_ViewMtx._m);
                if (cullsBehind && vgetq_lane_f32(view, 2) > 0.0f) {
                    continue;
                }
                if (cullsByDistance &&
                    nn::util::neon::VectorLengthSquared(view) > cullDistance * cullDistance) {
                    continue;
                }
            }
            if (hasCamera && (m_Manager->m_UpdateFlags & UPDATE_CULLS_BY_FRUSTUM) != 0) {
                nn::g3d::Sphere sphere;
                sphere.center._v = position;
                sphere.radius = m_Radius;
                if (!camera->m_RenderView.TestIntersection(sphere)) {
                    continue;
                }
            }

            // The instance's rotation under its bone's, at the position worked out above.
            float32x4x4_t world = nn::util::neon::MatrixMultiply4x3(instance.m_Matrix._m, bone);
            world.val[3] = position;
            nn::util::MatrixRowMajor4x3fType worldMatrix;
            worldMatrix._m = world;
            nn::util::MatrixStore(&matrices->m_World[m_InstanceCount], worldMatrix);

            // The normals turn with the rotation alone; with m_TiltsBySway the instance also
            // leans from +Y towards its sway.
            float32x4x4_t normal = world;
            if (m_TiltsBySway) {
                // TODO: main builds the lean from the normalised sway (QuaternionMakeVectorRotation
                // from +Y, then MatrixFromQuaternion) and multiplies it in; the lane shuffles are
                // not followed here.
                const float32x4_t up = {0.0f, 1.0f, 0.0f, 0.0f};
                float swayLengthSquared;
                float32x4_t lean = nn::util::neon::QuaternionMakeVectorRotation(
                    up, nn::util::neon::VectorNormalize(&swayLengthSquared,
                                                        vmlaq_n_f32(up, instance.m_Sway._v, m_SwayScale)));
                normal = nn::util::neon::MatrixMultiply4x3(nn::util::neon::MatrixFromQuaternion(lean), world);
            }
            normal.val[3] = vdupq_n_f32(0.0f);
            nn::util::MatrixRowMajor4x3fType normalMatrix;
            normalMatrix._m = normal;
            nn::util::MatrixStore(&matrices->m_Normal[m_InstanceCount], normalMatrix);

            std::memcpy(materials->m_Rows[m_InstanceCount], instance.m_Material, sizeof(instance.m_Material));
            if (++m_InstanceCount == INSTANCE_MAX) {
                break;
            }
        }
        first += count;
    }
    m_Matrices.unmap();
    m_Materials.unmap();
}

// 0x71003899dc
void BatchObj::draw(CommandBuffer& buffer) {
    if (m_Model == nullptr || m_InstanceCount == 0) {
        return;
    }
    if (m_Shader != nullptr) {
        m_Shader->m_Program->Load(&buffer.current());
    }
    nn::gfx::GpuAddress address;
    m_Matrices.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(9, nn::gfx::ShaderStage_Vertex, address, 0xc000);
    buffer.current().SetConstantBuffer(9, nn::gfx::ShaderStage_Pixel, address, 0xc000);
    m_Materials.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(10, nn::gfx::ShaderStage_Vertex, address, 0x6000);
    buffer.current().SetConstantBuffer(10, nn::gfx::ShaderStage_Pixel, address, 0x6000);
    m_Model->drawShapes(buffer, m_InstanceCount);
}

// 0x7100389c94
bool BatchObj::collect(element::Manager& manager, CollectType type) const {
    if (type == COLLECT_BATCH) {
        element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
            const_cast<BatchObj*>(this)->draw(buffer);
        };
        element::ElementArg arg;
        arg.m_Name = m_Name;
        arg.m_CollectType = m_CollectType;
        arg.m_Pass = 2;
        arg.m_Depth = m_ElementDepth;
        manager.add(std::move(draw), arg);
    }
    return true;
}

// 0x7100389d5c
void BatchObj::addInstance(s32 shape, const nn::util::MatrixRowMajor4x3fType& matrix,
                           const nn::util::Vector4fType& userData, const nn::util::Vector4fType& sway) {
    if (m_Groups.empty() || m_Groups.back().m_Shape != shape) {
        Group group;
        group.m_Shape = shape;
        group.m_Count = 1;
        group.m_CullsBehind = true;
        group.m_CullsByDistance = false;
        group.m_CullDistance = 0.0f;
        group.m_Flag = false;
        m_Groups.push_back(group);
    } else {
        m_Groups.back().m_Count++;
    }
    Instance instance;
    std::memmove(&instance.m_Matrix, &matrix, sizeof(instance.m_Matrix));
    instance.m_Group = static_cast<s32>(m_Groups.size()) - 1;
    for (f32& value : instance.m_Material) {
        value = 0.0f;
    }
    instance.m_UserData = userData;
    instance.m_Sway = sway;
    instance.m_IsVisible = true;
    m_Instances.push_back(instance);
}

// 0x710038a140
void BatchObj::setCullDistance(const char* bonePrefix, f32 distance, bool opaqueOnly) {
    if (m_Source == nullptr || (opaqueOnly && !m_Source->isOpaque())) {
        return;
    }
    for (Group& group : m_Groups) {
        const char* bone = m_Source->getShapeBoneName(group.m_Shape);
        if (bone == nullptr) {
            continue;
        }
        std::string name(bone);
        if (name.find(bonePrefix) == 0) {
            group.m_CullDistance = distance;
            group.m_CullsByDistance = true;
        }
    }
}

// 0x710038a368
void BatchObj::setGroupFlag(const char* bonePrefix, bool flag) {
    if (m_Source == nullptr) {
        return;
    }
    for (Group& group : m_Groups) {
        const char* bone = m_Source->getShapeBoneName(group.m_Shape);
        if (bone == nullptr) {
            continue;
        }
        std::string name(bone);
        if (name.find(bonePrefix) == 0) {
            group.m_Flag = flag;
        }
    }
}

// 0x710038a570
u32 BatchObj::getDrawFlags() const {
    return m_Model != nullptr ? m_Model->getDrawFlags() : 0;
}

// 0x710038a588
s32 BatchObj::getShapeCount() const {
    return m_Model != nullptr ? m_Model->getShapeCount() : 0;
}

}  // namespace models
}  // namespace gfx
