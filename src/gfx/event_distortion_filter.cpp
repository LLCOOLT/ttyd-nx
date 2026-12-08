// gfx::EventDistortionFilter.

#include "gfx/event_distortion_filter.h"

#include <cfloat>
#include <cmath>
#include <cstring>
#include <string>

#include "fs/crc32.h"
#include "gfx/cam/viewproj.h"
#include "gfx/camera.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "math/vector.h"
#include "nn/util/util_MathEst.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace gfx {

// 0x7100966308
EventDistortionFilter::EventDistortionFilter(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}),
      m_Viewproj(nullptr) {
    m_Center = nn::util::Vector3f::ConstantZero;
    m_InnerRadius = 0.0f;
    m_OuterRadius = 0.01f;
    m_Amplitude = 0.0f;
    m_Intensity = 1.0f;
    m_HorizontalDistortionCycleU = 0.0f;
    m_HorizontalDistortionCycleV = 0.0f;
    m_Speed = 0.0f;
    m_Angle = 0;
    m_IgnoresRadius = false;
    m_SavesForEvent = false;
    m_AmplitudeBasePosZ = 0.0f;
    m_AmplitudeMaxPosZ = 0.0f;
    m_AmplitudeMax = 0.0f;
    m_ClipsYZ = false;
    m_ClipPosY = 0.0f;
    m_ClipPosZ = 0.0f;

    m_Shaders[0] = std::make_shared<Shader>("filter", "distortion");
    m_Shaders[0]->addOption("clip_yz", 0);
    m_Shaders[0]->selectProgram();
    m_Shaders[1] = std::make_shared<Shader>("filter", "distortion");
    m_Shaders[1]->addOption("clip_yz", 1);
    m_Shaders[1]->selectProgram();
    m_CopyShader = std::make_shared<Shader>("filter", "copy");
    m_CopyShader->selectProgram();

    nn::gfx::SamplerInfo info = {};
    info.SetDefault();
    m_Sampler.Initialize(&m_Manager->m_Device, info);
    m_SamplerSlot = m_Manager->registerSampler(&m_Sampler);
    info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
    m_LinearSampler.Initialize(&m_Manager->m_Device, info);
    m_LinearSamplerSlot = m_Manager->registerSampler(&m_LinearSampler);

    m_ScreenCopy = m_Manager->findColorBuffer("full_r11g11b10");
    m_Constants.initialize(m_Manager->m_BufferMemory, sizeof(Constants));
    m_Constants.zero();

    m_IgnoresRadius = false;
    m_SavesForEvent = false;
    m_Amplitude = 0.0f;
    m_InnerRadius = 0.0f;
    m_OuterRadius = 0.01f;
    m_HorizontalDistortionCycleU = 0.0f;
    m_HorizontalDistortionCycleV = 0.0f;
    m_Speed = 0.0f;
    m_Angle = 0;
    m_AmplitudeBasePosZ = 0.0f;
    m_AmplitudeMaxPosZ = 0.0f;
    m_AmplitudeMax = 0.0f;
    m_ClipsYZ = false;
    m_ClipPosY = 0.0f;
    m_ClipPosZ = 0.0f;
    m_Constants.m_Current ^= 1;
    m_Center = nn::util::Vector3f::ConstantZero;
    m_ScreenCenter = nn::util::Vector3f::ConstantZero;
}

// 0x71009667b4
EventDistortionFilter::~EventDistortionFilter() {
    nn::gfx::Device* device = &m_Manager->m_Device;
    m_Sampler.Finalize(device);
    m_LinearSampler.Finalize(device);
    m_Constants.finalize();
}

// 0x7100966968
void EventDistortionFilter::calc() {
    ScreenSpaceObj::calc();
    m_Constants.m_Current ^= 1;
    math::Vec3 world(m_Center._v[0], m_Center._v[1] + 2.0f,
                     m_Center._v[2]);
    math::Vec3 screen;
    f32 x;
    f32 y;
    f32 z;
    if (m_Viewproj->calcScreenPos(&screen, world)) {
        x = screen.get_x() * 960.0f + 960.0f;
        y = 540.0f - screen.get_y() * 540.0f;
        z = 0.0f;
    } else {
        x = 1920.0f;
        y = 1080.0f;
        z = 1.0f;
    }
    bool is4k = m_Manager->m_Width == 3840 && m_Manager->m_Height == 2160;
    f32 width = is4k ? 3840.0f : (m_Manager->m_IsDocked ? 1920.0f : 1280.0f);
    f32 height = is4k ? 2160.0f : (m_Manager->m_IsDocked ? 1080.0f : 720.0f);
    m_ScreenCenter._v = nn::util::neon::VectorSet(x / width, 1.0f - y / height, z);

    Constants* constants = static_cast<Constants*>(m_Constants.m_Buffers[m_Constants.m_Current].m_Buffer.Map());
    if (!m_IgnoresRadius) {
        constants->m_CenterX = -1.0f;
        constants->m_CenterY = -1.0f;
        constants->m_InnerRadius = 0.0f;
        constants->m_InverseRange = 1.0f;
    } else {
        constants->m_CenterX = m_ScreenCenter._v[0];
        constants->m_CenterY = m_ScreenCenter._v[1];
        constants->m_InnerRadius = m_InnerRadius;
        constants->m_InverseRange = 1.0f / (m_OuterRadius - m_InnerRadius);
    }
    constants->m_CycleU = m_HorizontalDistortionCycleU;
    constants->m_CycleV = m_HorizontalDistortionCycleV;
    constants->m_Speed = m_Speed;
    constants->m_Amplitude = m_Amplitude * m_Intensity;
    constants->m_Angle = nn::util::FloatPi * m_Angle / 180.0f;
    constants->m_AmplitudeBasePosZ = m_AmplitudeBasePosZ;
    constants->m_AmplitudeMaxPosZ = m_AmplitudeMaxPosZ;
    constants->m_AmplitudeMax =
        (m_AmplitudeBasePosZ != m_AmplitudeMaxPosZ ? m_AmplitudeMax : m_Amplitude) * m_Intensity;
    constants->m_ClipPosY = m_ClipPosY;
    constants->m_ClipPosZ = m_ClipPosZ;
    const cam::Projection* proj = ::g_Wld->m_GfxObj->getCamera3d()->m_Projection;
    constants->m_ViewportScaleX =
        (proj->m_OrthoRight - proj->m_OrthoLeft) / static_cast<f32>(m_Manager->m_Width);
    constants->m_ViewportScaleY =
        (proj->m_OrthoTop - proj->m_OrthoBottom) / static_cast<f32>(m_Manager->m_Height);
    m_Constants.unmap();
}

// 0x7100966c44
void EventDistortionFilter::draw(CommandBuffer& buffer) {
    if ((m_Manager->m_StartupMask & 8) == 0) {
        return;
    }
    if (std::fabs(m_Amplitude * m_Intensity) < FLT_EPSILON) {
        return;
    }
    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    const nn::gfx::DepthStencilView* depthTarget = nullptr;
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_SharedFrameBuffer;
        depthTarget = frame->getDepthBuffer()->m_Targets.get();
    }
    {
        const nn::gfx::ColorTargetView* colorTarget = m_ScreenCopy->m_Targets.get();
        buffer.current().SetRenderTargets(1, &colorTarget, depthTarget);
        m_Manager->setScreenViewport(buffer);
        m_CopyShader->m_Program->Load(&buffer.current());
        nn::gfx::DescriptorSlot sourceSlot =
            std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->getColorSlot(0);
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, sourceSlot, m_SamplerSlot);
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    }

    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->setRenderTargets(buffer);
    m_Manager->setScreenViewport(buffer);
    m_Shaders[m_ClipsYZ]->m_Program->Load(&buffer.current());
    nn::gfx::DescriptorSlot copySlot = m_ScreenCopy->getSlot();
    {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress address = m_Constants.gpuAddress();
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, m_Constants.m_Size);
    }
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, copySlot, m_SamplerSlot);
    nn::gfx::DescriptorSlot depthSlot =
        std::shared_ptr<FrameBuffer>(g_Manager->m_FrameBuffer)->getDepthSlot();
    const nn::gfx::DescriptorSlot& linearSlot = m_LinearSamplerSlot;
    buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, depthSlot, linearSlot);
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

// 0x7100967500
bool EventDistortionFilter::onEvent(s32 event, const void* arg) {
    return false;
}

void EventDistortionFilter::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_IgnoresRadius = false;
        m_SavesForEvent = false;
        m_InnerRadius = 0.0f;
        m_OuterRadius = 0.01f;
        m_ClipPosY = 0.0f;
        m_ClipPosZ = 0.0f;
        m_AmplitudeBasePosZ = 0.0f;
        m_AmplitudeMaxPosZ = 0.0f;
        m_AmplitudeMax = 0.0f;
        m_ClipsYZ = false;
        m_Amplitude = 0.0f;
        m_HorizontalDistortionCycleU = 0.0f;
        m_HorizontalDistortionCycleV = 0.0f;
        m_Speed = 0.0f;
        m_Angle = 0;
        m_Center = nn::util::Vector3f::ConstantZero;
        m_ScreenCenter = nn::util::Vector3f::ConstantZero;
    }
    archive.pushPrefix("distortionFilter");
    bool visible = exchangeVisible(archive);
    archive.exchange("saveForEvent", &m_SavesForEvent, m_SavesForEvent);
    if (visible || m_SavesForEvent) {
        archive.exchange("ignoreRadiusEnable", &m_IgnoresRadius, m_IgnoresRadius);
        archive.exchange("innerRadius", &m_InnerRadius, m_InnerRadius);
        archive.exchange("outerRadius", &m_OuterRadius, m_OuterRadius);
        archive.exchange("amplitude", &m_Amplitude, m_Amplitude);
        archive.exchange("speed", &m_Speed, m_Speed);
        archive.exchange("angle", &m_Angle, m_Angle);
        archive.exchange("horizontalDistortionCycleU", &m_HorizontalDistortionCycleU, m_HorizontalDistortionCycleU);
        archive.exchange("horizontalDistortionCycleV", &m_HorizontalDistortionCycleV, m_HorizontalDistortionCycleV);
        archive.exchange("clipYZ", &m_ClipsYZ, m_ClipsYZ);
        archive.exchange("clipPosZ", &m_ClipPosZ, m_ClipPosZ);
        archive.exchange("clipPosY", &m_ClipPosY, m_ClipPosY);
        archive.exchange("amplitude_basePosZ", &m_AmplitudeBasePosZ, m_AmplitudeBasePosZ);
        archive.exchange("amplitude_maxPosZ", &m_AmplitudeMaxPosZ, m_AmplitudeMaxPosZ);
        archive.exchange("amplitude_max", &m_AmplitudeMax, m_AmplitudeMax);
    }
    archive.popPrefix();
}

// 0x7100967508
ParamTable::Vector3Entry* ParamTable::findVector3(u32 hash) {
    for (s32 i = 0; i < VECTOR3_ENTRY_COUNT; i++) {
        if (m_Vector3Entries[i].m_Hash == hash) {
            return &m_Vector3Entries[i];
        }
    }
    return nullptr;
}

// 0x7100967788
u32 ParamTable::getHash(const char* name) const {
    std::string key = m_Prefix + name;
    const char* text = key.c_str();
    return crc32(0, text, strlen(text));
}

// 0x71009678ec
void ParamTable::setString(const char* name, const char* value, size_t size) {
    u32 hash = getHash(name);
    for (StringEntry& found : m_StringEntries) {
        if (found.m_Hash == hash) {
            strcpy(found.m_Value, value);
            return;
        }
    }
    if (m_StringCount >= STRING_ENTRY_COUNT) {
        return;
    }
    StringEntry& entry = m_StringEntries[m_StringCount];
    entry.m_Hash = hash;
    strcpy(entry.m_Value, value);
    m_StringCount++;
}

}  // namespace gfx
