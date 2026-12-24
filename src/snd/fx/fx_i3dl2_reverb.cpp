#include "snd/fx/fx_i3dl2_reverb.h"

namespace snd {
namespace fx {

/**
 * An I3DL2 reverb called `name` for `type` channels; the back end's class adds the toolkit's
 * effect.
 */
FxI3dl2Reverb::FxI3dl2Reverb(Manager* owner, const char* name, s32 type) : FxBase(owner, name, type, 6) {}

/** Gives the effect back to its manager. */
void FxI3dl2Reverb::Release() {
    FxBase::Release();
}

}  // namespace fx
}  // namespace snd
