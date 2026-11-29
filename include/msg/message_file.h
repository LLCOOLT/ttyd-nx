#pragma once

// The message files as fs::File subclasses (RTTI msg::ProjectFile and msg::MessageFile): once
// the data is loaded, _setupTask hands it to LibMessageStudio, and the destructor closes it.

#include <string>

#include "fs/file.h"
#include "msg/lms.h"
#include "types.h"

namespace msg {

// The project file, contents:/msg/<language>/msg.msbp.
class ProjectFile : public fs::File {
public:
    // FIXME: inlined into fs::Manager::open<ProjectFile>; what it sets beyond fs::File is not traced.
    ProjectFile(fs::Manager* manager, const char* name, nn::MemoryResource* memory) : fs::File(manager, name, memory) {}
    ~ProjectFile() override;      // 0x710028b278
    void _setupTask() override;   // 0x710028b350
    bool _needsSetup() override;  // 0x710028b394

    LMS_ProjectBinary* m_Binary;
};

// One message file, contents:/msg/<language>/<name>.msbt.
class MessageFile : public fs::File {
public:
    // FIXME: inlined into fs::Manager::open<MessageFile>; what it sets beyond fs::File is not traced.
    MessageFile(fs::Manager* manager, const char* name, nn::MemoryResource* memory) : fs::File(manager, name, memory) {}
    ~MessageFile() override;      // 0x7100294704
    void _setupTask() override;   // 0x710029483c
    bool _needsSetup() override;  // 0x7100294880

    LMS_MessageBinary* m_Binary;
    std::string m_Name;
};

}  // namespace msg
