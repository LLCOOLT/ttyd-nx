#pragma once

// gfx::EffectDistributor (RTTI names): moves the effect emitters of the distributable kind into
// the draw view before the models while the renderer asks for it ("distributeEffectFixPreModel")
// or an event does, and back afterwards. Member names are invented (NAME_PROVENANCE.md).

#include <stddef.h>

#include "gfx/render_obj.h"

namespace gfx {

class EffectDistributor : public RenderObj {
public:
    // The event that asks for one distribution (onEvent).
    static const s32 EVENT_DISTRIBUTE = 0x11;
    // The emitter resources' draw path that is distributed.
    static const s32 DISTRIBUTED_DRAW_PATH = 10;
    // The draw views (nn::vfx::Emitter::m_DrawViewFlag) calc moves the emitters to: on a request
    // or to restore them, and while the renderer's setting or m_ForcesPreModel holds.
    static const s32 DRAW_VIEW_DISTRIBUTED = 3;
    static const s32 DRAW_VIEW_FIXED = 8;

    // Inlined into wld::GfxObj::initialize ("EffectDistributor").
    explicit EffectDistributor(Manager& manager)
        : RenderObj(manager), pad_598(), m_DistributeRequested(true), m_RestorePending(true),
          m_IsDistributing(true), m_ForcesPreModel(false) {}
    ~EffectDistributor() override;  // 0x7100964fa4

    // Nothing to wait for: the caller may delete the object at once (0x710096596c).
    bool destroy() override;
    // Sets the draw view of every distributable emitter of every effect, newest category first
    // (0x7100965054).
    void calc() override;
    void draw(CommandBuffer& buffer) override;  // 0x710096594c: nothing
    // EVENT_DISTRIBUTE sets m_DistributeRequested (0x7100965950).
    bool onEvent(s32 event, const void* arg) override;

    u8 pad_598[0x5a8 - 0x598];
    bool m_DistributeRequested;  // 0x5a8: by onEvent, for one frame
    bool m_RestorePending;       // 0x5a9: the emitters were moved last frame
    bool m_IsDistributing;       // 0x5aa: cleared by calc
    bool m_ForcesPreModel;       // 0x5ab
};
static_assert(sizeof(EffectDistributor) == 0x5b0, "EffectDistributor layout");
static_assert(offsetof(EffectDistributor, m_DistributeRequested) == 0x5a8, "EffectDistributor layout");
static_assert(offsetof(EffectDistributor, m_ForcesPreModel) == 0x5ab, "EffectDistributor layout");

}  // namespace gfx
