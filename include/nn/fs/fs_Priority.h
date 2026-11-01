#pragma once

// Access priority of the calling thread, from the NintendoSDK's nn::fs (import).

namespace nn {
namespace fs {

enum Priority {
    Priority_Realtime = 0,
    Priority_Normal = 1,
    Priority_Low = 2,
};

void SetPriorityOnCurrentThread(Priority priority);

}  // namespace fs
}  // namespace nn
