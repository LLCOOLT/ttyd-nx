// The HUD's icon lookup and the cores of the msg::pm2 natives: opening a message, adding text to
// an open one (0x710096db60-0x71009702a0).

#include "fake.h"
#include <cstring>
#include <string>

#include "fs/gfx_file.h"
#include "msg/manager.h"
#include "msg/message.h"
#include "gfx/camera.h"
#include "msg/pm2.h"
#include "nn/gfx/gfx_Texture.h"
#include "nn/util/util_StringUtil.h"
#include "ui/hud/message_window.h"
#include "wld/btl/battle.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/unit_handle.h"
#include "wld/fld/data/ui_data.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/player.h"
#include "nn/util/util_CharacterEncoding.h"

// The icon archives: the 2D icons (0x7102604830; the battle UI reads it as g_BattleIconFile) and
// the 3D ones, whose textures are named with "_3d" after the icon (0x7102604838). Names invented.
// Hidden: main reaches both directly from here (defined in this unit), the other units through the GOT.
extern __attribute__((visibility("hidden"))) fs::BntxFile* g_BattleIconFile;
extern __attribute__((visibility("hidden"))) fs::BntxFile* g_Icon3dFile;

// The help text, as UTF-8 (0x7102604890).
extern __attribute__((visibility("hidden"))) char g_HelpText[0xa00];

namespace msg {
namespace pm2 {
// Puts message `label` as UTF-8 into g_HelpText, or empties it for none. Out of line: the
// shops' list windows inline it at link time and keep their last call a tail call.
void SetHelpText(const char* label) {
    if (label != nullptr) {
        u16 text[0x400];
        msg::g_Manager->copyLabelText(text, sizeof(text), label, false, false, false);
        nn::util::ConvertStringUtf16NativeToUtf8(g_HelpText, sizeof(g_HelpText), text);
    } else {
        g_HelpText[0] = '\0';
    }
}

}  // namespace pm2
}  // namespace msg

namespace ui {
namespace hud {

// 0x710096db60
s32 IconGetIndex(const char* name, bool is3d) {
    const char* file = wld::fld::data::GetIconFile(name);
    if (file == nullptr) {
        return 0;
    }
    if (is3d) {
        std::string key = file + std::string("_3d");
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
        (*win.m_Owner)->m_Label = label;
        // The speaker's animations while it talks and while it waits.
        if (talk != "") {
            std::strncpy((*win.m_Owner)->m_TalkPose, talk.c_str(), sizeof((*win.m_Owner)->m_TalkPose));
            (*win.m_Owner)->m_TalkPose[sizeof((*win.m_Owner)->m_TalkPose) - 1] = '\0';
        }
        if (stay != "") {
            std::strncpy((*win.m_Owner)->m_StayPose, stay.c_str(), sizeof((*win.m_Owner)->m_StayPose));
            (*win.m_Owner)->m_StayPose[sizeof((*win.m_Owner)->m_StayPose) - 1] = '\0';
        }
        // The character the tail points at: found by the handle, else by the speaker's name.
        wld::chr::Chr* target = nullptr;
        // The speaker found: where the tail points, its name and voice, and the target character.
        // A macro: main keeps one copy of this for each way of finding the speaker.
#define POINT(CHR)                                                         \
    {                                                                      \
        wld::chr::Chr* chr_ = (CHR);                                       \
        if ((*toge & 0x1e3fffff) == 0) {                                   \
            math::Vec3 pos = chr_->m_Position;                             \
            win.m_TogePos = pos;                                           \
            win.m_TogePos.set_y(win.m_TogePos.get_y() + chr_->m_HitHeight); \
        }                                                                  \
        std::strcpy((*win.m_Owner)->m_SpeakerName, speaker);               \
        win.m_Message.get()->setSpeaker(speaker);                          \
        win.m_Message.get()->setTargetChr(wld::chr::ChrHandle(chr_));      \
        target = chr_;                                                     \
    }

        if (kind & PRINT_BATTLE) {
            // The speaker is a battle unit: its index is passed in `speaker`.
            (*win.m_Owner)->m_Flags |= ui::hud::MessageWindowOwner::FLAG_BATTLE_UNIT;
            (*win.m_Owner)->m_UnitId = static_cast<s32>(reinterpret_cast<intptr_t>(speaker));
            wld::btl::unit::BTLUNIT* unit = wld::btl::g_BattleWork->getUnit((*win.m_Owner)->m_UnitId);
            math::Vec3 sum = unit->m_UnitData->m_TogeOffset + unit->m_TogeOffset;
            f32 scale = wld::btl::ui::g_DispScale;
            f32 x = scale * (static_cast<f32>(unit->m_FaceDirection) * sum.get_x());
            f32 y = scale * sum.get_y();
            f32 z = scale * sum.get_z();
            wld::btl::unit::UnitHandle handle;
            handle.assign(unit);
            msg::Message* message = win.m_Message.get();
            message->m_Toge.m_TargetUnit = handle;
            bool valid = message->m_Toge.m_TargetUnit.get() != nullptr;
            message->m_Toge.m_TargetType = valid ? msg::Message::TARGET_UNIT : msg::Message::TARGET_POS;
            message->m_Toge.m_Visible = valid;
            win.m_Message.get()->setChrAnime(unit->m_TalkPose, unit->m_StayPose);
            math::Vec3 follow = unit->m_MsgOffset;
            win.m_Message.get()->m_FollowOffset = follow;
            win.m_Message.get()->m_Toge.m_TargetOffset = math::Vec3(x, y, z);
            win.m_TogeStyle = unit->m_MsgOffset.get_x() < 0.0f
                                  ? ui::hud::MessageWindow::TOGE_STYLE_SHOW | ui::hud::MessageWindow::TOGE_STYLE_FIXED |
                                        ui::hud::MessageWindow::TOGE_STYLE_RIGHT
                                  : ui::hud::MessageWindow::TOGE_STYLE_SHOW | ui::hud::MessageWindow::TOGE_STYLE_FIXED;
            if (!voice.empty()) {
                msg::Message* voiceMessage = win.m_Message.get();
                const char* name = voice.c_str();
                if (name != nullptr) {
                    voiceMessage->setVoice(name);
                }
            } else {
                msg::Message* voiceMessage = win.m_Message.get();
                bool hasVoice = unit->m_TalkSound[0] != '\0';
                voiceMessage->m_VoiceDisabled = !hasVoice;
                if (hasVoice) {
                    voiceMessage = win.m_Message.get();
                    std::string signal =
                        wld::btl::unit::GetSoundSignalName(unit, unit->m_TalkSound[0] ? unit->m_TalkSound : "");
                    const char* name = signal.c_str();
                    if (name != nullptr) {
                        voiceMessage->setVoice(name);
                    }
                }
            }
        } else {
            if (wld::fld::party::Party* party = wld::chr::DynamicCast<wld::fld::party::Party>(chr.get())) {
                POINT(party)
            } else if (wld::fld::player::Player* player =
                           wld::chr::DynamicCast<wld::fld::player::Player>(chr.get())) {
                POINT(player)
            } else if (wld::fld::npc::Npc* npc = wld::chr::DynamicCast<wld::fld::npc::Npc>(chr.get())) {
                POINT(npc)
            } else {
                wld::fld::party::PartyHandle party = wld::fld::party::GetHandle(speaker, wld::fld::party::PartyHandle());
                if (party.get() != nullptr) {
                    POINT(party.get())
                } else {
                    wld::fld::player::PlayerHandle player =
                        wld::fld::player::GetHandle(speaker, wld::fld::player::PlayerHandle());
                    if (player.get() != nullptr) {
                        POINT(player.get())
                    } else {
                        wld::fld::npc::NpcHandle npc = wld::fld::npc::GetHandle(speaker, wld::fld::npc::NpcHandle());
                        if (npc.get() != nullptr) {
                            POINT(npc.get())
                        }
                    }
                }
            }
            if (!voice.empty()) {
                msg::Message* voiceMessage = win.m_Message.get();
                const char* name = voice.c_str();
                if (name != nullptr) {
                    voiceMessage->setVoice(name);
                }
            }
            win.m_Message.get()->setChrAnime(talk.c_str(), stay.c_str());
        }
#undef POINT
        win.m_Message.get()->m_VoicePan = voicePan;
        // The balloon's tail: its style from the Toge* flags the native made (src/script/msg/pm2.cpp,
        // TogeSetUpdate applies the same flags to a window that is open).
        u32 flags = *toge;
        switch (flags & 0x1e3fffff) {
        case 0:
            if (target != nullptr) {
                math::Vec3 screen;
                ::g_Wld->m_GfxObj->getCamera3d()->calcScreenPos(&screen, win.m_TogePos);
                win.m_TogeStyle = win.m_Type == 1 ? ui::hud::MessageWindow::TOGE_STYLE_SHOW |
                                                        ui::hud::MessageWindow::TOGE_STYLE_FIXED |
                                                        ui::hud::MessageWindow::TOGE_STYLE_RIGHT
                                                  : 0x83;
            }
            break;
        case 1:
            win.m_TogeStyle = 0;
            break;
        case 2:
        case 3: {
            win.m_TogeStyle = (flags & 0x1e3fffff) == 2 ? ui::hud::MessageWindow::TOGE_STYLE_SHOW |
                                                              ui::hud::MessageWindow::TOGE_STYLE_FIXED |
                                                              ui::hud::MessageWindow::TOGE_STYLE_RIGHT
                                                        : ui::hud::MessageWindow::TOGE_STYLE_FIXED;
            win.m_TogePos = *pos;
            msg::Message* message = win.m_Message.get();
            message->m_Toge.m_TargetSet = true;
            message->m_Toge.m_Visible = true;
            message->m_Toge.m_Target = win.m_TogePos;
            break;
        }
        }
        if (flags & 0x80000000) {
            using ui::hud::MessageWindow;
            u16 style = MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED;
            if (flags & 0x40000000) {
                style |= MessageWindow::TOGE_STYLE_RIGHT;
            }
            win.m_TogeStyle = style;
            if (flags & 0x20000000) {
                style |= MessageWindow::TOGE_STYLE_UP;
                win.m_TogeStyle = style;
            }
            if (flags & 0x800000) {
                style |= MessageWindow::TOGE_STYLE_CORNER;
                win.m_TogeStyle = style;
            }
            if (flags & 0x400000) {
                style |= MessageWindow::TOGE_STYLE_SIDE;
                win.m_TogeStyle = style;
            }
        }
        if (flags & 0x1000000) {
            win.m_TogeStyle |= ui::hud::MessageWindow::TOGE_STYLE_2D;
        }
        *toge = 0;
        msg::Message* message = win.m_Message.get();
        if (message != nullptr) {
            using ui::hud::MessageWindow;
            u32 style = win.m_TogeStyle;
            if (!(style & ~(MessageWindow::TOGE_STYLE_FIXED | MessageWindow::TOGE_STYLE_2D))) {
                message->m_Toge.m_Visible = false;
            } else {
                if (target == nullptr && !(kind & PRINT_BATTLE)) {
                    message->m_Toge.m_TargetSet = true;
                    message->m_Toge.m_Visible = true;
                    math::Vec3 pos = win.m_TogePos;
                    message->m_Toge.m_Target = pos;
                    style = win.m_TogeStyle;
                }
                const u32 upFixed = MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED |
                                    MessageWindow::TOGE_STYLE_UP;
                const u32 right = MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED |
                                  MessageWindow::TOGE_STYLE_RIGHT;
                const u32 autoFixed = MessageWindow::TOGE_STYLE_AUTO | MessageWindow::TOGE_STYLE_SHOW |
                                      MessageWindow::TOGE_STYLE_FIXED;
                const u32 fixed = MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED;
                bool corner = style & MessageWindow::TOGE_STYLE_CORNER;
                bool side = style & MessageWindow::TOGE_STYLE_SIDE;
                if ((style & upFixed) == upFixed) {
                    if ((style & right) == right) {
                        message->m_Toge.m_Fix = corner ? 0xb : 0xd;
                    } else {
                        message->m_Toge.m_Fix = corner ? 0xa : 0xc;
                    }
                } else if ((style & right) == right) {
                    message->m_Toge.m_Fix = corner ? 3 : side ? 9 : 5;
                } else if ((style & autoFixed) == autoFixed) {
                    message->m_Toge.m_Fix = 7;
                } else if ((style & fixed) == fixed) {
                    message->m_Toge.m_Fix = corner ? 2 : side ? 8 : 4;
                }
            }
            if (index >= 1) {
                static const f32 s_Positions[][2] = {
                    {0.0f, 0.0f},     {-350.0f, -300.0f}, {0.0f, -300.0f}, {350.0f, -300.0f}, {-350.0f, 0.0f},
                    {0.0f, 0.0f},     {350.0f, 0.0f},     {-350.0f, 350.0f}, {0.0f, 350.0f},   {350.0f, 350.0f},
                    {0.0f, 250.0f},   {0.0f, 242.0f},     {-100.0f, 350.0f},
                };
                win.m_Message.get()->setPos(s_Positions[index][0], s_Positions[index][1]);
            }
        }
    }

    // `callback` is not called here (main's body has no call through it).
    (void)callback;
    ui::hud::MessageWindow& win = ui::hud::g_MessageWindowManager->m_Windows[*result];
    return (~win.m_Flags) & ui::hud::MessageWindow::FLAG_BUSY;
}

// 0x710096fb90
s32 AddCore(bool first, s32* window, bool raw, const char* label) {
    if (first) {
        WindowParam param;
        param.label = label;
        if (!raw) {
            if (label == nullptr) {
                g_HelpText[0] = '\0';
            } else {
                u16 text[0x400];
                msg::g_Manager->copyLabelText(text, sizeof(text), label, false, false, false);
                nn::util::ConvertStringUtf16NativeToUtf8(g_HelpText, sizeof(g_HelpText), text);
            }
            WindowParam copy = param;
            ui::hud::AddMessage(g_HelpText, *window, &copy);
        } else {
            WindowParam copy = param;
            ui::hud::AddMessage(label, *window, &copy);
        }
    }
    return (~ui::hud::g_MessageWindowManager->m_Windows[*window].m_Flags) & ui::hud::MessageWindow::FLAG_BUSY;
}

// 0x71009700a0
s32 AddInsertCore(bool first, s32* window, bool raw, const char* label, const WindowParam* param) {
    u16 text[0x400];
    if (first) {
        if (!raw) {
            if (label == nullptr) {
                g_HelpText[0] = '\0';
            } else {
                msg::g_Manager->copyLabelText(text, sizeof(text), label, false, false, false);
                nn::util::ConvertStringUtf16NativeToUtf8(g_HelpText, sizeof(g_HelpText), text);
            }
            // FAKE: empty barrier keeps the `label = g_HelpText` join block (main forms the address there).
            FAKE_BARRIER();
            label = g_HelpText;
        }
        s32 index = *window;
        WindowParam copy = *param;
        ui::hud::AddMessage(label, index, &copy);
    }
    s32 current = *window;
    return (~ui::hud::g_MessageWindowManager->m_Windows[current].m_Flags) & ui::hud::MessageWindow::FLAG_BUSY;
}

}  // namespace pm2
}  // namespace msg
