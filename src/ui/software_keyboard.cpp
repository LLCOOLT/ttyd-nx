// The system keyboard Yoshi's name is typed with (the script's ui::hud::ShowKeyboard).

#include <string.h>

#include <new>
#include <string>

#include "font/manager.h"
#include "mem/manager.h"
#include "msg/manager.h"
#include "msg/message.h"
#include "nn/oe/oe_ApplicationApi.h"
#include "nn/os/os_Thread.h"
#include "nn/swkbd/swkbd_Api.h"
#include "nn/util/util_CharacterEncoding.h"
#include "pouch/pouch.h"
#include "types.h"

// What the system keyboard returns: the text typed and whether it was decided.
struct SoftwareKeyboardResult {
    std::string text;
    bool decided = false;
};

// The language Yoshi's name is typed in (0x710251c740; who sets it is not traced).
extern __attribute__((visibility("hidden"))) s32 s_KeyboardLanguage;

namespace {

// The character a name shows for one the message font lacks (□).
const u16 MISSING_CHAR = 0x25a1;

// Expands the dialog message `label` into `outDialogText` as UTF-8.
inline void CopyDialogText(char* outDialogText, const char* label) {
    msg::pm2::InsertValues values;
    values.set = true;
    char16_t dialog[0x80];
    size_t length = msg::pm2::ExpandText(values, dialog, 0x100, label);
    int utf8Length = 0;
    nn::util::GetLengthOfConvertedStringUtf16NativeToUtf8(&utf8Length, reinterpret_cast<const u16*>(dialog),
                                                          static_cast<int>(length));
    char dialogUtf8[0x100] = {};
    nn::util::ConvertStringUtf16NativeToUtf8(dialogUtf8, 0x100, reinterpret_cast<const u16*>(dialog));
    strncpy(outDialogText, dialogUtf8, utf8Length);
    outDialogText[utf8Length] = '\0';
}

// The keyboard's text check: the characters the message font lacks become □, the name is
// given to Yoshi, and the keyboard asks to confirm it (with a note when a character was
// replaced).
// 0x710093d000
nn::swkbd::TextCheckResult CheckName(void* outDialogText, size_t* outDialogTextLength, nn::swkbd::String* text) {
    u16 name[0x80];
    nn::util::ConvertStringUtf8ToUtf16Native(name, 0x80, text->ptr);
    bool replaced = false;
    for (u16* c = name; *c != 0; c++) {
        if (!font::g_Manager->m_Fonts[1].HasGlyph(*c)) {
            replaced = true;
            *c = MISSING_CHAR;
        }
    }
    char utf8[0x100];
    auto* pouchData = pouch::g_PouchData;
    nn::util::ConvertStringUtf16NativeToUtf8(utf8, 0x100, name);
    pouchData->setYoshiName(utf8, false);

    const char* label = replaced ? "msg_nameent_ok_yoshi_annotation" : "msg_nameent_ok_yoshi";
    CopyDialogText(static_cast<char*>(outDialogText), label);
    return nn::swkbd::TextCheckResult_ShowConfirmDialog;
}

// The keyboard of a name typed in language `language` (s_KeyboardLanguage).
inline nn::swkbd::KeyboardMode GetKeyboardMode(s32 language) {
    switch (language) {
    case 0:
        return nn::swkbd::KeyboardMode_Full;
    case 6:
    case 15:
        return nn::swkbd::KeyboardMode_SimplifiedChinese;
    case 7:
        return nn::swkbd::KeyboardMode_Korean;
    case 11:
    case 16:
        return nn::swkbd::KeyboardMode_TraditionalChinese;
    default:
        return nn::swkbd::KeyboardMode_Alphabet;
    }
}

}  // namespace

// Shows the system keyboard for a name of `minLength` to `maxLength` characters: the text,
// undecided when the keyboard was cancelled. The applets' volume is raised to full
// while it shows.
// 0x710093d280
SoftwareKeyboardResult ShowSoftwareKeyboard(s32 minLength, s32 maxLength) {
    float applicationVolume = 0.0f;
    float appletVolume = 0.0f;
    nn::oe::GetExpectedVolumeBalance(&applicationVolume, &appletVolume);
    nn::oe::SetExpectedVolumeBalance(1.0f, 1.0f);
    nn::oe::SetFocusHandlingMode(nn::oe::FocusHandlingMode_Suspend);

    nn::swkbd::ShowKeyboardArg arg;
    nn::swkbd::InitializeKeyboardConfig(&arg.keyboardConfig);
    nn::swkbd::MakePreset(&arg.keyboardConfig, nn::swkbd::Preset_Default);
    arg.keyboardConfig.textMinLength = minLength;
    arg.keyboardConfig.isUseUtf8 = true;
    arg.keyboardConfig.isUseBlurBackground = true;
    arg.keyboardConfig.isPredictionEnabled = false;
    arg.keyboardConfig.isUseTextCheck = true;
    arg.keyboardConfig.invalidCharFlag = 1;
    arg.keyboardConfig.textMaxLength = maxLength;
    arg.keyboardConfig.keyboardMode = GetKeyboardMode(s_KeyboardLanguage);
    arg.keyboardConfig.inputFormMode = 0;

    size_t checkSize = nn::swkbd::GetRequiredTextCheckWorkBufferSize();
    u8* checkWork = new u8[checkSize]();
    arg.textCheckWorkBuf = checkWork;
    arg.textCheckWorkBufSize = checkSize;
    nn::swkbd::SetHeaderText(&arg.keyboardConfig, reinterpret_cast<const char16_t*>(msg::g_Manager->getText("msg_nameent_2")));
    nn::swkbd::SetTextCheckCallback(&arg, CheckName);

    size_t workSize = nn::swkbd::GetRequiredWorkBufferSize(false);
    u8* work = static_cast<u8*>(mem::g_Manager->Alloc(workSize, 0x1000, 0));
    arg.workBuf = work;
    arg.workBufSize = workSize;
    size_t stringSize = nn::swkbd::GetRequiredStringBufferSize();
    char* string = static_cast<char*>(mem::g_Manager->Alloc(stringSize, 0x1000, 0));
    nn::swkbd::String text = {string, stringSize};

    nn::Result shown = nn::swkbd::ShowKeyboard(&text, arg);
    // The typed name is built in a temporary of its own and moved into the result (main copies
    // it from a stack string), hence the std::move of the prvalue.
    SoftwareKeyboardResult result =
        nn::swkbd::IsResultCanceled(shown) ? SoftwareKeyboardResult{std::string(), false}
        : shown.IsSuccess()                ? SoftwareKeyboardResult{std::move(std::string(string)), true}
                                           : SoftwareKeyboardResult{std::string(), false};

    delete[] string;
    delete[] work;
    delete[] checkWork;
    nn::oe::SetExpectedVolumeBalance(applicationVolume, appletVolume);
    nn::os::SleepThread(nn::TimeSpan::FromMilliSeconds(16));
    nn::oe::SetFocusHandlingMode(nn::oe::FocusHandlingMode_InFocusOnly);
    return result;
}
