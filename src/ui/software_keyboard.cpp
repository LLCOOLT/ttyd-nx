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
#include "ui/software_keyboard.h"

namespace {

/** The character a name shows for one the message font lacks (□). */
const u16 MISSING_CHAR = 0x25a1;

/** Expands the dialog message `label` into `outDialogText` as UTF-8. */
inline void CopyDialogText(char* outDialogText, const char* label) {
    msg::pm2::InsertValues values;
    values.set = true;
    char16_t dialog[0x80];
    size_t length = msg::pm2::ExpandText(values, dialog, 0x100, label);
    int utf8Length = 0;
    nn::util::GetLengthOfConvertedStringUtf16NativeToUtf8(&utf8Length, msg::AsU16(dialog),
                                                          static_cast<int>(length));
    char dialogUtf8[0x100] = {};
    nn::util::ConvertStringUtf16NativeToUtf8(dialogUtf8, 0x100, msg::AsU16(dialog));
    strncpy(outDialogText, dialogUtf8, utf8Length);
    outDialogText[utf8Length] = '\0';
}

/**
 * The keyboard's text check: the characters the message font lacks become □, the name is given to Yoshi, and
 * the keyboard asks to confirm it (with a note when a character was replaced).
 */
nn::swkbd::TextCheckResult CheckName(void* outDialogText, size_t* outDialogTextLength, nn::swkbd::String* text) {
    u16 name[0x80];
    nn::util::ConvertStringUtf8ToUtf16Native(name, 0x80, text->ptr);
    bool replaced = false;
    for (u16* c = name; *c != 0; c++) {
        if (!font::g_Manager->m_Fonts[1].Slot21Direct(*c)) {
            replaced = true;
            *c = MISSING_CHAR;
        }
    }
    char utf8[0x100];
    nn::util::ConvertStringUtf16NativeToUtf8(utf8, 0x100, name);
    pouch::g_PouchData->setYoshiName(utf8, false);

    const char* label = replaced ? "msg_nameent_ok_yoshi_annotation" : "msg_nameent_ok_yoshi";
    CopyDialogText(static_cast<char*>(outDialogText), label);
    return nn::swkbd::TextCheckResult_ShowConfirmDialog;
}

/** The keyboard for a name typed in the language `language`. */
inline nn::swkbd::KeyboardMode GetKeyboardMode(s32 language) {
    switch (language) {
    case nn::settings::Language_Japanese:
        return nn::swkbd::KeyboardMode_Full;
    case nn::settings::Language_Chinese:
    case nn::settings::Language_SimplifiedChinese:
        return nn::swkbd::KeyboardMode_SimplifiedChinese;
    case nn::settings::Language_Korean:
        return nn::swkbd::KeyboardMode_Korean;
    case nn::settings::Language_Taiwanese:
    case nn::settings::Language_TraditionalChinese:
        return nn::swkbd::KeyboardMode_TraditionalChinese;
    default:
        return nn::swkbd::KeyboardMode_Alphabet;
    }
}

}  // namespace

/**
 * Shows the system keyboard for a name of `minLength` to `maxLength` characters: the text, undecided when the
 * keyboard was cancelled. The applets' volume is raised to full while it shows.
 */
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
    nn::swkbd::SetHeaderText(&arg.keyboardConfig, msg::AsChar16(msg::g_Manager->getText("msg_nameent_2")));
    nn::swkbd::SetTextCheckCallback(&arg, CheckName);

    size_t workSize = nn::swkbd::GetRequiredWorkBufferSize(false);
    u8* work = static_cast<u8*>(mem::g_Manager->Alloc(workSize, 0x1000, 0));
    arg.workBuf = work;
    arg.workBufSize = workSize;
    size_t stringSize = nn::swkbd::GetRequiredStringBufferSize();
    char* string = static_cast<char*>(mem::g_Manager->Alloc(stringSize, 0x1000, 0));
    nn::swkbd::String text = {string, stringSize};

    nn::Result shown = nn::swkbd::ShowKeyboard(&text, arg);
    // Kept (possibly original): the std::move of a temporary.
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
