// msg::ProjectFile and msg::MessageFile: the message files of the file system.

#include "msg/message_file.h"

#include <algorithm>
#include <vector>

#include "msg/manager.h"
#include "wld/manager.h"
#include "wld/res/res.h"

// The file's destructors reach the hooks directly: they belong to this unit.
extern "C" {
LMS_MallocFunc LMSi_MallocFunc;
LMS_FreeFunc LMSi_FreeFunc;
}

namespace msg {

ProjectFile::~ProjectFile() { LMS_CloseProject(m_Binary); }

void ProjectFile::_setupTask() {
    m_Binary = LMS_InitProject(getData());
    onFlag(FLAG_READY);
}

bool ProjectFile::_needsSetup() { return true; }

namespace {

// The depth of the first window of each group; each further one lies 1 deeper.
const f32 DEPTH_TARGET = -100.0f;
const f32 DEPTH_NO_TARGET = -50.0f;
const f32 DEPTH_PRIORITY = -10.0f;

}  // namespace

void Manager::update() {
    for (Message& message : m_Messages) {
        message.update();
    }

    std::vector<Message*> list;
    list.reserve(getMessageNum());

    // The windows with a target, nearest first.
    for (Message& message : m_Messages) {
        if (message.isAutoDepth() && !message.m_Priority && message.hasTarget()) {
            list.push_back(&message);
        }
    }
    std::sort(list.begin(), list.end(),
              [](Message* const& a, Message* const& b) { return a->getTargetDistance() < b->getTargetDistance(); });
    f32 depth = DEPTH_TARGET;
    for (Message* message : list) {
        message->m_Pos.set_z(depth);
        depth -= 1.0f;
    }
    list.clear();

    // The windows without one.
    for (Message& message : m_Messages) {
        if (message.isAutoDepth() && !message.m_Priority && !message.hasTarget()) {
            list.push_back(&message);
        }
    }
    std::sort(list.begin(), list.end(),
              [](Message* const& a, Message* const& b) { return a->getTargetDistance() < b->getTargetDistance(); });
    depth = DEPTH_NO_TARGET;
    for (Message* message : list) {
        message->m_Pos.set_z(depth);
        depth -= 1.0f;
    }
    list.clear();

    // The priority windows, in front of the others.
    for (Message& message : m_Messages) {
        if (message.isAutoDepth() && message.m_Priority) {
            list.push_back(&message);
        }
    }
    std::sort(list.begin(), list.end(),
              [](Message* const& a, Message* const& b) { return a->getTargetDistance() < b->getTargetDistance(); });
    depth = DEPTH_PRIORITY;
    for (Message* message : list) {
        message->m_Pos.set_z(depth);
        depth -= 1.0f;
    }

    // A stopped window is deleted once its layout file is loaded.
    for (MessageList::iterator it = m_Messages.begin(); it != m_Messages.end();) {
        Message& message = *it;
        ++it;
        if (message.m_Stopped &&
            (message.m_LayoutFile == nullptr || message.m_LayoutFile->isFlag(fs::File::FLAG_READY))) {
            if (message.IsLinked()) {
                message.m_Manager->m_Messages.erase(message);
            }
            delete &message;
        }
    }
}

// Defined after update: its lambdas are numbered in file order, and the names of update's
// sort instantiations hold their numbers.
void Manager::deleteMessages() {
    while (!m_Messages.empty()) {
        Message& message = m_Messages.back();
        if (message.IsLinked()) {
            m_Messages.erase(message);
        }
        delete &message;
    }
}

void Manager::releaseMapSlot() {
    for (;;) {
        std::vector<FileEntry>::iterator it =
            std::find_if(m_Files.begin(), m_Files.end(), [](const FileEntry& entry) { return entry.second != 0; });
        if (it == m_Files.end()) {
            break;
        }
        it->first->m_Manager->release(it->first);
        m_Files.erase(it);
    }
}

nn::util::Color4u8 Manager::getTextColor(const char* label) {
    u32 style = getStyleIndex(label);
    LMS_ProjectBinary* project = m_Project->m_Binary;
    nn::util::Color4u8 color;
    s32 index = LMS_GetStyleBaseColorIndex(project, style);
    if (index >= 0) {
        // FAKE: the LMS colour goes straight into the result (docs/FAKES.md).
        LMS_GetColor(project, index, reinterpret_cast<LMS_Color*>(&color));
    } else {
        color = nn::util::Color4u8::ConstantWhite;
    }
    return color;
}

// Style `index` of the UI data, or null.
static inline const UIStyleData* FindStyleData(s32 index) {
    wld::res::ResElf* elf = g_Wld->m_UiData.getAs<wld::res::ResElf>();
    if (elf->m_File != nullptr) {
        const UIStyleData* data = static_cast<const UIStyleData*>(elf->getSymbol("wld::fld::data::s_UIStyleData"));
        if (data != nullptr) {
            s32 count = 0;
            for (const UIStyleData* style = data; style->name != nullptr; style++) {
                count++;
            }
            if (index < count) {
                return &data[index];
            }
        }
    }
    return nullptr;
}

const UIStyleData* Manager::getStyleData(const char* label) {
    const UIStyleData* data = FindStyleData(getStyleIndex(label));
    if (data == nullptr) {
        data = FindStyleData(0);
    }
    return data;
}

MessageFile::~MessageFile() { LMS_CloseMessage(m_Binary); }

void MessageFile::_setupTask() {
    m_Binary = LMS_InitMessage(getData());
    onFlag(FLAG_READY);
}

bool MessageFile::_needsSetup() { return true; }

}  // namespace msg
