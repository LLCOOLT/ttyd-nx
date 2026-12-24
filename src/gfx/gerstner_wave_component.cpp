// gfx::GerstnerWaveComponent: moves the vertices of a model's water shapes with a sum of four Gerstner waves.
// Each shape gets its own uniform buffer, and its bone's "WaveHeightFog" and "WaveMeshFog" user values.

#include "gfx/gerstner_wave_component.h"

#include <arm_neon.h>
#include "fake.h"

#include <cmath>
#include <cstring>
#include <string>

#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/param_archive.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "pouch/pouch.h"
#include "scene/startup_data.h"

namespace gfx {

static_assert(sizeof(GerstnerWaveComponent::Shape) == 0x50, "");
static_assert(sizeof(GerstnerWaveComponent::Constants) == GerstnerWaveComponent::CONSTANTS_SIZE, "");

GerstnerWaveComponent::GerstnerWaveComponent() {
    m_Sampler.initialize([](nn::gfx::SamplerInfo& info) {});
}

GerstnerWaveComponent::~GerstnerWaveComponent() {
    for (Shape& shape : m_Shapes) {
        shape.m_Uniform->finalize();
        delete shape.m_Uniform;
    }
    m_Sampler.finalize();
}

/** Reads `scope` with its name through an archive over its property set of the startup data. */
template <typename Scope>
static inline void FindWaveProperty(Scope& scope, const char* id, size_t length) {
    std::string& name = scope.name;
    scene::StartupData::PropertyRef ref = scene::g_StartupData->getProperty(scope.kind, id, length, true);
    scope.property = ref.m_Property;
    name = ref.m_Name;
    if (ref.m_Property != nullptr) {
        scope.archive.m_Property = ref.m_Property;
        scope.archive.m_Table = nullptr;
        scope.archive.m_IsReading = true;
    }
}

/**
 * Adds shape `shapeIndex` of `model` (the model the component is first given) with the fog values of the
 * shape's bone, and reads the waves from the map's parameters.
 */
void GerstnerWaveComponent::addShape(models::DefaultObj* model, s32 shapeIndex) {
    if (m_Model == nullptr) {
        m_Model = model;
    }
    MemoryPoolSet* memory = m_Model->m_BufferMemory.get();
    UniformBuffer* uniform = new UniformBuffer();
    uniform->initialize(memory, CONSTANTS_SIZE);
    uniform->zero();

    // The fog values are the user data of the shape's bone.
    nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    s32 boneIndex = g3d->GetShape(shapeIndex)->GetResource()->GetBoneIndex();
    const nn::g3d::ResModel* res = static_cast<const nn::g3d::ResModel*>(m_Model->getResFile());
    const nn::g3d::ResBone* bone = res->GetSkeleton()->GetBone(boneIndex);

    Shape shape;
    shape.m_ShapeIndex = shapeIndex;
    shape.m_Uniform = uniform;
    float32x4_t heightColor;
    const nn::g3d::ResUserData* heightFog = bone->FindUserData("WaveHeightFog");
    if (heightFog != nullptr && heightFog->GetType() == nn::g3d::ResUserData::Type_Float && heightFog->GetCount() >= 7) {
        const f32* values = heightFog->GetFloat();
        heightColor = {values[0], values[1], values[2], 0.0f};
        shape.m_HeightFog[0] = values[4];
        shape.m_HeightFog[1] = values[5];
        shape.m_HeightFog[3] = values[3];
        shape.m_HeightFog[2] = values[6];
    } else {
        shape.m_HeightFog[0] = 20.0f;
        shape.m_HeightFog[1] = 45.0f;
        shape.m_HeightFog[2] = 2.0f;
        shape.m_HeightFog[3] = 1.0f;
        heightColor = {0.0f, 1.0f, 1.0f, 0.0f};
    }
    vst1q_f32(shape.m_HeightFogColor, heightColor);
    float32x4_t meshColor;
    const nn::g3d::ResUserData* meshFog = bone->FindUserData("WaveMeshFog");
    if (meshFog != nullptr && meshFog->GetType() == nn::g3d::ResUserData::Type_Float && meshFog->GetCount() > 4) {
        const f32* values = meshFog->GetFloat();
        meshColor = {values[0], values[1], values[2], 0.0f};
        shape.m_MeshFog[0] = values[3];
        shape.m_MeshFog[1] = values[4];
    } else {
        shape.m_MeshFog[0] = 5.0f;
        shape.m_MeshFog[1] = 1.0f;
        meshColor = {1.0f, 0.0f, 0.0f, 0.0f};
    }
    vst1q_f32(shape.m_MeshFogColor, meshColor);
    m_Shapes.emplace_back(shape);
    const std::string& mapName = pouch::g_PouchData->mapName;
    const char* mapId = mapName.c_str();
    size_t mapLength = std::strlen(mapId);

    // The kind, the archive, the property and its name are kept in one block.
    struct {
        s32 kind = 6;
        ParamArchive archive = {nullptr, nullptr, false};
        fs::ArchiveProperties::Property* property = nullptr;
        std::string name;
    } scope;
    ParamArchive& archive = scope.archive;
    FindWaveProperty(scope, mapId, mapLength);
    if (scope.property == nullptr) {
        return;
    }
    for (s32 i = 0; i < WAVE_COUNT; i++) {
        std::string name("wave");
        name += std::to_string(i);
        archive.pushPrefix(name.c_str());
        Wave& wave = m_Waves[i];
        archive.exchange("amp", &wave.m_Amplitude, wave.m_Amplitude);
        archive.exchange("freq", &wave.m_Frequency, wave.m_Frequency);
        archive.exchange("steep", &wave.m_Steepness, wave.m_Steepness);
        archive.exchange("speed", &wave.m_Speed, wave.m_Speed);
        archive.exchange("dir_x", &wave.m_Direction.m_X, wave.m_Direction.m_X);
        archive.exchange("dir_y", &wave.m_Direction.m_Y, wave.m_Direction.m_Y);
        archive.exchange("noise", &wave.m_Weight, wave.m_Weight);
        archive.popPrefix();
    }
}

/** Writes the waves and the fogs into each shape's constants and its draw's parameters. */
void GerstnerWaveComponent::calc() {
    for (Shape& shape : m_Shapes) {
        shape.m_Uniform->m_Current ^= 1;
        Constants* constants = static_cast<Constants*>(shape.m_Uniform->m_Buffers[shape.m_Uniform->m_Current].m_Buffer.Map());
        for (s32 i = 0; i < WAVE_COUNT; i++) {
            Wave& wave = constants->m_Waves[i].m_Wave;
            wave.m_Amplitude = m_Waves[i].m_Amplitude;
            wave.m_Frequency = m_Waves[i].m_Frequency;
            wave.m_Steepness = m_Waves[i].m_Steepness;
            wave.m_Speed = m_Waves[i].m_Speed;
            wave.m_Direction = m_Waves[i].m_Direction;
            wave.m_Weight = m_Waves[i].m_Weight;
        }
        constants->m_WaveCount = m_WaveCount;
        f32 start = shape.m_HeightFog[0];
        f32 end = shape.m_HeightFog[1];
        f32 inverse = std::fabs(end - start) < 1.0f ? 1.0f : 1.0f / (end - start);
        constants->m_HeightFog[0] = end * inverse;
        constants->m_HeightFog[1] = -inverse;
        constants->m_HeightFog[2] = shape.m_HeightFog[2];
        constants->m_HeightFog[3] = 0.0f;
        float32x4_t color = vld1q_f32(shape.m_HeightFogColor);
        // The height fog's strength times the blue.
        float32x4_t intensity = vsetq_lane_f32(shape.m_HeightFog[3], vdupq_n_f32(vgetq_lane_f32(color, 2)), 1);
        vst1q_f32(constants->m_HeightFogColor, vcombine_f32(vget_low_f32(color), vget_low_f32(intensity)));
        shape.m_Uniform->unmap();

        m_Model->setShapeEffectParams(shape.m_ShapeIndex, shape.m_MeshFog[0], shape.m_MeshFog[1], 0.0f);
        float32x4_t meshColor = vld1q_f32(shape.m_MeshFogColor);
        // FAKE: FAKE_KEEP_VECTOR has no effect; it keeps the four numbers together.
        FAKE_KEEP_VECTOR(meshColor);
        m_Model->setShapeClipParams(shape.m_ShapeIndex, vgetq_lane_f32(meshColor, 0), vgetq_lane_f32(meshColor, 1),
                                    vgetq_lane_f32(meshColor, 2), 1.0f);
    }
}

/** Binds the shape's constants and the scene's depth for the draws of COLLECT_TYPE_DEFAULT. */
void GerstnerWaveComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (collectType != COLLECT_TYPE_DEFAULT) {
        return;
    }
    auto it = m_Shapes.begin();
    for (; it != m_Shapes.end(); ++it) {
        if (it->m_ShapeIndex == shapeIndex) {
            break;
        }
    }
    if (it == m_Shapes.end()) {
        return;
    }
    nn::gfx::GpuAddress address;
    it->m_Uniform->getGpuAddress(&address);
    buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Vertex, address, CONSTANTS_SIZE);
    buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Pixel, address, CONSTANTS_SIZE);
    nn::gfx::DescriptorSlot depthSlot =
        std::shared_ptr<FrameBuffer>(g_Manager->m_FrameBuffer)->getDepthSlot();
    const nn::gfx::DescriptorSlot& samplerSlot = m_Sampler.m_Slot;
    buffer.current().SetTextureAndSampler(5, nn::gfx::ShaderStage_Pixel, depthSlot, samplerSlot);
}

}  // namespace gfx
