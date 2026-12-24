// The script namespace `hid`: the controller's buttons and sticks (hid::Manager).

#include "as/context.h"
#include "as/register.h"
#include "math/angle.h"
#include "script/game.h"

/** Whether the A button is held down. */
static bool IsButtonA() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_A) != 0;
}

/** Whether the A button was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatA() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_A) != 0;
}

/** Whether the A button was pressed in this frame. */
static bool IsTrigA() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_A) != 0;
}

/** Whether the A button was let go in this frame. */
static bool IsReleaseA() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_A) != 0;
}

/** Whether the B button is held down. */
static bool IsButtonB() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_B) != 0;
}

/** Whether the B button was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatB() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_B) != 0;
}

/** Whether the B button was pressed in this frame. */
static bool IsTrigB() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_B) != 0;
}

/** Whether the B button was let go in this frame. */
static bool IsReleaseB() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_B) != 0;
}

/** Whether the X button is held down. */
static bool IsButtonX() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_X) != 0;
}

/** Whether the X button was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatX() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_X) != 0;
}

/** Whether the X button was pressed in this frame. */
static bool IsTrigX() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_X) != 0;
}

/** Whether the X button was let go in this frame. */
static bool IsReleaseX() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_X) != 0;
}

/** Whether the Y button is held down. */
static bool IsButtonY() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_Y) != 0;
}

/** Whether the Y button was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatY() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_Y) != 0;
}

/** Whether the Y button was pressed in this frame. */
static bool IsTrigY() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_Y) != 0;
}

/** Whether the Y button was let go in this frame. */
static bool IsReleaseY() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_Y) != 0;
}

/** Whether the left stick is held down. */
static bool IsButtonStickL() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_STICK_L) != 0;
}

/** Whether the left stick was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatStickL() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_STICK_L) != 0;
}

/** Whether the left stick was pressed in this frame. */
static bool IsTrigStickL() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_STICK_L) != 0;
}

/** Whether the left stick was let go in this frame. */
static bool IsReleaseStickL() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_STICK_L) != 0;
}

/** Whether the right stick is held down. */
static bool IsButtonStickR() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_STICK_R) != 0;
}

/** Whether the right stick was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatStickR() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_STICK_R) != 0;
}

/** Whether the right stick was pressed in this frame. */
static bool IsTrigStickR() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_STICK_R) != 0;
}

/** Whether the right stick was let go in this frame. */
static bool IsReleaseStickR() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_STICK_R) != 0;
}

/** Whether the - button is held down. */
static bool IsButtonMinus() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_MINUS) != 0;
}

/** Whether the - button was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatMinus() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_MINUS) != 0;
}

/** Whether the - button was pressed in this frame. */
static bool IsTrigMinus() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_MINUS) != 0;
}

/** Whether the - button was let go in this frame. */
static bool IsReleaseMinus() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_MINUS) != 0;
}

/** Whether the + button is held down. */
static bool IsButtonPlus() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_PLUS) != 0;
}

/** Whether the + button was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatPlus() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_PLUS) != 0;
}

/** Whether the + button was pressed in this frame. */
static bool IsTrigPlus() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_PLUS) != 0;
}

/** Whether the + button was let go in this frame. */
static bool IsReleasePlus() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_PLUS) != 0;
}

/** Whether the Start button is held down. */
static bool IsButtonStart() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_START) != 0;
}

/** Whether the Start button was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatStart() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_START) != 0;
}

/** Whether the Start button was pressed in this frame. */
static bool IsTrigStart() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_START) != 0;
}

/** Whether the Start button was let go in this frame. */
static bool IsReleaseStart() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_START) != 0;
}

/** Whether the Select button is held down. */
static bool IsButtonSelect() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_SELECT) != 0;
}

/** Whether the Select button was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatSelect() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_SELECT) != 0;
}

/** Whether the Select button was pressed in this frame. */
static bool IsTrigSelect() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_SELECT) != 0;
}

/** Whether the Select button was let go in this frame. */
static bool IsReleaseSelect() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_SELECT) != 0;
}

/** Whether the ZL button is held down. */
static bool IsButtonZL() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_ZL) != 0;
}

/** Whether the ZL button was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatZL() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_ZL) != 0;
}

/** Whether the ZL button was pressed in this frame. */
static bool IsTrigZL() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_ZL) != 0;
}

/** Whether the ZL button was let go in this frame. */
static bool IsReleaseZL() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_ZL) != 0;
}

/** Whether the ZR button is held down. */
static bool IsButtonZR() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_ZR) != 0;
}

/** Whether the ZR button was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatZR() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_ZR) != 0;
}

/** Whether the ZR button was pressed in this frame. */
static bool IsTrigZR() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_ZR) != 0;
}

/** Whether the ZR button was let go in this frame. */
static bool IsReleaseZR() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_ZR) != 0;
}

/** Whether the L button is held down. */
static bool IsButtonL() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_L) != 0;
}

/** Whether the L button was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatL() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_L) != 0;
}

/** Whether the L button was pressed in this frame. */
static bool IsTrigL() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_L) != 0;
}

/** Whether the L button was let go in this frame. */
static bool IsReleaseL() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_L) != 0;
}

/** Whether the R button is held down. */
static bool IsButtonR() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_R) != 0;
}

/** Whether the R button was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatR() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_R) != 0;
}

/** Whether the R button was pressed in this frame. */
static bool IsTrigR() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_R) != 0;
}

/** Whether the R button was let go in this frame. */
static bool IsReleaseR() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_R) != 0;
}

/** Whether the touch screen is held down. */
static bool IsButtonTouch() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_TOUCH) != 0;
}

/** Whether the touch screen was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatTouch() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_TOUCH) != 0;
}

/** Whether the touch screen was pressed in this frame. */
static bool IsTrigTouch() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_TOUCH) != 0;
}

/** Whether the touch screen was let go in this frame. */
static bool IsReleaseTouch() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_TOUCH) != 0;
}

/** Whether up on the control pad is held down. */
static bool IsButtonUp() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_UP) != 0;
}

/** Whether up on the control pad was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatUp() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_UP) != 0;
}

/** Whether up on the control pad was pressed in this frame. */
static bool IsTrigUp() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_UP) != 0;
}

/** Whether up on the control pad was let go in this frame. */
static bool IsReleaseUp() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_UP) != 0;
}

/** Whether down on the control pad is held down. */
static bool IsButtonDown() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_DOWN) != 0;
}

/** Whether down on the control pad was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatDown() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_DOWN) != 0;
}

/** Whether down on the control pad was pressed in this frame. */
static bool IsTrigDown() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_DOWN) != 0;
}

/** Whether down on the control pad was let go in this frame. */
static bool IsReleaseDown() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_DOWN) != 0;
}

/** Whether left on the control pad is held down. */
static bool IsButtonLeft() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_LEFT) != 0;
}

/** Whether left on the control pad was pressed in this frame, or is held down and counts as pressed again. */
static bool IsRepeatLeft() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_LEFT) != 0;
}

/** Whether left on the control pad was pressed in this frame. */
static bool IsTrigLeft() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_LEFT) != 0;
}

/** Whether left on the control pad was let go in this frame. */
static bool IsReleaseLeft() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_LEFT) != 0;
}

/** Whether right on the control pad is held down. */
static bool IsButtonRight() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_RIGHT) != 0;
}

/**
 * Whether right on the control pad was pressed in this frame, or is held down and counts as pressed again.
 */
static bool IsRepeatRight() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_RIGHT) != 0;
}

/** Whether right on the control pad was pressed in this frame. */
static bool IsTrigRight() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_RIGHT) != 0;
}

/** Whether right on the control pad was let go in this frame. */
static bool IsReleaseRight() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_RIGHT) != 0;
}

/** Whether the left stick is held up. */
static bool IsButtonLsUp() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_LS_UP) != 0;
}

/** Whether the left stick was moved up in this frame, or is held up and counts as moved again. */
static bool IsRepeatLsUp() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_LS_UP) != 0;
}

/** Whether the left stick was moved up in this frame. */
static bool IsTrigLsUp() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_LS_UP) != 0;
}

/** Whether the left stick was let go in this frame after being held up. */
static bool IsReleaseLsUp() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_LS_UP) != 0;
}

/** Whether the left stick is held down. */
static bool IsButtonLsDown() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_LS_DOWN) != 0;
}

/** Whether the left stick was moved down in this frame, or is held down and counts as moved again. */
static bool IsRepeatLsDown() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_LS_DOWN) != 0;
}

/** Whether the left stick was moved down in this frame. */
static bool IsTrigLsDown() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_LS_DOWN) != 0;
}

/** Whether the left stick was let go in this frame after being held down. */
static bool IsReleaseLsDown() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_LS_DOWN) != 0;
}

/** Whether the left stick is held left. */
static bool IsButtonLsLeft() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_LS_LEFT) != 0;
}

/** Whether the left stick was moved left in this frame, or is held left and counts as moved again. */
static bool IsRepeatLsLeft() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_LS_LEFT) != 0;
}

/** Whether the left stick was moved left in this frame. */
static bool IsTrigLsLeft() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_LS_LEFT) != 0;
}

/** Whether the left stick was let go in this frame after being held left. */
static bool IsReleaseLsLeft() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_LS_LEFT) != 0;
}

/** Whether the left stick is held right. */
static bool IsButtonLsRight() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_LS_RIGHT) != 0;
}

/** Whether the left stick was moved right in this frame, or is held right and counts as moved again. */
static bool IsRepeatLsRight() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_LS_RIGHT) != 0;
}

/** Whether the left stick was moved right in this frame. */
static bool IsTrigLsRight() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_LS_RIGHT) != 0;
}

/** Whether the left stick was let go in this frame after being held right. */
static bool IsReleaseLsRight() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_LS_RIGHT) != 0;
}

/** The direction in which the left stick is held, in degrees. */
static f32 getLStickDir() {
    as::Context::current()->done();
    hid::Manager* hid = hid::g_Manager;
    float32x4_t sticks = hid->m_Sticks;
    return math::CalcDir(sticks[0], sticks[1]);
}

/** How far the left stick is held to the right, from -1 to 1. */
static f32 getLStickX() {
    as::Context::current()->done();
    return hid::g_Manager->m_Sticks[0];
}

/** How far the left stick is held up, from -1 to 1. */
static f32 getLStickY() {
    as::Context::current()->done();
    return hid::g_Manager->m_Sticks[1];
}

/** The direction in which the right stick is held, in degrees. */
static f32 getRStickDir() {
    as::Context::current()->done();
    hid::Manager* hid = hid::g_Manager;
    return math::CalcDir(hid->m_Sticks[2], hid->m_Sticks[3]);
}

/** How far the right stick is held to the right, from -1 to 1. */
static f32 getRStickX() {
    as::Context::current()->done();
    return hid::g_Manager->m_Sticks[2];
}

/** How far the right stick is held up, from -1 to 1. */
static f32 getRStickY() {
    as::Context::current()->done();
    return hid::g_Manager->m_Sticks[3];
}

/** Whether the right stick is held up. */
static bool IsButtonRsUp() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_RS_UP) != 0;
}

/** Whether the right stick was moved up in this frame, or is held up and counts as moved again. */
static bool IsRepeatRsUp() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_RS_UP) != 0;
}

/** Whether the right stick was moved up in this frame. */
static bool IsTrigRsUp() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_RS_UP) != 0;
}

/** Whether the right stick was let go in this frame after being held up. */
static bool IsReleaseRsUp() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_RS_UP) != 0;
}

/** Whether the right stick is held down. */
static bool IsButtonRsDown() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_RS_DOWN) != 0;
}

/** Whether the right stick was moved down in this frame, or is held down and counts as moved again. */
static bool IsRepeatRsDown() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_RS_DOWN) != 0;
}

/** Whether the right stick was moved down in this frame. */
static bool IsTrigRsDown() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_RS_DOWN) != 0;
}

/** Whether the right stick was let go in this frame after being held down. */
static bool IsReleaseRsDown() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_RS_DOWN) != 0;
}

/** Whether the right stick is held left. */
static bool IsButtonRsLeft() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_RS_LEFT) != 0;
}

/** Whether the right stick was moved left in this frame, or is held left and counts as moved again. */
static bool IsRepeatRsLeft() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_RS_LEFT) != 0;
}

/** Whether the right stick was moved left in this frame. */
static bool IsTrigRsLeft() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_RS_LEFT) != 0;
}

/** Whether the right stick was let go in this frame after being held left. */
static bool IsReleaseRsLeft() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_RS_LEFT) != 0;
}

/** Whether the right stick is held right. */
static bool IsButtonRsRight() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadHold & hid::PAD_RS_RIGHT) != 0;
}

/** Whether the right stick was moved right in this frame, or is held right and counts as moved again. */
static bool IsRepeatRsRight() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRepeat & hid::PAD_RS_RIGHT) != 0;
}

/** Whether the right stick was moved right in this frame. */
static bool IsTrigRsRight() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadTrigger & hid::PAD_RS_RIGHT) != 0;
}

/** Whether the right stick was let go in this frame after being held right. */
static bool IsReleaseRsRight() {
    as::Context::current()->done();
    return (hid::g_Manager->m_PadRelease & hid::PAD_RS_RIGHT) != 0;
}

/** Whether the console is used in handheld mode. */
static bool IsHandheld() {
    as::Context::current()->done();
    return hid::g_Manager->m_IsHandheld;
}

/**
 * Whether the Party button was pressed in this frame. The partner button (X), tested without finishing the
 * native call.
 */
static bool IsTrigParty() {
    return (hid::g_Manager->m_PadTrigger & hid::PAD_X) != 0;
}

/** The script API of namespace `hid`. */
static as::RegisterGlobalFunction s_IsButtonA("hid", asFUNCTION(IsButtonA), "bool IsButtonA()");
static as::RegisterGlobalFunction s_IsRepeatA("hid", asFUNCTION(IsRepeatA), "bool IsRepeatA()");
static as::RegisterGlobalFunction s_IsTrigA("hid", asFUNCTION(IsTrigA), "bool IsTrigA()");
static as::RegisterGlobalFunction s_IsReleaseA("hid", asFUNCTION(IsReleaseA), "bool IsReleaseA()");
static as::RegisterGlobalFunction s_IsButtonB("hid", asFUNCTION(IsButtonB), "bool IsButtonB()");
static as::RegisterGlobalFunction s_IsRepeatB("hid", asFUNCTION(IsRepeatB), "bool IsRepeatB()");
static as::RegisterGlobalFunction s_IsTrigB("hid", asFUNCTION(IsTrigB), "bool IsTrigB()");
static as::RegisterGlobalFunction s_IsReleaseB("hid", asFUNCTION(IsReleaseB), "bool IsReleaseB()");
static as::RegisterGlobalFunction s_IsButtonX("hid", asFUNCTION(IsButtonX), "bool IsButtonX()");
static as::RegisterGlobalFunction s_IsRepeatX("hid", asFUNCTION(IsRepeatX), "bool IsRepeatX()");
static as::RegisterGlobalFunction s_IsTrigX("hid", asFUNCTION(IsTrigX), "bool IsTrigX()");
static as::RegisterGlobalFunction s_IsReleaseX("hid", asFUNCTION(IsReleaseX), "bool IsReleaseX()");
static as::RegisterGlobalFunction s_IsButtonY("hid", asFUNCTION(IsButtonY), "bool IsButtonY()");
static as::RegisterGlobalFunction s_IsRepeatY("hid", asFUNCTION(IsRepeatY), "bool IsRepeatY()");
static as::RegisterGlobalFunction s_IsTrigY("hid", asFUNCTION(IsTrigY), "bool IsTrigY()");
static as::RegisterGlobalFunction s_IsReleaseY("hid", asFUNCTION(IsReleaseY), "bool IsReleaseY()");
static as::RegisterGlobalFunction s_IsButtonStickL("hid", asFUNCTION(IsButtonStickL), "bool IsButtonStickL()");
static as::RegisterGlobalFunction s_IsRepeatStickL("hid", asFUNCTION(IsRepeatStickL), "bool IsRepeatStickL()");
static as::RegisterGlobalFunction s_IsTrigStickL("hid", asFUNCTION(IsTrigStickL), "bool IsTrigStickL()");
static as::RegisterGlobalFunction s_IsReleaseStickL("hid", asFUNCTION(IsReleaseStickL), "bool IsReleaseStickL()");
static as::RegisterGlobalFunction s_IsButtonStickR("hid", asFUNCTION(IsButtonStickR), "bool IsButtonStickR()");
static as::RegisterGlobalFunction s_IsRepeatStickR("hid", asFUNCTION(IsRepeatStickR), "bool IsRepeatStickR()");
static as::RegisterGlobalFunction s_IsTrigStickR("hid", asFUNCTION(IsTrigStickR), "bool IsTrigStickR()");
static as::RegisterGlobalFunction s_IsReleaseStickR("hid", asFUNCTION(IsReleaseStickR), "bool IsReleaseStickR()");
static as::RegisterGlobalFunction s_IsButtonMinus("hid", asFUNCTION(IsButtonMinus), "bool IsButtonMinus()");
static as::RegisterGlobalFunction s_IsRepeatMinus("hid", asFUNCTION(IsRepeatMinus), "bool IsRepeatMinus()");
static as::RegisterGlobalFunction s_IsTrigMinus("hid", asFUNCTION(IsTrigMinus), "bool IsTrigMinus()");
static as::RegisterGlobalFunction s_IsReleaseMinus("hid", asFUNCTION(IsReleaseMinus), "bool IsReleaseMinus()");
static as::RegisterGlobalFunction s_IsButtonPlus("hid", asFUNCTION(IsButtonPlus), "bool IsButtonPlus()");
static as::RegisterGlobalFunction s_IsRepeatPlus("hid", asFUNCTION(IsRepeatPlus), "bool IsRepeatPlus()");
static as::RegisterGlobalFunction s_IsTrigPlus("hid", asFUNCTION(IsTrigPlus), "bool IsTrigPlus()");
static as::RegisterGlobalFunction s_IsReleasePlus("hid", asFUNCTION(IsReleasePlus), "bool IsReleasePlus()");
static as::RegisterGlobalFunction s_IsButtonStart("hid", asFUNCTION(IsButtonStart), "bool IsButtonStart()");
static as::RegisterGlobalFunction s_IsRepeatStart("hid", asFUNCTION(IsRepeatStart), "bool IsRepeatStart()");
static as::RegisterGlobalFunction s_IsTrigStart("hid", asFUNCTION(IsTrigStart), "bool IsTrigStart()");
static as::RegisterGlobalFunction s_IsReleaseStart("hid", asFUNCTION(IsReleaseStart), "bool IsReleaseStart()");
static as::RegisterGlobalFunction s_IsButtonSelect("hid", asFUNCTION(IsButtonSelect), "bool IsButtonSelect()");
static as::RegisterGlobalFunction s_IsRepeatSelect("hid", asFUNCTION(IsRepeatSelect), "bool IsRepeatSelect()");
static as::RegisterGlobalFunction s_IsTrigSelect("hid", asFUNCTION(IsTrigSelect), "bool IsTrigSelect()");
static as::RegisterGlobalFunction s_IsReleaseSelect("hid", asFUNCTION(IsReleaseSelect), "bool IsReleaseSelect()");
static as::RegisterGlobalFunction s_IsButtonZL("hid", asFUNCTION(IsButtonZL), "bool IsButtonZL()");
static as::RegisterGlobalFunction s_IsRepeatZL("hid", asFUNCTION(IsRepeatZL), "bool IsRepeatZL()");
static as::RegisterGlobalFunction s_IsTrigZL("hid", asFUNCTION(IsTrigZL), "bool IsTrigZL()");
static as::RegisterGlobalFunction s_IsReleaseZL("hid", asFUNCTION(IsReleaseZL), "bool IsReleaseZL()");
static as::RegisterGlobalFunction s_IsButtonZR("hid", asFUNCTION(IsButtonZR), "bool IsButtonZR()");
static as::RegisterGlobalFunction s_IsRepeatZR("hid", asFUNCTION(IsRepeatZR), "bool IsRepeatZR()");
static as::RegisterGlobalFunction s_IsTrigZR("hid", asFUNCTION(IsTrigZR), "bool IsTrigZR()");
static as::RegisterGlobalFunction s_IsReleaseZR("hid", asFUNCTION(IsReleaseZR), "bool IsReleaseZR()");
static as::RegisterGlobalFunction s_IsButtonL("hid", asFUNCTION(IsButtonL), "bool IsButtonL()");
static as::RegisterGlobalFunction s_IsRepeatL("hid", asFUNCTION(IsRepeatL), "bool IsRepeatL()");
static as::RegisterGlobalFunction s_IsTrigL("hid", asFUNCTION(IsTrigL), "bool IsTrigL()");
static as::RegisterGlobalFunction s_IsReleaseL("hid", asFUNCTION(IsReleaseL), "bool IsReleaseL()");
static as::RegisterGlobalFunction s_IsButtonR("hid", asFUNCTION(IsButtonR), "bool IsButtonR()");
static as::RegisterGlobalFunction s_IsRepeatR("hid", asFUNCTION(IsRepeatR), "bool IsRepeatR()");
static as::RegisterGlobalFunction s_IsTrigR("hid", asFUNCTION(IsTrigR), "bool IsTrigR()");
static as::RegisterGlobalFunction s_IsReleaseR("hid", asFUNCTION(IsReleaseR), "bool IsReleaseR()");
static as::RegisterGlobalFunction s_IsButtonTouch("hid", asFUNCTION(IsButtonTouch), "bool IsButtonTouch()");
static as::RegisterGlobalFunction s_IsRepeatTouch("hid", asFUNCTION(IsRepeatTouch), "bool IsRepeatTouch()");
static as::RegisterGlobalFunction s_IsTrigTouch("hid", asFUNCTION(IsTrigTouch), "bool IsTrigTouch()");
static as::RegisterGlobalFunction s_IsReleaseTouch("hid", asFUNCTION(IsReleaseTouch), "bool IsReleaseTouch()");
static as::RegisterGlobalFunction s_IsButtonUp("hid", asFUNCTION(IsButtonUp), "bool IsButtonUp()");
static as::RegisterGlobalFunction s_IsRepeatUp("hid", asFUNCTION(IsRepeatUp), "bool IsRepeatUp()");
static as::RegisterGlobalFunction s_IsTrigUp("hid", asFUNCTION(IsTrigUp), "bool IsTrigUp()");
static as::RegisterGlobalFunction s_IsReleaseUp("hid", asFUNCTION(IsReleaseUp), "bool IsReleaseUp()");
static as::RegisterGlobalFunction s_IsButtonDown("hid", asFUNCTION(IsButtonDown), "bool IsButtonDown()");
static as::RegisterGlobalFunction s_IsRepeatDown("hid", asFUNCTION(IsRepeatDown), "bool IsRepeatDown()");
static as::RegisterGlobalFunction s_IsTrigDown("hid", asFUNCTION(IsTrigDown), "bool IsTrigDown()");
static as::RegisterGlobalFunction s_IsReleaseDown("hid", asFUNCTION(IsReleaseDown), "bool IsReleaseDown()");
static as::RegisterGlobalFunction s_IsButtonLeft("hid", asFUNCTION(IsButtonLeft), "bool IsButtonLeft()");
static as::RegisterGlobalFunction s_IsRepeatLeft("hid", asFUNCTION(IsRepeatLeft), "bool IsRepeatLeft()");
static as::RegisterGlobalFunction s_IsTrigLeft("hid", asFUNCTION(IsTrigLeft), "bool IsTrigLeft()");
static as::RegisterGlobalFunction s_IsReleaseLeft("hid", asFUNCTION(IsReleaseLeft), "bool IsReleaseLeft()");
static as::RegisterGlobalFunction s_IsButtonRight("hid", asFUNCTION(IsButtonRight), "bool IsButtonRight()");
static as::RegisterGlobalFunction s_IsRepeatRight("hid", asFUNCTION(IsRepeatRight), "bool IsRepeatRight()");
static as::RegisterGlobalFunction s_IsTrigRight("hid", asFUNCTION(IsTrigRight), "bool IsTrigRight()");
static as::RegisterGlobalFunction s_IsReleaseRight("hid", asFUNCTION(IsReleaseRight), "bool IsReleaseRight()");
static as::RegisterGlobalFunction s_IsButtonLsUp("hid", asFUNCTION(IsButtonLsUp), "bool IsButtonLsUp()");
static as::RegisterGlobalFunction s_IsRepeatLsUp("hid", asFUNCTION(IsRepeatLsUp), "bool IsRepeatLsUp()");
static as::RegisterGlobalFunction s_IsTrigLsUp("hid", asFUNCTION(IsTrigLsUp), "bool IsTrigLsUp()");
static as::RegisterGlobalFunction s_IsReleaseLsUp("hid", asFUNCTION(IsReleaseLsUp), "bool IsReleaseLsUp()");
static as::RegisterGlobalFunction s_IsButtonLsDown("hid", asFUNCTION(IsButtonLsDown), "bool IsButtonLsDown()");
static as::RegisterGlobalFunction s_IsRepeatLsDown("hid", asFUNCTION(IsRepeatLsDown), "bool IsRepeatLsDown()");
static as::RegisterGlobalFunction s_IsTrigLsDown("hid", asFUNCTION(IsTrigLsDown), "bool IsTrigLsDown()");
static as::RegisterGlobalFunction s_IsReleaseLsDown("hid", asFUNCTION(IsReleaseLsDown), "bool IsReleaseLsDown()");
static as::RegisterGlobalFunction s_IsButtonLsLeft("hid", asFUNCTION(IsButtonLsLeft), "bool IsButtonLsLeft()");
static as::RegisterGlobalFunction s_IsRepeatLsLeft("hid", asFUNCTION(IsRepeatLsLeft), "bool IsRepeatLsLeft()");
static as::RegisterGlobalFunction s_IsTrigLsLeft("hid", asFUNCTION(IsTrigLsLeft), "bool IsTrigLsLeft()");
static as::RegisterGlobalFunction s_IsReleaseLsLeft("hid", asFUNCTION(IsReleaseLsLeft), "bool IsReleaseLsLeft()");
static as::RegisterGlobalFunction s_IsButtonLsRight("hid", asFUNCTION(IsButtonLsRight), "bool IsButtonLsRight()");
static as::RegisterGlobalFunction s_IsRepeatLsRight("hid", asFUNCTION(IsRepeatLsRight), "bool IsRepeatLsRight()");
static as::RegisterGlobalFunction s_IsTrigLsRight("hid", asFUNCTION(IsTrigLsRight), "bool IsTrigLsRight()");
static as::RegisterGlobalFunction s_IsReleaseLsRight("hid", asFUNCTION(IsReleaseLsRight), "bool IsReleaseLsRight()");
static as::RegisterGlobalFunction s_getLStickDir("hid", asFUNCTION(getLStickDir), "float getLStickDir()");
static as::RegisterGlobalFunction s_getLStickX("hid", asFUNCTION(getLStickX), "float getLStickX()");
static as::RegisterGlobalFunction s_getLStickY("hid", asFUNCTION(getLStickY), "float getLStickY()");
static as::RegisterGlobalFunction s_getRStickDir("hid", asFUNCTION(getRStickDir), "float getRStickDir()");
static as::RegisterGlobalFunction s_getRStickX("hid", asFUNCTION(getRStickX), "float getRStickX()");
static as::RegisterGlobalFunction s_getRStickY("hid", asFUNCTION(getRStickY), "float getRStickY()");
static as::RegisterGlobalFunction s_IsButtonRsUp("hid", asFUNCTION(IsButtonRsUp), "bool IsButtonRsUp()");
static as::RegisterGlobalFunction s_IsRepeatRsUp("hid", asFUNCTION(IsRepeatRsUp), "bool IsRepeatRsUp()");
static as::RegisterGlobalFunction s_IsTrigRsUp("hid", asFUNCTION(IsTrigRsUp), "bool IsTrigRsUp()");
static as::RegisterGlobalFunction s_IsReleaseRsUp("hid", asFUNCTION(IsReleaseRsUp), "bool IsReleaseRsUp()");
static as::RegisterGlobalFunction s_IsButtonRsDown("hid", asFUNCTION(IsButtonRsDown), "bool IsButtonRsDown()");
static as::RegisterGlobalFunction s_IsRepeatRsDown("hid", asFUNCTION(IsRepeatRsDown), "bool IsRepeatRsDown()");
static as::RegisterGlobalFunction s_IsTrigRsDown("hid", asFUNCTION(IsTrigRsDown), "bool IsTrigRsDown()");
static as::RegisterGlobalFunction s_IsReleaseRsDown("hid", asFUNCTION(IsReleaseRsDown), "bool IsReleaseRsDown()");
static as::RegisterGlobalFunction s_IsButtonRsLeft("hid", asFUNCTION(IsButtonRsLeft), "bool IsButtonRsLeft()");
static as::RegisterGlobalFunction s_IsRepeatRsLeft("hid", asFUNCTION(IsRepeatRsLeft), "bool IsRepeatRsLeft()");
static as::RegisterGlobalFunction s_IsTrigRsLeft("hid", asFUNCTION(IsTrigRsLeft), "bool IsTrigRsLeft()");
static as::RegisterGlobalFunction s_IsReleaseRsLeft("hid", asFUNCTION(IsReleaseRsLeft), "bool IsReleaseRsLeft()");
static as::RegisterGlobalFunction s_IsButtonRsRight("hid", asFUNCTION(IsButtonRsRight), "bool IsButtonRsRight()");
static as::RegisterGlobalFunction s_IsRepeatRsRight("hid", asFUNCTION(IsRepeatRsRight), "bool IsRepeatRsRight()");
static as::RegisterGlobalFunction s_IsTrigRsRight("hid", asFUNCTION(IsTrigRsRight), "bool IsTrigRsRight()");
static as::RegisterGlobalFunction s_IsReleaseRsRight("hid", asFUNCTION(IsReleaseRsRight), "bool IsReleaseRsRight()");
static as::RegisterGlobalFunction s_IsHandheld("hid", asFUNCTION(IsHandheld), "bool IsHandheld()");
static as::RegisterGlobalFunction s_IsTrigParty("hid", asFUNCTION(IsTrigParty), "bool IsTrigParty()");
