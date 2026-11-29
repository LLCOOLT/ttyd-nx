#pragma once

// nn::os::EventClearMode from the NintendoSDK, shared by the event types.

namespace nn {
namespace os {

enum EventClearMode {
    EventClearMode_ManualClear = 0,
    EventClearMode_AutoClear = 1,
};

}  // namespace os
}  // namespace nn
