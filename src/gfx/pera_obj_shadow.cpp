// gfx::PeraObjShadow.

#include "gfx/pera_obj_shadow.h"

#include "gfx/manager.h"

namespace gfx {

bool PeraObjShadow::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

void PeraObjShadow::draw(CommandBuffer& buffer) {
    drawMain(buffer, -1);
    drawPost(buffer);
}

bool PeraObjShadow::drawMain(CommandBuffer& buffer, int taskIndex) {
    _drawCore(buffer, taskIndex, false);
    return true;
}

// Stays U: main computes the command buffer's address after the texture slot is read (4 bytes
// shorter); the same two calls in DecalRendererOnShadow::drawShadow do not match either.
void PeraObjShadow::bindShadowTexture(CommandBuffer& buffer) {
    buffer.current().SetTextureAndSampler(11, nn::gfx::ShaderStage_Pixel, m_ShadowTexture->getSlot(),
                                          m_ShadowSampler.m_Slot);
    buffer.current().SetTextureAndSampler(11, nn::gfx::ShaderStage_Compute, m_ShadowTexture->getSlot(),
                                          m_ShadowSampler.m_Slot);
}

}  // namespace gfx
