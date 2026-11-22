#pragma once

// The save data file system from the NintendoSDK's nn::fs (imports).

#include "nn/account/account_Types.h"
#include "nn/nn_Result.h"

namespace nn {
namespace fs {

Result MountSaveData(const char* name, const account::Uid& user);
Result Commit(const char* name);
Result CreateDirectory(const char* path);

}  // namespace fs
}  // namespace nn
