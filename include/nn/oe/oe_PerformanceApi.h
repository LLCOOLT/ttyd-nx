#pragma once

#include "nn/os/os_Tick.h"

namespace nn {
namespace oe {

enum CpuBoostMode {
    CpuBoostMode_Normal = 0,
    CpuBoostMode_FastLoad = 1,
};

void SetCpuBoostMode(CpuBoostMode mode);

/** How long the program has been running in the foreground (import). */
TimeSpan GetProgramTotalActiveTime();

}  // namespace oe
}  // namespace nn
