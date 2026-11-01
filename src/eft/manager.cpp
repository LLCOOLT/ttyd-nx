#include "eft/manager.h"

#include "eft/sound_signal.h"

namespace eft {

namespace {

// Takes the effect out of its category and puts it back on the free list.
inline void ReleaseEffect(Manager* manager, Effect* effect) {
    manager->m_Categories[effect->m_Category]->m_Effects.erase(*effect);
    effect->m_Id = 0;
    effect->m_Data = nullptr;
    effect->m_EmitterCount = 0;
    effect->m_DrawPriority = Effect::DRAW_PRIORITY_DEFAULT;
    if (effect->m_SoundSignalTarget != nullptr) {
        delete effect->m_SoundSignalTarget;
        effect->m_SoundSignalTarget = nullptr;
    }
    effect->m_GroupId = "";
    effect->m_NextFree = manager->m_FreeEffects;
    manager->m_FreeEffects = effect;
}

}  // namespace

void Manager::fadeEffect(Effect* effect) {
    if (effect == nullptr) {
        return;
    }
    for (u32 i = 0; i < effect->m_EmitterCount; i++) {
        Emitter* emitter = effect->m_Emitters[i];
        if (emitter != nullptr) {
            emitter->m_Effect = nullptr;
            emitter->m_Index = -1;
            emitter->setVisible(true);
            emitter->kill();
            effect->m_Emitters[i] = nullptr;
        }
    }
    ReleaseEffect(this, effect);
}

void Manager::killEffect(Effect* effect) {
    if (effect == nullptr) {
        return;
    }
    for (u32 i = 0; i < effect->m_EmitterCount; i++) {
        Emitter* emitter = effect->m_Emitters[i];
        if (emitter != nullptr) {
            emitter->m_Effect = nullptr;
            emitter->m_Index = -1;
            emitter->setVisible(true);
            if (emitter->m_Bind != nullptr) {
                emitter->m_Bind->unbind();
            }
            g_Manager->m_Categories[emitter->m_Category]->m_Emitters.erase(*emitter);
            delete emitter;
            effect->m_Emitters[i] = nullptr;
        }
    }
    ReleaseEffect(this, effect);
}

}  // namespace eft
