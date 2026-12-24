#pragma once

// gfx::EffectDistributor: moves the effect emitters of the distributable kind into the draw view
// before the models while the renderer asks for it ("distributeEffectFixPreModel") or an event does, and back
// afterwards. Member names are invented.

#include <stddef.h>

#include "gfx/render_obj.h"

namespace gfx {

/** Moves the effects that ask for it in front of the models while they are drawn. */
class EffectDistributor : public RenderObj {
public:
    // The emitter resources' draw path that is distributed.
    static const s32 DISTRIBUTED_DRAW_PATH = 10;
    // The draw views (nn::vfx::Emitter::m_DrawViewFlag) calc moves the emitters to: on a request
    // or to restore them, and while the renderer's setting or m_ForcesPreModel holds.
    static const s32 DRAW_VIEW_DISTRIBUTED = 3;
    static const s32 DRAW_VIEW_FIXED = 8;
    // An emitter found in this view is moved to DRAW_VIEW_DISTRIBUTED without a request.
    static const s32 DRAW_VIEW_RESTORED = 10;

    /** Made by wld::GfxObj::initialize ("EffectDistributor"). */
    explicit EffectDistributor(Manager& manager)
        : RenderObj(manager), reserved_598(), m_DistributeRequested(true), m_RestorePending(true),
          m_IsDistributing(true), m_ForcesPreModel(false) {}
    ~EffectDistributor() override;

    /** Nothing to wait for: the caller may delete the object at once. */
    bool destroy() override;
    /** Sets the draw view of every distributable emitter of every effect, newest category first. */
    void calc() override;
    void draw(CommandBuffer& buffer) override;  // nothing
    /** Renderer::EVENT_DISTRIBUTE_EFFECTS asks for one distribution. */
    bool onEvent(s32 event, const void* arg) override;

    u8 reserved_598[0x5a8 - 0x598];
    bool m_DistributeRequested;  // 0x5a8: by onEvent, for one frame
    bool m_RestorePending;       // 0x5a9: the emitters were moved last frame
    bool m_IsDistributing;       // 0x5aa: cleared by calc
    bool m_ForcesPreModel;       // 0x5ab
};
static_assert(sizeof(EffectDistributor) == 0x5b0, "EffectDistributor layout");
static_assert(offsetof(EffectDistributor, m_DistributeRequested) == 0x5a8, "EffectDistributor layout");
static_assert(offsetof(EffectDistributor, m_ForcesPreModel) == 0x5ab, "EffectDistributor layout");

}  // namespace gfx
