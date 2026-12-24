// The HUD's icon lookup and the cores of the msg::pm2 natives: opening a message, adding text to an open
// one.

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

// The icon archives: the 2D icons (the battle UI reads it as g_BattleIconFile) and the 3D ones, whose
// textures are named with "_3d" after the icon. Names invented.
// Kept (possibly original): hidden visibility, here and below: the original reaches it as from its own file.
extern __attribute__((visibility("hidden"))) fs::BntxFile* g_BattleIconFile;
extern __attribute__((visibility("hidden"))) fs::BntxFile* g_Icon3dFile;

// The help text, as UTF-8.
extern __attribute__((visibility("hidden"))) char g_HelpText[0xa00];

namespace msg {
namespace pm2 {
/** Puts message `label` as UTF-8 into g_HelpText, or empties it for none. */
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

/** The index of icon `name` in the HUD icon archive. */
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

/** The tail flags that the natives give PrintCore (the same as in src/script/msg/pm2.cpp). */
const u32 TOGE_SIDE = 0x400000;
const u32 TOGE_CORNER = 0x800000;
const u32 TOGE_2D = 0x1000000;     // the position is one on the screen
const u32 TOGE_UP = 0x20000000;    // the balloon is above its speaker
const u32 TOGE_RIGHT = 0x40000000;
const u32 TOGE_FIXED = 0x80000000;  // a fixed side, left unless TOGE_RIGHT
/** What is left of them says what the tail points at. */
const u32 TOGE_KIND_MASK = 0x1e3fffff;
const u32 TOGE_KIND_SPEAKER = 0;
const u32 TOGE_KIND_NONE = 1;  // no tail
const u32 TOGE_KIND_POS = 2;
const u32 TOGE_KIND_POS_HIDDEN = 3;  // a position too, but the tail is not shown

/** Points the message's tail at `unit`, if it names one. */
// FAKE: SetTargetUnit tests the handle again; the test here keeps the lookup's null tests, as in the original.
static inline void PointAtUnit(msg::Message* message, const wld::btl::unit::UnitHandle& unit) {
    if (unit.get() != nullptr) {
        SetTargetUnit(*message, unit);
    }
}

/** The NPC that `handle` names, or null; the handle is passed by value, as in the original. */
static inline wld::fld::npc::Npc* NpcOf(wld::fld::npc::NpcHandle handle) {
    return handle.get();
}

/** The character `chr` names as a T, or null. */
// FAKE: the lookup is a function, not inline, so that each cast looks the handle up again, as in the original.
template <class T>
static inline T* CastHandle(const wld::chr::ChrHandle& chr) {
    return wld::chr::DynamicCast<T>(static_cast<wld::chr::Chr*>(util::GetHandleObject(chr)));
}

// The three lookups below are Handle::operator-> with its reads in another order; which one stands where was
// read from the original.
// FAKE: invented functions. They are not static, or the compiler would move the reads into the callers.

/** The message `handle` names; its index was read already. */
inline msg::Message* MessageAtIndex(const msg::Handle<msg::Message>& handle, u32 index) {
    util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][index];
    msg::Message* message = (msg::Message*)static_cast<msg::HandlePtr*>(slot.object);
    return slot.serial == handle.m_Serial ? message : nullptr;
}

/** The message `handle` names; every field of the handle is read before the slot, the index first. */
inline msg::Message* MessageFieldsFirst(const msg::Handle<msg::Message>& handle) {
    u32 index = handle.m_Index;
    u32 type = handle.m_Type;
    u64 serial = handle.m_Serial;
    util::HandleSlot& slot = util::g_HandleSlots[type][index];
    msg::Message* message = (msg::Message*)static_cast<msg::HandlePtr*>(slot.object);
    return slot.serial == serial ? message : nullptr;
}

/** The message `handle` names; the type of the handle is read before its index. */
inline msg::Message* MessageTypeFirst(const msg::Handle<msg::Message>& handle) {
    u32 type = handle.m_Type;
    u32 index = handle.m_Index;
    util::HandleSlot& slot = util::g_HandleSlots[type][index];
    u64 serial = handle.m_Serial;
    msg::Message* message = (msg::Message*)static_cast<msg::HandlePtr*>(slot.object);
    return slot.serial == serial ? message : nullptr;
}

/** Points the message's tail at `chr`; the handle is passed by value, as in the original. */
static inline void SetTargetChr(msg::Message* message, wld::chr::ChrHandle chr) {
    message->setTargetChr(chr);
}

/** Opens a message with a copy of `param`, as the original does. */
static inline s32 EntryMessageCopy(const char* label, ui::hud::MessageCallback callback, s16 priority,
                                   WindowParam param) {
    return ui::hud::EntryMessage(label, callback, priority, &param);
}

/**
 * Opens the message `label` the first time; after that it tells whether the window has closed, and
 * `result` gets the choice.
 */
// FAKE: noinline, so that it stays a call, as in the original.
__attribute__((noinline)) s32 PrintCore(bool first, s32* result, s32* state, u32* togeWork, s32 index,
                                        const math::Vec3* pos, s32 kind, const char* label,
                                        PrintCallbackFunc callback, const char* speaker,
                                        wld::chr::ChrHandle chr, PrintValues values, std::string voice,
                                        std::string talk, std::string stay, f32 voicePan) {
    // FAKE: may_alias: the original reads the flags again after each store of the window's tail style.
    typedef u32 __attribute__((may_alias)) TogeFlags;
    TogeFlags* toge = togeWork;
    if (first) {
        using ui::hud::MessageWindow;
        const char* textLabel;
        const char* settings = label;
        if (kind & 1) {
            textLabel = label;
            settings = "DIRECT";
        } else {
            SetHelpText(label);
            // FAKE: an empty barrier keeps the two paths' meeting point here, as in AddInsertCore.
            FAKE_BARRIER();
            textLabel = g_HelpText;
        }
        WindowParam param;
        param.label = settings;
        param.values = values;
        {
            *result = EntryMessageCopy(textLabel, reinterpret_cast<ui::hud::MessageCallback>(callback),
                                       static_cast<s16>(*state), param);
        }
        *state = 0;

        s32 window = *result;
        ui::hud::MessageWindow& win = ui::hud::g_MessageWindowManager->m_Windows[window];
        (*win.m_Owner)->m_Label = settings;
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
#define POINT(CHR)                                                          \
    {                                                                       \
        auto* chr_ = (CHR);                                                 \
        if ((*toge & TOGE_KIND_MASK) == TOGE_KIND_SPEAKER) {                \
            math::Vec3 pos = chr_->m_Position;                              \
            win.m_TogePos = pos;                                            \
            win.m_TogePos.set_y(win.m_TogePos.get_y() + chr_->m_HitHeight); \
        }                                                                   \
        std::strcpy((*win.m_Owner)->m_SpeakerName, speaker);                \
        win.m_Message.get()->setSpeaker(speaker);                           \
        SetTargetChr(win.m_Message.get(), wld::chr::ChrHandle(chr_));       \
        target = chr_;                                                      \
    }

        if (kind & PRINT_BATTLE) {
            // The speaker is a battle unit: its index is passed in `speaker`.
            (*win.m_Owner)->m_Flags |= ui::hud::MessageWindowOwner::FLAG_BATTLE_UNIT;
            (*win.m_Owner)->m_UnitId = static_cast<s32>(reinterpret_cast<intptr_t>(speaker));
            f32 x;
            f32 y;
            f32 z;
            GetUnitTogeOffset(wld::btl::g_BattleWork->getUnit((*win.m_Owner)->m_UnitId), &x, &y, &z);
            wld::btl::unit::BTLUNIT* unit = wld::btl::g_BattleWork->getUnit((*win.m_Owner)->m_UnitId);
            wld::btl::unit::UnitHandle handle;
            handle.assign(unit);
            PointAtUnit(win.m_Message.get(), handle);
            u32 messageIndex = win.m_Message.m_Index;
            const char* talkPose = unit->m_TalkPose;
            const char* stayPose = unit->m_StayPose;
            // FAKE: three empty uses keep the reads below in the original's order.
            FAKE_USE_FP_VOLATILE(voicePan);
            FAKE_USE_FP_VOLATILE(voicePan);
            FAKE_USE_FP_VOLATILE(voicePan);
            MessageAtIndex(win.m_Message, messageIndex)->setChrAnime(talkPose, stayPose);
            math::Vec3 follow = unit->m_MsgOffset;
            MessageFieldsFirst(win.m_Message)->m_FollowOffset = follow;
            win.m_Message.get()->m_Toge.m_TargetOffset = math::Vec3(x, y, z);
            win.m_TogeStyle = unit->m_MsgOffset.get_x() < 0.0f
                                  ? MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED |
                                        MessageWindow::TOGE_STYLE_RIGHT
                                  : MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED;
            // The voice: the one asked for, else the unit's own.
            // FAKE: the paths that end in setting a voice meet in a block of their own (the two barriers) before the
            // rest, each with its own null `target` (FAKE_VALUE), as in the original.
            do {
                if (!voice.empty()) {
                    msg::Message* voiceMessage = win.m_Message.get();
                    const char* name = voice.c_str();
                    if (name != nullptr) {
                        // msg::Message::setVoice.
                        if (std::strcmp(name, "Enable") == 0) {
                            // FAKE: an empty asm hides `target` from the optimiser.
                            FAKE_VALUE(target);
                            voiceMessage->m_VoiceDisabled = false;
                            break;
                        }
                        if (std::strcmp(name, "Disable") == 0) {
                            FAKE_VALUE(target);
                            voiceMessage->m_VoiceDisabled = true;
                            break;
                        }
                        voiceMessage->m_Voice = name;
                    }
                } else {
                    bool hasVoice = unit->m_TalkSound[0] != '\0';
                    msg::Message* voiceMessage = win.m_Message.get();
                    if (!hasVoice) {
                        voiceMessage->m_VoiceDisabled = true;
                        goto voiceDone;
                    }
                    voiceMessage->m_VoiceDisabled = false;
                    voiceMessage = win.m_Message.get();
                    // FAKE: `spare` is only read by the empty asm: with it the compiler keeps the
                    // string's name as long as in the original.
                    wld::btl::unit::BTLUNIT* spare = unit;
                    {
                        std::string signal =
                            wld::btl::unit::GetSoundSignalName(unit, unit->m_TalkSound[0] ? unit->m_TalkSound : "");
                        const char* name = signal.c_str();
                        if (name != nullptr) {
                            voiceMessage->setVoice(name);
                            wld::btl::unit::BTLUNIT* unset;
                            // FAKE: an empty asm hides `unset` from the optimiser.
                            FAKE_VALUE(unset);
                            FAKE_VALUE(unset);
                            spare = unset;
                        }
                    }
                    FAKE_USE_VOLATILE(spare);
                }
                // FAKE: an empty asm hides `target` from the optimiser.
                FAKE_VALUE(target);
            } while (false);
            FAKE_BARRIER();
            FAKE_BARRIER();
        voiceDone:;
        } else {
            if (wld::fld::party::Party* party = CastHandle<wld::fld::party::Party>(chr)) {
                POINT(party)
            } else if (wld::fld::player::Player* player =
                           CastHandle<wld::fld::player::Player>(chr)) {
                POINT(player)
            } else if (wld::fld::npc::Npc* npc = CastHandle<wld::fld::npc::Npc>(chr)) {
                POINT(npc)
            } else if (wld::fld::party::Party* partyByName =
                           wld::fld::party::GetHandle(speaker, wld::fld::party::PartyHandle()).get()) {
                // By name: the handle is a temporary of the test, so it is gone before the pointing.
                POINT(partyByName)
            } else if (wld::fld::player::Player* playerByName =
                           wld::fld::player::GetHandle(speaker, wld::fld::player::PlayerHandle()).get()) {
                POINT(playerByName)
            } else if (wld::fld::npc::Npc* npcByName =
                           wld::fld::npc::GetHandle(speaker, wld::fld::npc::NpcHandle()).get()) {
                POINT(npcByName)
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
        // FAKE: as above, for this lookup of the message.
        FAKE_USE_FP_VOLATILE(voicePan);
        FAKE_USE_FP_VOLATILE(voicePan);
        FAKE_USE_FP_VOLATILE(voicePan);
        win.m_Message.get()->m_VoicePan = voicePan;
        // The balloon's tail: its style from the Toge* flags the native made (src/script/msg/pm2.cpp,
        // TogeSetUpdate applies the same flags to a window that is open).
        switch (*toge & TOGE_KIND_MASK) {
        case TOGE_KIND_SPEAKER:
            if (target != nullptr) {
                math::Vec3 screen;
                ::g_Wld->m_GfxObj->getCamera3d()->calcScreenPos(&screen, win.m_TogePos);
                win.m_TogeStyle = win.m_Type == MessageWindow::TYPE_SMALL
                                      ? MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED |
                                            MessageWindow::TOGE_STYLE_RIGHT
                                      : MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED |
                                            MessageWindow::TOGE_STYLE_AUTO;
            }
            break;
        case TOGE_KIND_NONE:
            win.m_TogeStyle = 0;
            break;
        case TOGE_KIND_POS:
            win.m_TogeStyle = MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED |
                              MessageWindow::TOGE_STYLE_RIGHT;
            win.m_TogePos = *pos;
            PointTogeAt(win.m_Message.operator->(), win.m_TogePos);
            break;
        case TOGE_KIND_POS_HIDDEN:
            win.m_TogeStyle = MessageWindow::TOGE_STYLE_FIXED;
            win.m_TogePos = *pos;
            PointTogeAt(win.m_Message.operator->(), win.m_TogePos);
            break;
        }
        if (*toge & TOGE_FIXED) {
            win.m_TogeStyle = MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED;
            if (*toge & TOGE_RIGHT) {
                win.m_TogeStyle |= MessageWindow::TOGE_STYLE_RIGHT;
            }
            if (*toge & TOGE_UP) {
                win.m_TogeStyle |= MessageWindow::TOGE_STYLE_UP;
            }
            if (*toge & TOGE_CORNER) {
                win.m_TogeStyle |= MessageWindow::TOGE_STYLE_CORNER;
            }
            if (*toge & TOGE_SIDE) {
                win.m_TogeStyle |= MessageWindow::TOGE_STYLE_SIDE;
            }
        }
        if (*toge & TOGE_2D) {
            win.m_TogeStyle |= MessageWindow::TOGE_STYLE_2D;
        }
        *toge = 0;
        msg::Message* message = win.m_Message.get();
        if (message != nullptr) {
            u32 style = win.m_TogeStyle;
            if (!(style & ~(MessageWindow::TOGE_STYLE_FIXED | MessageWindow::TOGE_STYLE_2D))) {
                message->m_Toge.m_Visible = false;
            } else {
                if (target == nullptr && !(kind & PRINT_BATTLE)) {
                    message->setTarget(win.m_TogePos);
                    style = win.m_TogeStyle;
                }
                const u32 upFixed = MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED |
                                    MessageWindow::TOGE_STYLE_UP;
                const u32 right = MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED |
                                  MessageWindow::TOGE_STYLE_RIGHT;
                const u32 autoFixed = MessageWindow::TOGE_STYLE_AUTO | MessageWindow::TOGE_STYLE_SHOW |
                                      MessageWindow::TOGE_STYLE_FIXED;
                const u32 fixed = MessageWindow::TOGE_STYLE_SHOW | MessageWindow::TOGE_STYLE_FIXED;
                // The fix is stored through a fresh lookup of the message each time.
                if ((style & upFixed) == upFixed) {
                    if ((style & right) == right) {
                        msg::Message* tailMessage = win.m_Message.get();
                        if (style & MessageWindow::TOGE_STYLE_CORNER) {
                            tailMessage->m_Toge.m_Fix = msg::Toge::FIX_UP_RIGHT;
                        } else {
                            tailMessage->m_Toge.m_Fix = msg::Toge::FIX_UP_MIDDLE_RIGHT;
                        }
                    } else if ((style & fixed) == fixed) {
                        msg::Message* tailMessage = win.m_Message.get();
                        if (style & MessageWindow::TOGE_STYLE_CORNER) {
                            tailMessage->m_Toge.m_Fix = msg::Toge::FIX_UP_LEFT;
                        } else {
                            tailMessage->m_Toge.m_Fix = msg::Toge::FIX_UP_MIDDLE_LEFT;
                        }
                    }
                } else if ((style & right) == right) {
                    if (style & MessageWindow::TOGE_STYLE_CORNER) {
                        MessageTypeFirst(win.m_Message)->m_Toge.m_Fix = msg::Toge::FIX_RIGHT;
                    } else {
                        msg::Message* tailMessage = win.m_Message.get();
                        if (style & MessageWindow::TOGE_STYLE_SIDE) {
                            tailMessage->m_Toge.m_Fix = msg::Toge::FIX_SIDE_RIGHT;
                        } else {
                            tailMessage->m_Toge.m_Fix = msg::Toge::FIX_MIDDLE_RIGHT;
                        }
                    }
                } else if ((style & autoFixed) == autoFixed) {
                    MessageTypeFirst(win.m_Message)->m_Toge.m_Fix = msg::Toge::FIX_AUTO;
                } else if ((style & fixed) == fixed) {
                    if (style & MessageWindow::TOGE_STYLE_CORNER) {
                        MessageTypeFirst(win.m_Message)->m_Toge.m_Fix = msg::Toge::FIX_LEFT;
                    } else {
                        msg::Message* tailMessage = win.m_Message.get();
                        if (style & MessageWindow::TOGE_STYLE_SIDE) {
                            tailMessage->m_Toge.m_Fix = msg::Toge::FIX_SIDE_LEFT;
                        } else {
                            tailMessage->m_Toge.m_Fix = msg::Toge::FIX_MIDDLE_LEFT;
                        }
                    }
                }
            }
            if (index >= 1) {
                static const f32 s_Positions[][2] = {
                    {0.0f, 0.0f},
                    {-350.0f, -300.0f},
                    {0.0f, -300.0f},
                    {350.0f, -300.0f},
                    {-350.0f, 0.0f},
                    {0.0f, 0.0f},
                    {350.0f, 0.0f},
                    {-350.0f, 350.0f},
                    {0.0f, 350.0f},
                    {350.0f, 350.0f},
                    {0.0f, 250.0f},
                    {0.0f, 242.0f},
                    {-100.0f, 350.0f},
                };
                win.m_Message.get()->setPos(s_Positions[index][0], s_Positions[index][1]);
            }
        }
    }

    s32 window = *result;
    return (~ui::hud::g_MessageWindowManager->m_Windows[window].m_Flags) & ui::hud::MessageWindow::FLAG_BUSY;
}

/** Adds the text `label` to the message in window `window`, with a copy of `param` as in the original. */
static inline void AddMessageCopy(const char* label, s32 window, WindowParam param) {
    ui::hud::AddMessage(label, window, &param);
}

/**
 * Adds the text `label` to the message open in `*window` the first time; after that it tells whether it
 * has been read.
 */
s32 AddCore(bool first, s32* window, s32 kind, const char* label) {
    // FAKE: a branch weight just under even, which only steers the compiler.
    if (__builtin_expect_with_probability(first, 1, 0.49)) {
        WindowParam param;
        param.label = label;
        if (!(kind & 1)) {
            SetHelpText(label);
            AddMessageCopy(g_HelpText, *window, param);
        } else {
            AddMessageCopy(label, *window, param);
        }
    }
    s32 current = *window;
    return (~ui::hud::g_MessageWindowManager->m_Windows[current].m_Flags) & ui::hud::MessageWindow::FLAG_BUSY;
}

/** As AddCore, for a text with values put in (`param`); `raw` gives the text itself in place of a label. */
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
            // FAKE: an empty barrier keeps the two paths' meeting point here, as in the original.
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
