#include "snd/target/file.h"

#include <string.h>

namespace snd {
namespace target {

// 0x710006ea50
File::File(Manager* owner, const char* name, s32 type) : m_Owner(owner), m_Data(nullptr), m_Type(type) {
    m_Node.prev = nullptr;
    m_Node.next = nullptr;
    memset(m_Name, 0, sizeof(m_Name));
    strcpy(m_Name, name);
}

// 0x710006eae4 (the deleting destructor is 0x710006eaf8)
File::~File() {}

// 0x710006eb2c
ElfFile::ElfFile(Manager* owner, const char* name, s32 type) : File(owner, name, type) {}

// The deleting destructor of ElfFile (0x710006ebd4) comes from its inline destructor.

// The defaults: nothing to load, the data always there and empty.
// 0x710006ec08
void File::Update() {}
// 0x710006ec0c
void File::Release() {}
// 0x710006ec10
void File::Load() {}
// 0x710006ec14
void File::LoadNow() {}
// 0x710006ec18
bool File::IsLoaded() { return true; }
// 0x710006ec20
void* File::GetData() { return nullptr; }
// 0x710006ec28
size_t File::GetSize() { return 0; }

// 0x710006ec30
void ElfFile::Load() {}
// 0x710006ec34
void ElfFile::LoadNow() {}
// 0x710006ec38
bool ElfFile::IsLoaded() { return true; }
// 0x710006ec40
void* ElfFile::GetData() { return nullptr; }
// 0x710006ec48
size_t ElfFile::GetSize() { return 0; }
// 0x710006ec50
void* ElfFile::FindSymbol(const char* name) { return nullptr; }
// 0x710006ec58
void* ElfFile::FindFunction(const char* name) { return nullptr; }

}  // namespace target
}  // namespace snd
