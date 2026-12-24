#include "snd/target/file.h"

#include <string.h>

namespace snd {
namespace target {

/** A file called `name` that has not been read. */
File::File(Manager* owner, const char* name, s32 type)
    : m_Node(), m_Owner(owner), m_Name(), m_Data(nullptr), m_Type(type) {
    strcpy(m_Name, name);
}

/** Has nothing to free. */
File::~File() {}

/** An ELF file called `name` that has not been read. */
ElfFile::ElfFile(Manager* owner, const char* name, s32 type) : File(owner, name, type) {}

/**
 * A file of the library itself has nothing to read: it is always loaded and empty. The game's
 * files (snd::TargetFile) do the work.
 */
void File::Update() {}
void File::Release() {}
void File::Load() {}
void File::LoadNow() {}
bool File::IsLoaded() {
    return true;
}
void* File::GetData() {
    return nullptr;
}
u32 File::GetSize() {
    return 0;
}

void ElfFile::Load() {}
void ElfFile::LoadNow() {}
bool ElfFile::IsLoaded() {
    return true;
}
void* ElfFile::GetData() {
    return nullptr;
}
u32 ElfFile::GetSize() {
    return 0;
}
/** The library's own module has no symbols either; snd::TargetElfFile looks them up. */
void* ElfFile::FindSymbol(const char* name) {
    return nullptr;
}
void* ElfFile::FindFunction(const char* name) {
    return nullptr;
}

}  // namespace target
}  // namespace snd
