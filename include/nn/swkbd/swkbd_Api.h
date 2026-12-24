#pragma once

// The software keyboard applet of the NintendoSDK (nn::swkbd): the parts the name entry uses.
// The structures are laid out only as far as the game writes them; the names of the fields
// follow the SDK's where they are known, the others are invented.

#include <stddef.h>
#include <stdint.h>

#include "nn/nn_Result.h"

namespace nn {
namespace swkbd {

enum Preset {
    Preset_Default = 0,
};

enum KeyboardMode {
    KeyboardMode_Full = 0,
    KeyboardMode_Alphabet = 4,
    KeyboardMode_SimplifiedChinese = 5,
    KeyboardMode_TraditionalChinese = 6,
    KeyboardMode_Korean = 7,
};

/** What a text check callback answers. */
enum TextCheckResult {
    TextCheckResult_ShowConfirmDialog = 2,
};

/** The text the keyboard returns, in a buffer of the caller's. */
struct String {
    char* ptr;
    size_t bufSize;
};

// Checks the text typed; `outDialogText` (`outDialogTextLength` bytes) gets the text of the
// dialog the answer shows.
typedef TextCheckResult (*TextCheckCallback)(void* outDialogText, size_t* outDialogTextLength, String* text);

struct KeyboardConfig {
    KeyboardMode keyboardMode;  // 0x000
    u8 pad_004[0x01a - 0x004];
    bool isPredictionEnabled;   // 0x01a
    u8 pad_01b[0x020 - 0x01b];
    s32 invalidCharFlag;        // 0x020
    u8 pad_024[0x3ac - 0x024];
    s32 textMaxLength;          // 0x3ac
    s32 textMinLength;          // 0x3b0
    u8 pad_3b4[0x3b8 - 0x3b4];
    s32 inputFormMode;          // 0x3b8
    u8 pad_3bc[0x3bd - 0x3bc];
    bool isUseUtf8;             // 0x3bd
    bool isUseBlurBackground;   // 0x3be
    u8 pad_3bf[0x4c1 - 0x3bf];
    bool isUseTextCheck;        // 0x4c1
    u8 pad_4c2[0x4d0 - 0x4c2];
};
static_assert(sizeof(KeyboardConfig) == 0x4d0, "KeyboardConfig layout");
static_assert(offsetof(KeyboardConfig, isUseTextCheck) == 0x4c1, "KeyboardConfig layout");

struct ShowKeyboardArg {
    KeyboardConfig keyboardConfig;  // 0x000
    void* workBuf;                  // 0x4d0
    size_t workBufSize;             // 0x4d8
    void* textCheckWorkBuf;         // 0x4e0
    size_t textCheckWorkBufSize;    // 0x4e8
    void* customizeDicBuf;          // 0x4f0: the user dictionary (not used by the game)
    size_t customizeDicBufSize;     // 0x4f8
};
static_assert(sizeof(ShowKeyboardArg) == 0x500, "ShowKeyboardArg layout");
static_assert(offsetof(ShowKeyboardArg, customizeDicBufSize) == 0x4f8, "ShowKeyboardArg layout");

void InitializeKeyboardConfig(KeyboardConfig* config);
void MakePreset(KeyboardConfig* config, Preset preset);
void SetHeaderText(KeyboardConfig* config, const char16_t* text);
void SetTextCheckCallback(ShowKeyboardArg* arg, TextCheckCallback callback);
size_t GetRequiredWorkBufferSize(bool useDictionary);
size_t GetRequiredTextCheckWorkBufferSize();
size_t GetRequiredStringBufferSize();
Result ShowKeyboard(String* outText, const ShowKeyboardArg& arg);

/** What ShowKeyboard gives when the user cancels. */
inline bool IsResultCanceled(Result result) {
    return (result.GetInnerValueForDebug() & 0x3fffff) == 0x29f;
}

}  // namespace swkbd
}  // namespace nn
