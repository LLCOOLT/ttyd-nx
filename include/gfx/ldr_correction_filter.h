#pragma once

// gfx::LdrCorrectionFilter (RTTI names): the low dynamic range correction of the screen, a
// "filter"/"correct" pass over the "pre_hud" colour buffer whose strength steps with a level, and
// a "filter"/"gradation" preview; each is drawn in a rectangle given in 1920x1080 units. Member
// names are invented (NAME_PROVENANCE.md).

#include <memory>

#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "math/vector.h"
#include "types.h"

namespace gfx {

class ColorBuffer;

class LdrCorrectionFilter : public ScreenSpaceObj {
public:
    explicit LdrCorrectionFilter(Manager& manager);  // 0x71003aebc8
    ~LdrCorrectionFilter() override;                 // 0x71003aeef8

    // Follows the screen size, works out m_Strength from m_Level, writes it to the constants and
    // tells the render objects (event 7; 0x71003af020).
    void calc() override;
    void draw(CommandBuffer& buffer) override;  // 0x71003af1d4

    std::shared_ptr<Shader> m_CorrectShader;          // 0x618: "filter"/"correct"
    UniformBuffer m_Constants;                        // 0x628: 0x10 bytes, slot 4 of the pixel stage
    std::shared_ptr<Shader> m_GradationShader;        // 0x6c8: "filter"/"gradation"
    ColorBuffer* m_PreHud = nullptr;                  // 0x6d8: "pre_hud"
    s32 m_Level = 0;                                  // 0x6e0: -4 to 4
    f32 m_Strength = 1.0f;                            // 0x6e4
    f32 m_MaxStrength = 0.75f;                        // 0x6e8: at level 4
    f32 m_MinStrength = 1.25f;                        // 0x6ec: at level -4
    bool m_Enable = false;                            // 0x6f0
    // The rectangles in 1920x1080 units, as a corner and a size. Two members each, not one
    // rectangle struct: the corner and the size are addressed from the object, which gives main's
    // separate address for each half of the correction rectangle in the constructor.
    math::Vec2 m_CorrectPos{0.0f, 0.0f};              // 0x6f4
    math::Vec2 m_CorrectSize{1.0f, 1.0f};             // 0x6fc
    bool m_ShowsGradation = false;                    // 0x704
    math::Vec2 m_GradationPos{0.0f, 0.0f};            // 0x708
    math::Vec2 m_GradationSize{1.0f, 1.0f};           // 0x710
};
static_assert(sizeof(LdrCorrectionFilter) == 0x720, "LdrCorrectionFilter layout");
static_assert(offsetof(LdrCorrectionFilter, m_CorrectShader) == 0x618, "LdrCorrectionFilter layout");
static_assert(offsetof(LdrCorrectionFilter, m_CorrectSize) == 0x6fc, "LdrCorrectionFilter layout");
static_assert(offsetof(LdrCorrectionFilter, m_GradationSize) == 0x710, "LdrCorrectionFilter layout");

}  // namespace gfx
