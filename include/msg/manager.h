#pragma once

// The message system (msg::Manager, 0x7102525048 holds it). Only the members the natives read
// are mapped.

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

// One text style of the UI data (wld::fld::data::s_UIStyleData in data_ui.elf; 0x70 bytes, the
// table ends with a null name), indexed by the message files' style numbers.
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

class Manager {
public:
    // Sets the window parameters to their defaults, hands LibMessageStudio the allocator and
    // opens the project file of the language (0x71002886dc).
    Manager();

    // A loaded message file and its slot; the files of the map's slot (slot not 0) are replaced
    // by loadMapSlot.
    typedef std::pair<MessageFile*, s32> FileEntry;

    // Deletes every open window, and releases the message files of the map's slot. Both are
    // inlined into every caller (the scenes' destructors).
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
        return reinterpret_cast<const u16*>(u" ");
    }
    // Copies the text of `size` bytes into `out` (`outSize` bytes), without its tags; with
    // `pageBreaks` a page break becomes two line feeds, with `kana` small kana are replaced
    // (0x710028a0f0).
    size_t copyText(u16* out, size_t outSize, const u16* text, size_t size, bool pageBreaks, bool kana);
    // Copies the text with this label into `out` as copyText does (0x710028a464); the last
    // argument is not read.
    // FAKE: noescape: the function doesn't keep the pointer, which clang can't see from here.
    size_t copyLabelText(__attribute__((noescape)) u16* out, size_t outSize, const char* label, bool pageBreaks, bool kana, bool unused);
    // Copies the text of `size` bytes into `out` (`outSize` bytes) with its tags, then lower-
    // or upper-cases its letters ('IJ' as a pair in Dutch) (0x7100289e6c, 0x7100289c6c).
    s32 copyCaseText(u16* out, s32 outSize, const u16* text, size_t size, bool lower, bool upper);
    s32 copyLabelCaseText(u16* out, s32 outSize, const char* label, bool lower, bool upper);
    // The number of characters of the text with this label: line feeds and tags not counted, a
    // ruby tag counted as its base text (0x710028a658).
    s32 getCharNum(const char* label);
    // The "holder" attribute of the text with this label, or null (0x710028acc8).
    const char* getHolder(const char* label);
    // Whether the top of `chr` is above the tail's border on screen
    // (UI_PARAM_TOGE_CHECK_BORDER_Y, in pixels of a 1080-line screen) (0x710028b014).
    bool isTogeOverLimit(const wld::chr::ChrHandle& chr);
    // The place of the text with this label in the message sort table (0x710028ae5c).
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
    // The UI style of the text with this label, or the first style when it has none
    // (0x710028b104).
    const UIStyleData* getStyleData(const char* label);
    // The base colour of the style of the text with this label, or white (0x7100289b58).
    nn::util::Color4u8 getTextColor(const char* label);
    // The size in bytes of the text with this label (0x71002899fc).
    s32 getTextSize(const char* label);
    // Loads the messages of the map's slot file (0x7100289788).
    void loadMapSlot(const char* fileName);
    // Opens the message file with this name in `slot` (0x7100288c90).
    void loadFile(const char* name, s32 slot);
    // The voice attribute of the message text with this label, or null (0x710028a88c).
    const char* getVoice(const char* label);

    // Updates the open windows, orders the depth of those that leave it to the manager by
    // their targets' distance from the camera, and deletes the stopped ones (0x7100289164).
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
    u8 pad_50[0x52 - 0x50];
    // Debug: no balloons in cut scenes.
    bool m_DebugHideDemoBalloon;
    u8 pad_53[0x54 - 0x53];
    // A centred text is moved by the height of its tallest characters (calcTextPos).
    bool m_CenterByLineHeight;
    u8 pad_55[0x84 - 0x55];
    f32 m_RubyOffsetY;    // 0x84
    f32 m_RubyScale;      // 0x88
    f32 m_RubySpacing;    // 0x8c
    bool m_RubyStretch;   // 0x90
    u8 pad_91[0x9c - 0x91];
    f32 m_SizeOffsetY;    // 0x9c
    f32 m_FontOffsetY;    // 0xa0
    s32 m_KeyLockFrames;  // 0xa4
    // The frames a window waits after the key moved its text on.
    s32 m_KeyDelayFrame;  // 0xa8
    s32 m_DefaultPrintWait;  // 0xac
    f32 m_DefaultStep;       // 0xb0
    u8 pad_b4[0xc4 - 0xb4];
    s32 m_CharSpace;         // 0xc4
    // The frames an item's get notice waits before its key star shows, and with quick.
    s32 m_NotificationWait;       // 0xc8
    s32 m_NotificationQuickWait;  // 0xcc
    // The frames a lecture message waits.
    s32 m_LectureWait;
    u8 pad_d4[0xe0 - 0xd4];
    // How far the target may be from the window's middle before an automatic fixed tail turns.
    s32 m_TogeAutoMargin;
    u8 pad_e4[4];
    f32 m_MonosiriBalloonOffsetX;  // 0xe8
    f32 m_MonosiriBalloonOffsetZ;  // 0xec
    // The frames the text scrolls for when a page is added (Message::addText).
    s32 m_AddScrollFrames;
    // The speed the art gallery's zoomed picture pans with the stick.
    f32 m_ArtViewPanSpeed;  // 0xf4
};
static_assert(sizeof(Manager) == 0xf8, "Manager layout");
static_assert(offsetof(Manager, m_DefaultPrintWait) == 0xac, "Manager layout");
static_assert(offsetof(Manager, m_ArtViewPanSpeed) == 0xf4, "Manager layout");

extern Manager* g_Manager;

// The flags of a message label, kept as game flags named "GF_MSG_" + label: read (0x710029a994,
// 0x710029b9b8, 0x710029bac8) and skipped (0x710029b820).
void SetReadFlag(const char* label);
// Whether the text with this label may be skipped: its read flag was set since the last
// ClearSkipFlag (0x710029a848; the switch keeps the hashes of the flag names).
bool GetSkipFlag(const char* label);
bool GetReadFlag(const char* label);
void ClearReadFlag(const char* label);
void ClearSkipFlag(const char* label);

// The label without what follows a '#' (0x710029b670).
std::string BaseLabel(const char* label);

// Where a window for the message with this label opens when it points at `target`, and its size
// (0x710029ec98).
void CalcWindow(math::Vec2& pos, math::Vec2& size, math::Vec3 target, const char* label);

// The character after the one at `text`, skipping a tag (0x71002a4ad4).
const u16* NextChar(const u16* text);

// The number of pages of the message with this label (0x710029a5a0).
s32 GetPageNum(const char* label);

// Whether character `count` of the text with this label (line feeds not counted) is white space
// (0x71002a4bfc).
bool IsSpace(const char* label, s32 count);

}  // namespace msg
