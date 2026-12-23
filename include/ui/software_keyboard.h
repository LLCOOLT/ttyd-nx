#pragma once

// The system keyboard Yoshi's name is typed with (src/ui/software_keyboard.cpp).

#include <string>

#include "types.h"

// What the system keyboard returns: the text typed and whether it was decided.
struct SoftwareKeyboardResult {
    std::string text;      // 0x00
    bool decided = false;  // 0x18
};
static_assert(sizeof(SoftwareKeyboardResult) == 0x20, "SoftwareKeyboardResult layout");
static_assert(offsetof(SoftwareKeyboardResult, decided) == 0x18, "SoftwareKeyboardResult layout");

// Shows the system keyboard for a word of up to `maxLength` characters (0x710093d280; name
// invented). Unknown: the meaning of `mode`.
SoftwareKeyboardResult ShowSoftwareKeyboard(s32 mode, s32 maxLength);

// The language Yoshi's name is typed in (0x710251c740; who sets it is not traced).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) s32 s_KeyboardLanguage;
