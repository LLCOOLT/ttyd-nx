#include "snd/fx/fx_delay.h"

namespace snd {
namespace fx {

/** A delay called `name` for `type` channels; the back end's class adds the toolkit's effect. */
FxDelay::FxDelay(Manager* owner, const char* name, s32 type) : FxBase(owner, name, type, 6) {}

/** Gives the effect back to its manager. */
void FxDelay::Release() {
    FxBase::Release();
}

}  // namespace fx
}  // namespace snd
