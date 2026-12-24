#pragma once

// gfx::CharaEnvObj: looks up the character effect textures ("Cmn_CharacterRainbow",
// "Cmn_MAR_gold") each frame and keeps the two samplers they are read with. It draws nothing itself. Member
// names are invented.

#include <stddef.h>

#include "gfx/render_obj.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DescriptorSlot.h"

namespace gfx {

/** Holds the textures of the character effects and their samplers. */
class CharaEnvObj : public RenderObj, private UtilMixin {
public:
    explicit CharaEnvObj(Manager& manager);
    ~CharaEnvObj() override;

    /** Hands the object to the manager's delayed deletion. */
    bool destroy() override;
    /** Looks the two textures up again. */
    void calc() override;
    void draw(CommandBuffer& buffer) override;

    util::Sampler m_RainbowSampler;            // 0x5b0: anisotropic
    nn::gfx::DescriptorSlot m_RainbowTexture;  // 0x630
    nn::gfx::DescriptorSlot m_GoldTexture;     // 0x638
    util::Sampler m_GoldSampler;               // 0x640: repeating
};
static_assert(sizeof(CharaEnvObj) == 0x6c0, "CharaEnvObj layout");
static_assert(offsetof(CharaEnvObj, m_RainbowSampler) == 0x5b0, "CharaEnvObj layout");
static_assert(offsetof(CharaEnvObj, m_GoldSampler) == 0x640, "CharaEnvObj layout");

}  // namespace gfx
