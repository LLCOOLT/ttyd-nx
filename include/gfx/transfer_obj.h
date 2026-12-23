#pragma once

// gfx::TransferObj (RTTI names): a render object whose updates and drawing are std::functions set
// by its owner (wld::GfxObj::initialize hands it other objects' draw functions: "ApplyProbeShadow",
// "AR_DeferredDecal", ...). Member names are invented after the virtuals that call them
// (NAME_PROVENANCE.md).

#include <stddef.h>
#include <functional>

#include "gfx/render_obj.h"

namespace gfx {

class TransferObj : public RenderObj {
public:
    // Inlined into wld::GfxObj::initialize.
    explicit TransferObj(Manager& manager);
    ~TransferObj() override;  // 0x7100a8bb4c
    // Nothing to wait for: the caller may delete the object at once (0x7100a8bdcc).
    bool destroy() override;
    void calc() override;                                    // 0x7100a8bdd4
    void draw(CommandBuffer& buffer) override;               // 0x7100a8bdec
    void prepareDraw() override;                             // 0x7100a8be04
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;  // 0x7100a8be1c
    void drawPost(CommandBuffer& buffer) override;           // 0x7100a8be5c

    void setDraw(const std::function<void(CommandBuffer&)>& func) { m_Draw = func; }
    void setDrawMain(const std::function<bool(CommandBuffer&, int)>& func) { m_DrawMain = func; }
    void setDrawPost(const std::function<void(CommandBuffer&)>& func) { m_DrawPost = func; }

    // Called by calc (0x7100a8bdd4), draw (0x7100a8bdec), prepareDraw (0x7100a8be04), drawMain
    // (0x7100a8be1c; true without one) and drawPost (0x7100a8be5c) when set.
    std::function<void()> m_Calc;                         // 0x5a0
    std::function<void(CommandBuffer&)> m_Draw;           // 0x5d0
    std::function<void()> m_PrepareDraw;                  // 0x600
    std::function<bool(CommandBuffer&, int)> m_DrawMain;  // 0x630
    std::function<void(CommandBuffer&)> m_DrawPost;       // 0x660
};
static_assert(sizeof(TransferObj) == 0x690, "TransferObj layout");
static_assert(offsetof(TransferObj, m_Calc) == 0x5a0, "TransferObj layout");
static_assert(offsetof(TransferObj, m_DrawPost) == 0x660, "TransferObj layout");

}  // namespace gfx
