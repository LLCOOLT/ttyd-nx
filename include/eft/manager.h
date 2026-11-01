#pragma once

// The effect manager: the vfx system, the effect categories (loaded groups of effect data) and
// the pool of eft::Effect objects. The class name comes from the RTTI of the std::function that
// start-up binds to it (std::__bind<void (eft::Manager::*)(), eft::Manager*>); method and member
// names are invented (NAME_PROVENANCE.md).

#include <vector>

#include "eft/effect.h"
#include "eft/emitter.h"
#include "nn/util/util_IntrusiveList.h"
#include "types.h"

namespace eft {

typedef nn::util::IntrusiveList<Effect, nn::util::IntrusiveListBaseNodeTraits<Effect> > EffectList;
typedef nn::util::IntrusiveList<Emitter, nn::util::IntrusiveListBaseNodeTraits<Emitter> >
    EmitterList;

// One loaded group of effect data, with the effects and emitters created from it.
struct Category {
    u8 pad_00[0x20];
    EffectList m_Effects;    // 0x20
    EmitterList m_Emitters;  // 0x30
};

class Manager {
public:
    // Detaches the effect's emitters and lets them fade out, then frees the effect (0x710022d540).
    void fadeEffect(Effect* effect);
    // Destroys the effect's emitters at once, then frees the effect (0x710022d650).
    void killEffect(Effect* effect);

    u8 pad_000[0x100];
    Effect* m_FreeEffects;  // 0x100
    std::vector<Category*> m_Categories;  // 0x108
};

// The manager in use (0x7102525070).
extern Manager* g_Manager;

}  // namespace eft
