#include "snd/fx/fx_reverb.h"

namespace snd {
namespace fx {

/** A reverb called `name` for `type` channels; the back end's class adds the toolkit's effect. */
FxReverb::FxReverb(Manager* owner, const char* name, s32 type) : FxBase(owner, name, type, 6) {}

/** Gives the effect back to its manager. */
void FxReverb::Release() {
    FxBase::Release();
}

}  // namespace fx
}  // namespace snd
