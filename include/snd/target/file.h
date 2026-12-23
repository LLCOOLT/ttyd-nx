#pragma once

// snd::target::File and ElfFile: a file the back end reads and an ELF module file (class names
// from RTTI; vtables 0x7100e97c70 and 0x7100e97cd0); snd::IProxy makes them, and the game's
// snd::TargetFile and snd::TargetElfFile implement them on its file system. A file is a
// HandlePtr, so the file manager hands out handles to it, and it sits in the file manager's list
// (m_Node). The base versions do nothing; the slot names come from what TargetFile's versions do.

#include "snd/fnd/list.h"
#include "snd/fnd/runtime_type_info.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class Manager;

namespace target {

class File : public HandlePtr {
public:
    // (0x710006ea50)
    File(Manager* owner, const char* name, s32 type);
    // (0x710006eae4, 0x710006eaf8)
    ~File() override;

    SND_RUNTIME_TYPEINFO_ROOT()

    // Slots 3-9: per-frame work, releasing the data, loading in the background (5,
    // fs::Manager::open in TargetFile) and at once (6, fs::Manager::openNow), whether the data is
    // in (7), and its address and size in bytes. FIXME: slots 3 and 4
    // were also read as Initialize/Finalize and Open/Close, slot 6 as LoadToDataHeap, slot 8 as
    // GetBuffer.
    virtual void Update();
    virtual void Release();
    virtual void Load();
    virtual void LoadNow();
    virtual bool IsLoaded();
    virtual void* GetData();
    virtual u32 GetSize();

    // Its place in the file manager's list (FileManager::m_Files).
    fnd::ListNode<File> m_Node;  // 0x10
    Manager* m_Owner;   // 0x20
    char m_Name[0x78];  // 0x28
    void* m_Data;       // 0xa0
    s32 m_Type;         // 0xa8
};
static_assert(sizeof(File) == 0xb0, "File layout");
static_assert(offsetof(File, m_Node) == 0x10, "File layout");
static_assert(offsetof(File, m_Type) == 0xa8, "File layout");

class ElfFile : public File {
public:
    // (0x710006eb2c)
    ElfFile(Manager* owner, const char* name, s32 type);
    // (0x710006ebd4)
    ~ElfFile() override {}

    SND_RUNTIME_TYPEINFO(File)

    void Load() override;
    void LoadNow() override;
    bool IsLoaded() override;
    void* GetData() override;
    u32 GetSize() override;
    // The address of the symbol and of the function `name` in the loaded module (slots 10, 11).
    virtual void* FindSymbol(const char* name);
    virtual void* FindFunction(const char* name);
};

}  // namespace target
}  // namespace snd
