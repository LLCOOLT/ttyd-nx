#pragma once

// The message system: the texts of the message files and the open message windows.

#include <algorithm>
#include <utility>
#include <vector>

#include "fs/manager.h"
#include "msg/message.h"
#include "nn/util/util_Color.h"
#include "msg/message_file.h"
#include "nn/util/util_IntrusiveList.h"
#include "types.h"

namespace msg {

typedef nn::util::IntrusiveList<Message, nn::util::IntrusiveListBaseNodeTraits<Message> > MessageList;

/**
 * One text style of the UI data (wld::fld::data::s_UIStyleData in data_ui.elf; 0x70 bytes, the table ends
 * with a null name), indexed by the message files' style numbers.
 */
struct UIStyleData {
    const char* name;
    u8 pad_08[0x48 - 0x08];
    f32 fontSize;  // the writer's font height, scaled by the writer's base scale
    u8 pad_4c[0x54 - 0x4c];
    s32 lineSpace;  // the writer's line space, negated
    u8 pad_58[0x68 - 0x58];
    f32 widthRate;  // percent; below 100 the pane is narrow (TextPane::m_NarrowStyle)
    u8 pad_6c[0x70 - 0x6c];
};
static_assert(sizeof(UIStyleData) == 0x70, "UIStyleData layout");

/** The message files of the game's language, the open message windows, and the settings both share. */
class Manager {
public:
    // Sets the window parameters to their defaults, hands LibMessageStudio the allocator and opens the project and
    // message files of the language.
    Manager();

    // A loaded message file and its slot; the files of the map's slot (slot not 0) are replaced
    // by loadMapSlot.
    typedef std::pair<MessageFile*, s32> FileEntry;

    // Deletes every open window, and releases the message files of the map's slot.
    void deleteMessages();
    void releaseMapSlot();

    // The text with this label in the first ready file that has it, or a space.
    const u16* getText(const char* label) const {
        for (const FileEntry& entry : m_Files) {
            MessageFile* file = entry.first;
            if (file->isFlag(fs::File::FLAG_READY)) {
                const u16* text = static_cast<const u16*>(LMS_GetTextByLabel(file->m_Binary, label));
                if (text != nullptr) {
                    return text;
                }
            }
        }
        return AsU16(u" ");
    }
    // Copies the text of `size` bytes into `out` (`outSize` bytes) without its tags, and gives its length. With
    // `pageBreaks` line feeds stay and a page break becomes two; with `kana` the text is written as it is sorted.
    size_t copyText(u16* out, size_t outSize, const u16* text, size_t size, bool pageBreaks, bool kana);
    // Copies the text with this label into `out` as copyText does; the last argument is not read.
    // FAKE: noescape: tells the compiler that the function doesn't keep the pointer.
    size_t copyLabelText(__attribute__((noescape)) u16* out, size_t outSize, const char* label, bool pageBreaks,
                         bool kana, bool unused);
    // Copies the text of `size` bytes into `out` (`outSize` bytes) with its tags, then makes its first letter small
    // or a capital; copyLabelCaseText does so for the text with a label.
    s32 copyCaseText(u16* out, s32 outSize, const u16* text, size_t size, bool lower, bool upper);
    s32 copyLabelCaseText(u16* out, s32 outSize, const char* label, bool lower, bool upper);
    s32 copyLabelCaseText(char16_t* out, s32 outSize, const char* label, bool lower, bool upper) {
        return copyLabelCaseText(AsU16(out), outSize, label, lower, upper);
    }
    // The number of characters of the text with this label: line feeds and tags not counted, a ruby tag
    // counted as its base text.
    s32 getCharNum(const char* label);
    // Who speaks the text with this label (its "holder" attribute), or null.
    const char* getHolder(const char* label);
    // Whether the top of `chr` is above the tail's border on screen (UI_PARAM_TOGE_CHECK_BORDER_Y, in pixels
    // of a 1080-line screen).
    bool isTogeOverLimit(const wld::chr::ChrHandle& chr);
    // The place of the text with this label in the message sort table.
    u32 getSortIndex(const char* label);
    // The style of the text with this label in the first ready file that has it, or 0.
    u32 getStyleIndex(const char* label) const {
        for (const FileEntry& entry : m_Files) {
            MessageFile* file = entry.first;
            if (file->isFlag(fs::File::FLAG_READY)) {
                s32 style = LMS_GetStyleIndexByLabel(file->m_Binary, label);
                if (style >= 0) {
                    return style;
                }
            }
        }
        return 0;
    }
    // The UI style of the text with this label, or the first style when it has none.
    const UIStyleData* getStyleData(const char* label);
    // The base colour of the style of the text with this label, or white.
    nn::util::Color4u8 getTextColor(const char* label);
    // The size in bytes of the text with this label.
    s32 getTextSize(const char* label);
    // Loads the message files of a map (`fileName`: their names with commas) in place of the last map's.
    void loadMapSlot(const char* fileName);
    // Opens the message file with this name in `slot`.
    void loadFile(const char* name, s32 slot);
    // The sound the speaker of the text with this label talks with, or null.
    const char* getVoice(const char* label);

    // Updates the open windows, orders the depth of those that leave it to the manager by their targets'
    // distance from the camera, and deletes the stopped ones.
    void update();
    // How many windows are open.
    s32 getMessageNum() {
        s32 count = 0;
        for (MessageList::iterator it = m_Messages.begin(); it != m_Messages.end(); ++it) {
            count++;
        }
        return count;
    }

    u8 pad_0[0x8] = {};
    ProjectFile* m_Project = nullptr;  // msg.msbp
    std::vector<FileEntry> m_Files;
    std::vector<MessageFile*> m_SlotFiles;
    MessageList m_Messages;  // the open windows
    bool reserved_50 = false;
    bool reserved_51 = false;
    bool m_DebugHideDemoBalloon = false;  // debug: no balloons in cut scenes
    bool m_DebugDraw = false;             // debug: draws the target of the tails and the choices' frames
    // A centred text is moved by the height of its tallest characters (calcTextPos).
    bool m_CenterByLineHeight = true;
    bool reserved_55 = false;
    bool reserved_56 = false;
    bool reserved_57 = false;
    bool reserved_58 = false;
    bool reserved_59 = false;
    u8 pad_5a[0x60 - 0x5a];
    u16 reserved_60 = 0;
    u8 pad_62[0x78 - 0x62];
    f32 reserved_78 = 186.0f;
    f32 reserved_7c = 52.0f;
    f32 m_BalloonScale = 1.0f;   // the scale of the action balloons (ui::hud::Balloon)
    f32 m_RubyOffsetY = 0.157f;  // 0x84
    f32 m_RubyScale = 0.36f;
    f32 m_RubySpacing = 0.3f;
    bool m_RubyStretch = false;  // 0x90
    f32 m_WaveOffsetY = 5.0f;    // 0x94: how far the letters of a waving text move up and down
    f32 m_WaveAngle = 0.2f;      // and turn, in radians
    f32 m_SizeOffsetY = 0.7f;    // 0x9c
    f32 m_FontOffsetY = 0.5f;
    s32 m_KeyLockFrames = 5;  // 0xa4: the frames the key star does not react
    s32 m_KeyDelayFrame = 5;  // the frames a window waits after the key moved its text on
    s32 m_DefaultPrintWait = 20;  // 0xac
    f32 m_DefaultStep = 1.0f;     // the letters a frame prints at the normal speed
    s32 reserved_b4 = 150;
    s32 reserved_b8 = 1000;
    s32 reserved_bc = 8000;
    bool reserved_c0 = false;
    s32 m_CharSpace = 0;  // 0xc4
    // The frames an item's get notice waits before its key star shows, and with quick.
    s32 m_NotificationWait = 28;  // 0xc8
    s32 m_NotificationQuickWait = 13;
    s32 m_LectureWait = 700;  // the frames a lecture message waits
    // A fixed tail is drawn at m_TogeNearScale of its length when its target is within m_TogeNearDist of it
    // (or a character with its own balloon locator), for its first frames or all the time.
    s32 m_TogeNearDist = 300;  // 0xd4
    f32 m_TogeNearScale = 0.6f;
    bool m_TogeScaleAlways = false;
    // How far the target may be from the window's middle before an automatic fixed tail turns.
    s32 m_TogeAutoMargin = 350;  // 0xe0
    bool reserved_e4 = false;
    f32 m_MonosiriBalloonOffsetX = 1.0f;  // 0xe8
    f32 m_MonosiriBalloonOffsetZ = -1.0f;
    s32 m_AddScrollFrames = 12;  // the frames the text scrolls for when a page is added (Message::addText)
    f32 m_ArtViewPanSpeed = 0.25f;  // 0xf4: the speed the art gallery's zoomed picture pans with the stick
};
static_assert(sizeof(Manager) == 0xf8, "Manager layout");
static_assert(offsetof(Manager, m_DefaultPrintWait) == 0xac, "Manager layout");
static_assert(offsetof(Manager, m_ArtViewPanSpeed) == 0xf4, "Manager layout");

/** The one message manager. */
extern Manager* g_Manager;

/** Marks the text with this label as read (a game flag named "GF_MSG_" + label). */
void SetReadFlag(const char* label);
/**
 * Whether the text with this label may be skipped: its read flag was set since the last ClearSkipFlag (the
 * switch keeps the hashes of the flag names).
 */
bool GetSkipFlag(const char* label);
/** Whether the text with this label has been read. */
bool GetReadFlag(const char* label);
/** Makes the text with this label unread, or read but not to be skipped. */
void ClearReadFlag(const char* label);
void ClearSkipFlag(const char* label);

/** The label without what follows a '#'. */
std::string BaseLabel(const char* label);

/** Where a window for the message with this label opens when it points at `target`, and its size. */
void CalcWindow(math::Vec2& pos, math::Vec2& size, math::Vec3 target, const char* label);

/** The character after the one at `text`, skipping a tag. */
const u16* NextChar(const u16* text);

/** The number of pages of the message with this label. */
s32 GetPageNum(const char* label);

/** Whether character `count` of the text with this label (line feeds not counted) is white space. */
bool IsSpace(const char* label, s32 count);

}  // namespace msg
