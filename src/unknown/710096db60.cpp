// The HUD's icon lookup and the cores of the msg::pm2 natives: opening a message, adding text to
// an open one (0x710096db60-0x71009702a0).

#include <cstring>
#include <string>

#include "fs/gfx_file.h"
#include "msg/manager.h"
#include "msg/message.h"
#include "msg/pm2.h"
#include "nn/gfx/gfx_Texture.h"
#include "nn/util/util_StringUtil.h"
#include "ui/hud/message_window.h"
#include "wld/fld/data/ui_data.h"
#include "nn/util/util_CharacterEncoding.h"

// The icon archives: the 2D icons (0x7102604830; the battle UI reads it as g_BattleIconFile) and
// the 3D ones, whose textures are named with "_3d" after the icon (0x7102604838). Names invented.
extern fs::BntxFile* g_BattleIconFile;
extern fs::BntxFile* g_Icon3dFile;

// The help text, as UTF-8 (0x7102604890).
extern char g_HelpText[0xa00];

namespace ui {
namespace hud {

// 0x710096db60
s32 IconGetIndex(const char* name, bool is3d) {
    const char* file = wld::fld::data::GetIconFile(name);
    if (file == nullptr) {
        return 0;
    }
    if (is3d) {
        std::string key = std::string(file) + "_3d";
        nn::gfx::ResTextureFile* textures = nn::gfx::ResTextureFile::ResCast(g_Icon3dFile->getData());
        s32 index = textures->FindTextureIndex(key.c_str());
        if (index != -1) {
            return index;
        }
    }
    nn::gfx::ResTextureFile* textures = nn::gfx::ResTextureFile::ResCast(g_BattleIconFile->getData());
    s32 index = textures->FindTextureIndex(file);
    if (index != -1) {
        return index;
    }
    return 0;
}

}  // namespace hud
}  // namespace ui

namespace msg {
namespace pm2 {

// 0x710096de30
// FAKE: noinline, optnone (docs/FAKES.md): keeps ThinLTO from inlining or inferring attributes/constant return.
__attribute__((noinline, optnone)) s32 PrintCore(bool first, s32* result, s32* state, u32* toge, s32 index,
                                                 const math::Vec3* pos, s32 kind, const char* label,
                                                 PrintCallbackFunc callback, const char* speaker,
                                                 wld::chr::ChrHandle chr, PrintValues values, std::string voice,
                                                 std::string talk, std::string stay, f32 voicePan) {
    // TODO: 7.5 KB. The first time: builds the print settings (the tail style and position from
    // `toge` and `pos`, the speaker's character `chr` or the unit `speaker` in a battle, the
    // insert values when values.set, the voice with its pan and the talk and stay poses), opens
    // the message with ui::hud::EntryMessage and keeps the window in *result and the state in
    // *state. Every frame after: follows the speaker, calls `callback` with the message's
    // MSGCB_TYPE_* at its changes, and returns 2 once the window has closed.
    s32 ret = 2;
    asm volatile(""
                 :
                 : "r"(first), "r"(result), "r"(state), "r"(toge), "r"(index), "r"(pos), "r"(kind), "r"(label)
                 : "memory");
    asm volatile(""
                 : "+r"(ret)
                 : "r"(callback), "r"(speaker), "r"(&chr), "r"(&values), "r"(&voice), "r"(&talk), "r"(&stay),
                   "w"(voicePan)
                 : "memory");
    return ret;
}

// 0x710096fb90
s32 AddCore(bool first, s32* window, const void* reserved, const char* label) {
    if (first) {
        WindowParam param;
        param.label = label;
        if (reserved == nullptr) {
            if (label == nullptr) {
                g_HelpText[0] = '\0';
            } else {
                u16 text[0x400];
                msg::g_Manager->copyLabelText(text, sizeof(text), label, false, false, false);
                nn::util::ConvertStringUtf16NativeToUtf8(g_HelpText, sizeof(g_HelpText), text);
            }
            ui::hud::AddMessage(g_HelpText, *window, &param);
        } else {
            ui::hud::AddMessage(label, *window, &param);
        }
    }
    return (~ui::hud::g_MessageWindowManager->m_Windows[*window].m_Flags) & ui::hud::MessageWindow::FLAG_BUSY;
}

// 0x71009700a0
s32 AddInsertCore(bool first, s32* window, const void* reserved, const char* label, const WindowParam* param) {
    if (first) {
        if (reserved == nullptr) {
            if (label == nullptr) {
                g_HelpText[0] = '\0';
            } else {
                u16 text[0x400];
                msg::g_Manager->copyLabelText(text, sizeof(text), label, false, false, false);
                nn::util::ConvertStringUtf16NativeToUtf8(g_HelpText, sizeof(g_HelpText), text);
            }
            label = g_HelpText;
        }
        WindowParam copy = *param;
        ui::hud::AddMessage(label, *window, &copy);
    }
    return (~ui::hud::g_MessageWindowManager->m_Windows[*window].m_Flags) & ui::hud::MessageWindow::FLAG_BUSY;
}

}  // namespace pm2
}  // namespace msg
