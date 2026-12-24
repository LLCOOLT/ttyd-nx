#include "snd/fx/fx_light_limiter.h"

namespace snd {
namespace fx {

/**
 * A light limiter called `name` for `type` channels; the back end's class adds the toolkit's
 * effect.
 */
FxLightLimiter::FxLightLimiter(Manager* owner, const char* name, s32 type) : FxBase(owner, name, type, 6) {}

/** Gives the effect back to its manager. */
void FxLightLimiter::Release() {
    FxBase::Release();
}

}  // namespace fx
}  // namespace snd
