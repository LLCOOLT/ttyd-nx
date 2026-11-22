// msg::ProjectFile and msg::MessageFile: the message files of the file system.

#include "msg/message_file.h"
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
