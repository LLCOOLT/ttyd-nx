#pragma once

// nn::account::Uid from the NintendoSDK: the user a save file belongs to.

#include <stdint.h>

namespace nn {
namespace account {

struct Uid {
    uint64_t _data[2];
};

}  // namespace account
}  // namespace nn
