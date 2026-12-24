#pragma once

// save::Manager (RTTI name, from the std::bind of its members in start-up): the save system. It
// keeps the paths of the file being worked on and a storage that reads and writes the files of
// the "save" mount on a thread of its own; save::data::Pouch and save::data::Config post their
// file work to it. Member and field names are invented (docs/NAME_PROVENANCE.md).

#include <stddef.h>
#include <string.h>

#include <functional>

#include "nn/account/account_Api.h"
#include "nn/account/account_Types.h"
#include "nn/diag/diag_Abort.h"
#include "nn/fs/fs_File.h"
#include "nn/fs/fs_Mount.h"
#include "nn/fs/fs_SaveData.h"
#include "nn/nn_Result.h"
#include "nn/os/os_Cache.h"
#include "nn/os/os_MessageQueue.h"
#include "nn/os/os_Thread.h"
#include "types.h"

namespace save {

namespace data {
class Config;
class Pouch;
}  // namespace data

// The name the save data is mounted under ("save").
extern const char* g_MountName;

/**
 * The paths the save thread works on. Written with the data cache flushed, since the thread
 * reads them.
 */
struct Paths {
    static const size_t PATH_SIZE = 0x100;

    /** Sets the path of the file to work on: `path`, or the base path when it is null. */
    void setPath(const char* path) {
        char* dst = strncpy(m_Path, path != nullptr ? path : m_BasePath, PATH_SIZE);
        dst[PATH_SIZE - 1] = '\0';
        nn::os::FlushDataCache(dst, PATH_SIZE);
    }

    /** Sets the path of the file a copy reads ("" when `path` is null). */
    void setCopyPath(const char* path) {
        char* dst = strncpy(m_CopyPath, path != nullptr ? path : "", PATH_SIZE);
        m_CopyPath[PATH_SIZE - 1] = '\0';
        nn::os::FlushDataCache(dst, PATH_SIZE);
    }

    char m_Path[PATH_SIZE];      // 0x000: the file being worked on
    char m_BasePath[PATH_SIZE];  // 0x100: the save file's path, slot suffix and all
    char m_CopyPath[PATH_SIZE];  // 0x200: the file a copy reads
};
static_assert(sizeof(Paths) == 0x300, "Paths layout");
static_assert(offsetof(Paths, m_CopyPath) == 0x200, "Paths layout");

/**
 * The save thread and its three task slots, which Storage::post fills; a slot's flag is set while it is free.
 */
struct StorageTasks {
    struct Slot {
        std::function<void()> m_Task;
        bool m_Free;  // 0x30
        u8 pad_31[0x40 - 0x31];
    };

    static const s32 SLOT_COUNT = 3;
    static const size_t STACK_SIZE = 0x10000;

    /** Starts the save thread ("SAVE_Task") with every slot free. */
    StorageTasks();
    /** The save thread: runs each slot it is sent and frees it, until it is sent null. */
    static void ThreadFunc(void* arg);

    /** Whether the save thread has nothing left to do. */
    bool isIdle() const { return m_Slots[0].m_Free && m_Slots[1].m_Free && m_Slots[2].m_Free; }

    nn::os::ThreadType m_Thread;         // 0x000
    u8* m_Stack;                         // 0x1c0
    nn::os::MessageQueueType m_Queue;    // 0x1c8: the slots to run
    uintptr_t m_QueueBuffer[SLOT_COUNT];  // 0x210
    u8 pad_228[0x230 - 0x228];
    Slot m_Slots[SLOT_COUNT];  // 0x230
};
static_assert(sizeof(StorageTasks) == 0x2f0, "StorageTasks layout");
static_assert(offsetof(StorageTasks, m_Slots) == 0x230, "StorageTasks layout");
static_assert(sizeof(StorageTasks::Slot) == 0x40, "StorageTasks::Slot layout");
static_assert(offsetof(StorageTasks::Slot, m_Free) == 0x30, "StorageTasks::Slot layout");

/** Reads and writes the encrypted files of the save data ("save:/"), which is mounted only while a file is open. */
class Storage {
public:
    /** Opens the preselected user and starts the save thread. */
    Storage();

    /**
     * Runs `task` on the save thread in a free slot, which it returns (null when none is free);
     * `untracked` leaves it out of m_Current.
     */
    StorageTasks::Slot* post(const std::function<void()>& task, bool untracked);
    /**
     * Mounts the save data and opens `path` with nn::fs::OpenMode `mode`, creating the file and its
     * directories when it is opened for writing. Returns the result, which stays in m_Result.
     */
    nn::Result open(const char* path, int mode);
    /**
     * Reads and decrypts the open file into `buffer` (`size` bytes); `readSize` is what the
     * decryption gave, 0 when the file was damaged.
     */
    nn::Result read(void* buffer, size_t size, size_t* readSize);
    /** Encrypts `size` bytes of `buffer` into the open file. */
    nn::Result write(const void* buffer, size_t size);
    /** Deletes the file `path`. */
    nn::Result remove(const char* path);

    /** Mounts the user's save data; close or remove unmounts it. */
    void mount() {
        NN_ABORT_UNLESS_RESULT_SUCCESS(m_Result = nn::fs::MountSaveData(g_MountName, m_User));
        m_MountName = g_MountName;
        m_MountNameLength = strlen(g_MountName);
        m_Commit = true;
        m_Unmount = true;
        m_Result = nn::Result();
    }

    /** Closes the open file, commits what was written and unmounts. */
    void close() {
        if (m_Result.IsSuccess()) {
            nn::fs::CloseFile(m_File);
            if (m_Result.IsSuccess() && m_MountName == g_MountName && m_Commit) {
                m_Result = nn::fs::Commit(m_MountName);
            }
        }
        if (m_Unmount && m_MountName != nullptr) {
            nn::fs::Unmount(m_MountName);
        }
        m_Commit = false;
        m_Unmount = false;
        m_MountName = nullptr;
        m_MountNameLength = 0;
    }

    nn::account::UserHandle m_UserHandle;  // 0x00
    nn::account::Uid m_User;  // 0x18
    StorageTasks* m_Tasks;  // 0x28
    StorageTasks::Slot* m_Current;  // 0x30: the last slot posted (tracked)
    nn::Result m_Result;         // 0x38
    u8 pad_3c[0x40 - 0x3c];
    nn::fs::FileHandle m_File;   // 0x40
    u64 m_FileTail;              // 0x48: cleared with the file handle, never used
    const char* m_MountName;     // 0x50
    size_t m_MountNameLength;    // 0x58
    bool m_Commit;               // 0x60
    bool m_Unmount;              // 0x61
};
static_assert(sizeof(Storage) == 0x68, "Storage layout");
static_assert(offsetof(Storage, m_File) == 0x40, "Storage layout");
static_assert(offsetof(Storage, m_Unmount) == 0x61, "Storage layout");

class Manager {
public:
    /** Sets every path to "save:/data00_0.bin" and makes the storage, the pouch and the settings. */
    Manager();
    /** The manager's frame task; it does nothing. */
    void main();

    Paths* m_Paths;      // 0x00
    Storage* m_Storage;  // 0x08
    data::Pouch* m_Pouch;  // 0x10
    data::Config* m_Config;  // 0x18
};
static_assert(sizeof(Manager) == 0x20, "Manager layout");
static_assert(offsetof(Manager, m_Config) == 0x18, "Manager layout");

// The save system.
extern Manager* g_Manager;

}  // namespace save
