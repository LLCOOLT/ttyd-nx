#include "eft/manager.h"

#include "eft/data.h"
#include "eft/effect.h"
#include "eft/emitter.h"

namespace eft {

namespace {

/** Removes every effect and every emitter of `category`. */
// FAKE: always_inline: ~Category and reset inline clear(), while Category::clear itself stays noinline so
// ResourceManager::loadStartup calls it out of line.
__attribute__((always_inline)) static inline void ClearCategory(Category& category) {
    while (!category.m_Effects.empty()) {
        g_Manager->killEffect(&category.m_Effects.front());
    }
    while (!category.m_Emitters.empty()) {
        Emitter& emitter = category.m_Emitters.front();
        g_Manager->m_Categories[emitter.m_Category]->m_Emitters.erase(emitter);
        delete &emitter;
    }
}

}  // namespace

/** Destroys every effect of the category. */
void Category::clear() { ClearCategory(*this); }

Category::~Category() { ClearCategory(*this); }

/**
 * Resumes a suspended category, destroying the emitters created since, or destroys everything in an active
 * one.
 */
void Category::reset() {
    if (!m_IsSuspended) {
        ClearCategory(*this);
        return;
    }
    m_IsSuspended = false;
    for (Effect& effect : m_Effects) {
        effect.m_IsSuspended = false;
        u32 count = effect.m_EmitterCount;
        for (size_t i = 0; i < count; i++) {
            Emitter* emitter = effect.m_Emitters[i];
            if (emitter != nullptr) {
                if (emitter->m_IsSuspended) {
                    emitter->m_IsSuspended = false;
                } else {
                    // Created while the category was suspended.
                    g_Manager->m_Categories[emitter->m_Category]->m_Emitters.erase(*emitter);
                    delete emitter;
                }
                count = effect.m_EmitterCount;
            }
        }
    }
}

/**
 * Destroys the emitter sets made from vfx resource `index` and the emitters and effects whose data needs that
 * resource, before it is released.
 */
void Category::killResource(s32 index) {
    for (EmitterList::iterator it = m_Emitters.begin(); it != m_Emitters.end();) {
        Emitter& emitter = *it++;
        EffectEmitter* effectEmitter = dynamic_cast<EffectEmitter*>(&emitter);
        if (effectEmitter != nullptr) {
            nn::vfx::EmitterSet* set = effectEmitter->m_Handle.GetEmitterSet();
            if (set != nullptr && set->m_ResourceId == index) {
                set->m_pUserData = nullptr;
                set->Kill(true);
            }
        }
        if (emitter.m_Effect != nullptr && emitter.m_Effect->m_Data != nullptr &&
            emitter.m_Effect->m_Data->needsResource(index)) {
            g_Manager->m_Categories[emitter.m_Category]->m_Emitters.erase(emitter);
            delete &emitter;
        }
    }
    for (EffectList::iterator it = m_Effects.begin(); it != m_Effects.end();) {
        Effect& effect = *it++;
        if (effect.m_Data != nullptr && effect.m_Data->needsResource(index)) {
            g_Manager->killEffect(&effect);
        }
    }
}

/** Kills the effects marked to be skipped (the script's eft::KillSkip). */
void Category::killSkip() {
    for (EmitterList::iterator it = m_Emitters.begin(); it != m_Emitters.end();) {
        Emitter& emitter = *it++;
        EffectEmitter* effectEmitter = dynamic_cast<EffectEmitter*>(&emitter);
        if (effectEmitter != nullptr && effectEmitter->m_IsSkip) {
            g_Manager->m_Categories[effectEmitter->m_Category]->m_Emitters.erase(*effectEmitter);
            delete effectEmitter;
        }
    }
    for (EffectList::iterator it = m_Effects.begin(); it != m_Effects.end();) {
        Effect& effect = *it++;
        if (effect.m_IsSkip) {
            g_Manager->killEffect(&effect);
        }
    }
}

}  // namespace eft
