// gfx::Env2dObj.

#include "gfx/env2d_obj.h"

#include <cmath>
#include <cstring>

#include "gfx/env_obj.h"
#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "nn/util/util_VectorApi.h"

namespace gfx {

static_assert(offsetof(Env2dObj, m_Uniforms) == 0x5a0, "");
static_assert(offsetof(Env2dObj, m_Envs) == 0x780, "");
static_assert(sizeof(Env2dObj::Env) == 0xa0, "");
static_assert(offsetof(Env2dObj, m_Sampler) == 0x980, "");

namespace {

// The IBL textures an environment falls back on (0x7100efac18; EnvObj's).
const char* const sDefaultIblNames[Env2dObj::IBL_COUNT] = {
    "Env0_Specular-CC",
    "Env0_Diffuse-CC",
    "nok_01_Specular-CC",
};

// The defaults of an environment.
void ResetEnv(Env2dObj::Env& env) {
    env.m_LightAltitude = 45.0f;
    env.m_LightAzimuth = 170.0f;
    env.m_ExposureBias = 0.0f;
    nn::util::VectorSet(&env.m_LightColor, 1.0f, 1.0f, 1.0f);
    nn::util::VectorSet(&env.m_Intensities, 1.0f, 1.0f, 1.0f);
    env.m_Params = {0.0f, 0.0f, 0.0f, 0.0f};
    for (s32 i = 0; i < Env2dObj::IBL_COUNT; i++) {
        env.m_IblSlots[i] = nn::gfx::DescriptorSlot();
    }
}

}  // namespace

// 0x71009ef2b4
Env2dObj::Env2dObj(Manager& manager) : RenderObj(manager), m_Base(nullptr) {
    for (s32 i = 0; i < ENV_COUNT; i++) {
        ResetEnv(m_Envs[i]);
    }
    m_SamplerSlot = nn::gfx::DescriptorSlot();
    m_PreDfgSlot = nn::gfx::DescriptorSlot();
    m_SecondSamplerSlot = nn::gfx::DescriptorSlot();
    for (s32 i = 0; i < ENV_COUNT; i++) {
        m_Uniforms[i].initialize(m_Manager->m_BufferMemory, sizeof(Constants));
        m_Uniforms[i].zero();
    }
    nn::gfx::SamplerInfo info = {};
    info.SetDefault();
    std::function<void(nn::gfx::SamplerInfo&)> setup = [](nn::gfx::SamplerInfo&) {};
    if (setup) {
        setup(info);
    }
    m_Sampler.Initialize(&g_Manager->m_Device, info);
    m_SamplerSlot = g_Manager->registerSampler(&m_Sampler);

    // The three environments' settings.
    {
        std::string empty;
        for (s32 i = 0; i < IBL_COUNT; i++) {
            m_Envs[0].m_IblNames[i] = empty;
        }
    }
    {
        std::string empty;
        for (s32 i = 0; i < IBL_COUNT; i++) {
            m_Envs[1].m_IblNames[i] = empty;
        }
    }
    m_Envs[1].m_LightAltitude = 17.0f;
    m_Envs[1].m_LightAzimuth = 180.0f;
    m_Envs[1].m_Params = {-280.0f, 0.0f, 0.0f, 0.0f};
    nn::util::VectorSet(&m_Envs[1].m_LightColor, 1.0f, 0.9f, 0.8f);
    nn::util::VectorSet(&m_Envs[1].m_Intensities, 3.0f, 1.0f, 0.9f);
    {
        std::string empty;
        for (s32 i = 0; i < IBL_COUNT; i++) {
            m_Envs[2].m_IblNames[i] = empty;
        }
    }
    nn::util::VectorSet(&m_Envs[2].m_LightColor, 0.6f, 0.43f, 0.5f);
    m_Envs[2].m_LightAltitude = 17.0f;
    m_Envs[2].m_LightAzimuth = 177.0f;
    m_Envs[2].m_Params = {100.0f, 0.0f, 0.0f, 0.0f};
    nn::util::VectorSet(&m_Envs[2].m_Intensities, 0.0f, 1.0f, 0.7f);
}

// 0x71009ef9f0
Env2dObj::~Env2dObj() {
    Manager* manager = g_Manager;
    m_Sampler.Finalize(&manager->m_Device);
    for (s32 i = 0; i < ENV_COUNT; i++) {
        m_Uniforms[i].finalize();
    }
}

// 0x71009efd48
void Env2dObj::calc() {
    apply(0, m_Envs[0]);
    apply(1, m_Envs[1]);
    apply(2, m_Envs[2]);
}

// 0x71009efd8c
void Env2dObj::apply(s32 index, const Env& env) {
    // The tables are indexed with the index zero-extended (as unsigned).
    u32 envIndex = index;
    UniformBuffer& uniform = m_Uniforms[envIndex];
    uniform.m_Current ^= 1;
    m_LightDirection = CalcLightDirection(env.m_LightAzimuth, env.m_LightAltitude);
    const Constants* base;
    if (m_Base == nullptr) {
        std::memset(uniform.m_Buffers[uniform.m_Current].m_Buffer.Map(), 0, uniform.m_Size);
        uniform.m_Buffers[uniform.m_Current].m_Buffer.Unmap();
        base = nullptr;
    } else {
        base = static_cast<const Constants*>(m_Base->m_Uniform.m_Buffers[m_Base->m_Uniform.m_Current].m_Buffer.Map());
    }
    Constants* constants = static_cast<Constants*>(uniform.m_Buffers[uniform.m_Current].m_Buffer.Map());
    if (base == nullptr) {
        constants->m_FixedReflectance = -1.0f;
        constants->m_FixedGlossiness = -1.0f;
    } else {
        std::memcpy(constants, base, sizeof(Constants));
    }
    nn::util::Vector3fType direction = m_LightDirection;
    nn::util::VectorStore(&constants->m_SunDirection, direction);
    nn::util::Vector3fType color;
    nn::util::VectorMultiply(&color, env.m_LightColor, nn::util::FloatPi);
    constants->m_IndirectSaturation = 0.0f;
    nn::util::VectorStore(&constants->m_SunColor, color);
    constants->m_IndirectIntensity = 1.0f;
    nn::util::Vector3fType one;
    nn::util::VectorSet(&one, 1.0f, 1.0f, 1.0f);
    nn::util::VectorStore(&constants->m_Ambient, one);
    nn::util::Vector3fType ibl;
    f32 intensity = nn::util::VectorGetX(env.m_Intensities);
    nn::util::VectorSet(&ibl, intensity, intensity, intensity);
    nn::util::VectorStore(&constants->m_SpecularIbl, ibl);
    intensity = nn::util::VectorGetY(env.m_Intensities);
    nn::util::VectorSet(&ibl, intensity, intensity, intensity);
    nn::util::VectorStore(&constants->m_MetalIbl, ibl);
    intensity = nn::util::VectorGetZ(env.m_Intensities);
    nn::util::VectorSet(&ibl, intensity, intensity, intensity);
    nn::util::VectorStore(&constants->m_DiffuseIbl, ibl);
    constants->m_MetalIblAlpha = m_Manager->m_Renderer->m_SpecAmbientMetalAlpha;
    constants->m_DiffuseIblAlpha = m_Manager->m_Renderer->m_DiffIblAlpha;
    nn::util::Vector4fType exposure;
    nn::util::VectorSet(&exposure, exp2f(env.m_ExposureBias), 1.0f, 0.0f, 1.0f);
    nn::util::VectorStore(&constants->m_Exposure, exposure);
    nn::util::Vector4fType params;
    params._v = vcombine_f32(vld1_f32(&env.m_Params.x), vld1_f32(&env.m_Params.z));
    nn::util::VectorStore(&constants->m_IblRotation, params);
    nn::util::Vector4fType capturePoint = nn::util::Vector4f::ConstantZero;
    capturePoint._v[3] = -1.0f;
    nn::util::VectorStore(&constants->m_CapturePoint, capturePoint);
    // As unmap(), with the buffer picked before the size is read.
    nn::gfx::Buffer& uniformBuffer = uniform.m_Buffers[uniform.m_Current].m_Buffer;
    uniformBuffer.FlushMappedRange(0, uniform.m_Size);
    uniformBuffer.Unmap();
    if (m_Base != nullptr) {
        // As unmap(), with the current index read before the size.
        UniformBuffer& baseUniform = m_Base->m_Uniform;
        s32 current = baseUniform.m_Current;
        size_t size = baseUniform.m_Size;
        nn::gfx::Buffer& buffer = baseUniform.m_Buffers[current].m_Buffer;
        buffer.FlushMappedRange(0, size);
        buffer.Unmap();
    }
}

// 0x71009effec
void Env2dObj::draw(CommandBuffer& buffer) {
    bindConstants(buffer, 0);
    setTextures(buffer, m_Envs[0]);
    if (m_PreDfgSlot.IsValid()) {
        buffer.current().SetTextureAndSampler(31, nn::gfx::ShaderStage_Pixel, m_PreDfgSlot, m_SamplerSlot);
        buffer.current().SetTextureAndSampler(31, nn::gfx::ShaderStage_Compute, m_PreDfgSlot, m_SamplerSlot);
    }
}

void Env2dObj::bindConstants(CommandBuffer& buffer, s32 index) const {
    nn::gfx::GpuAddress address;
    m_Uniforms[index].getGpuAddress(&address);
    buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Vertex, address, sizeof(Constants));
    buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Pixel, address, sizeof(Constants));
    buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Compute, address, sizeof(Constants));
    buffer.current().SetConstantBuffer(0, nn::gfx::ShaderStage_Domain, address, sizeof(Constants));
}

// 0x71009f011c
void Env2dObj::setTextures(CommandBuffer& buffer, const Env& env) {
    nn::gfx::DescriptorSlot slot = env.m_IblSlots[0];
    if (slot.IsValid()) {
        buffer.current().SetTextureAndSampler(13, nn::gfx::ShaderStage_Pixel, slot, m_SamplerSlot);
        buffer.current().SetTextureAndSampler(13, nn::gfx::ShaderStage_Compute, slot, m_SamplerSlot);
    }
    slot = env.m_IblSlots[1];
    if (slot.IsValid()) {
        buffer.current().SetTextureAndSampler(30, nn::gfx::ShaderStage_Pixel, slot, m_SamplerSlot);
        buffer.current().SetTextureAndSampler(30, nn::gfx::ShaderStage_Compute, slot, m_SamplerSlot);
    }
    slot = env.m_IblSlots[2];
    if (slot.IsValid()) {
        buffer.current().SetTextureAndSampler(28, nn::gfx::ShaderStage_Pixel, slot, m_SamplerSlot);
        buffer.current().SetTextureAndSampler(28, nn::gfx::ShaderStage_Compute, slot, m_SamplerSlot);
    }
}

bool Env2dObj::destroy() {
    m_Manager->delayDelete(this);
    return false;
}


// Replaces the first `from` in `text` with `to`.
static inline void ReplaceFirst(std::string& text, const char* fromName, const char* toName) {
    std::string from = fromName;
    std::string to = toName;
    size_t pos = text.find(from);
    if (pos != std::string::npos) {
        text.replace(pos, from.size(), to);
    }
}

// 0x71009f0320
void Env2dObj::setIblTexture(Env& env, s32 index) {
    // The tables are indexed with the index zero-extended (as unsigned).
    u32 slotIndex = index;
    TextureLibrary* library = m_Manager->m_TextureLibrary;
    std::string& texture = env.m_IblNames[slotIndex];
    if (texture == "") {
        const char* base = env.m_IblNames[0].c_str();
        if (index == 1) {
            // The diffuse texture of the specular one.
            std::string diffuse = base;
            ReplaceFirst(diffuse, "Specular-CC", "Diffuse-CC");
            texture = std::move(diffuse);
        } else {
            texture = base;
        }
    }
    nn::gfx::DescriptorSlot slot = library->findTexture(1, texture.c_str());
    if (!slot.IsValid()) {
        texture = sDefaultIblNames[slotIndex];
        slot = library->findTexture(1, sDefaultIblNames[slotIndex]);
    }
    env.m_IblSlots[slotIndex] = slot;
    if (!m_PreDfgSlot.IsValid()) {
        m_PreDfgSlot = library->findTexture(1, "PreDFG");
    }
}

// 0x71009f0658
bool Env2dObj::onEvent(s32 event, const void* arg) {
    if (event == 2 || event == 8) {
        // Looks the textures up again under their names.
        for (s32 i = 0; i < IBL_COUNT; i++) {
            m_Envs[0].m_IblNames[i] = m_Envs[0].m_IblNames[i].c_str();
            setIblTexture(m_Envs[0], i);
            m_Envs[1].m_IblNames[i] = m_Envs[1].m_IblNames[i].c_str();
            setIblTexture(m_Envs[1], i);
            m_Envs[2].m_IblNames[i] = m_Envs[2].m_IblNames[i].c_str();
            setIblTexture(m_Envs[2], i);
        }
        return true;
    }
    if (event != 9) {
        return false;
    }
    for (s32 i = 0; i < IBL_COUNT; i++) {
        m_Envs[0].m_IblNames[i] = "";
        setIblTexture(m_Envs[0], i);
        m_Envs[1].m_IblNames[i] = "";
        setIblTexture(m_Envs[1], i);
        m_Envs[2].m_IblNames[i] = "";
        setIblTexture(m_Envs[2], i);
    }
    return true;
}

}  // namespace gfx
