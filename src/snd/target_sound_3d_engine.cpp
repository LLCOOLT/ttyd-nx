// The game's back-end 3D engine (snd::TargetSound3DEngine): it owns the toolkit engine it holds.

#include "snd/proxy.h"
#include "snd/proxy_mem_snd.h"

namespace snd {

/** Destroys the toolkit's engine. */
TargetSound3DEngine::~TargetSound3DEngine() {
    nn::atk::Sound3DEngine* engine = m_Engine;
    if (engine != nullptr) {
        engine->~Sound3DEngine();
        g_ProxyMem->Free(engine);
    }
}

}  // namespace snd
