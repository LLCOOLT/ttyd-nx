#include "snd/fx/fx_reverb.h"

namespace snd {
namespace fx {

FxReverb::FxReverb(Manager* owner, const char* name, s32 type) : FxBase(owner, name, type, 6) {}

void FxReverb::Release() { FxBase::Release(); }

}  // namespace fx
}  // namespace snd
