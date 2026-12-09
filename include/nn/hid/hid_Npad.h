#pragma once

// The Npad (controller) part of the NintendoSDK's nn::hid (imports).

#include <stddef.h>
#include <stdint.h>

#include "nn/util/util_BitFlagSet.h"

namespace nn {
namespace hid {

typedef uint32_t NpadIdType;
struct NpadStyleTag;

// How a single Joy-Con is held.
enum NpadJoyHoldType {
    NpadJoyHoldType_Vertical = 0,
    NpadJoyHoldType_Horizontal = 1,
};
// NpadStyleFullKey (bit 0), NpadStyleHandheld (bit 1), NpadStyleJoyDual (bit 2), ...
typedef util::BitFlagSet<32, NpadStyleTag> NpadStyleSet;

const NpadIdType NpadId_No1 = 0;
const NpadIdType NpadId_Handheld = 0x20;

struct AnalogStickState {
    int32_t x;
    int32_t y;
};

// The attributes of a state: connected (bit 0); for two Joy-Con, the left (bit 2) and the right
// (bit 4) one.
enum NpadAttribute {
    NpadAttribute_IsConnected = 0x1,
    NpadAttribute_IsLeftConnected = 0x4,
    NpadAttribute_IsRightConnected = 0x10,
};

struct NpadState {
    int64_t samplingNumber;
    uint64_t buttons;
    AnalogStickState analogStickL;
    AnalogStickState analogStickR;
    uint32_t attributes;
};

struct NpadFullKeyState : NpadState {};
struct NpadHandheldState : NpadState {};
struct NpadJoyDualState : NpadState {};

void InitializeNpad();
void SetSupportedNpadIdType(const NpadIdType* ids, size_t count);
void SetSupportedNpadStyleSet(NpadStyleSet styles);
void SetNpadJoyHoldType(NpadJoyHoldType holdType);
NpadStyleSet GetNpadStyleSet(const NpadIdType& id);
void GetNpadState(NpadFullKeyState* outValue, const NpadIdType& id);
void GetNpadState(NpadHandheldState* outValue, const NpadIdType& id);
void GetNpadState(NpadJoyDualState* outValue, const NpadIdType& id);

struct ControllerSupportArg {
    uint8_t playerCountMin;
    uint8_t playerCountMax;
    bool enableTakeOverConnection;
    bool enableLeftJustify;
    bool enablePermitJoyDual;
    bool enableSingleMode;
    uint8_t pad[0x430 - 6];

    void SetDefault();
};

uint32_t ShowControllerSupport(const ControllerSupportArg& arg);

}  // namespace hid
}  // namespace nn
