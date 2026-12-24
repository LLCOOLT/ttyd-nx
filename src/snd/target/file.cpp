#include "snd/target/file.h"

#include <string.h>

namespace snd {
namespace target {

File::File(Manager* owner, const char* name, s32 type)
    : m_Node(), m_Owner(owner), m_Name(), m_Data(nullptr), m_Type(type) {
    strcpy(m_Name, name);
}

File::~File() {}

ElfFile::ElfFile(Manager* owner, const char* name, s32 type) : File(owner, name, type) {}

/** The defaults: nothing to load, the data always there and empty. */
void File::Update() {}
void File::Release() {}
void File::Load() {}
void File::LoadNow() {}
bool File::IsLoaded() { return true; }
void* File::GetData() { return nullptr; }
u32 File::GetSize() { return 0; }

void ElfFile::Load() {}
void ElfFile::LoadNow() {}
bool ElfFile::IsLoaded() { return true; }
void* ElfFile::GetData() { return nullptr; }
u32 ElfFile::GetSize() { return 0; }
/** The address of the symbol and of the function `name` in the loaded module (slots 10, 11). */
void* ElfFile::FindSymbol(const char* name) { return nullptr; }
void* ElfFile::FindFunction(const char* name) { return nullptr; }

}  // namespace target
}  // namespace snd
