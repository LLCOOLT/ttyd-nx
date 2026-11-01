#pragma once

// nn::oe user inactivity detection (auto-sleep) from the NintendoSDK (imports).

namespace nn {
namespace oe {

bool IsUserInactivityDetectionTimeExtended();
void SetUserInactivityDetectionTimeExtended(bool isExtended);

}  // namespace oe
}  // namespace nn
