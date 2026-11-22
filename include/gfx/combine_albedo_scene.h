#pragma once

// gfx::CombineAlbedoScene (RTTI: gfx::SceneObj, private gfx::UtilMixin at 0x6e8): draws the models
// that have a gfx::CombineAlbedoComponent into its own albedo buffers ("filter"/"clear_depth",
// "reflection"/"make_mipmap", 256x256 and 128x128 frame buffers). Only the members that
// decompiled code uses are mapped; their names are invented (NAME_PROVENANCE.md).

#include <memory>
#include <string>

#include "gfx/frame_buffer.h"
#include "gfx/model_component.h"
#include "gfx/scene_obj.h"
#include "gfx/shader.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

class CombineAlbedoCore;
class ModelObj;

// The component of a model drawn by CombineAlbedoScene (RTTI name; its destructor is in
// src/gfx/combine_albedo_component.cpp). Only the members the destructor and the calc read are
// mapped.
class CombineAlbedoComponent : public ModelComponent {
public:
    static const u16 KIND = 0x2f;

    ~CombineAlbedoComponent() override;  // 0x7100a83300

    std::shared_ptr<CombineAlbedoCore> m_Core;  // 0x08: the drawing state (RTTI name)
    ModelObj* m_Model;                          // 0x18
    std::string m_Name;                         // 0x20
};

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

    // Draws the models of the scene that combine albedo (0x7100a81990).
    void _drawCore(CommandBuffer& buffer, int taskIndex, bool first, bool second) const;

    SceneObj* m_Scene;                          // 0x700: whose models are drawn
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
    // ("SlitTex", ...).
    struct Target {
        std::string m_Name;
        std::unique_ptr<FrameBuffer> m_FrameBuffer;
    };
    Target m_Targets[4];                         // 0x880
    s32 m_TargetCount;                           // 0x900
};

}  // namespace gfx
