// gfx::CharaEnvObj: looks up the character effect textures ("Cmn_CharacterRainbow", "Cmn_MAR_gold") each
// frame and keeps the two samplers they are read with. It draws nothing itself.

#include "gfx/chara_env_obj.h"

#include "gfx/manager.h"

namespace gfx {

CharaEnvObj::CharaEnvObj(Manager& manager) : RenderObj(manager) {
    m_RainbowSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
            info.SetFilterMode(nn::gfx::FilterMode_Anisotropic);
            info.SetMaxAnisotropy(4);
        },
        &m_Finalizer);
    m_GoldSampler.initialize(
        [](nn::gfx::SamplerInfo& info) {
            info.SetAddressU(nn::gfx::TextureAddressMode_Repeat);
            info.SetAddressV(nn::gfx::TextureAddressMode_Repeat);
        },
        &m_Finalizer);
}

CharaEnvObj::~CharaEnvObj() {
    m_Finalizer.finalize();
}

/** Hands the object to the manager's delayed deletion. */
bool CharaEnvObj::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

/** Looks the two textures up again. */
void CharaEnvObj::calc() {
    TextureLibrary* library = m_Manager->m_TextureLibrary;
    m_RainbowTexture = library->findTexture(0, "Cmn_CharacterRainbow");
    m_GoldTexture = library->findTexture(0, "Cmn_MAR_gold");
}

/** Draws nothing: the object only holds what the paper characters' shaders read. */
void CharaEnvObj::draw(CommandBuffer& buffer) {}

}  // namespace gfx
