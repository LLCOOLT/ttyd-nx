#pragma once

// The message system (msg::Manager, 0x7102525048 holds it). Only the members the natives read
// are mapped.

#include <vector>

#include "msg/message.h"
#include "msg/message_file.h"
#include "nn/util/util_IntrusiveList.h"
#include "types.h"

namespace msg {

typedef nn::util::IntrusiveList<Message, nn::util::IntrusiveListBaseNodeTraits<Message> > MessageList;

class Manager {
public:
    // A loaded message file; the files of the map's slot (slot not 0) are replaced by loadMapSlot.
    struct FileEntry {
        MessageFile* file;
        s32 slot;
    };

    // The text with this label in the first ready file that has it, or a space.
    const u16* getText(const char* label) const {
        for (const FileEntry& entry : m_Files) {
            MessageFile* file = entry.file;
            if (file->isFlag(fs::File::FLAG_READY)) {
                const u16* text = static_cast<const u16*>(LMS_GetTextByLabel(file->m_Binary, label));
                if (text != nullptr) {
                    return text;
                }
            }
        }
        return reinterpret_cast<const u16*>(u" ");
    }
    // The size in bytes of the text with this label (0x71002899fc).
    s32 getTextSize(const char* label);
    // Loads the messages of the map's slot file (0x7100289788).
    void loadMapSlot(const char* fileName);
    // The voice attribute of the message text with this label, or null (0x710028a88c).
    const char* getVoice(const char* label);

    u8 pad_0[0x10];
    std::vector<FileEntry> m_Files;
    u8 pad_28[0x40 - 0x28];
    MessageList m_Messages;  // the open windows
    u8 pad_50[0x52 - 0x50];
    // Debug: no balloons in cut scenes.
    bool m_DebugHideDemoBalloon;
    u8 pad_53[0xd0 - 0x53];
    // The frames a lecture message waits.
    s32 m_LectureWait;
};

extern Manager* g_Manager;

// The flags of a message label, kept as game flags named "GF_MSG_" + label: read (0x710029a994,
// 0x710029b9b8, 0x710029bac8) and skipped (0x710029b820).
void SetReadFlag(const char* label);
bool GetReadFlag(const char* label);
void ClearReadFlag(const char* label);
void ClearSkipFlag(const char* label);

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
