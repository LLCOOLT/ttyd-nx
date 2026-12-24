#pragma once

// gfx::models::PeraChara: the model of a paper character. Member names are invented.

#include <vector>

#include "gfx/models/default_obj.h"
#include "types.h"

namespace gfx {
namespace models {

/**
 * The model of a paper character ("pera"): a flat figure whose sheets carry pictures. It binds those textures
 * itself and passes the looks of the paper (its white back, the effects of yflip) to the shaders.
 */
class PeraChara : public DefaultObj {
public:
    /** The shader parameters PeraChara sets on every material, in m_ParamIndices order. */
    enum Param {
        PARAM_YFLIP,
        PARAM_WHITE_BACK,
        PARAM_RESOLUTION,
        PARAM_PARAM_0F,
        PARAM_COUNT,
    };

    /** The effects of the paper model: each is one of the yflip bits (m_YFlipBits). */
    enum EffectType {
        EFFECT_TYPE_GRAY = 3,   // chr::SetEffectGray
        EFFECT_TYPE_GOLD = 6,   // chr::SetBadgeGold
        EFFECT_TYPE_FIX_Z = 8,  // chr::SetFixZEnable
    };

    // The key of gfx::TessellationComponent, whose presence clears yflip bit 4 (calc).
    static const u16 COMPONENT_KIND_HIDES_YFLIP_BIT4 = 0x34;

    PeraChara(Manager& manager, SceneObj* scene, const CreateArg& arg);
    ~PeraChara() override;
    void calc() override;
    /** True: the callers may cast the model to PeraChara. */
    bool isPeraChara() const override { return true; }
    void bindTextures(CommandBuffer& buffer, CollectType type, s32 shapeIndex) override;
    /**
     * Once the model's components are added: its translucent pass, if any, draws it at half opacity while it
     * is shown with yflip bit 5 set.
     */
    void postAddComponent();

    // Members from 0x934, in DefaultObj's tail padding. calc writes them to the materials'
    // shader parameters (Param).
    bool m_IsFlipped = false;  // 0x934: the character is mirrored (wld::chr::ModelCtrl::setFlip)
    // white_back: 1 when m_ShowsWhiteBack, -m_WhiteBackValue (0.5 when not positive) when
    // m_UsesWhiteBackValue, else 0.
    bool m_ShowsWhiteBack = false;       // 0x935
    bool m_UsesWhiteBackValue = false;   // 0x936
    f32 m_WhiteBackValue = 0.0f;         // 0x938
    // yflip: these flags as the bits 0-9 of a float (bit 4 dropped while the model has a
    // gfx::TessellationComponent). Cleared by the constructor unless m_KeepsYFlipBits is set.
    bool m_YFlipBits[10];                // 0x93c
    bool m_KeepsYFlipBits = false;       // 0x946
    f32 m_Param0f = 0.0f;                // 0x948: param_0f, -1 after the constructor
    // Set by the constructor, cleared by every calc.
    bool m_FirstCalcFlags[3] = {};       // 0x94c
    // The indices of the shader parameters (Param) of each material, -1 for a missing one.
    std::vector<std::vector<s32>> m_ParamIndices;  // 0x950
};
static_assert(sizeof(PeraChara) == 0x970, "PeraChara layout");
static_assert(offsetof(PeraChara, m_IsFlipped) == 0x934, "PeraChara layout");
static_assert(offsetof(PeraChara, m_ParamIndices) == 0x950, "PeraChara layout");

}  // namespace models
}  // namespace gfx
