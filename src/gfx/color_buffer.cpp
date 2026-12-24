// gfx::ColorBuffer: a texture that can be drawn into, one colour target of a frame buffer.

#include "gfx/texture.h"

#include "gfx/manager.h"

namespace gfx {

/** One color view of every layer, then one per layer. */
void ColorBuffer::createTargets(s32 arrayLength, nn::gfx::ImageFormat format) {
    nn::gfx::Device* device = &m_Manager->m_Device;
    m_Targets.reset(new nn::gfx::ColorTargetView[m_TargetCount]);
    {
        nn::gfx::ColorTargetViewInfo info = {};
        info.SetDefault();
        info.SetImageDimension(m_TargetCount > 1 ? nn::gfx::ImageDimension_2dArray : nn::gfx::ImageDimension_2d);
        info.SetImageFormat(format);
        info.SetArrayRange(0, m_TargetCount > 1 ? arrayLength : 1);
        info.SetTexturePtr(m_Texture.get());
        m_Targets[0].Initialize(device, info);
    }
    for (s32 i = 1; i < m_TargetCount; i++) {
        nn::gfx::ColorTargetViewInfo info = {};
        info.SetDefault();
        info.SetTexturePtr(m_Texture.get());
        info.SetImageDimension(nn::gfx::ImageDimension_2dArray);
        info.SetArrayRange(i - 1, 1);
        info.SetImageFormat(format);
        m_Targets[i].Initialize(device, info);
    }
}

/** Destroys the views and the texture. */
void ColorBuffer::finalize() {
    nn::gfx::Device* device = &m_Manager->m_Device;
    for (s32 i = 0; i < m_TargetCount; i++) {
        m_Targets[i].Finalize(device);
    }
    m_Targets.reset();
    Texture::finalize(true);
}

/** Releases the render target views of the buffer. */
void ColorBuffer::finalizeTargets() {
    nn::gfx::Device* device = &m_Manager->m_Device;
    for (s32 i = 0; i < m_TargetCount; i++) {
        m_Targets[i].Finalize(device);
    }
    m_Targets.reset();
}

ColorBuffer::~ColorBuffer() {}

}  // namespace gfx
