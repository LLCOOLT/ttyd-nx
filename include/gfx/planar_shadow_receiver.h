#pragma once

// gfx::PlanarShadowReceiver (RTTI names): draws the planar shadows of the casters onto the
// receivers. Member names are invented (NAME_PROVENANCE.md).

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

class PlanarShadowReceiver : public ScreenSpaceObj, private UtilMixin {
public:
    explicit PlanarShadowReceiver(Manager& manager);  // 0x71009f765c
    ~PlanarShadowReceiver() override;                 // 0x71009f7a30
    // Hands the object to the manager's delayed deletion (0x71009f8118).
    bool destroy() override;
    // Collects the scene's models into m_Elements as collect type 0x17 (0x71009f7bd0).
    void calc() override;
    // Nothing: drawEx draws the receivers (0x71009f7c10).
    void draw(CommandBuffer& buffer) override;
    // Handles event 0 only (0x71009f810c).
    bool onEvent(s32 event, const void* arg) override;
    // The parameters, under the object's name (0x71009f81e0).
    void exchangeParams(ParamArchive& archive) override;
    // Draws the receivers (0x71009f7c14; name from its lambda).
    void drawEx(CommandBuffer& buffer);

    Renderer* m_Renderer;               // 0x630
    std::shared_ptr<Shader> m_Shader;   // 0x638: "receive_shadow"/"receive_planar_shadow"
    nn::gfx::DepthStencilState m_DepthEqual;  // 0x648: depth equal, no writes
    nn::gfx::BlendState m_CasterBlend;  // 0x668: mode 10, for the casters (shader types 0x30)
    nn::gfx::BlendState m_ReceiverBlend;  // 0x690: mode 3, for the receivers (0x31)
    ColorBuffer* m_Target;              // 0x6b8: "full_r8g8b8a8", looked up by each drawEx
    FrameBuffer* m_FrameBuffer;         // 0x6c0: the receivers are drawn into
    util::Sampler m_Sampler;            // 0x6c8
    std::unique_ptr<element::Manager> m_Elements;  // 0x748
    SceneObj* m_Scene;                  // 0x750: whose models are collected
    // Cleared by the constructor and never read (provisional name).
    void* m_Reserved;                   // 0x758
    bool m_ReceivesShadowOnBackground;  // 0x760: "useReceiveShadowToBackGround"
};
static_assert(sizeof(PlanarShadowReceiver) == 0x770, "PlanarShadowReceiver layout");
static_assert(offsetof(PlanarShadowReceiver, m_Renderer) == 0x630, "PlanarShadowReceiver layout");
static_assert(offsetof(PlanarShadowReceiver, m_Target) == 0x6b8, "PlanarShadowReceiver layout");
static_assert(offsetof(PlanarShadowReceiver, m_ReceivesShadowOnBackground) == 0x760, "PlanarShadowReceiver layout");

}  // namespace gfx
