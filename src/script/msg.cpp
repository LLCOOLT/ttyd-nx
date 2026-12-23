// The script namespace `msg`: message windows (msg::Message) and their handles.

#include <cstring>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "fade/fade.h"
#include "fake.h"
#include "math/vector.h"
#include "msg/handle.h"
#include "wld/chr/handle.h"
#include "msg/manager.h"
#include "msg/message.h"
#include "ui/hud/items.h"
#include "nn/util/util_CharacterEncoding.h"
#include "script/game.h"
#include "gfx/camera.h"
#include "gfx/manager.h"
#include "script/field.h"
#include "ui/hud/items.h"
#include "ui/hud/notification.h"
#include "wld/fld/item/data.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/res.h"

// The script type msg::MessageHandle: its construct and destruct behaviours and opAssign.
static void ConstructMessageHandle(msg::Handle<msg::Message>* self) {
    new (self) msg::Handle<msg::Message>();
}

static void DestructMessageHandle(msg::Handle<msg::Message>* self) {
    self->~Handle();
}

template <class T>
msg::Handle<T>& msg::Handle<T>::operator=(const Handle& other) = default;

template msg::Handle<msg::Message>& msg::Handle<msg::Message>::operator=(const msg::Handle<msg::Message>& other);

namespace msg {

// Script constants (registered by address).
const s32 TogeDir_Up = 0;
const s32 TogeDir_Down = 1;
const s32 TogeDir_Left = 2;
const s32 TogeDir_Right = 3;
const s32 TogeFix_Up = 0;
const s32 TogeFix_Down = 1;
const s32 TogeFix_Left = 2;
const s32 TogeFix_Right = 3;
const s32 TogeFix_MiddleLeft = 4;
const s32 TogeFix_MiddleRight = 5;
const s32 TogeFix_SideLeft = 8;
const s32 TogeFix_SideRight = 9;
const s32 TogeFix_Center = 6;
const s32 TogeFix_UpLeft = 10;
const s32 TogeFix_UpRight = 11;
const s32 TogeFix_UpMiddleLeft = 12;
const s32 TogeFix_UpMiddleRight = 13;

}  // namespace msg

namespace msg {
namespace x {

// Script constants (registered by address).
const s32 LEFT = -350;
const s32 CENTER = 0;
const s32 RIGHT = 350;

}  // namespace x
}  // namespace msg

namespace msg {
namespace y {

// Script constants (registered by address).
const s32 UP = 350;
const s32 CENTER = 0;
const s32 DOWN = -300;

}  // namespace y
}  // namespace msg

// Opens the message `label` for `chr` (none: no speaker), with or without the balloon's tail, and
// keeps it in the context's native work (0x7100611200); then waits for it to close and returns
// the choice, or -1 (0x7100611670). Not decompiled yet.
// 0x7100610ff0
// Gives `handle`'s message the voice of the speaker `chr`, an NPC or else a partner of that name:
// "Enable" and "Disable" switch the voice on and off, any other label is the voice.
static inline wld::chr::Chr* GetChrLikely(const wld::chr::ChrHandle& h) {
    // Kept (possibly original): branch hint.
    if (__builtin_expect(h.m_Index == util::HANDLE_INDEX_NONE, 0)) {
        return nullptr;
    }
    util::HandleSlot& slot = util::g_HandleSlots[h.m_Type][h.m_Index];
    if (slot.object == nullptr) {
        return nullptr;
    }
    return slot.serial == h.m_Serial ? static_cast<wld::chr::Chr*>(slot.object) : nullptr;
}

// Gives a message the voice of a partner or another character. Without either it keeps its own.
static void SetChrVoice(msg::Handle<msg::Message> handle, wld::chr::ChrHandle chr) {
    wld::fld::npc::NpcHandle npc = wld::fld::npc::GetHandle(GetChrLikely(chr)->m_Name, wld::fld::npc::NpcHandle());
    wld::fld::party::PartyHandle party = wld::fld::party::GetHandle(chr.get()->m_Name, wld::fld::party::PartyHandle());
    wld::chr::Chr* speaker = party.get();
    if (speaker == nullptr) {
        speaker = npc.get();
        if (speaker == nullptr) {
            return;
        }
    }
    msg::Message* message = handle.get();
    // FIXME: the voice comes from Chr's virtual slot 80 (declared as getKeyControl).
    const char* voice = static_cast<const char*>(speaker->getKeyControl());
    if (voice == nullptr) {
        return;
    }
    if (std::strcmp(voice, "Enable") == 0) {
        message->m_VoiceDisabled = false;
    } else if (std::strcmp(voice, "Disable") == 0) {
        message->m_VoiceDisabled = true;
    } else {
        message->m_Voice.assign(voice);
    }
}

// Makes a message window from `param`, links it into the manager's open windows and gives its
// handle.
static msg::Handle<msg::Message> OpenMessage(const msg::MessageParam& param) {
    msg::Manager* manager = msg::g_Manager;
    msg::Message* message = new msg::Message(manager, param);
    manager->m_Messages.push_back(*message);
    return msg::Handle<msg::Message>(message);
}

// The voice attribute of the window's label decides the voice: "Enable", "Disable" or a voice
// label.
static void SetLabelVoice(msg::Message* message) {
    const char* voice = msg::g_Manager->getVoice(message->m_Label);
    if (voice == nullptr) {
        return;
    }
    if (std::strcmp(voice, "Enable") == 0) {
        message->m_VoiceDisabled = false;
    } else if (std::strcmp(voice, "Disable") == 0) {
        message->m_VoiceDisabled = true;
    } else {
        message->m_Voice.assign(voice);
    }
}

// The character `chr` names, with the serial number compared in the order main loads it.
static wld::chr::Chr* SpeakerOf(const wld::chr::ChrHandle& chr) {
    if (chr.m_Index == util::HANDLE_INDEX_NONE) {
        return nullptr;
    }
    util::HandleSlot& slot = util::g_HandleSlots[chr.m_Type][chr.m_Index];
    if (slot.object == nullptr) {
        return nullptr;
    }
    u64 serial = chr.m_Serial;
    return slot.serial == serial ? static_cast<wld::chr::Chr*>(slot.object) : nullptr;
}

// Opens a message window for Print. `toge` says whether it has a tail that points at the speaker.
// 0x7100611430
void PrintStart(wld::chr::ChrHandle chr, const as::string& label, bool toge) {
    msg::MessageParam param = {};
    param.clipScroll = true;
    param.label = label.c_str();
    param.scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
    if (chr.get() != nullptr) {
        param.speaker.assign(chr.get());
    }
    msg::Handle<msg::Message> handle = OpenMessage(param);
    if (!toge) {
        handle->m_Toge.m_Visible = false;
    }
    // FAKE: an empty asm before the m_OpenRequest store; without it the registers of the speaker
    // lookup differ from main (PrintStart).
    FAKE_BARRIER();
    handle->m_OpenRequest = true;
    if (chr.get() != nullptr) {
        SetChrVoice(handle, chr);
    }
    // The window waits in the native's work until PrintWait closes it.
    as::Context::current()->m_NativeWork.setPointer(handle.get());
    as::Context::current()->wait();
}

// Waits until the message of Print has been read and its window is closed. Returns the choice made
// in it.
// 0x7100611670
s32 PrintWait() {
    msg::Message* message = static_cast<msg::Message*>(as::Context::running()->m_NativeWork.getPointer());
    msg::Handle<msg::Message> handle(message);
    if (handle.get() == nullptr) {
        as::Context::current()->done();
        return -1;
    }
    // FIXME: the window states (Message::m_State) are not named: 0x11 waits to open and goes on
    // to 5.
    if (handle->m_State == 0x11) {
        handle->m_State = 5;
    }
    // At the end of the text the window is told to close, and the native waits for it.
    bool end = handle->isTextEnd();
    msg::Message* window = handle.get();
    if (end) {
        // Message::close() written out.
        // FAKE: a new value for the window after the first store, so CodeGenPrepare does not rebase
        // the m_CloseRequest store on m_OpenRequest's address and the m_State load stays after that
        // store, as in main.
        window->m_OpenRequest = false;
        FAKE_VALUE(window);
        if (window->m_State >= msg::Message::STATE_READY) {
            window->m_State = msg::Message::STATE_CLOSE;
        } else {
            window->m_CloseRequest = true;
        }
        as::Context::current()->wait();
        return -1;
    }
    if (!window->isFinish()) {
        as::Context::current()->wait();
        return -1;
    }
    // Closed: take the choice, unlink the window and delete it.
    msg::Message* closed = handle.operator->();
    msg::Manager* manager = closed->m_Manager;
    // FAKE: a use of the manager here keeps its load ahead of the IsLinked test, so the two tests fold
    // into cmp + ccmp as in main.
    FAKE_USE_VOLATILE(manager);
    s32 result = closed->m_SelectResult;
    if (closed->IsLinked()) {
        manager->m_Messages.erase(*closed);
    }
    delete closed;
    as::Context::current()->done();
    return result;
}

// Shows a message without a speaker and waits until it has been read. Returns the choice made in
// it.
static s32 Print(const as::string& label) {
    if (as::Context::running()->isFirstCall()) {
        PrintStart(wld::chr::ChrHandle(), label, true);
        return -1;
    }
    return PrintWait();
}

// Shows a message that a character says and waits until it has been read. Returns the choice made
// in it.
static s32 Print(wld::chr::ChrHandle handle, const as::string& label) {
    if (as::Context::running()->isFirstCall()) {
        PrintStart(handle, label, true);
        return -1;
    }
    return PrintWait();
}

// Shows a message that a character says, without the window's tail, and waits until it has been
// read. Returns the choice made in it.
static s32 PrintHideToge(wld::chr::ChrHandle handle, const as::string& label) {
    if (as::Context::running()->isFirstCall()) {
        PrintStart(handle, label, false);
        return -1;
    }
    return PrintWait();
}

// The partners by their character names (UTF-8) and the speaker names of their messages.
// FIXME: the character names are the Japanese ones, not checked against main's strings.
static const char* const s_PartyHelpNames[][2] = {
    {"\xe3\x82\xaf\xe3\x83\xaa\xe3\x82\xb9\xe3\x83\x81\xe3\x83\xbc\xe3\x83\x8c", "Christine"},  // クリスチーヌ
    {"\xe3\x83\x8e\xe3\x82\xb3\xe3\x82\xbf\xe3\x83\xad\xe3\x82\xa6", "Nokotaro"},  // ノコタロウ
    {"\xe3\x83\x90\xe3\x83\xac\xe3\x83\xab", "Barrel"},  // バレル
    {"\xe3\x83\x81\xe3\x83\x93\xe3\x83\xa8\xe3\x83\x83\xe3\x82\xb7\xe3\x83\xbc", "Yoshi"},  // チビヨッシー
    {"\xe3\x82\xaf\xe3\x83\xa9\xe3\x82\xa6\xe3\x83\x80", "Cloud"},  // クラウダ
    {"\xe3\x83\x93\xe3\x83\x93\xe3\x82\xa2\xe3\x83\xb3", "Vivian"},  // ビビアン
    {"\xe3\x83\x81\xe3\x83\xa5\xe3\x83\x81\xe3\x83\xa5\xe3\x83\xaa\xe3\x83\xbc\xe3\x83\x8a", "Chuchulina"},  // チュチュリーナ
};

// The handle is passed by value: its copy keeps a stack slot of its own. The manager is read
// before the copy is made.
static inline bool IsTogeOverLimit(msg::Manager* manager, wld::chr::ChrHandle chr) {
    return manager->isTogeOverLimit(chr);
}

// Shows the help that a partner gives and waits until it has been read. It is told by the partner
// only when the message is its own and it can be seen on the field.
// 0x7100611bc0
static s32 PrintPartyHelp(wld::chr::ChrHandle handle, const as::string& label) {
    // A partner's help message is spoken by the partner only when the message's holder is that
    // partner; else it prints as a plain message.
    bool own = false;
    if ((wld::fld::g_Manager == nullptr || !wld::fld::g_Manager->isBattle()) &&
        handle.get() != nullptr && handle->isVisible()) {
        const char* holder = msg::g_Manager->getHolder(label.c_str());
        if (holder != nullptr) {
            const char* name = handle->m_Name;
            // A character with no name speaks a message with no holder.
            if (name[0] == '\0' && holder[0] == '\0') {
                own = true;
            } else {
                for (u32 i = 0; i < sizeof(s_PartyHelpNames) / sizeof(s_PartyHelpNames[0]); i++) {
                    if (std::strcmp(s_PartyHelpNames[i][0], name) == 0 && std::strcmp(s_PartyHelpNames[i][1], holder) == 0) {
                        own = true;
                        break;
                    }
                }
            }
        }
    }
    if (own) {
        if (!as::Context::running()->isFirstCall()) {
            return PrintWait();
        }
        // Riding Yoshi, Mario speaks for him.
        wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
        if (mario->isYoshiRide()) {
            handle.reset();
            handle.set(mario);
        }
        PrintStart(handle, label, true);
        msg::Handle<msg::Message> msgHandle(
            static_cast<msg::Message*>(as::Context::running()->m_NativeWork.getPointer()));
        if (IsTogeOverLimit(msg::g_Manager, handle)) {
            msgHandle->m_Toge.m_Visible = false;
        }
        return -1;
    }
    if (!as::Context::running()->isFirstCall()) {
        return PrintWait();
    }
    PrintStart(wld::chr::ChrHandle(), label, true);
    msg::Handle<msg::Message> msgHandle(
        static_cast<msg::Message*>(as::Context::running()->m_NativeWork.getPointer()));
    if (const char* voice = msg::g_Manager->getVoice(label.c_str())) {
        std::string hintVoice(voice);
        hintVoice += "_Hint";
        msg::Message* msg = msgHandle.get();
        if (const char* v = hintVoice.c_str()) {
            if (std::strcmp(v, "Enable") == 0) {
                msg->m_VoiceDisabled = false;
            } else if (std::strcmp(v, "Disable") == 0) {
                msg->m_VoiceDisabled = true;
            } else {
                msg->m_Voice.assign(v);
            }
        }
    }
    // The holder is looked up through a checked get.
    msg::Message* message = msgHandle.get();
    if (const char* holder = msg::g_Manager->getHolder(message->m_Label)) {
        message->m_Holder.assign(holder);
    }
    msgHandle->m_Toge.m_Visible = false;
    return -1;
}

// Makes the message window for what a character says, without opening it.
// 0x7100612290
static msg::Handle<msg::Message> Create(wld::chr::ChrHandle chr, const as::string& label) {
    msg::MessageParam param = {};
    param.clipScroll = true;
    param.label = label.c_str();
    param.scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
    wld::chr::Chr* speaker = SpeakerOf(chr);
    if (speaker != nullptr) {
        param.speaker.assign(speaker);
    } else {
        param.speaker.reset();
    }
    msg::Handle<msg::Message> handle = OpenMessage(param);
    SetChrVoice(handle, chr);
    as::Context::current()->done();
    return handle;
}

// Makes a message window without a speaker, without opening it.
// 0x7100612620
static msg::Handle<msg::Message> Create(const as::string& label) {
    msg::MessageParam param = {};
    param.clipScroll = true;
    param.label = label.c_str();
    param.scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
    msg::Handle<msg::Message> handle = OpenMessage(param);
    SetLabelVoice(handle.get());
    as::Context::current()->done();
    return handle;
}

// Makes a message window that is shown over a fade, without opening it.
// 0x7100612960
static msg::Handle<msg::Message> CreateFade(const as::string& label) {
    msg::MessageParam param = {};
    param.clipScroll = true;
    param.label = label.c_str();
    param.scene = fade::g_Manager->m_Scene;
    msg::Handle<msg::Message> handle = OpenMessage(param);
    SetLabelVoice(handle.get());
    as::Context::current()->done();
    return handle;
}

// Makes a message window that stands in the world, without opening it.
// 0x7100612c90
static msg::Handle<msg::Message> Create3D(const as::string& label) {
    msg::MessageParam param = {};
    param.clipScroll = true;
    param.label = label.c_str();
    param.scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj;
    msg::Handle<msg::Message> handle = OpenMessage(param);
    SetLabelVoice(handle.get());
    as::Context::current()->done();
    return handle;
}

// Adds another text to a message.
// 0x7100612fd0
static void Add(msg::Handle<msg::Message> handle, const as::string& label) {
    if (handle.get() != nullptr) {
        msg::MessageParam param = {};
        param.clipScroll = true;
        param.label = label.c_str();
        handle.get()->addText(param);
    }
    as::Context::current()->done();
}

// Where the window for a message would be if its speaker were at `pos`.
static math::Vec2 CalcWindowPos(math::Vec3 pos, const as::string& label) {
    as::Context::current()->done();
    math::Vec2 windowPos;
    math::Vec2 windowSize;
    msg::CalcWindow(windowPos, windowSize, pos, label.c_str());
    return windowPos;
}

// How large the window for a message would be.
static math::Vec2 CalcWindowSize(const as::string& label) {
    as::Context::current()->done();
    math::Vec2 windowPos;
    math::Vec2 windowSize;
    msg::CalcWindow(windowPos, windowSize, math::Vec3(), label.c_str());
    return windowSize;
}

// Where a message window is.
static math::Vec3 GetPos(msg::Handle<msg::Message> handle) {
    as::Context::current()->done();
    msg::Message* message = handle.get();
    if (message != nullptr) {
        return message->m_Pos;
    }
    return math::Vec3Static::Zero();
}

// Centres the text of a message from top to bottom, or not.
static void SetCenteringY(msg::Handle<msg::Message> handle, bool flag) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_CenteringY = flag;
    }
    as::Context::current()->done();
}

// Sets the point in the world that a message window points at.
static void SetTarget(msg::Handle<msg::Message> handle, f32 x, f32 y, f32 z) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->setTarget(math::Vec3(x, y, z));
    }
    as::Context::current()->done();
}

// Sets the point in the world that a message window points at.
static void SetTarget(msg::Handle<msg::Message> handle, const math::Vec3& pos) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->setTarget(pos);
    }
    as::Context::current()->done();
}

// Shifts the point that a message window points at.
static void SetTargetOffset(msg::Handle<msg::Message> handle, const math::Vec3& offsetPos) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->setTargetOffset(offsetPos);
    }
    as::Context::current()->done();
}

// Draws a message window in front of others.
static void SetPriority(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_Priority = true;
    }
    as::Context::current()->done();
}

// The window positions SetPosIndex chooses from (0x7100d18698): the centre, a 3 x 3 grid, below
// the status bar, in the action command monitor, the tutorial mail.
static const f32 s_IndexPos[][2] = {
    {0.0f, 0.0f},      {-350.0f, -300.0f}, {0.0f, -300.0f}, {350.0f, -300.0f}, {-350.0f, 0.0f},
    {0.0f, 0.0f},      {350.0f, 0.0f},     {-350.0f, 350.0f}, {0.0f, 350.0f},  {350.0f, 350.0f},
    {0.0f, 250.0f},    {0.0f, 242.0f},     {-100.0f, 350.0f},
};

// Puts a message window at one of the fixed places on the screen.
static void SetPosIndex(msg::Handle<msg::Message> handle, s32 dex) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->setPos(s_IndexPos[dex][0], s_IndexPos[dex][1]);
    }
    as::Context::current()->done();
}

// Lets a message window find its place on the screen by itself.
static void SetPosAuto(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->setPosAuto();
    }
    as::Context::current()->done();
}

// Sets the position of a message window.
static void SetPos(msg::Handle<msg::Message> handle, f32 x, f32 y, f32 z) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_Pos = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

// Sets the position of a message window on the screen.
static void SetPos(msg::Handle<msg::Message> handle, f32 x, f32 y) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->setPos(x, y);
    }
    as::Context::current()->done();
}

// Sets the position of a message window on the screen.
static void SetPos(msg::Handle<msg::Message> handle, math::Vec2& pos) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->setPos(pos.x, pos.y);
    }
    as::Context::current()->done();
}

// Sets how far in front a message window is drawn.
static void SetPosZ(msg::Handle<msg::Message> handle, f32 z) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_Pos.set_z(z);
        handle.get()->m_PosZSet = true;
    }
    as::Context::current()->done();
}

// Sets the number that is filled in at place `no` of a message.
static void SetValue(msg::Handle<msg::Message> handle, s32 no, s32 value) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_Values.values[no] = msg::Message::Value(value);
    }
    as::Context::current()->done();
}

// Sets the text that is filled in at place `no` of a message, by its label.
static void SetValue(msg::Handle<msg::Message> handle, s32 no, const as::string& label) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->setValue(no, label.c_str());
    }
    as::Context::current()->done();
}

// Sets for how many frames a choice cannot be made yet.
static void SetSelectWaitFrame(msg::Handle<msg::Message> handle, s32 frame) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_SelectWaitFrame = frame;
    }
    as::Context::current()->done();
}

// Sets which choice the cursor stands on at first.
static void SetSelectDefaultCursor(msg::Handle<msg::Message> handle, s32 cursorPos) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_SelectDefaultCursor = cursorPos;
        message->m_SelectDefaultCursorSet = true;
    }
    as::Context::current()->done();
}

// Chooses which of the choices of a message are offered, one bit each.
static void SetSelectFilter(msg::Handle<msg::Message> handle, u32 flag) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_SelectFilter = flag;
    }
    as::Context::current()->done();
}

// Chooses which of the choices of a message are offered, one value each.
static void SetSelectFilter(msg::Handle<msg::Message> handle, bool b0, bool b1, bool b2, bool b3, bool b4, bool b5,
                            bool b6, bool b7, bool b8, bool b9, bool b10, bool b11) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_SelectFilter = (b0 ? 1 : 0) | (b1 ? 2 : 0) | (b2 ? 4 : 0) | (b3 ? 8 : 0) | (b4 ? 0x10 : 0) |
                                  (b5 ? 0x20 : 0) | (b6 ? 0x40 : 0) | (b7 ? 0x80 : 0) | (b8 ? 0x100 : 0) |
                                  (b9 ? 0x200 : 0) | (b10 ? 0x400 : 0) | (b11 ? 0x800 : 0) | 0xfffff000;
    }
    as::Context::current()->done();
}

// Sets in how many frames the text scrolls to the next page.
static void SetScrollFrameNum(msg::Handle<msg::Message> handle, s32 frame) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_ScrollFrameNum = frame;
    }
    as::Context::current()->done();
}

// Gives a message window a long tail of fixed length, or not. Guess: from the name.
static void SetTogeFixLong(msg::Handle<msg::Message> handle, bool flag) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_Toge.m_FixLong = flag;
    }
    as::Context::current()->done();
}

// Draws the tail of a message window in the fourth form. Guess: from the name.
static void SetToge4(msg::Handle<msg::Message> handle, bool flag) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_Toge4 = flag;
    }
    as::Context::current()->done();
}

// Sets on which side of a message window its tail is.
static void SetTogeDir(msg::Handle<msg::Message> handle, s32 dir) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        msg::Toge& toge = message->m_Toge;
        toge.m_Dir = dir;
        if (toge.m_Created) {
            if (toge.m_Owner->m_Style->fixedToge) {
                toge.updateFixed();
            } else {
                toge.updateFree();
            }
        }
    }
    as::Context::current()->done();
}

// Fixes the tail of a message window to one side.
static void SetTogeFix(msg::Handle<msg::Message> handle, s32 dir) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_Toge.m_Fix = dir;
    }
    as::Context::current()->done();
}

// Fixes the tail of a message window to one side and turns it by `deg` degrees.
static void SetTogeFixRotate(msg::Handle<msg::Message> handle, s32 dir, f32 deg) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_Toge.m_Fix = dir;
        message = handle.get();
        message->m_Toge.m_FixRotate = true;
        message->m_Toge.m_FixRotateDeg = deg;
    }
    as::Context::current()->done();
}

// Shows the tail of a message window.
static void ShowToge(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_Toge.m_Visible = true;
    }
    as::Context::current()->done();
}

// Hides the tail of a message window.
static void HideToge(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_Toge.m_Visible = false;
    }
    as::Context::current()->done();
}

// Lets the tail of a message window find its side by itself, or not.
static void AutoToge(msg::Handle<msg::Message> handle, bool enable) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_Toge.m_Auto = enable;
    }
    as::Context::current()->done();
}

// Lets a message window follow the speaker, or not. It then also stays on the screen.
static void SetFollow(msg::Handle<msg::Message> handle, bool flag) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        if (!message->m_Follow && flag) {
            message->m_FollowStarted = false;
        }
        message->m_Follow = flag;
        message->m_FollowClamp = flag;
    }
    as::Context::current()->done();
}

// Shifts a message window that follows the speaker.
static void SetFollowOffset(msg::Handle<msg::Message> handle, const math::Vec3& offsetPos) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_FollowOffset.set_x(offsetPos.get_x());
        message->m_FollowOffset.set_y(offsetPos.get_y());
        message->m_FollowOffset.set_z(offsetPos.get_z());
    }
    as::Context::current()->done();
}

// Keeps a message window that follows the speaker on the screen, or not.
static void SetFollowClamp(msg::Handle<msg::Message> handle, bool flag) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_FollowClamp = flag;
    }
    as::Context::current()->done();
}

// Turns a message window in the world towards the camera.
static void SetBillboard(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_Billboard = true;
    }
    as::Context::current()->done();
}

// Sets the size of a message window.
static void SetScale(msg::Handle<msg::Message> handle, const math::Vec3& scale) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->setScale(scale);
    }
    as::Context::current()->done();
}

// Shows the speaker's face at the left of a message window.
static void EnableFaceLeft(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_FaceLeft = true;
        message->m_FaceRight = false;
        const char* voice = msg::g_Manager->getVoice(message->m_Label);
        if (voice != nullptr) {
            message->setVoice(voice);
        }
    }
    as::Context::current()->done();
}

// Shows the speaker's face at the right of a message window.
static void EnableFaceRight(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_FaceLeft = false;
        message->m_FaceRight = true;
        const char* voice = msg::g_Manager->getVoice(message->m_Label);
        if (voice != nullptr) {
            message->setVoice(voice);
        }
    }
    as::Context::current()->done();
}

// Sets the look on the speaker's face in a message window.
static void SetFaceState(msg::Handle<msg::Message> handle, const as::string& state) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_FaceState = state.c_str();
    }
    as::Context::current()->done();
}

// Sets the voice of a message. An empty label gives it the voice its text usually has.
static void SetVoice(msg::Handle<msg::Message> handle, const as::string& label) {
    if (handle.get() != nullptr) {
        bool empty = label.empty();
        msg::Message* message = handle.get();
        if (empty) {
            const char* voice = msg::g_Manager->getVoice(message->m_Label);
            if (voice != nullptr) {
                message->setVoice(voice);
            }
        } else {
            const char* voice = label.c_str();
            if (voice != nullptr) {
                message->setVoice(voice);
            }
        }
    }
    as::Context::current()->done();
}

// Plays the voice of small talk without regard to where the speaker is, or not.
static void SetSmallVoice2DMode(msg::Handle<msg::Message> handle, bool flag) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_SmallVoice2DMode = flag;
    }
    as::Context::current()->done();
}

// Plays a voice for small talk too.
static void EnableSmallVoice(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_SmallVoice = true;
    }
    as::Context::current()->done();
}

// Shows a message without a voice.
static void DisableVoice(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_VoiceDisabled = true;
    }
    as::Context::current()->done();
}

// Shows a message with a voice again.
static void EnableVoice(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_VoiceDisabled = false;
    }
    as::Context::current()->done();
}

// Lets the speaker of small talk move its mouth for a short time.
static void EnableSmallTalkAnime(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_TalkAnimeFrame = 20;
    }
    as::Context::current()->done();
}

// Sets the sound with which a message window opens.
static void SetOpenSE(msg::Handle<msg::Message> handle, const as::string& openSE) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_OpenSE = openSE.c_str();
    }
    as::Context::current()->done();
}

// Sets the sound with which a message window closes.
static void SetCloseSE(msg::Handle<msg::Message> handle, const as::string& closeSE) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_CloseSE = closeSE.c_str();
    }
    as::Context::current()->done();
}

// Sets the sound with which the text scrolls.
static void SetScrollSE(msg::Handle<msg::Message> handle, const as::string& scrollSE) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_ScrollSE = scrollSE.c_str();
    }
    as::Context::current()->done();
}

// Sets the sound with which the last page is closed.
static void SetPageLastSE(msg::Handle<msg::Message> handle, const as::string& pageLastSE) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_PageLastSE = pageLastSE.c_str();
    }
    as::Context::current()->done();
}

// How many pages a message has.
static s32 GetPageNum(const as::string& label) {
    as::Context::current()->done();
    return msg::GetPageNum(label.c_str());
}

// Sets the page of a message that is shown.
static void SetPage(msg::Handle<msg::Message> handle, s32 page) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_Page = page;
    }
    as::Context::current()->done();
}

// Marks a message as a hint. Nothing differs in this version: the same buttons move it on.
static void EnableHintMode(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_HintMode = true;
    }
    as::Context::current()->done();
}

// Shows only the text of a message, without a window.
static void SetTextOnly(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_TextOnly = true;
    }
    as::Context::current()->done();
}

// Lets small talk vanish while the menu is open, or not.
static void SetAutoHide(msg::Handle<msg::Message> handle, bool flag) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_AutoHide = flag;
    }
    as::Context::current()->done();
}

// Opens a message window that has been made with Create.
static void Open(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_OpenRequest = true;
    }
    as::Context::current()->done();
}

// After how many milliseconds a page of a message ends by itself, or 0.
static s32 GetLifeTime(msg::Handle<msg::Message> handle) {
    as::Context::current()->done();
    msg::Message* message = handle.get();
    if (message != nullptr) {
        return message->m_PageWaitMsec;
    }
    return 0;
}

// Waits until a message has been shown for as long as it is meant to be.
static void WaitLife(msg::Handle<msg::Message> handle) {
    if (handle.get() == nullptr) {
        as::Context::current()->done();
        return;
    }
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(0);
    }
    if (handle->isTextEnd()) {
        s32 life = as::Context::current()->m_NativeWork.getInt();
        as::Variable& work = as::Context::current()->m_NativeWork;
        if (life <= 0) {
            work.setInt(handle.get()->m_PageWaitMsec);
        } else {
            s32 rest = work.getInt();
            as::Context::current()->m_NativeWork.setInt(rest - 1);
            if (rest <= 1) {
                as::Context::current()->done();
                return;
            }
        }
    }
    as::Context::running()->wait();
}

// Removes all message windows at once.
static void CloseAll() {
    msg::Manager* manager = msg::g_Manager;
    while (!manager->m_Messages.empty()) {
        msg::Message& message = manager->m_Messages.back();
        if (message.IsLinked()) {
            manager->m_Messages.erase(message);
        }
        delete &message;
    }
    as::Context::current()->done();
}

// Closes a message window, waits until it is closed and removes it.
static void Close(msg::Handle<msg::Message> handle) {
    if (handle.get() != nullptr) {
        if (as::Context::running()->isFirstCall()) {
            handle->close();
        }
        if (handle->isFinish()) {
            msg::Message* message = handle.get();
            if (message->IsLinked()) {
                message->m_Manager->m_Messages.erase(*message);
            }
            delete message;
            as::Context::current()->done();
        } else {
            as::Context::running()->wait();
        }
        return;
    }
    as::Context::current()->done();
}

// Sets the animations of the speaker while it talks and while it is silent.
static void SetChrAnime(msg::Handle<msg::Message> handle, const as::string& talkAnime, const as::string& stayAnime) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->setChrAnime(talkAnime.c_str(), stayAnime.c_str());
    }
    as::Context::current()->done();
}

// Closes a message window without waiting for it.
static void CloseQuick(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->close();
        message->m_StopOnFinish = true;
    }
    as::Context::current()->done();
}

// Whether a message window still exists.
static bool IsValid(msg::Handle<msg::Message> handle) {
    as::Context::current()->done();
    return handle.get() != nullptr;
}

// Whether a message has stopped and waits for the script to go on.
static bool IsOnceStop(msg::Handle<msg::Message> handle) {
    as::Context::current()->done();
    msg::Message* message = handle.get();
    if (message != nullptr) {
        return message->m_State == msg::Message::STATE_IDLE;
    }
    return false;
}

// Lets a message go on that has stopped for the script.
static void Restart(msg::Handle<msg::Message> handle) {
    as::Context::current()->done();
    msg::Message* message = handle.get();
    if (message != nullptr && message->m_State == msg::Message::STATE_IDLE) {
        message->m_State = msg::Message::STATE_PRINT;
    }
}

// Whether the whole text of a message has been shown and read.
static bool IsTextEnd(msg::Handle<msg::Message> handle) {
    as::Context::current()->done();
    msg::Message* message = handle.get();
    if (message != nullptr) {
        return message->isTextEnd();
    }
    return true;
}

// Whether a message window is closed.
static bool IsFinish(msg::Handle<msg::Message> handle) {
    as::Context::current()->done();
    msg::Message* message = handle.get();
    if (message != nullptr) {
        return message->isFinish();
    }
    return true;
}

// Waits for the window to finish, playing the speaker's talk and stay animations or running the
// talk and stay scripts while it prints; a positive `msec` ends each page after that time.
// 0x7100617f10
s32 WaitMessage(msg::Handle<msg::Message> handle, const as::string& talkAnime, const as::string& stayAnime,
                const as::string& talkScript, const as::string& stayScript, f32 msec) {
    if (handle.get() == nullptr) {
        as::Context::current()->done();
        return -1;
    }
    if (as::Context::running()->isFirstCall()) {
        // The speaker's talk and stay: script functions when given, else animations.
        if (!talkScript.empty() || !stayScript.empty()) {
            msg::Message* message = handle.get();
            as::Context* context = as::Context::current();
            const char* talk = talkScript.c_str();
            const char* stay = stayScript.c_str();
            message->m_ScriptContext = context;
            message->m_TalkScript.assign(talk);
            message->m_StayScript.assign(stay);
        } else {
            handle.get()->setChrAnime(talkAnime.c_str(), stayAnime.c_str());
        }
        // The time waited, in frames.
        as::Context::current()->m_NativeWork.setFloat(0.0f);
    }
    if (msec == 0.0f) {
        // FIXME: the window states (Message::m_State) are not named; state 0x11 also ends the wait.
        if (handle->m_State == 0x11 || handle->isTextEnd()) {
            // FAKE: getSetWord: main reads the object from the slot again here.
            s32 result = handle.getSetWord()->m_SelectResult;
            as::Context::current()->done();
            return result;
        }
    }
    if (msec > 0.0f) {
        // The game looks the context up once more and drops it.
        as::Context::current();
        f32 waited = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate +
                     as::Context::current()->m_NativeWork.getFloat();
        as::Context::current()->m_NativeWork.setFloat(waited);
        if (handle->m_State >= 2 && waited >= msec / 16.666666f) {
            as::Context::current()->done();
            return -2;
        }
    }
    as::Context::running()->wait();
    return -1;
}

// Waits until a message has been read, without animations of the speaker. Returns the choice made
// in it.
static s32 WaitNoAnime(msg::Handle<msg::Message> handle) {
    return WaitMessage(handle, as::string(""), as::string(""), as::string(""), as::string(""), 0.0f);
}

// Waits until a message has been read, while the speaker plays the given animations. Returns the
// choice made in it.
static s32 Wait(msg::Handle<msg::Message> handle, const as::string& talkAnime, const as::string& stayAnime) {
    return WaitMessage(handle, talkAnime, stayAnime, as::string(""), as::string(""), 0.0f);
}

// Waits until a message has been shown for `waitMsec` milliseconds, without a button press. Returns
// the choice made in it.
static s32 WaitMsec(msg::Handle<msg::Message> handle, f32 waitMsec, const as::string& talkAnime,
                    const as::string& stayAnime) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_Star.m_KeyWaitDisabled = true;
    }
    return WaitMessage(handle, talkAnime, stayAnime, as::string(""), as::string(""), waitMsec);
}

// Waits until a message has been read, while the script functions given for talking and for silence
// run. Returns the choice made in it.
static s32 WaitScript(msg::Handle<msg::Message> handle, const as::string& talkScript, const as::string& stayScript) {
    return WaitMessage(handle, as::string(""), as::string(""), talkScript, stayScript, 0.0f);
}

// Lets a message go on without a button press.
static void DisableKeyWait(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_Star.m_KeyWaitDisabled = true;
    }
    as::Context::current()->done();
}

// The id of the item chosen in a message, empty for none.
// 0x71006188c0
static as::string GetSelectItem(msg::Handle<msg::Message> handle) {
    const char* id = nullptr;
    if (msg::Message* message = handle.get()) {
        as::Context::current()->done();
        s32 index = handle->m_SelectIndex;
        if (index < 0) {
            id = "";
        } else {
            // The item table's entry of the choice.
            const wld::fld::item::ItemData* table = static_cast<const wld::fld::item::ItemData*>(
                g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
            const wld::fld::item::ItemData* data = table != nullptr ? &table[index] : nullptr;
            id = data->id;
        }
        (void)message;
        return as::string(id);
    }
    as::Context::current()->done();
    return as::string(id);
}

// Whether a message window is open. Small talk does not count.
static bool IsOpenWindow() {
    as::Context::current()->done();
    for (msg::Message& message : msg::g_Manager->m_Messages) {
        if (!message.isSmallTalk()) {
            return true;
        }
    }
    return false;
}

// Notes that a message has been read.
static void SetReadFlag(const as::string& msgLabel) {
    msg::SetReadFlag(msgLabel.c_str());
    as::Context::current()->done();
}

// Whether a message has been read before.
static bool GetReadFlag(const as::string& msgLabel) {
    as::Context::current()->done();
    return msg::GetReadFlag(msgLabel.c_str());
}

// Forgets that a message has been read.
static void ClearReadFlag(const as::string& msgLabel) {
    msg::ClearReadFlag(msgLabel.c_str());
    as::Context::current()->done();
}

// Forgets that a message may be skipped.
static void ClearSkipFlag(const as::string& msgLabel) {
    msg::ClearSkipFlag(msgLabel.c_str());
    as::Context::current()->done();
}

// Keeps the player from skipping a message.
static void SetNoSkip(msg::Handle<msg::Message> handle) {
    msg::Message* message = handle.get();
    if (message != nullptr) {
        message->m_Skippable = false;
    }
    as::Context::current()->done();
}

// Shakes a message window `count` times and waits until it is still.
static void Shake(msg::Handle<msg::Message> handle, s32 count, f32 ampX, f32 ampY) {
    if (handle.get() != nullptr) {
        bool first = as::Context::running()->isFirstCall();
        msg::Message* message = handle.get();
        if (first) {
            message->m_ShakeCount = count;
            message->m_ShakeAmpX = ampX;
            message->m_ShakeAmpY = ampY;
            as::Context::running()->wait();
            return;
        }
        s32 rest = message->m_ShakeCount;
        as::Context* context = as::Context::current();
        if (rest > 0) {
            context->wait();
        } else {
            context->done();
        }
        return;
    }
    as::Context::current()->done();
}

// Loads the messages of a map.
static void LoadMapSlot(const as::string& fileName) {
    msg::g_Manager->loadMapSlot(fileName.c_str());
    as::Context::current()->done();
}

// The text of a message, cut off after 255 bytes.
static as::string GetText(const as::string& label) {
    char text[0x100] = {};
    const u16* source = msg::g_Manager->getText(label.c_str());
    s32 size = msg::g_Manager->getTextSize(label.c_str());
    nn::util::ConvertStringUtf16NativeToUtf8(text, sizeof(text), source, size);
    as::Context::current()->done();
    return as::string(text);
}

// How many characters a message has, line breaks left out.
static s32 GetTextCharNum(const as::string& label) {
    as::Context::current()->done();
    const char* name = label.c_str();
    const u16* text = msg::g_Manager->getText(name);
    s32 rest = msg::g_Manager->getTextSize(name) / 2;
    s32 count = 0;
    if (rest > 0) {
        do {
            const u16* next = msg::NextChar(text);
            rest -= next - text;
            if (*text != '\n') {
                count++;
            }
            text = next;
        } while (rest > 0);
    }
    return count;
}

// Whether character number `count` of a message is a space. Line breaks are not counted.
static bool IsSpace(const as::string& label, s32 count) {
    as::Context::current()->done();
    return msg::IsSpace(label.c_str(), count);
}

// Stores a flag (converted where it is stored, as main).
static inline void SetFlag(bool& flag, bool value) {
    flag = value;
}

// Opens a ui::hud::NotificationItem with the message `baseMsg` about `itemMsg`, the sound `se`,
// drawn into `scene` (null: the default layer), and keeps it in the context's native work
// (0x7100619b40); then waits until it is closed (0x7100619f10). Not decompiled yet.
// 0x7100619b40
void OpenNotification(const as::string& baseMsg, const as::string& itemMsg, const as::string& se,
                      gfx::SceneObj* scene, bool quick, bool isFull, bool isTransparent, f32 offsetPosY) {
    const wld::fld::item::ItemData* data = wld::fld::data::GetItemData(itemMsg.c_str());
    const char* contentsLabel = data->contentsLabel;
    if (contentsLabel != nullptr) {
        // The item's explanation opens with the notification.
        if (ui::hud::Explain* explain = ui::g_Manager->m_Explain) {
            explain->m_NeedBp = -1;
            explain->m_ShowHands = false;
            explain->m_ShowShine = false;
            explain->setTexts(nullptr, contentsLabel, "", "");
            explain->updateTexts();
            explain->m_InRequested = true;
            explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
            explain->m_Ending = false;
            explain->m_Shown = true;
        }
        // FAKE: an empty barrier at the end of the explanation block; without it the register
        // allocator swaps the explanation/item pointer and `quick` (x21/x22).
        FAKE_BARRIER();
    }
    ui::hud::Manager* hud = ui::g_Manager;
    ui::hud::NotificationItem* item = new ui::hud::NotificationItem(hud, scene);
    hud->m_Items.push_back(*item);
    item->setMessage(baseMsg.c_str(), itemMsg.c_str());
    const char* sound = se.c_str();
    item->m_SE.assign(sound);
    item->m_OffsetPosY = offsetPosY;
    SetFlag(item->m_Quick, quick);
    SetFlag(item->m_Full, isFull);
    SetFlag(item->m_Under, isTransparent);
    // The notification, then WaitNotification's phase and frame count.
    as::Context::current()->m_NativeWork.setPointer(item);
    as::Context::current()->m_NativeWork2.setInt(0);
    as::Context::current()->m_NativeWorks[0].setInt(0);
}

// Waits until the notice of an item is closed: first until it is open, then for a button press.
// 0x7100619f10
void WaitNotification() {
    ui::hud::NotificationItem* item =
        static_cast<ui::hud::NotificationItem*>(as::Context::current()->m_NativeWork.getPointer());
    s32 phase = as::Context::current()->m_NativeWork2.getInt();
    s32 frame = as::Context::current()->m_NativeWorks[0].getInt();
    switch (phase) {
    case 0: {
        bool pressed = (hid::g_Manager->m_PadTrigger & (hid::PAD_A | hid::PAD_B)) != 0;
        if ((item->m_State == ui::hud::NOTIFICATION_STATE_KEY_STAR ||
             item->m_State == ui::hud::NOTIFICATION_STATE_SHOWN) &&
            pressed) {
            for (ui::hud::Item& hudItem : ui::g_Manager->m_Items) {
                if (hudItem.getNotificationKind()) {
                    hudItem.close();
                }
            }
            frame = 0;
            phase = 1;
        }
        break;
    }
    case 1:
        if (frame >= 5) {
            ui::g_Manager->m_Explain->out(1);
            frame = 0;
            phase = 2;
        } else {
            frame++;
        }
        break;
    case 2:
        if (frame >= 5) {
            as::Context::current()->done();
            return;
        }
        frame++;
        break;
    }
    as::Context::current()->m_NativeWork2.setInt(phase);
    as::Context::current()->m_NativeWorks[0].setInt(frame);
    as::Context::running()->wait();
}

// The jingle of getting the item `itemId`: "FF_Item_Get", "FF_Badge_Get", "FF_KeyItem_Get", ...
// 0x71006196f0
const char* GetItemJingle(const as::string& itemId) {
    const wld::fld::item::ItemData* data = wld::fld::item::GetData(itemId.c_str());
    if (data != nullptr) {
        switch (data->kind) {
        case wld::fld::item::ITEM_KIND_BADGE_JUMP:
        case wld::fld::item::ITEM_KIND_BADGE_HAMMER:
        case wld::fld::item::ITEM_KIND_BADGE_COMMAND:
        case wld::fld::item::ITEM_KIND_BADGE_PARAM:
        case wld::fld::item::ITEM_KIND_BADGE_STATUS:
        case wld::fld::item::ITEM_KIND_BADGE_OTHER:
            return "FF_Badge_Get";
        case wld::fld::item::ITEM_KIND_KEY_NORMAL:
        case wld::fld::item::ITEM_KIND_KEY_KEY:
        case wld::fld::item::ITEM_KIND_KEY_STAGE:
        case wld::fld::item::ITEM_KIND_KEY_STARSTONE: {
            // The key items; the boots, hammers and a few others get the important jingle.
            as::string id(data->id);
            if (id == "ITEM_KEY_SENSYU_PANTS") {
                return "FF_Item_Get";
            }
            if (id == "ITEM_KEY_BELLOWS" || id == "ITEM_KEY_BOOTS_LV1" || id == "ITEM_KEY_BOOTS_LV2" ||
                id == "ITEM_KEY_HAMMER_LV1" || id == "ITEM_KEY_HAMMER_LV3" || id == "ITEM_KEY_KAITEN_HAMMER") {
                return "FF_Important_Item_Get";
            }
            return id == "ITEM_KEY_POUCH" ? "FF_Important_Item_Get" : "FF_KeyItem_Get";
        }
        default:
            break;
        }
        if (itemId == "ITEM_USE_STARPIECE") {
            FAKE_BARRIER(); // FAKE: stops EarlyIfConverter from turning STARPIECE into csel, matching main's 960 B and single x19 save
            return "FF_StarBit_Get";
        }
    }
    return "FF_Item_Get";
}

// Shows the notice that Mario got `coinNum` coins and waits until it is closed.
// 0x710061a3a0
static void GetEvtCoin(s32 coinNum, wld::chr::ChrHandle chr) {
    if (as::Context::running()->isFirstCall()) {
        {
            as::string baseMsg("Info_GetItem_Get_01");
            ui::hud::Manager* hud = ui::g_Manager;
            ui::hud::NotificationItem* item = new ui::hud::NotificationItem(hud, nullptr);
            hud->m_Items.push_back(*item);
            const char* labelStr = baseMsg.c_str();
            item->m_Label.assign(labelStr);
            item->m_Values.values[0] = msg::Message::Value(coinNum);
            item->m_SE.assign("FF_Item_Get");
            as::Context::current()->m_NativeWork.setPointer(item);
            as::Context::current()->m_NativeWork2.setInt(0);
            as::Context::current()->m_NativeWorks[0].setInt(0);
        }
        wld::chr::ChrHandle target = chr;
        as::Context* ctx = as::Context::running();
        if (wld::chr::Chr* p = target.get()) {
            static_cast<ui::hud::NotificationItem*>(ctx->m_NativeWork.getPointer())->m_Chr.assign(p);
        }
    }
    WaitNotification();
}

// The notification the native opened (kept in its native work by OpenNotification).
static inline ui::hud::NotificationItem* GetOpenedNotification() {
    return static_cast<ui::hud::NotificationItem*>(as::Context::running()->m_NativeWork.getPointer());
}

// Shows the notice that Mario got an item and waits until it is closed. With `isTransparent` it
// stays solid even when the item is behind it. With `quick` it waits a shorter
// time; `isFull` changes nothing.
// 0x710061a7d0
static void GetEvt(wld::fld::item::ItemHandle handle, bool quick, bool isFull, bool isTransparent) {
    s32 borderY = static_cast<s32>(GetParameter("UI_PARAM_NOTIFICATION_BORDER_Y", 0)->m_Float);
    if (as::Context::running()->isFirstCall()) {
        const char* jingle = GetItemJingle(as::string(handle->m_Data->id));
        // The badges have a message of their own.
        s32 kind = wld::fld::item::GetData(handle->m_Data->id)->kind;
        const char* label = static_cast<u32>(kind - wld::fld::item::ITEM_KIND_BADGE_JUMP) < 6 ? "Info_GetItem_Get_02"
                                                                                             : "Info_GetItem_Get_00";
        // The notification is see-through when the item is shown above the border of the screen;
        // isTransparent skips the test and leaves it opaque.
        bool transparent = false;
        if (!isTransparent) {
            wld::fld::item::Item* item = handle.get();
            math::Vec3 top = item->m_Position + math::Vec3(0.0f, item->m_HitHeight, 0.0f);
            math::Vec3 screen(0.0f, 0.0f, 0.0f);
            bool visible = ::g_Wld->m_GfxObj->getCamera3d()->calcScreenPos(&screen, top);
            math::Vec3 shown = visible ? screen : math::Vec3(0.0f, 0.0f, 0.0f);
            transparent = shown.get_y() * 1080.0f * 0.5f > static_cast<f32>(borderY);
        }
        OpenNotification(as::string(label), as::string(handle->m_Data->id), as::string(jingle), nullptr, quick, isFull,
                         transparent, 0.0f);
    }
    WaitNotification();
}

// Shows the notice `baseMsg` about an item over a character and waits until it is closed.
// 0x710061aaa0
static void GetEvt(const as::string& baseMsg, const as::string& itemID, wld::chr::ChrHandle chr) {
    if (as::Context::running()->isFirstCall()) {
        const char* jingle = GetItemJingle(itemID);
        OpenNotification(baseMsg, itemID, as::string(jingle), nullptr, false, false, false, 0.0f);
        wld::chr::ChrHandle target = chr;
        ui::hud::NotificationItem* item = GetOpenedNotification();
        if (wld::chr::Chr* c = target.get()) {
            item->m_Chr.assign(c);
        }
    }
    WaitNotification();
}

// Shows the notice `baseMsg` about an item over a character and waits until it is closed.
// 0x710061ac30
static void GetEvt(const as::string& baseMsg, wld::fld::item::ItemHandle handle, wld::chr::ChrHandle chr) {
    if (as::Context::running()->isFirstCall()) {
        const char* jingle = GetItemJingle(as::string(handle->m_Data->id));
        OpenNotification(baseMsg, as::string(handle->m_Data->id), as::string(jingle), nullptr, false, false, false,
                         0.0f);
        wld::chr::ChrHandle target = chr;
        ui::hud::NotificationItem* item = GetOpenedNotification();
        if (wld::chr::Chr* c = target.get()) {
            item->m_Chr.assign(c);
        }
    }
    WaitNotification();
}

// Shows the notice that a character got an item and waits until it is closed.
// 0x710061ae60
static void GetEvt(const as::string& msg, wld::chr::ChrHandle chr) {
    if (as::Context::running()->isFirstCall()) {
        const char* jingle = GetItemJingle(msg);
        OpenNotification(as::string("Notification_Item"), msg, as::string(jingle), nullptr, false, false, false, 0.0f);
        wld::chr::ChrHandle target = chr;
        ui::hud::NotificationItem* item = GetOpenedNotification();
        if (wld::chr::Chr* c = target.get()) {
            item->m_Chr.assign(c);
        }
    }
    WaitNotification();
}

// Shows the notice about an item at the point `pos` and waits until it is closed.
static void GetEvt(const as::string& msg, const math::Vec3& pos) {
    if (as::Context::running()->isFirstCall()) {
        const char* jingle = GetItemJingle(msg);
        OpenNotification(as::string("Notification_Item"), msg, as::string(jingle), nullptr, false, false, false, 0.0f);
        ui::hud::NotificationItem* item =
            static_cast<ui::hud::NotificationItem*>(as::Context::running()->m_NativeWork.getPointer());
        item->m_Pos = pos;
        item->m_PosSet = true;
    }
    WaitNotification();
}

// Shows the notice about an item at the point `pos`, over a fade, and waits until it is closed.
// 0x710061b180
static void GetEvtFade(const as::string& msg, const math::Vec3& pos) {
    if (as::Context::running()->isFirstCall()) {
        const char* jingle = GetItemJingle(msg);
        // Drawn into the fade's scene, over the fade.
        gfx::SceneObj* scene = gfx::g_Manager->m_Renderer->find<gfx::SceneObj>("fade_scene");
        OpenNotification(as::string("Notification_Item"), msg, as::string(jingle), scene, false, false, false, 0.0f);
        ui::hud::NotificationItem* item = GetOpenedNotification();
        item->m_Pos = pos;
        item->m_PosSet = true;
    }
    WaitNotification();
}

// Shows the notice that an item cannot be used and waits until it is closed. Guess: from its sound,
// that of a refusal.
// 0x710061b360
static void GetEvt2(wld::fld::item::ItemHandle handle) {
    if (as::Context::running()->isFirstCall()) {
        OpenNotification(as::string("Notification_UseItem_00"), as::string(handle->m_Data->labelName),
                         as::string("FF_SYS_NG"), nullptr, false, false, false, 0.0f);
    }
    WaitNotification();
}

// Shows the notice that an item cannot be used and waits until it is closed. Guess: from its sound,
// that of a refusal.
static void GetEvt2(const as::string& msg) {
    if (as::Context::running()->isFirstCall()) {
        OpenNotification(as::string("Notification_UseItem_00"), msg, as::string("FF_SYS_NG"), nullptr, false, false,
                         false, 0.0f);
    }
    WaitNotification();
}

// Shows the notice that an item is used and waits until it is closed.
// 0x710061b5a0
static void UseEvt(wld::fld::item::ItemHandle handle) {
    if (as::Context::running()->isFirstCall()) {
        OpenNotification(as::string("Notification_UseItem"), as::string(handle->m_Data->labelName),
                         as::string("SE_SYS_Decide_Normal"), nullptr, false, false, false, 0.0f);
        GetOpenedNotification()->m_Use = true;
    }
    WaitNotification();
}

// Shows the notice that an item is used and waits until it is closed.
static void UseEvt(const as::string& msg) {
    if (as::Context::running()->isFirstCall()) {
        OpenNotification(as::string("Notification_UseItem"), msg, as::string("SE_SYS_Decide_Normal"), nullptr, false,
                         false, false, 0.0f);
        static_cast<ui::hud::NotificationItem*>(as::Context::running()->m_NativeWork.getPointer())->m_Use = true;
    }
    WaitNotification();
}

// Shows the notice `baseMsg` about an item that is used, with the sound `se`, and waits until it is
// closed.
static void UseEvt(const as::string& baseMsg, const as::string& itemMsg, const as::string& se, f32 offsetPosY) {
    if (as::Context::running()->isFirstCall()) {
        OpenNotification(baseMsg, itemMsg, se, nullptr, false, false, false, offsetPosY);
        static_cast<ui::hud::NotificationItem*>(as::Context::running()->m_NativeWork.getPointer())->m_Use = true;
    }
    WaitNotification();
}

// Shows only the name of an item that is used and waits until it is closed.
// 0x710061b950
static void UseEvtSimple(wld::fld::item::ItemHandle handle) {
    if (as::Context::running()->isFirstCall()) {
        OpenNotification(as::string("Notification_Item"), as::string(handle->m_Data->labelName),
                         as::string("SE_SYS_Decide_Normal"), nullptr, false, false, false, 0.0f);
        GetOpenedNotification()->m_Use = true;
    }
    WaitNotification();
}

// Shows only the name of an item that is used and waits until it is closed.
static void UseEvtSimple(const as::string& msg) {
    if (as::Context::running()->isFirstCall()) {
        OpenNotification(as::string("Notification_Item"), msg, as::string("SE_SYS_Decide_Normal"), nullptr, false,
                         false, false, 0.0f);
        static_cast<ui::hud::NotificationItem*>(as::Context::running()->m_NativeWork.getPointer())->m_Use = true;
    }
    WaitNotification();
}

// The script API.
static as::RegisterObjectType s_MessageHandle("msg", "MessageHandle", sizeof(msg::Handle<msg::Message>), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_MessageHandle_construct("msg", "MessageHandle", asFUNCTION(ConstructMessageHandle), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_MessageHandle_destruct("msg", "MessageHandle", asFUNCTION(DestructMessageHandle), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_MessageHandle_opAssign("msg", "MessageHandle", asMETHOD(msg::Handle<msg::Message>, operator=), "MessageHandle &opAssign(const MessageHandle &)", asCALL_THISCALL);
static as::RegisterGlobalProperty s_TogeDir_Up("msg", "const as_s32 TogeDir_Up", &msg::TogeDir_Up);
static as::RegisterGlobalProperty s_TogeDir_Down("msg", "const as_s32 TogeDir_Down", &msg::TogeDir_Down);
static as::RegisterGlobalProperty s_TogeDir_Left("msg", "const as_s32 TogeDir_Left", &msg::TogeDir_Left);
static as::RegisterGlobalProperty s_TogeDir_Right("msg", "const as_s32 TogeDir_Right", &msg::TogeDir_Right);
static as::RegisterGlobalProperty s_TogeFix_Up("msg", "const as_s32 TogeFix_Up", &msg::TogeFix_Up);
static as::RegisterGlobalProperty s_TogeFix_Down("msg", "const as_s32 TogeFix_Down", &msg::TogeFix_Down);
static as::RegisterGlobalProperty s_TogeFix_Left("msg", "const as_s32 TogeFix_Left", &msg::TogeFix_Left);
static as::RegisterGlobalProperty s_TogeFix_Right("msg", "const as_s32 TogeFix_Right", &msg::TogeFix_Right);
static as::RegisterGlobalProperty s_TogeFix_MiddleLeft("msg", "const as_s32 TogeFix_MiddleLeft", &msg::TogeFix_MiddleLeft);
static as::RegisterGlobalProperty s_TogeFix_MiddleRight("msg", "const as_s32 TogeFix_MiddleRight", &msg::TogeFix_MiddleRight);
static as::RegisterGlobalProperty s_TogeFix_SideLeft("msg", "const as_s32 TogeFix_SideLeft", &msg::TogeFix_SideLeft);
static as::RegisterGlobalProperty s_TogeFix_SideRight("msg", "const as_s32 TogeFix_SideRight", &msg::TogeFix_SideRight);
static as::RegisterGlobalProperty s_TogeFix_Center("msg", "const as_s32 TogeFix_Center", &msg::TogeFix_Center);
static as::RegisterGlobalProperty s_TogeFix_UpLeft("msg", "const as_s32 TogeFix_UpLeft", &msg::TogeFix_UpLeft);
static as::RegisterGlobalProperty s_TogeFix_UpRight("msg", "const as_s32 TogeFix_UpRight", &msg::TogeFix_UpRight);
static as::RegisterGlobalProperty s_TogeFix_UpMiddleLeft("msg", "const as_s32 TogeFix_UpMiddleLeft", &msg::TogeFix_UpMiddleLeft);
static as::RegisterGlobalProperty s_TogeFix_UpMiddleRight("msg", "const as_s32 TogeFix_UpMiddleRight", &msg::TogeFix_UpMiddleRight);
static as::RegisterGlobalFunction s_Print("msg", asFUNCTIONPR(Print, (const as::string&), s32), "as_s32 Print(const string& label)");
static as::RegisterGlobalFunction s_Print2("msg", asFUNCTIONPR(Print, (wld::chr::ChrHandle, const as::string&), s32), "as_s32 Print(chr::Handle handle, const string& label)");
static as::RegisterGlobalFunction s_PrintHideToge("msg", asFUNCTION(PrintHideToge), "as_s32 PrintHideToge(chr::Handle handle, const string& label)");
static as::RegisterGlobalFunction s_PrintPartyHelp("msg", asFUNCTION(PrintPartyHelp), "as_s32 PrintPartyHelp(chr::Handle handle, const string& label)");
static as::RegisterGlobalFunction s_Create("msg", asFUNCTIONPR(Create, (wld::chr::ChrHandle, const as::string&), msg::Handle<msg::Message>), "MessageHandle Create(chr::Handle chr, const string& label)");
static as::RegisterGlobalFunction s_Create2("msg", asFUNCTIONPR(Create, (const as::string&), msg::Handle<msg::Message>), "MessageHandle Create(const string& label)");
static as::RegisterGlobalFunction s_CreateFade("msg", asFUNCTION(CreateFade), "MessageHandle CreateFade(const string& label)");
static as::RegisterGlobalFunction s_Create3D("msg", asFUNCTION(Create3D), "MessageHandle Create3D(const string& label)");
static as::RegisterGlobalFunction s_Add("msg", asFUNCTION(Add), "void Add(MessageHandle handle, const string& label)");
static as::RegisterGlobalFunction s_CalcWindowPos("msg", asFUNCTION(CalcWindowPos), "math::Vec2 CalcWindowPos(math::Vec3 pos, const string& label)");
static as::RegisterGlobalFunction s_CalcWindowSize("msg", asFUNCTION(CalcWindowSize), "math::Vec2 CalcWindowSize(const string& label)");
static as::RegisterGlobalFunction s_GetPos("msg", asFUNCTION(GetPos), "math::Vec3 GetPos(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetCenteringY("msg", asFUNCTION(SetCenteringY), "void SetCenteringY(MessageHandle handle, bool flag)");
static as::RegisterGlobalFunction s_SetTarget("msg", asFUNCTIONPR(SetTarget, (msg::Handle<msg::Message>, f32, f32, f32), void), "void SetTarget(MessageHandle handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetTarget2("msg", asFUNCTIONPR(SetTarget, (msg::Handle<msg::Message>, const math::Vec3&), void), "void SetTarget(MessageHandle handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetTargetOffset("msg", asFUNCTION(SetTargetOffset), "void SetTargetOffset(MessageHandle handle, const math::Vec3& offsetPos)");
static as::RegisterGlobalFunction s_SetPriority("msg", asFUNCTION(SetPriority), "void SetPriority(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetPosIndex("msg", asFUNCTION(SetPosIndex), "void SetPosIndex(MessageHandle handle, as_s32 index)");
static as::RegisterGlobalFunction s_SetPosAuto("msg", asFUNCTION(SetPosAuto), "void SetPosAuto(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetPos("msg", asFUNCTIONPR(SetPos, (msg::Handle<msg::Message>, f32, f32, f32), void), "void SetPos(MessageHandle handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetPos2("msg", asFUNCTIONPR(SetPos, (msg::Handle<msg::Message>, f32, f32), void), "void SetPos(MessageHandle handle, as_f32 x, as_f32 y)");
static as::RegisterGlobalFunction s_SetPos3("msg", asFUNCTIONPR(SetPos, (msg::Handle<msg::Message>, math::Vec2&), void), "void SetPos(MessageHandle handle, math::Vec2& pos)");
static as::RegisterGlobalFunction s_SetPosZ("msg", asFUNCTION(SetPosZ), "void SetPosZ(MessageHandle handle, as_f32 z)");
static as::RegisterGlobalFunction s_SetValue("msg", asFUNCTIONPR(SetValue, (msg::Handle<msg::Message>, s32, s32), void), "void SetValue(MessageHandle handle, as_s32 no, as_s32 value)");
static as::RegisterGlobalFunction s_SetValue2("msg", asFUNCTIONPR(SetValue, (msg::Handle<msg::Message>, s32, const as::string&), void), "void SetValue(MessageHandle handle, as_s32 no, const string& label)");
static as::RegisterGlobalFunction s_SetSelectWaitFrame("msg", asFUNCTION(SetSelectWaitFrame), "void SetSelectWaitFrame(MessageHandle handle, as_s32 frame)");
static as::RegisterGlobalFunction s_SetSelectDefaultCursor("msg", asFUNCTION(SetSelectDefaultCursor), "void SetSelectDefaultCursor(MessageHandle handle, as_s32 cursorPos)");
static as::RegisterGlobalFunction s_SetSelectFilter("msg", asFUNCTIONPR(SetSelectFilter, (msg::Handle<msg::Message>, u32), void), "void SetSelectFilter(MessageHandle handle, as_u32 flag)");
static as::RegisterGlobalFunction s_SetSelectFilter2("msg", asFUNCTIONPR(SetSelectFilter, (msg::Handle<msg::Message>, bool, bool, bool, bool, bool, bool, bool, bool, bool, bool, bool, bool), void), "void SetSelectFilter(MessageHandle handle, bool b0, bool b1=true, bool b2=true, bool b3=true, bool b4=true, bool b5=true, bool b6=true, bool b7=true, bool b8=true, bool b9=true, bool b10=true, bool b11=true)");
static as::RegisterGlobalFunction s_SetScrollFrameNum("msg", asFUNCTION(SetScrollFrameNum), "void SetScrollFrameNum(MessageHandle handle, int frame)");
static as::RegisterGlobalFunction s_SetTogeFixLong("msg", asFUNCTION(SetTogeFixLong), "void SetTogeFixLong(MessageHandle handle, bool flag)");
static as::RegisterGlobalFunction s_SetToge4("msg", asFUNCTION(SetToge4), "void SetToge4(MessageHandle handle, bool flag)");
static as::RegisterGlobalFunction s_SetTogeDir("msg", asFUNCTION(SetTogeDir), "void SetTogeDir(MessageHandle handle, as_s32 dir)");
static as::RegisterGlobalFunction s_SetTogeFix("msg", asFUNCTION(SetTogeFix), "void SetTogeFix(MessageHandle handle, as_s32 dir)");
static as::RegisterGlobalFunction s_SetTogeFixRotate("msg", asFUNCTION(SetTogeFixRotate), "void SetTogeFixRotate(MessageHandle handle, as_s32 dir, float deg)");
static as::RegisterGlobalFunction s_ShowToge("msg", asFUNCTION(ShowToge), "void ShowToge(MessageHandle handle)");
static as::RegisterGlobalFunction s_HideToge("msg", asFUNCTION(HideToge), "void HideToge(MessageHandle handle)");
static as::RegisterGlobalFunction s_AutoToge("msg", asFUNCTION(AutoToge), "void AutoToge(MessageHandle handle, bool enable)");
static as::RegisterGlobalFunction s_SetFollow("msg", asFUNCTION(SetFollow), "void SetFollow(MessageHandle handle, bool flag)");
static as::RegisterGlobalFunction s_SetFollowOffset("msg", asFUNCTION(SetFollowOffset), "void SetFollowOffset(MessageHandle handle, const math::Vec3& offsetPos=math::Vec3(0, 100, 0))");
static as::RegisterGlobalFunction s_SetFollowClamp("msg", asFUNCTION(SetFollowClamp), "void SetFollowClamp(MessageHandle handle, bool flag)");
static as::RegisterGlobalFunction s_SetBillboard("msg", asFUNCTION(SetBillboard), "void SetBillboard(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetScale("msg", asFUNCTION(SetScale), "void SetScale(MessageHandle handle, const math::Vec3& scale)");
static as::RegisterGlobalFunction s_EnableFaceLeft("msg", asFUNCTION(EnableFaceLeft), "void EnableFaceLeft(MessageHandle handle)");
static as::RegisterGlobalFunction s_EnableFaceRight("msg", asFUNCTION(EnableFaceRight), "void EnableFaceRight(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetFaceState("msg", asFUNCTION(SetFaceState), "void SetFaceState(MessageHandle handle, const string& state)");
static as::RegisterGlobalFunction s_SetVoice("msg", asFUNCTION(SetVoice), "void SetVoice(MessageHandle handle, const string& label=\"\")");
static as::RegisterGlobalFunction s_SetSmallVoice2DMode("msg", asFUNCTION(SetSmallVoice2DMode), "void SetSmallVoice2DMode(MessageHandle handle, bool flag)");
static as::RegisterGlobalFunction s_EnableSmallVoice("msg", asFUNCTION(EnableSmallVoice), "void EnableSmallVoice(MessageHandle handle)");
static as::RegisterGlobalFunction s_DisableVoice("msg", asFUNCTION(DisableVoice), "void DisableVoice(MessageHandle handle)");
static as::RegisterGlobalFunction s_EnableVoice("msg", asFUNCTION(EnableVoice), "void EnableVoice(MessageHandle handle)");
static as::RegisterGlobalFunction s_EnableSmallTalkAnime("msg", asFUNCTION(EnableSmallTalkAnime), "void EnableSmallTalkAnime(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetOpenSE("msg", asFUNCTION(SetOpenSE), "void SetOpenSE(MessageHandle handle, const string& openSE)");
static as::RegisterGlobalFunction s_SetCloseSE("msg", asFUNCTION(SetCloseSE), "void SetCloseSE(MessageHandle handle, const string& closeSE)");
static as::RegisterGlobalFunction s_SetScrollSE("msg", asFUNCTION(SetScrollSE), "void SetScrollSE(MessageHandle handle, const string& scrollSE)");
static as::RegisterGlobalFunction s_SetPageLastSE("msg", asFUNCTION(SetPageLastSE), "void SetPageLastSE(MessageHandle handle, const string& pageLastSE)");
static as::RegisterGlobalFunction s_GetPageNum("msg", asFUNCTION(GetPageNum), "int GetPageNum(const string& label)");
static as::RegisterGlobalFunction s_SetPage("msg", asFUNCTION(SetPage), "void SetPage(MessageHandle handle, int page)");
static as::RegisterGlobalFunction s_EnableHintMode("msg", asFUNCTION(EnableHintMode), "void EnableHintMode(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetTextOnly("msg", asFUNCTION(SetTextOnly), "void SetTextOnly(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetAutoHide("msg", asFUNCTION(SetAutoHide), "void SetAutoHide(MessageHandle handle, bool flag)");
static as::RegisterGlobalFunction s_Open("msg", asFUNCTION(Open), "void Open(MessageHandle handle)");
static as::RegisterGlobalFunction s_GetLifeTime("msg", asFUNCTION(GetLifeTime), "as_s32 GetLifeTime(MessageHandle handle)");
static as::RegisterGlobalFunction s_WaitLife("msg", asFUNCTION(WaitLife), "void WaitLife(MessageHandle handle)");
static as::RegisterGlobalFunction s_CloseAll("msg", asFUNCTION(CloseAll), "void CloseAll()");
static as::RegisterGlobalFunction s_Close("msg", asFUNCTION(Close), "void Close(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetChrAnime("msg", asFUNCTION(SetChrAnime), "void SetChrAnime(MessageHandle handle, const string& talkAnime=\"会話\", const string& stayAnime=\"静止\")");
static as::RegisterGlobalFunction s_CloseQuick("msg", asFUNCTION(CloseQuick), "void CloseQuick(MessageHandle handle)");
static as::RegisterGlobalFunction s_IsValid("msg", asFUNCTION(IsValid), "bool IsValid(MessageHandle handle)");
static as::RegisterGlobalFunction s_IsOnceStop("msg", asFUNCTION(IsOnceStop), "bool IsOnceStop(MessageHandle handle)");
static as::RegisterGlobalFunction s_Restart("msg", asFUNCTION(Restart), "void Restart(MessageHandle handle)");
static as::RegisterGlobalFunction s_IsTextEnd("msg", asFUNCTION(IsTextEnd), "bool IsTextEnd(MessageHandle handle)");
static as::RegisterGlobalFunction s_IsFinish("msg", asFUNCTION(IsFinish), "bool IsFinish(MessageHandle handle)");
static as::RegisterGlobalFunction s_WaitNoAnime("msg", asFUNCTION(WaitNoAnime), "as_s32 WaitNoAnime(MessageHandle handle)");
static as::RegisterGlobalFunction s_Wait("msg", asFUNCTION(Wait), "as_s32 Wait(MessageHandle handle, const string& talkAnime=\"会話\", const string& stayAnime=\"静止\")");
static as::RegisterGlobalFunction s_WaitMsec("msg", asFUNCTION(WaitMsec), "as_s32 WaitMsec(MessageHandle handle, f32 wait_msec, const string& talkAnime=\"会話\", const string& stayAnime=\"静止\")");
static as::RegisterGlobalFunction s_WaitScript("msg", asFUNCTION(WaitScript), "as_s32 WaitScript(MessageHandle handle, const string& talkScript, const string& stayScript)");
static as::RegisterGlobalFunction s_DisableKeyWait("msg", asFUNCTION(DisableKeyWait), "void DisableKeyWait(MessageHandle handle)");
static as::RegisterGlobalFunction s_GetSelectItem("msg", asFUNCTION(GetSelectItem), "string GetSelectItem(MessageHandle handle)");
static as::RegisterGlobalFunction s_IsOpenWindow("msg", asFUNCTION(IsOpenWindow), "bool IsOpenWindow()");
static as::RegisterGlobalFunction s_SetReadFlag("msg", asFUNCTION(SetReadFlag), "void SetReadFlag(const string& msgLabel)");
static as::RegisterGlobalFunction s_GetReadFlag("msg", asFUNCTION(GetReadFlag), "bool GetReadFlag(const string& msgLabel)");
static as::RegisterGlobalFunction s_ClearReadFlag("msg", asFUNCTION(ClearReadFlag), "void ClearReadFlag(const string& msgLabel)");
static as::RegisterGlobalFunction s_ClearSkipFlag("msg", asFUNCTION(ClearSkipFlag), "void ClearSkipFlag(const string& msgLabel)");
static as::RegisterGlobalFunction s_SetNoSkip("msg", asFUNCTION(SetNoSkip), "void SetNoSkip(MessageHandle handle)");
static as::RegisterGlobalFunction s_Shake("msg", asFUNCTION(Shake), "void Shake(MessageHandle handle, int count, float ampX, float ampY)");
static as::RegisterGlobalFunction s_LoadMapSlot("msg", asFUNCTION(LoadMapSlot), "void LoadMapSlot(const string& fileName)");
static as::RegisterGlobalFunction s_GetText("msg", asFUNCTION(GetText), "string GetText(const string& label)");
static as::RegisterGlobalFunction s_GetTextCharNum("msg", asFUNCTION(GetTextCharNum), "int GetTextCharNum(const string& label)");
static as::RegisterGlobalFunction s_IsSpace("msg", asFUNCTION(IsSpace), "bool IsSpace(const string& label, int count)");
static as::RegisterGlobalFunction s_GetEvtCoin("msg", asFUNCTION(GetEvtCoin), "void GetEvtCoin(int coinNum, chr::Handle chr = chr::Handle())");
static as::RegisterGlobalFunction s_GetEvt("msg", asFUNCTIONPR(GetEvt, (wld::fld::item::ItemHandle, bool, bool, bool), void), "void GetEvt(item::Handle handle, bool quick=false, bool isFull=false, bool isTransparent=false)");
static as::RegisterGlobalFunction s_GetEvt2("msg", asFUNCTIONPR(GetEvt, (const as::string&, const as::string&, wld::chr::ChrHandle), void), "void GetEvt(const string& baseMsg, const string& itemID, chr::Handle chr = chr::Handle())");
static as::RegisterGlobalFunction s_GetEvt3("msg", asFUNCTIONPR(GetEvt, (const as::string&, wld::fld::item::ItemHandle, wld::chr::ChrHandle), void), "void GetEvt(const string& baseMsg, item::Handle handle, chr::Handle chr = chr::Handle())");
static as::RegisterGlobalFunction s_GetEvt4("msg", asFUNCTIONPR(GetEvt, (const as::string&, wld::chr::ChrHandle), void), "void GetEvt(const string& msg, chr::Handle chr = chr::Handle())");
static as::RegisterGlobalFunction s_GetEvt5("msg", asFUNCTIONPR(GetEvt, (const as::string&, const math::Vec3&), void), "void GetEvt(const string& msg, const math::Vec3 &pos)");
static as::RegisterGlobalFunction s_GetEvtFade("msg", asFUNCTION(GetEvtFade), "void GetEvtFade(const string& msg, const math::Vec3 &pos)");
static as::RegisterGlobalFunction s_GetEvt22("msg", asFUNCTIONPR(GetEvt2, (wld::fld::item::ItemHandle), void), "void GetEvt2(item::Handle handle)");
static as::RegisterGlobalFunction s_GetEvt23("msg", asFUNCTIONPR(GetEvt2, (const as::string&), void), "void GetEvt2(const string& msg)");
static as::RegisterGlobalFunction s_UseEvt("msg", asFUNCTIONPR(UseEvt, (wld::fld::item::ItemHandle), void), "void UseEvt(item::Handle handle)");
static as::RegisterGlobalFunction s_UseEvt2("msg", asFUNCTIONPR(UseEvt, (const as::string&), void), "void UseEvt(const string& msg)");
static as::RegisterGlobalFunction s_UseEvt3("msg", asFUNCTIONPR(UseEvt, (const as::string&, const as::string&, const as::string&, f32), void), "void UseEvt(const string& baseMsg, const string& itemMsg, const string& se=\"SE_SYS_Decide_Normal\", float offsetPosY=0)");
static as::RegisterGlobalFunction s_UseEvtSimple("msg", asFUNCTIONPR(UseEvtSimple, (wld::fld::item::ItemHandle), void), "void UseEvtSimple(item::Handle handle)");
static as::RegisterGlobalFunction s_UseEvtSimple2("msg", asFUNCTIONPR(UseEvtSimple, (const as::string&), void), "void UseEvtSimple(const string& msg)");
static as::RegisterGlobalProperty s_LEFT("msg::x", "int LEFT", &msg::x::LEFT);
static as::RegisterGlobalProperty s_CENTER("msg::x", "int CENTER", &msg::x::CENTER);
static as::RegisterGlobalProperty s_RIGHT("msg::x", "int RIGHT", &msg::x::RIGHT);
static as::RegisterGlobalProperty s_UP("msg::y", "int UP", &msg::y::UP);
static as::RegisterGlobalProperty s_CENTER2("msg::y", "int CENTER", &msg::y::CENTER);
static as::RegisterGlobalProperty s_DOWN("msg::y", "int DOWN", &msg::y::DOWN);
