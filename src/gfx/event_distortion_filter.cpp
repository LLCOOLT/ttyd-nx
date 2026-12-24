// gfx::EventDistortionFilter: a screen distortion around a point that the events place.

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
#include "nn/util/util_VectorApi.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace gfx {

EventDistortionFilter::EventDistortionFilter(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}),
      m_Viewproj(nullptr) {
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
    nn::gfx::Device* device = &m_Manager->m_Device;

    for (s32 i = 0; i < 2; i++) {
        m_Shaders[i] = std::make_shared<Shader>("filter", "distortion");
        m_Shaders[i]->addOption("clip_yz", i);
        m_Shaders[i]->selectProgram();
    }
    m_CopyShader = std::make_shared<Shader>("filter", "copy");
    m_CopyShader->selectProgram();

    {
        nn::gfx::SamplerInfo info = {};
        info.SetDefault();
        m_Sampler.Initialize(device, info);
        m_SamplerSlot = m_Manager->registerSampler(&m_Sampler);
        info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
        m_LinearSampler.Initialize(device, info);
        m_LinearSamplerSlot = m_Manager->registerSampler(&m_LinearSampler);
    }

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
    m_Center = nn::util::Vector3f::ConstantZero;
    m_ScreenCenter = nn::util::Vector3f::ConstantZero;
}

EventDistortionFilter::~EventDistortionFilter() {
    nn::gfx::Device* device = &m_Manager->m_Device;
    m_Sampler.Finalize(device);
    m_LinearSampler.Finalize(device);
    m_Constants.finalize();
}

/** Projects m_Center onto the screen and writes the constants. */
void EventDistortionFilter::calc() {
    ScreenSpaceObj::calc();
    // Switches to the other buffer before projecting.
    m_Constants.m_Current ^= 1;
    nn::util::Vector3f screen;
    math::Vec3 world = math::Vec3(m_Center._v) + math::Vec3(0.0f, 2.0f, 0.0f);
    math::Vec3 pos;
    if (m_Viewproj->calcScreenPos(static_cast<math::Vec3*>(&screen), world)) {
        f32 x = nn::util::VectorGetX(screen) * 960.0f + 960.0f;
        f32 y = 540.0f - nn::util::VectorGetY(screen) * 540.0f;
        pos = math::Vec3(x, y, 0.0f);
    } else {
        pos = math::Vec3(1920.0f, 1080.0f, 1.0f);
    }
    m_ScreenCenter = pos;
    m_ScreenCenter._v = vsetq_lane_f32(
        nn::util::VectorGetX(m_ScreenCenter) / static_cast<f32>(m_Manager->getScreenWidth()), m_ScreenCenter._v, 0);
    m_ScreenCenter._v = vsetq_lane_f32(
        1.0f - nn::util::VectorGetY(m_ScreenCenter) / static_cast<f32>(m_Manager->getScreenHeight()),
        m_ScreenCenter._v, 1);

    Constants* constants = static_cast<Constants*>(m_Constants.m_Buffers[m_Constants.m_Current].m_Buffer.Map());
    if (!m_IgnoresRadius) {
        vst1q_f32(&constants->m_CenterX, nn::util::neon::VectorSet(-1.0f, -1.0f, 0.0f, 1.0f));
    } else {
        vst1q_f32(&constants->m_CenterX,
                  nn::util::neon::VectorSet(nn::util::VectorGetX(m_ScreenCenter), nn::util::VectorGetY(m_ScreenCenter),
                                            m_InnerRadius, 1.0f / (m_OuterRadius - m_InnerRadius)));
    }
    vst1q_f32(&constants->m_CycleU, nn::util::neon::VectorSet(m_HorizontalDistortionCycleU, m_HorizontalDistortionCycleV,
                                                              m_Speed, m_Amplitude * m_Intensity));
    f32 amplitudeMax = m_AmplitudeBasePosZ == m_AmplitudeMaxPosZ ? m_Amplitude : m_AmplitudeMax;
    vst1q_f32(&constants->m_Angle, nn::util::neon::VectorSet(nn::util::FloatPi * m_Angle / 180.0f, m_AmplitudeBasePosZ,
                                                             m_AmplitudeMaxPosZ, amplitudeMax * m_Intensity));
    const cam::Projection* proj = ::g_Wld->m_GfxObj->getCamera3d()->m_Projection;
    Manager* manager = m_Manager;
    f32 dx = proj->m_OrthoRight - proj->m_OrthoLeft;
    f32 top = proj->m_OrthoTop;
    f32 bottom = proj->m_OrthoBottom;
    f32 width = static_cast<f32>(manager->m_Width);
    f32 height = static_cast<f32>(manager->m_Height);
    f32 dy = top - bottom;
    f32 scaleX = dx / width;
    f32 scaleY = dy / height;
    vst1q_f32(&constants->m_ClipPosY, nn::util::neon::VectorSet(m_ClipPosY, m_ClipPosZ, scaleX, scaleY));
    m_Constants.unmap();
}

/**
 * Copies the screen and draws the distortion over it while the filter is shown and the amplitude is not zero.
 */
void EventDistortionFilter::draw(CommandBuffer& buffer) {
    if ((m_Manager->m_DrawMask & Manager::DRAW_MASK_EVENT_FILTERS) == 0) {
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

/** Takes no events. */
bool EventDistortionFilter::onEvent(s32 event, const void* arg) {
    return false;
}

/**
 * Exchanges the "distortionFilter" parameters with `archive`, when the filter is visible or kept for an
 * event.
 */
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

/** The 3-vector entry of `hash`, or null. */
ParamTable::Vector3Entry* ParamTable::findVector3(u32 hash) {
    for (s32 i = 0; i < VECTOR3_ENTRY_COUNT; i++) {
        if (m_Vector3Entries[i].m_Hash == hash) {
            return &m_Vector3Entries[i];
        }
    }
    return nullptr;
}

/** The CRC-32 of the prefix followed by `name`. */
u32 ParamTable::getHash(const char* name) const {
    std::string key = m_Prefix + name;
    const char* text = key.c_str();
    return crc32(0, text, strlen(text));
}

/**
 * Sets the text of `name` to `value`, adding an entry while there is room. The callers pass the size of their
 * buffer, which the copy does not use.
 */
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
