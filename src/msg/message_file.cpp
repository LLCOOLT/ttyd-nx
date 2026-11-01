// msg::ProjectFile and msg::MessageFile: the message files of the file system.

#include "msg/message_file.h"

namespace msg {

ProjectFile::~ProjectFile() { LMS_CloseProject(m_Binary); }

void ProjectFile::_setupTask() {
    m_Binary = LMS_InitProject(getData());
    onFlag(FLAG_READY);
}

bool ProjectFile::_needsSetup() { return true; }

MessageFile::~MessageFile() { LMS_CloseMessage(m_Binary); }

void MessageFile::_setupTask() {
    m_Binary = LMS_InitMessage(getData());
    onFlag(FLAG_READY);
}

bool MessageFile::_needsSetup() { return true; }

}  // namespace msg
