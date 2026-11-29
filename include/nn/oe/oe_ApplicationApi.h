#pragma once

// The nn::oe application functions of the NintendoSDK that the start-up and the notification
// thread use (imports).

#include "types.h"

namespace nn {
namespace oe {

enum OperationMode {
    OperationMode_Handheld = 0,
    OperationMode_Console = 1,
};

enum PerformanceMode {
    PerformanceMode_Normal = 0,
    PerformanceMode_Boost = 1,
};

enum FocusState {
    FocusState_InFocus = 1,
    FocusState_OutOfFocus = 2,
    FocusState_Background = 3,
};

enum FocusHandlingMode {
    FocusHandlingMode_Suspend = 0,
    FocusHandlingMode_Notify = 1,
    FocusHandlingMode_SuspendAndNotify = 2,
    FocusHandlingMode_InFocusOnly = 3,
};

typedef u32 Message;
const Message MessageExitRequest = 4;
const Message MessageFocusStateChanged = 15;
const Message MessageResume = 16;
const Message MessageOperationModeChanged = 30;
const Message MessagePerformanceModeChanged = 31;

void Initialize();
void SetPerformanceConfiguration(PerformanceMode mode, s32 configuration);
OperationMode GetOperationMode();
PerformanceMode GetPerformanceMode();
Message PopNotificationMessage();
FocusState GetCurrentFocusState();
void SetFocusHandlingMode(FocusHandlingMode mode);
// The volume balance of the application against the applets' (0 to 1 each).
void GetExpectedVolumeBalance(float* application, float* applet);
void SetExpectedVolumeBalance(float application, float applet);
void SetOperationModeChangedNotificationEnabled(bool enabled);
void SetPerformanceModeChangedNotificationEnabled(bool enabled);
void SetResumeNotificationEnabled(bool enabled);
void EnterExitRequestHandlingSection();
void LeaveExitRequestHandlingSection();

}  // namespace oe
}  // namespace nn
