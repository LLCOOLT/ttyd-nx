#include "snd/fx/fx_light_limiter.h"

namespace snd {
namespace fx {

FxLightLimiter::FxLightLimiter(Manager* owner, const char* name, s32 type) : FxBase(owner, name, type, 6) {}

void FxLightLimiter::Release() { FxBase::Release(); }

}  // namespace fx
}  // namespace snd
