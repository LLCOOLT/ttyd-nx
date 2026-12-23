#pragma once

// gfx::CombineAlbedoScene (RTTI: gfx::SceneObj, private gfx::UtilMixin at 0x6e8): draws the models
// that have a gfx::CombineAlbedoComponent into its own albedo buffers ("filter"/"clear_depth",
// "reflection"/"make_mipmap", 256x256 and 128x128 frame buffers). Only the members that
// decompiled code uses are mapped; their names are invented (NAME_PROVENANCE.md).

#include <memory>
#include <string>
#include <vector>

#include "gfx/camera.h"
#include "gfx/command_buffer.h"
#include "gfx/frame_buffer.h"
#include "gfx/model_component.h"
#include "gfx/scene_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "types.h"
#include "util/ptr_holder.h"

namespace gfx {

class Camera;
struct GpuMemory;
class ModelObj;
namespace models {
class DefaultObj;
}

// The drawing state of a CombineAlbedoComponent (RTTI name; made with std::make_shared by
// CombineAlbedoCore::setup). Only what the decompiled code reads is mapped.
class CombineAlbedoCore {
public:
    // What a CombineAlbedoComponent's core is set up from (0x30 bytes; filled on the stack by
    // chr::SetupAfterReflection and SlitModelCtrl::initialize). Names invented.
    struct InitArg {
        // The defaults (1 x 1, a 1 x 1 volume, one mip) are stored in main before the caller's own
        // values (chr::SetupAfterReflection).
        const char* m_Name = nullptr;  // 0x00: the component's name ("<model>_FrontReflectionImage", ...)
        s32 m_Width = 1;     // 0x08: the texture's size
        s32 m_Height = 1;    // 0x0c
        math::Vec2 m_Size = math::Vec2(1.0f, 1.0f);  // 0x10: the camera's volume
        math::Vec2 m_Center; // 0x18
        f32 m_Category;      // 0x20: copied as a float in main (CombineAlbedoComponent::setup)
        f32 m_Flags;         // 0x24
        s32 m_MipCount = 1;  // 0x28: the texture's mip count (_makeMipmap fills mips 1-3)
        bool m_FitBounds;    // 0x2c
        bool m_Flip;         // 0x2d: the camera looks from behind
        bool m_FollowModel;  // 0x2e: the camera follows the model's transform
        bool m_Unk2f;        // 0x2f
    };

    // Sets the core up from `arg`: the texture and its memory, and the camera (inlined into
    // CombineAlbedoComponent::setup in main).
    void setup(::util::PtrHolder<models::DefaultObj> model, const InitArg& arg);

    // Copies the combined albedo into the manager's shared frame buffer (0x7100a83200).
    void copyResult(CommandBuffer& buffer) const;

    // User-provided: the object is not cleared before its members are set (main's make_shared stores
    // each one; the view's size and centre are left as they are).
    CombineAlbedoCore() {
        m_VolumeMtx._m.val[0] = nn::util::neon::VectorSet(1.0f, 0.0f, 0.0f, 0.0f);
        m_VolumeMtx._m.val[1] = nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f, 0.0f);
        m_VolumeMtx._m.val[2] = nn::util::neon::VectorSet(0.0f, 0.0f, 1.0f, 0.0f);
        m_VolumeMtx._m.val[3] = nn::util::neon::VectorSet(0.0f, 0.0f, 0.0f, 0.0f);
    }

    ~CombineAlbedoCore() {
        if (m_CameraHolder != nullptr) {
            m_CameraHolder.reset();
            m_Camera = nullptr;
        } else {
            m_Camera->m_Manager->removeCamera(m_Camera);
        }
        m_Finalizer.finalize();
        m_Memory->destroy();
    }

    Finalizer m_Finalizer;            // 0x00
    bool m_Flip = false;              // 0x18: InitArg::m_Flip
    bool m_FollowModel = false;       // 0x19
    bool m_Unk1a = false;             // 0x1a
    u8 pad_1b;
    math::Vec2 m_Size = math::Vec2(1.0f, 1.0f);  // 0x1c: InitArg::m_Size (SlitModelCtrl::setMode)
    math::Vec2 m_Center;              // 0x24
    math::Vec2 m_Offset;              // 0x2c: (-0.02, -0.2) when flipped
    u8 pad_34[0x38 - 0x34];
    nn::util::Vector2f m_ViewSize;    // 0x38: what calc fits the camera to
    nn::util::Vector2f m_ViewCenter;  // 0x40
    u8 pad_48[0x50 - 0x48];
    // The camera volume in the world (calc, when following the model; columns x, y, z, origin).
    math::Mtx44 m_VolumeMtx;          // 0x50
    bool m_Behind = false;            // 0x90: the camera looks at the model's back
    u8 pad_91[0x94 - 0x91];
    f32 m_Category = 0.0f;            // 0x94
    f32 m_Flags = 0.0f;               // 0x98
    bool m_FitBounds = false;         // 0x9c
    bool m_Mirror = false;            // 0x9d
    u8 pad_9e[0xa0 - 0x9e];
    s32 m_Width = 0;                  // 0xa0
    s32 m_Height = 0;                 // 0xa4
    s32 m_MipCount = 0;               // 0xa8: InitArg::m_MipCount
    u8 pad_ac[0xb0 - 0xac];
    // The texture the albedo is combined in, and its sampler (initialized by setup).
    util::TextureSet m_Target;         // 0xb0
    // The orthographic camera "CombineAlbedo" (owned by m_CameraHolder); its constants are what
    // bindConstants binds. FIXME: mapped before as a std::shared_ptr<Shader> m_Shader.
    Camera* m_Camera = nullptr;        // 0x148
    std::unique_ptr<Camera> m_CameraHolder;  // 0x150
    GpuMemory* m_Memory = nullptr;     // 0x158: the texture's memory
    u32 m_LastCounter = 0;             // 0x160: the sys::g_Counter of the last calc
    // Drawn by either pass (inline in main: calc tests the two bytes or-ed, not one by one).
    bool isDrawn() const { return m_IsDrawn || m_IsDrawnShading; }
    // Whether m_IsSuppressed is set. Only the copy inlined into CombineAlbedoScene::_drawCore at link
    // time exists (provisional name).
    bool isSuppressed() const;
    bool m_IsDrawn = false;            // 0x164
    bool m_IsDrawnShading = false;     // 0x165
    bool m_IsSuppressed = false;       // 0x166: the core is not drawn while it is set (provisional name)
};
static_assert(offsetof(CombineAlbedoCore, m_VolumeMtx) == 0x50, "CombineAlbedoCore layout");
static_assert(offsetof(CombineAlbedoCore, m_Camera) == 0x148, "CombineAlbedoCore layout");
static_assert(offsetof(CombineAlbedoCore, m_IsSuppressed) == 0x166, "CombineAlbedoCore layout");
static_assert(sizeof(CombineAlbedoCore::InitArg) == 0x30, "CombineAlbedoCore::InitArg layout");
static_assert(offsetof(CombineAlbedoCore::InitArg, m_Category) == 0x20, "CombineAlbedoCore::InitArg layout");
static_assert(offsetof(CombineAlbedoCore::InitArg, m_FollowModel) == 0x2e, "CombineAlbedoCore::InitArg layout");

// The component of a model drawn by CombineAlbedoScene (RTTI name; its destructor is in
// src/gfx/combine_albedo_component.cpp). Only the members the destructor and the calc read are
// mapped.
class CombineAlbedoComponent : public ModelComponent {
public:
    static const u16 KIND = 0x2f;

    // FAKE: out of line in src/gfx/combine_albedo_component.cpp: main inlines the construction (wld::chr::SlitModelCtrl), and a
    // constructor inline in the header gives that unit an available_externally copy of the vtable,
    // which then loses dso_local and the destructors reach it through the GOT instead of directly.
    CombineAlbedoComponent();
    ~CombineAlbedoComponent() override;  // 0x7100a83300
    // Places the core's camera on the model and updates it (0x7100a83454; partly drafted).
    void calc() override;
    // Gives the component its core: `share`'s when given, else a new one set up from `arg`
    // (CombineAlbedoCore::setup inlined: the texture, its memory and the camera); then the model
    // and the name (0x7100a838d0).
    void setup(models::DefaultObj* model, const CombineAlbedoComponent* share,
               const CombineAlbedoCore::InitArg& arg);
    // Binds the core's shader constants at slot 2, and of the domain stage too when `model` has
    // an enabled component 0x34 (0x7100a83e14).
    void bindConstants(CommandBuffer& buffer, models::DefaultObj* model) const;

    std::shared_ptr<CombineAlbedoCore> m_Core;  // 0x08: the drawing state (RTTI name)
    ModelObj* m_Model;                          // 0x18
    std::string m_Name;                         // 0x20
};
static_assert(offsetof(CombineAlbedoComponent, m_Core) == 0x8, "CombineAlbedoComponent layout");
static_assert(offsetof(CombineAlbedoComponent, m_Name) == 0x20, "CombineAlbedoComponent layout");

class CombineAlbedoScene : public SceneObj, private UtilMixin {
public:
    explicit CombineAlbedoScene(Manager& manager);  // 0x7100a80928
    ~CombineAlbedoScene() override;                 // 0x7100a812ac

    // Finalizes the states, then SceneObj::destroy; never deleted at once (0x7100a814c0).
    bool destroy() override;
    void calc() override { SceneObj::calc(); }  // 0x7100a81578
    void draw(CommandBuffer& buffer) override;                      // 0x7100a8157c
    void prepareDraw() override;                                    // 0x7100a815bc
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;  // 0x7100a81630
    void drawPost(CommandBuffer& buffer) override {}                // 0x7100a823d4
    void exchangeParams(ParamArchive& archive) override {}          // 0x7100a82938

    // The shading pass that ShadingCombineAlbedoScene draws, for task `taskIndex` (-1 when
    // drawn without tasks; 0x7100a823d8).
    void drawShading(CommandBuffer& buffer, int taskIndex);

    // Draws the models of the scene that combine albedo, each into a frame buffer of its size (or
    // the shared one) and then makes its mips; returns whether the shared frame buffer was drawn
    // into, which the caller clears. `first` draws the models of m_Scene instead of its own
    // (0x7100a81990). The last flag is known from the lambda's type name only: nothing reads it, and
    // main's callers leave its register unset.
    bool _drawCore(CommandBuffer& buffer, int taskIndex, bool first, bool) const;
    // Makes the mips of the component's combined albedo with m_MipmapShader (0x7100a82734).
    void _makeMipmap(CommandBuffer& buffer, const CombineAlbedoComponent* component) const;
    // The component called `name` of the first visible model that has one, or null (inlined into
    // UseCombineAlbedoComponent::calc at the link).
    const CombineAlbedoComponent* findComponent(std::string_view name) const;

    SceneObj* m_Scene = nullptr;                // 0x700: whose models are drawn
    nn::gfx::RasterizerState m_Rasterizer;      // 0x708
    nn::gfx::DepthStencilState m_DepthTestWrite;  // 0x738: less or equal, with writes
    nn::gfx::DepthStencilState m_DepthGreater;    // 0x754: greater depth, where the stencil is not 1
    nn::gfx::DepthStencilState m_StencilClear;    // 0x770
    u8 pad_78c[0x790 - 0x78c];
    nn::gfx::BlendState m_AlphaMaxBlend;        // 0x790: the alpha is the largest written
    nn::gfx::BlendState m_Blend;                // 0x7b8
    util::Sampler m_Sampler;                    // 0x7e0
    std::shared_ptr<Shader> m_ClearDepthShader;  // 0x860: "filter", "clear_depth"
    std::shared_ptr<Shader> m_MipmapShader;      // 0x870: "reflection", "make_mipmap"
    // The frame buffers the albedo is drawn into, by the texture name they are bound as
    // ("SlitTex", ...). The constructor builds three (SlitTex 215x250, 256x256 and 128x128);
    // the fourth slot is never filled.
    struct Target {
        std::string m_Name;
        std::unique_ptr<FrameBuffer> m_FrameBuffer;
    };
    Target m_Targets[4];                         // 0x880
    s32 m_TargetCount = 0;                       // 0x900
    // Every core is drawn into the manager's shared frame buffer, not into the target of its size
    // (provisional name).
    bool m_DrawsToSharedFrameBuffer = false;     // 0x904
    // The mips of the results are not made (provisional name).
    bool m_SkipsMipmaps = false;                 // 0x905
};
static_assert(sizeof(CombineAlbedoScene) == 0x910, "CombineAlbedoScene layout");
static_assert(offsetof(CombineAlbedoScene, m_Scene) == 0x700, "CombineAlbedoScene layout");
static_assert(offsetof(CombineAlbedoScene, m_Sampler) == 0x7e0, "CombineAlbedoScene layout");
static_assert(offsetof(CombineAlbedoScene, m_SkipsMipmaps) == 0x905, "CombineAlbedoScene layout");

}  // namespace gfx
