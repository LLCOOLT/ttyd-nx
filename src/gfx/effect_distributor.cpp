// gfx::EffectDistributor.

#include "gfx/effect_distributor.h"

#include "eft/manager.h"
#include "gfx/manager.h"
#include "nn/vfx/vfx_Emitter.h"

namespace gfx {

// 0x7100964fa4 (the deleting destructor is 0x7100964fe8)
EffectDistributor::~EffectDistributor() {}

namespace {

// Moves `emitter` into its draw view if it is of the distributed kind: DRAW_VIEW_FIXED when
// `fix` (the renderer's setting) or the distributor forces it, else DRAW_VIEW_DISTRIBUTED when
// there was a request, a pending restore, or the emitter is in view 10.
inline void DistributeEmitter(const EffectDistributor* distributor, nn::vfx::Emitter* emitter, bool fix) {
    if (emitter->m_pEmitterResource->m_DrawPath != EffectDistributor::DISTRIBUTED_DRAW_PATH) {
        return;
    }
    if (fix || distributor->m_ForcesPreModel) {
        emitter->SetDrawViewFlag(EffectDistributor::DRAW_VIEW_FIXED);
    } else if (distributor->m_DistributeRequested) {
        emitter->SetDrawViewFlag(EffectDistributor::DRAW_VIEW_DISTRIBUTED);
    } else if (distributor->m_RestorePending || emitter->m_DrawViewFlag == 10) {
        emitter->SetDrawViewFlag(EffectDistributor::DRAW_VIEW_DISTRIBUTED);
    }
}

}  // namespace

bool EffectDistributor::destroy() {
    return true;
}

// 0x7100965054
void EffectDistributor::calc() {
    bool fix = g_Manager->m_Renderer->m_DistributeEffectFixPreModel;
    if (!m_DistributeRequested && !fix) {
        if (!m_ForcesPreModel) {
            bool restore = m_RestorePending;
            m_IsDistributing = false;
            if (!restore) {
                return;
            }
        }
    }
    m_IsDistributing = false;
    auto distributeAll = [&](bool useFix) {
        std::vector<std::unique_ptr<eft::Category> >& categories = eft::g_Manager->m_Categories;
        for (s32 c = static_cast<s32>(categories.size()) - 1; c >= 0; c--) {
            for (eft::Effect& effect : categories[c]->m_Effects) {
#pragma unroll
                for (s32 i = 0; i < eft::Effect::EMITTER_MAX; i++) {
                    if (i >= effect.m_EmitterCount) {
                        break;
                    }
                    eft::Emitter* emitter = effect.m_Emitters[i];
                    if (emitter == nullptr) {
                        continue;
                    }
                    eft::EffectEmitter* effectEmitter = dynamic_cast<eft::EffectEmitter*>(emitter);
                    if (effectEmitter == nullptr) {
                        continue;
                    }
                    nn::vfx::EmitterSet* set = effectEmitter->m_Handle.GetEmitterSet();
                    if (set == nullptr) {
                        continue;
                    }
                    s32 count = set->m_pEmitterSetResource->m_EmitterCount;
                    for (s32 j = 0; j < count; j++) {
                        nn::vfx::Emitter* vfxEmitter = set->GetAliveEmitter(j);
                        if (vfxEmitter == nullptr) {
                            continue;
                        }
                        DistributeEmitter(this, vfxEmitter, useFix);
                        for (nn::vfx::Emitter* child = vfxEmitter->m_pChildHead; child != nullptr;
                             child = child->m_pNextEmitter) {
                            DistributeEmitter(this, child, useFix);
                        }
                    }
                }
            }
        }
    };
    if (fix) {
        distributeAll(true);
    } else {
        distributeAll(false);
    }
    if (m_RestorePending) {
        m_RestorePending = false;
    }
    if (m_DistributeRequested || fix || m_ForcesPreModel) {
        m_DistributeRequested = false;
        m_RestorePending = true;
    }
}

// 0x710096594c
void EffectDistributor::draw(CommandBuffer& buffer) {}

// 0x7100965950
bool EffectDistributor::onEvent(s32 event, const void* arg) {
    if (event == EVENT_DISTRIBUTE) {
        m_DistributeRequested = true;
    }
    return event == EVENT_DISTRIBUTE;
}

}  // namespace gfx
