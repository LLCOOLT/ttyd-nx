#include "snd/fx/fx_cpu_i3dl2_reverb.h"

namespace snd {
namespace fx {

FxCpuI3dl2Reverb::FxCpuI3dl2Reverb(Manager* owner, const char* name, s32 type, const I3dl2ReverbParam* param, s32 option)
    : FxBase(owner, name, type, option) {}

void FxCpuI3dl2Reverb::Release() { FxBase::Release(); }

}  // namespace fx
}  // namespace snd
