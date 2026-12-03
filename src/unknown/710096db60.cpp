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
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/player.h"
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
__attribute__((noinline)) s32 PrintCore(bool first, s32* result, s32* state, u32* toge, s32 index,
                                        const math::Vec3* pos, s32 kind, const char* label,
                                        PrintCallbackFunc callback, const char* speaker,
                                        wld::chr::ChrHandle chr, PrintValues values, std::string voice,
                                        std::string talk, std::string stay, f32 voicePan) {
    (void)voice;
    (void)talk;
    (void)stay;
    (void)voicePan;
    if (first) {
        const char* textLabel;
        const char* settings = label;
        if (kind & 1) {
            textLabel = label;
            settings = "DIRECT";
        } else {
            if (label != nullptr) {
                u16 text[0x400];
                msg::g_Manager->copyLabelText(text, sizeof(text), label, false, false, false);
                nn::util::ConvertStringUtf16NativeToUtf8(g_HelpText, sizeof(g_HelpText), text);
            } else {
                g_HelpText[0] = '\0';
            }
            textLabel = g_HelpText;
        }
        WindowParam param;
        param.label = settings;
        param.values = values;
        *result = ui::hud::EntryMessage(textLabel, &param, static_cast<s16>(index), &param);
        *state = 0;

        ui::hud::MessageWindow& win = ui::hud::g_MessageWindowManager->m_Windows[*result];
        if (win.m_Owner != nullptr && *win.m_Owner != nullptr) {
            (*win.m_Owner)->m_Label = label;
            if (speaker != nullptr && speaker[0] != '\0') {
                std::strncpy((*win.m_Owner)->m_SpeakerName, speaker, sizeof((*win.m_Owner)->m_SpeakerName));
                if (kind == PRINT_BATTLE) {
                    (*win.m_Owner)->m_Flags |= ui::hud::MessageWindowOwner::FLAG_BATTLE_UNIT;
                } else {
                    wld::fld::party::PartyHandle party =
                        wld::fld::party::GetHandle(speaker, wld::fld::party::PartyHandle());
                    if (party.get() != nullptr) {
                        if (win.m_Message.get() != nullptr) {
                            win.m_Message.get()->setSpeaker(speaker);
                        }
                    } else {
                        wld::fld::player::PlayerHandle player =
                            wld::fld::player::GetHandle(speaker, wld::fld::player::PlayerHandle());
                        if (player.get() != nullptr) {
                            if (win.m_Message.get() != nullptr) {
                                win.m_Message.get()->setSpeaker(speaker);
                            }
                        } else {
                            wld::fld::npc::NpcHandle npc =
                                wld::fld::npc::GetHandle(speaker, wld::fld::npc::NpcHandle());
                            if (npc.get() != nullptr && win.m_Message.get() != nullptr) {
                                win.m_Message.get()->setSpeaker(speaker);
                            }
                        }
                    }
                }
            } else if (chr.get() != nullptr) {
                if (win.m_Message.get() != nullptr) {
                    win.m_Message.get()->setSpeaker(chr.get()->m_Name);
                }
            }
        }
        if (toge != nullptr) {
            win.m_TogeStyle = static_cast<u16>(*toge);
        }
        if (pos != nullptr) {
            win.m_TogePos = *pos;
        }
    }

    ui::hud::MessageWindow& win = ui::hud::g_MessageWindowManager->m_Windows[*result];
    if (callback != nullptr && *state == 0 && !(win.m_Flags & ui::hud::MessageWindow::FLAG_BUSY)) {
        callback(0);
        *state = 1;
    }
    return (~win.m_Flags) & ui::hud::MessageWindow::FLAG_BUSY;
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
