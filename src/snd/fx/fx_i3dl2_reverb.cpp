#include "snd/fx/fx_i3dl2_reverb.h"

namespace snd {
namespace fx {

FxI3dl2Reverb::FxI3dl2Reverb(Manager* owner, const char* name, s32 type) : FxBase(owner, name, type, 6) {}

void FxI3dl2Reverb::Release() { FxBase::Release(); }

}  // namespace fx
}  // namespace snd
