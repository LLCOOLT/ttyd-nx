// gfx::DepthBuffer: a depth and stencil texture that can be drawn into.

#include "gfx/texture.h"

#include "gfx/manager.h"

namespace gfx {

/** One depth view of every layer, then one per layer. */
void DepthBuffer::createTargets(s32 arrayLength) {
    nn::gfx::Device* device = &m_Manager->m_Device;
    m_Targets.reset(new nn::gfx::DepthStencilView[m_TargetCount]);
    {
        nn::gfx::DepthStencilViewInfo info = {};
        info.SetDefault();
        info.SetImageDimension(m_TargetCount > 1 ? nn::gfx::ImageDimension_2dArray : nn::gfx::ImageDimension_2d);
        info.SetArrayRange(0, m_TargetCount > 1 ? arrayLength : 1);
        info.SetTexturePtr(m_Texture.get());
        m_Targets[0].Initialize(device, info);
    }
    for (s32 i = 1; i < m_TargetCount; i++) {
        nn::gfx::DepthStencilViewInfo info = {};
        info.SetDefault();
        info.SetTexturePtr(m_Texture.get());
        info.SetImageDimension(nn::gfx::ImageDimension_2dArray);
        info.SetArrayRange(i - 1, 1);
        m_Targets[i].Initialize(device, info);
    }
}

/** Destroys the views and the texture. */
void DepthBuffer::finalize() {
    nn::gfx::Device* device = &m_Manager->m_Device;
    for (s32 i = 0; i < m_TargetCount; i++) {
        m_Targets[i].Finalize(device);
    }
    m_Targets.reset();
    Texture::finalize(true);
}

/** Releases the depth target views of the buffer. */
void DepthBuffer::finalizeTargets() {
    nn::gfx::Device* device = &m_Manager->m_Device;
    for (s32 i = 0; i < m_TargetCount; i++) {
        m_Targets[i].Finalize(device);
    }
    m_Targets.reset();
}

DepthBuffer::~DepthBuffer() {}

}  // namespace gfx
