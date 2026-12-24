#pragma once

// snd::target::File and ElfFile: a file the back end reads and an ELF module file (class names
// from RTTI); snd::IProxy makes them, and the game's
// snd::TargetFile and snd::TargetElfFile implement them on its file system. A file is a
// HandlePtr, so the file manager hands out handles to it, and it sits in the file manager's list
// (m_Node). The base versions do nothing; the function names come from what TargetFile's versions do.

#include "snd/fnd/list.h"
#include "snd/fnd/runtime_type_info.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class Manager;

namespace target {

class File : public HandlePtr {
public:
    File(Manager* owner, const char* name, s32 type);
    ~File() override;

    SND_RUNTIME_TYPEINFO_ROOT()

    /** The work of a frame. */
    virtual void Update();
    /** Frees the data. */
    virtual void Release();
    /** Starts to load the data in the background. */
    virtual void Load();
    /** Loads the data and waits for it. */
    virtual void LoadNow();
    /** Whether the data is there. */
    virtual bool IsLoaded();
    /** The address of the data. */
    virtual void* GetData();
    /** The size of the data in bytes. */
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
    ElfFile(Manager* owner, const char* name, s32 type);
    ~ElfFile() override {}

    SND_RUNTIME_TYPEINFO(File)

    void Load() override;
    void LoadNow() override;
    bool IsLoaded() override;
    void* GetData() override;
    u32 GetSize() override;
    /** The address of the symbol `name` in the loaded module. */
    virtual void* FindSymbol(const char* name);
    /** Calls the function `name` of the loaded module, or null. */
    virtual void* FindFunction(const char* name);
};

}  // namespace target
}  // namespace snd
