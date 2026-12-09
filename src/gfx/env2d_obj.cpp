// gfx::Env2dObj.

#include "gfx/env2d_obj.h"

#include <cmath>
#include <cstring>

#include "gfx/env_obj.h"
#include "gfx/light_base.h"
#include "gfx/manager.h"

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
    env.m_LightColor = {1.0f, 1.0f, 1.0f, 0.0f};
    env.m_AmbientIntensity = 1.0f;
    env.m_SpecAmbientMetalIntensity = 1.0f;
    env.m_DiffIblIntensity = 1.0f;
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
    m_Envs[1].m_LightColor = {1.0f, 0.9f, 0.8f, 0.0f};
    m_Envs[1].m_AmbientIntensity = 3.0f;
    m_Envs[1].m_SpecAmbientMetalIntensity = 1.0f;
    m_Envs[1].m_DiffIblIntensity = 0.9f;
    {
        std::string empty;
        for (s32 i = 0; i < IBL_COUNT; i++) {
            m_Envs[2].m_IblNames[i] = empty;
        }
    }
    m_Envs[2].m_LightColor = {0.6f, 0.43f, 0.5f, 0.0f};
    m_Envs[2].m_LightAltitude = 17.0f;
    m_Envs[2].m_LightAzimuth = 177.0f;
    m_Envs[2].m_Params = {100.0f, 0.0f, 0.0f, 0.0f};
    m_Envs[2].m_AmbientIntensity = 0.0f;
    m_Envs[2].m_SpecAmbientMetalIntensity = 1.0f;
    m_Envs[2].m_DiffIblIntensity = 0.7f;
}

// 0x71009ef9f0
Env2dObj::~Env2dObj() {
    m_Sampler.Finalize(&g_Manager->m_Device);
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
    UniformBuffer& uniform = m_Uniforms[index];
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
        constants->m_Values[0x75] = -1.0f;
        constants->m_Values[0x76] = -1.0f;
    } else {
        std::memcpy(constants, base, sizeof(Constants));
    }
    f32* values = constants->m_Values;
    values[0] = m_LightDirection._v[0];
    values[1] = m_LightDirection._v[1];
    values[2] = m_LightDirection._v[2];
    values[0x1f] = 0.0f;
    values[4] = env.m_LightColor.x * nn::util::FloatPi;
    values[5] = env.m_LightColor.y * nn::util::FloatPi;
    values[6] = env.m_LightColor.z * nn::util::FloatPi;
    values[7] = 1.0f;
    values[8] = 1.0f;
    values[9] = 1.0f;
    values[10] = 1.0f;
    values[0xc] = values[0xd] = values[0xe] = env.m_AmbientIntensity;
    values[0x30] = values[0x31] = values[0x32] = env.m_SpecAmbientMetalIntensity;
    values[0x2c] = values[0x2d] = values[0x2e] = env.m_DiffIblIntensity;
    values[0x33] = m_Manager->m_Renderer->m_SpecAmbientMetalAlpha;
    values[0x2f] = m_Manager->m_Renderer->m_DiffIblAlpha;
    values[0x24] = exp2f(env.m_ExposureBias);
    values[0x25] = 1.0f;
    values[0x26] = 0.0f;
    values[0x27] = 1.0f;
    values[0x34] = env.m_Params.x;
    values[0x35] = env.m_Params.y;
    values[0x36] = env.m_Params.z;
    values[0x37] = env.m_Params.w;
    values[0x50] = nn::util::Vector3f::ConstantZero.GetX();
    values[0x51] = nn::util::Vector3f::ConstantZero.GetY();
    values[0x52] = nn::util::Vector3f::ConstantZero.GetZ();
    values[0x53] = -1.0f;
    uniform.unmap();
    if (m_Base != nullptr) {
        m_Base->m_Uniform.unmap();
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

// 0x71009f0320
void Env2dObj::setIblTexture(Env& env, s32 index) {
    TextureLibrary* library = m_Manager->m_TextureLibrary;
    std::string& texture = env.m_IblNames[index];
    if (texture.empty()) {
        if (index == 1) {
            // The diffuse texture of the specular one.
            std::string diffuse = env.m_IblNames[0].c_str();
            size_t pos = diffuse.find("Specular-CC");
            if (pos != std::string::npos) {
                diffuse.replace(pos, 11, "Diffuse-CC");
            }
            texture = diffuse;
        } else {
            texture = env.m_IblNames[0].c_str();
        }
    }
    nn::gfx::DescriptorSlot slot = library->findTexture(1, texture.c_str());
    if (!slot.IsValid()) {
        texture = sDefaultIblNames[index];
        slot = library->findTexture(1, sDefaultIblNames[index]);
    }
    env.m_IblSlots[index] = slot;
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
