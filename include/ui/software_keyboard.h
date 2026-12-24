#pragma once

// The system keyboard Yoshi's name is typed with (src/ui/software_keyboard.cpp).

#include <string>

#include "types.h"

/** What the system keyboard returns: the text typed and whether it was decided. */
struct SoftwareKeyboardResult {
    std::string text;      // 0x00
    bool decided = false;  // 0x18
};
static_assert(sizeof(SoftwareKeyboardResult) == 0x20, "SoftwareKeyboardResult layout");
static_assert(offsetof(SoftwareKeyboardResult, decided) == 0x18, "SoftwareKeyboardResult layout");

/**
 * Shows the system keyboard for a name of `minLength` to `maxLength` characters: the text, undecided when the
 * keyboard was cancelled.
 */
SoftwareKeyboardResult ShowSoftwareKeyboard(s32 minLength, s32 maxLength);

/** The language Yoshi's name is typed in (who sets it is not traced). */
// Kept (possibly original): hidden visibility, here and below: the original reaches it as from its own file.
extern __attribute__((visibility("hidden"))) s32 s_KeyboardLanguage;
