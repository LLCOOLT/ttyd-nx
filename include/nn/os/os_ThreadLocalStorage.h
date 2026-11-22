#pragma once

// nn::os thread-local storage slots from the NintendoSDK (imports from nnSdk).

#include <stdint.h>

#include "nn/nn_Result.h"

namespace nn {
namespace os {

struct TlsSlot {
    uint32_t _innerValue;
};

typedef void (*TlsDestructor)(uintptr_t value);

Result AllocateTlsSlot(TlsSlot* slot, TlsDestructor destructor);
void FreeTlsSlot(TlsSlot slot);
uintptr_t GetTlsValue(TlsSlot slot);
void SetTlsValue(TlsSlot slot, uintptr_t value);

}  // namespace os
}  // namespace nn
