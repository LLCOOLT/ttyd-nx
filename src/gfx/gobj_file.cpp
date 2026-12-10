// gfx::GobjFile: the gobj data of a model archive. A unit of its own in main (0x7100925e74, ended by
// its own basic_string throw stub before gfx::GobjManager).

#include <cstddef>
#include <map>
#include <string>

#include "fs/elf_file.h"
#include "fs/gfx_file.h"
#include "fs/manager.h"
#include "gfx/manager.h"

namespace gfx {

// 0x7100925e74
GobjFile::GobjFile(fs::ResFile::BlockTable* blocks) : m_Data(nullptr) {
    fs::ResFile* file = blocks->m_File;
    std::map<std::string, void*> modules = file->m_EmbeddedFiles;
    if (modules.empty()) {
        return;
    }
    std::string key(file->getName());
    key = key.substr(key.rfind('/') + 1);
    key = key.substr(0, key.rfind('.') + 1) + "grs";
    std::map<std::string, void*>::iterator it = modules.find(key);
    if (it != modules.end()) {
        m_Data = static_cast<const s32*>(static_cast<fs::Elf*>(it->second)->getSymbol("wld::fld::data::data"));
    }
}

static_assert(sizeof(GobjFile::PointV2) == 0x40, "");
static_assert(sizeof(GobjFile::Point) == 0x50, "");
static_assert(sizeof(GobjFile::GroupShape) == 0x20, "");
static_assert(sizeof(GobjFile::Group) == 0x18, "");
static_assert(offsetof(GobjFile::Header, m_GroupCount) == 0x30, "");
static_assert(offsetof(GobjFile::Header, m_Groups) == 0x38, "");

}  // namespace gfx
