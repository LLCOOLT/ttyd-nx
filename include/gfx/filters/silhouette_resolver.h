#pragma once

// gfx::filters::SilhouetteResolver (RTTI name): draws the silhouettes collected in
// "full_r8g8b8a8" over the screen in one colour (wld::GfxObj::m_SilhouetteResolver; the
// SetSilhouetteResolverVisibility native shows and hides it). Its code opens the unit of the HUD's
// status bar. Member names are invented (NAME_PROVENANCE.md).

#include <stddef.h>
#include <memory>

#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"

namespace gfx {

class ColorBuffer;

namespace filters {

class SilhouetteResolver : public ScreenSpaceObj {
public:
    // The event that hides the resolver (onEvent).
    static const s32 EVENT_HIDE = 1;

    // The constants: the colour in linear light and its opacity.
    struct Constants {
        f32 m_Color[3];
        f32 m_Alpha;
    };

    explicit SilhouetteResolver(Manager& manager);  // 0x71009679fc
    ~SilhouetteResolver() override;                  // 0x7100967d1c
    // Converts the colour from sRGB and writes the constants (0x7100967e2c).
    void calc() override;
    // Clears the silhouette target once, then draws it over the current target (0x7100968030).
    void draw(CommandBuffer& buffer) override;
    // EVENT_HIDE sets the first hide flag (0x7100968300).
    bool onEvent(s32 event, const void* arg) override;

    ColorBuffer* m_Target;           // 0x618: "full_r8g8b8a8"
    UniformBuffer m_Constants;       // 0x620
    std::shared_ptr<Shader> m_Shader;  // 0x6c0: "filter"/"silhouette_resolver"
    util::Sampler m_Sampler;         // 0x6d0: linear filters with mipmaps
    bool m_IsTargetCleared;          // 0x750
    s32 m_Color[3];                  // 0x754: sRGB, 0-255 (45, 30, 20)
    f32 m_Alpha;                     // 0x760: 0.75
};
static_assert(sizeof(SilhouetteResolver) == 0x770, "SilhouetteResolver layout");
static_assert(offsetof(SilhouetteResolver, m_Target) == 0x618, "SilhouetteResolver layout");
static_assert(offsetof(SilhouetteResolver, m_Alpha) == 0x760, "SilhouetteResolver layout");

}  // namespace filters
}  // namespace gfx
