#pragma once

// gfx::PlanarShadowReceiver: draws the planar shadows of the casters onto the receivers. Member
// names are invented.

#include <stddef.h>
#include <memory>

#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"

namespace gfx {

class ColorBuffer;
class FrameBuffer;
class Renderer;
class SceneObj;
namespace element {
class Manager;
}

/** Draws the flat shadows of the casters onto the receivers. */
class PlanarShadowReceiver : public ScreenSpaceObj, private UtilMixin {
public:
    explicit PlanarShadowReceiver(Manager& manager);
    ~PlanarShadowReceiver() override;
    /** Hands the object to the manager's delayed deletion. */
    bool destroy() override;
    /** Collects the scene's models into m_Elements for COLLECT_TYPE_PLANAR_SHADOW. */
    void calc() override;
    /** Nothing: drawEx draws the receivers. */
    void draw(CommandBuffer& buffer) override;
    /** Does nothing; true for EVENT_RESIZE. */
    bool onEvent(s32 event, const void* arg) override;
    /** Exchanges the parameters with `archive`, under the object's name. */
    void exchangeParams(ParamArchive& archive) override;
    /** Draws the shadows of the casters and lays them over the receivers. */
    void drawEx(CommandBuffer& buffer);

    Renderer* m_Renderer;               // 0x630
    std::shared_ptr<Shader> m_Shader;   // 0x638: "receive_shadow"/"receive_planar_shadow"
    nn::gfx::DepthStencilState m_DepthEqual;  // 0x648: depth equal, no writes
    nn::gfx::BlendState m_CasterBlend;  // 0x668: BLEND_MODE_MIN, for the casters (RENDER_CATEGORY_PLANAR_SHADOW)
    nn::gfx::BlendState m_ReceiverBlend;  // 0x690: BLEND_MODE_MULTIPLY, for the receivers
    ColorBuffer* m_Target;              // 0x6b8: "full_r8g8b8a8", looked up by each drawEx
    FrameBuffer* m_FrameBuffer;         // 0x6c0: the receivers are drawn into
    util::Sampler m_Sampler;            // 0x6c8
    std::unique_ptr<element::Manager> m_Elements;  // 0x748
    SceneObj* m_Scene;                  // 0x750: whose models are collected
    // Cleared by the constructor and never read.
    void* reserved_758;                   // 0x758
    bool m_ReceivesShadowOnBackground;  // 0x760: "useReceiveShadowToBackGround"
};
static_assert(sizeof(PlanarShadowReceiver) == 0x770, "PlanarShadowReceiver layout");
static_assert(offsetof(PlanarShadowReceiver, m_Renderer) == 0x630, "PlanarShadowReceiver layout");
static_assert(offsetof(PlanarShadowReceiver, m_Target) == 0x6b8, "PlanarShadowReceiver layout");
static_assert(offsetof(PlanarShadowReceiver, m_ReceivesShadowOnBackground) == 0x760, "PlanarShadowReceiver layout");

}  // namespace gfx
