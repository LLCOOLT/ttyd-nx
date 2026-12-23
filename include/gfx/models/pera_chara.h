#pragma once

// gfx::models::PeraChara (RTTI; derived from gfx::models::DefaultObj): a paper character's model.
// It is drawn batched and binds textures of its own. Member names are invented.

#include <vector>

#include "gfx/models/default_obj.h"
#include "types.h"

namespace gfx {
namespace models {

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

    // The kind of the component (not identified) whose presence clears yflip bit 4 (calc).
    static const u16 COMPONENT_KIND_HIDES_YFLIP_BIT4 = 0x34;

    PeraChara(Manager& manager, SceneObj* scene, const CreateArg& arg);
    ~PeraChara() override;
    void calc() override;
    /** Slot 20. */
    bool isBatched() const override { return true; }
    void bindTextures(CommandBuffer& buffer, CollectType type, s32 shapeIndex) override;
    /**
     * Once the model's components are added: its translucent pass, if any, draws it at half opacity while it
     * is shown with yflip bit 5 set.
     */
    void postAddComponent();

    // Members from 0x934, in DefaultObj's tail padding. calc writes them to the materials'
    // shader parameters (Param).
    bool m_Flag = false;  // 0x934: only the constructor's clear is traced
    // white_back: 1 when m_ShowsWhiteBack, -m_WhiteBackValue (0.5 when not positive) when
    // m_UsesWhiteBackValue, else 0.
    bool m_ShowsWhiteBack = false;       // 0x935
    bool m_UsesWhiteBackValue = false;   // 0x936
    f32 m_WhiteBackValue = 0.0f;         // 0x938
    // yflip: these flags as the bits 0-9 of a float (bit 4 dropped while the model has component
    // 0x34). Cleared by the constructor unless m_KeepsYFlipBits is set.
    bool m_YFlipBits[10];                // 0x93c
    bool m_KeepsYFlipBits = false;       // 0x946
    f32 m_Param0f = 0.0f;                // 0x948: param_0f, -1 after the constructor
    // Set by the constructor, cleared by every calc.
    bool m_FirstCalcFlags[3] = {};       // 0x94c
    // The indices of the shader parameters (Param) of each material, -1 for a missing one.
    std::vector<std::vector<s32>> m_ParamIndices;  // 0x950
};
static_assert(sizeof(PeraChara) == 0x970, "PeraChara layout");
static_assert(offsetof(PeraChara, m_Flag) == 0x934, "PeraChara layout");
static_assert(offsetof(PeraChara, m_ParamIndices) == 0x950, "PeraChara layout");

}  // namespace models
}  // namespace gfx
