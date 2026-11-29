// gfx::filters::SilhouetteResolver. main has it at the start of the status bar's address range
// (ui/hud_4) but in a unit of its own: its sampler lambda is $_0, as is ui::hud::Initialize's.

#include <cmath>
#include <memory>

#include "gfx/filters/silhouette_resolver.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "gfx/shader.h"

namespace gfx {
namespace filters {

// 0x71009679fc
SilhouetteResolver::SilhouetteResolver(Manager& manager)
    : ScreenSpaceObj(manager, {1, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}),
      m_Target(nullptr),
      m_IsTargetCleared(false) {
    m_Target = m_Manager->findColorBuffer("full_r8g8b8a8");
    m_Shader = std::make_shared<Shader>("filter", "silhouette_resolver");
    m_Shader->selectProgram();
    // The lambda's call operator:
    // 0x71009683bc
    m_Sampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
    });
    m_Color[0] = 45;
    m_Color[1] = 30;
    m_Color[2] = 20;
    m_Alpha = 0.75f;
    m_Constants.initialize(m_Manager->m_BufferMemory, sizeof(Constants));
    m_Constants.clear<Constants>();
}

// 0x7100967d1c
SilhouetteResolver::~SilhouetteResolver() {
    m_Sampler.finalize();
    m_Constants.finalize();
}

namespace {

// The linear-light value of the sRGB channel `value` (0-255).
inline f32 SrgbToLinear(s32 value) {
    f32 c = value / 255.0f;
    if (c <= 0.04045f) {
        return c / 12.92f;
    }
    return powf((c + 0.055f) / 1.055f, 2.4f);
}

}  // namespace

// 0x7100967e2c
void SilhouetteResolver::calc() {
    ScreenSpaceObj::calc();
    Constants* constants = m_Constants.map<Constants>();
    if (constants == nullptr) {
        return;
    }
    constants->m_Color[0] = SrgbToLinear(m_Color[0]);
    constants->m_Color[1] = SrgbToLinear(m_Color[1]);
    constants->m_Color[2] = SrgbToLinear(m_Color[2]);
    constants->m_Alpha = m_Alpha;
    m_Constants.unmap();
}

// 0x7100968030
void SilhouetteResolver::draw(CommandBuffer& buffer) {
    // TODO: 720 bytes. Invalidates the texture cache; the first time (m_IsTargetCleared clear)
    // binds m_Target alone, clears it to 0 and unbinds it. Then binds the current colour target
    // of the manager's frame, loads m_Shader, binds m_Target through m_Sampler and m_Constants
    // to the pixel stage, sets the object's blend, depth and rasterizer states and draws a
    // full-screen triangle.
}

// 0x7100968300
bool SilhouetteResolver::onEvent(s32 event, const void* arg) {
    if (event == EVENT_HIDE) {
        m_HideFlags |= 1;
    }
    return event == EVENT_HIDE;
}

}  // namespace filters
}  // namespace gfx
