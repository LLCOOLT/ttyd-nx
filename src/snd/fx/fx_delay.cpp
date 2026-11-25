#include "snd/fx/fx_delay.h"

namespace snd {
namespace fx {

FxDelay::FxDelay(Manager* owner, const char* name, s32 type) : FxBase(owner, name, type, 6) {}

void FxDelay::Release() { FxBase::Release(); }

}  // namespace fx
}  // namespace snd
