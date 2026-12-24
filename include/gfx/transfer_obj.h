#pragma once

// gfx::TransferObj: a render object whose updates and drawing are std::functions set
// by its owner (wld::GfxObj::initialize hands it other objects' draw functions: "ApplyProbeShadow",
// "AR_DeferredDecal", ...). Member names are invented after the virtuals that call them.

#include <stddef.h>
#include <functional>

#include "gfx/render_obj.h"

namespace gfx {

/** A render object that calls functions its owner sets, to draw at a place of its own in the order. */
class TransferObj : public RenderObj {
public:
    /** Makes an object without functions, paused. */
    explicit TransferObj(Manager& manager);
    ~TransferObj() override;
    /** Nothing to wait for: the caller may delete the object at once. */
    bool destroy() override;
    void calc() override;
    void draw(CommandBuffer& buffer) override;
    void prepareDraw() override;
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;
    void drawPost(CommandBuffer& buffer) override;

    void setDraw(const std::function<void(CommandBuffer&)>& func) { m_Draw = func; }
    void setDrawMain(const std::function<bool(CommandBuffer&, int)>& func) { m_DrawMain = func; }
    void setDrawPost(const std::function<void(CommandBuffer&)>& func) { m_DrawPost = func; }

    /** Called by calc, draw, prepareDraw, drawMain (true without one) and drawPost when set. */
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
