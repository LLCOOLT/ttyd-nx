// gfx::models::BatchObj: a model drawn as a batch of instances of another model, with the instances' matrices
// and materials in two uniform buffers.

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

/**
 * What the vertex and pixel shaders read at slot 9: each instance's world matrix and the matrix its normals
 * are turned by.
 */
struct MatricesBlock {
    // 0x0000: the world matrices, INSTANCE_MAX of them; 0x6000: the normals' matrices, as many.
    nn::util::FloatColumnMajor4x3 m_Matrices[BatchObj::INSTANCE_MAX * 2];
};

/** Slot 10: three rows of material constants per instance. */
struct MaterialsBlock {
    nn::util::Float4 m_Rows[BatchObj::INSTANCE_MAX][3];  // 0x0000
};

/** The collect type the batch draws for. */
const CollectType COLLECT_BATCH = COLLECT_TYPE_DEFAULT;

/** Whether `str` starts with `prefix` (the callers build the string: it is destroyed after the test). */
bool StartsWith(const std::string& str, const char* prefix) {
    return str.find(prefix) == 0;
}

/** Four lanes picked by byte index (0-15 from `a`, 16-31 from `b`), two lanes per half. */
float32x4_t Lookup(float32x4_t a, float32x4_t b, uint8x8_t low, uint8x8_t high) {
    uint8x16x2_t table = {{vreinterpretq_u8_f32(a), vreinterpretq_u8_f32(b)}};
    return vcombine_f32(vreinterpret_f32_u8(vqtbl2_u8(table, low)), vreinterpret_f32_u8(vqtbl2_u8(table, high)));
}

/** The rotation matrix of a unit quaternion as three rows. */
void RotationRows(float32x4_t q, float32x4_t& row0, float32x4_t& row1, float32x4_t& row2) {
    using namespace nn::util::neon;
    const uint32x4_t xyzMask = {0xffffffffu, 0xffffffffu, 0xffffffffu, 0u};
    const uint8x8_t swizzleYX = {4, 5, 6, 7, 0, 1, 2, 3};
    const uint8x8_t swizzleZZ = {8, 9, 10, 11, 8, 9, 10, 11};
    float32x4_t xyz = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(q), xyzMask));
    float32x2_t yxxHigh = VectorSwizzle2(xyz, detail::SwizzleXW);
    float32x2_t yxxLow = VectorSwizzle2(xyz, swizzleYX);
    float32x4_t yxx = vcombine_f32(yxxLow, yxxHigh);
    float32x4_t zzy = VectorSwizzle(xyz, swizzleZZ, detail::SwizzleYW);
    float32x4_t yzx = VectorSwizzle(xyz, detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t products = vmulq_f32(yzx, xyz);
    float32x4_t squaresA = vmulq_f32(yxx, yxx);
    float32x4_t squaresB = vmulq_f32(zzy, zzy);
    squaresA = vaddq_f32(squaresA, squaresA);
    squaresB = vaddq_f32(squaresB, squaresB);
    products = vaddq_f32(products, products);
    const float32x4_t ones = {1.0f, 1.0f, 1.0f, 0.0f};
    float32x4_t diagonal = vsubq_f32(ones, vaddq_f32(squaresB, squaresA));
    float32x4_t zxy = VectorSwizzle(xyz, detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t withW = vmulq_laneq_f32(zxy, q, 3);
    withW = vaddq_f32(withW, withW);
    float32x4_t sums = vaddq_f32(withW, products);
    float32x4_t differences = vsubq_f32(products, withW);
    const uint8x8_t lastLow = {8, 9, 10, 11, 20, 21, 22, 23};
    const uint8x8_t lastHigh = {28, 29, 30, 31, 28, 29, 30, 31};
    const uint8x8_t mixedLow = {0, 1, 2, 3, 24, 25, 26, 27};
    const uint8x8_t mixedHigh = {16, 17, 18, 19, 4, 5, 6, 7};
    float32x4_t last = Lookup(sums, differences, lastLow, lastHigh);
    float32x4_t mixed = Lookup(sums, differences, mixedLow, mixedHigh);
    const uint8x8_t row0Low = {0, 1, 2, 3, 16, 17, 18, 19};
    const uint8x8_t row0High = {20, 21, 22, 23, 12, 13, 14, 15};
    const uint8x8_t row1Low = {24, 25, 26, 27, 4, 5, 6, 7};
    const uint8x8_t row1High = {28, 29, 30, 31, 12, 13, 14, 15};
    const uint8x8_t row2Low = {16, 17, 18, 19, 20, 21, 22, 23};
    const uint8x8_t row2High = {8, 9, 10, 11, 12, 13, 14, 15};
    row0 = Lookup(diagonal, mixed, row0Low, row0High);
    row1 = Lookup(diagonal, mixed, row1Low, row1High);
    row2 = Lookup(diagonal, last, row2Low, row2High);
}

}  // namespace

BatchObj::BatchObj(Manager& manager, ::util::PtrHolder<SceneObj> scene, const ModelObj::InitArg& arg)
    : ModelObj(manager, scene.get(), arg),
      m_Memory(nullptr),
      m_Source(nullptr),
      m_Model(nullptr),
      m_Radius(1.0f),
      m_InstanceCount(0) {
    m_TiltsBySway = false;
    m_SwayScale = 0.01f;
    m_CollectType = element::COLLECT_DEFAULT;
    m_Offset._v = vdupq_n_f32(0.0f);

    {
        GpuMemory::InitArg memoryArg;
        memoryArg.m_Name = "Pool_BatchObj";
        memoryArg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuUncached | nn::gfx::MemoryPoolProperty_GpuCached;
        memoryArg.m_Size = 0x24000;
        Manager* gfxManager = m_Manager;
        GpuMemory* memory = new GpuMemory(gfxManager, memoryArg);
        gfxManager->addGpuMemory(memory);
        m_Memory = memory;
    }

    m_Matrices.initialize(m_Memory, sizeof(MatricesBlock));
    m_Matrices.fill<MatricesBlock>([](MatricesBlock* block) {
        for (s32 i = 0; i < INSTANCE_MAX; i++) {
            nn::util::MatrixStore(&block->m_Matrices[i], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
            nn::util::MatrixStore(&block->m_Matrices[INSTANCE_MAX + i], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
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

BatchObj::~BatchObj() {
    m_Matrices.finalize();
    m_Materials.finalize();
    m_Memory->destroy();
}

/** Starts a new frame with no instances. */
void BatchObj::calc() {
    m_InstanceCount = 0;
}

/** Writes the matrices and materials of the instances that pass the culling. */
void BatchObj::calcWorld() {
    // Both buffers move on even when nothing is written.
    m_Matrices.m_Current ^= 1;
    m_Materials.m_Current ^= 1;
    if (isHidden() || (m_Source != nullptr && m_Source->isHidden())) {
        return;
    }
    MatricesBlock* matrices =
        static_cast<MatricesBlock*>(m_Matrices.m_Buffers[m_Matrices.m_Current].m_Buffer.Map());
    MaterialsBlock* materials =
        static_cast<MaterialsBlock*>(m_Materials.m_Buffers[m_Materials.m_Current].m_Buffer.Map());

    bool hasCamera = m_Scene != nullptr && m_Scene->m_Camera != nullptr;
    u64 flags = m_Manager->m_UpdateFlags;
    s32 first = 0;
    for (Group& group : m_Groups) {
        s32 count = group.m_Count;
        if (m_Source != nullptr && !m_Source->isShapeVisible(group.m_Shape)) {
            first += count;
            continue;
        }
        bool hasSource = m_Source != nullptr;
        if (hasCamera && hasSource && (m_Manager->m_UpdateFlags & UPDATE_CULLS_BY_FRUSTUM) != 0) {
            float32x4_t bounds = m_Source->getShapeBoundingSphere(group.m_Shape);
            nn::g3d::Sphere sphere;
            sphere.radius = vgetq_lane_f32(bounds, 3);
            sphere.center._v = vsetq_lane_f32(0.0f, bounds, 3);
            if (!m_Scene->m_Camera->m_RenderView.TestIntersection(sphere)) {
                first += count;
                continue;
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
            // The instance under its bone, moved by its sway and the batch's offset.
            nn::util::MatrixRowMajor4x3fType world;
            world._m = nn::util::neon::MatrixMultiply4x3(instance.m_Matrix._m, bone);
            f32 swayScale = m_SwayScale;
            world._m.val[3] = vaddq_f32(vmulq_n_f32(instance.m_Sway._v, swayScale), world._m.val[3]);
            world._m.val[3] = vaddq_f32(world._m.val[3], m_Offset._v);
            float32x4_t position = world._m.val[3];

            if (cullsBehind || cullsByDistance) {
                float32x4_t view = nn::util::neon::VectorTransform(position, m_Scene->m_Camera->m_ViewMtx._m);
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
                sphere.radius = m_Radius;
                sphere.center._v = vsetq_lane_f32(0.0f, position, 3);
                if (!m_Scene->m_Camera->m_RenderView.TestIntersection(sphere)) {
                    continue;
                }
            }
            nn::util::MatrixStore(&matrices->m_Matrices[m_InstanceCount], world);

            // The matrix the normals are turned by; with m_TiltsBySway the instance also leans
            // from +Y towards its sway.
            if (m_TiltsBySway) {
                const float32x4_t up = {0.0f, 1.0f, 0.0f, 0.0f};
                float32x4x4_t rotation;
                float32x4_t lean = nn::util::neon::QuaternionMakeVectorRotation(up, instance.m_Sway._v);
                RotationRows(lean, rotation.val[0], rotation.val[1], rotation.val[2]);
                world._m.val[0] = nn::util::neon::VectorTransformNormal(world._m.val[0], rotation);
                world._m.val[1] = nn::util::neon::VectorTransformNormal(world._m.val[1], rotation);
                world._m.val[2] = nn::util::neon::VectorTransformNormal(world._m.val[2], rotation);
                world._m.val[3] = vaddq_f32(world._m.val[3], vmulq_n_f32(instance.m_Sway._v, m_SwayScale));
            }
            nn::util::MatrixStore(&matrices->m_Matrices[INSTANCE_MAX + m_InstanceCount], world);

            const f32* material = instance.m_Material;
            float32x4_t row0 = {material[0], material[1], material[2], material[3]};
            float32x4_t row1 = {material[4], material[5], material[6], material[7]};
            float32x4_t row2 = {material[8], material[9], material[10], material[11]};
            vst1q_f32(reinterpret_cast<f32*>(&materials->m_Rows[m_InstanceCount][0]), row0);
            vst1q_f32(reinterpret_cast<f32*>(&materials->m_Rows[m_InstanceCount][1]), row1);
            vst1q_f32(reinterpret_cast<f32*>(&materials->m_Rows[m_InstanceCount][2]), row2);
            if (++m_InstanceCount == INSTANCE_MAX) {
                break;
            }
        }
        first += count;
    }
    m_Matrices.unmap();
    m_Materials.unmap();
}

/** Draws the instances added this frame. */
void BatchObj::draw(CommandBuffer& buffer) {
    if (m_Model == nullptr || m_InstanceCount == 0) {
        return;
    }
    if (m_Shader != nullptr) {
        m_Shader->m_Program->Load(&buffer.current());
    }
    m_Matrices.bindVertexPixel(buffer, 9, 0xc000);
    m_Materials.bindVertexPixel(buffer, 10, 0x6000);
    m_Model->drawShapes(buffer, m_InstanceCount);
}

/** Adds the batch's one draw element, for the scenes' own pass only. */
bool BatchObj::collect(element::Manager& manager, CollectType type) const {
    if (type == COLLECT_BATCH) {
        element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
            const_cast<BatchObj*>(this)->draw(buffer);
        };
        element::ElementArg arg;
        arg.m_Name = m_Name;
        arg.m_Depth = m_ElementDepth;
        arg.m_CollectType = m_CollectType;
        manager.add(std::move(draw), arg);
    }
    return true;
}

/**
 * Adds an instance of shape `shape`, in the run of the last group when that group has the same shape, else in
 * a new group.
 */
void BatchObj::addInstance(s32 shape, const nn::util::MatrixRowMajor4x3fType& matrix,
                           const nn::util::Vector4fType& userData, const nn::util::Vector4fType& sway) {
    if (m_Groups.empty() || m_Groups.back().m_Shape != shape) {
        Group group;
        group.m_Shape = shape;
        group.m_Count = 1;
        group.m_CullsBehind = true;
        group.m_CullsByDistance = false;
        group.m_CullDistance = 0.0f;
        group.m_IsUncrushable = false;
        m_Groups.emplace_back(group);
    } else {
        m_Groups.back().m_Count++;
    }
    Instance instance;
    std::memmove(&instance.m_Matrix, &matrix, sizeof(instance.m_Matrix));
    // The group index and the material rows are cleared together.
    std::memset(&instance.m_Group, 0, offsetof(Instance, pad_74) - offsetof(Instance, m_Group));
    instance.m_Group = static_cast<s32>(m_Groups.size()) - 1;
    instance.m_UserData = userData;
    instance.m_Sway = sway;
    instance.m_IsVisible = true;
    m_Instances.emplace_back(instance);
}

/** Instance `index` of the batch. */
BatchObj::Instance& BatchObj::getInstance(s32 index) {
    return m_Instances[index];
}

/** Sets the material values of one instance of the batch. */
void BatchObj::setInstanceMaterial(s32 index, const f32* material) {
    for (size_t i = 0; i < std::size(m_Instances[index].m_Material); i++) {
        m_Instances[index].m_Material[i] = material[i];
    }
}

/**
 * Gives every group whose shape's bone name starts with `bonePrefix` a cull distance; with `sceneryOnly` only
 * when the source model is scenery.
 */
void BatchObj::setCullDistance(const char* bonePrefix, f32 distance, bool sceneryOnly) {
    if (m_Source == nullptr || (sceneryOnly && !m_Source->isScenery())) {
        return;
    }
    for (Group& group : m_Groups) {
        const char* bone = m_Source->getShapeBoneName(group.m_Shape);
        if (bone != nullptr && StartsWith(std::string(bone), bonePrefix)) {
            group.m_CullDistance = distance;
            group.m_CullsByDistance = true;
        }
    }
}

/** Sets Group::m_IsUncrushable of the groups whose bone name starts with `bonePrefix`. */
void BatchObj::setGroupFlag(const char* bonePrefix, bool flag) {
    if (m_Source == nullptr) {
        return;
    }
    for (Group& group : m_Groups) {
        const char* bone = m_Source->getShapeBoneName(group.m_Shape);
        if (bone != nullptr && StartsWith(std::string(bone), bonePrefix)) {
            group.m_IsUncrushable = flag;
        }
    }
}

/** The number of triangles of the batched model, 0 without a model. */
u32 BatchObj::getTriangleCount() const {
    return m_Model != nullptr ? m_Model->getTriangleCount() : 0;
}

/** The number of shapes of the batched model, 0 without a model. */
s32 BatchObj::getShapeCount() const {
    return m_Model != nullptr ? m_Model->getShapeCount() : 0;
}

}  // namespace models
}  // namespace gfx
