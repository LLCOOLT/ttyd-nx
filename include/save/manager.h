#pragma once

// save::Manager (RTTI name, from the std::bind of its members in start-up): the save system. It
// keeps the paths of the file being worked on and a storage that reads and writes the files of
// the "save" mount on a thread of its own; save::data::Pouch and save::data::Config post their
// file work to it. Member and field names are invented (NAME_PROVENANCE.md).

#include <stddef.h>
#include <string.h>

#include <functional>

#include "nn/account/account_Types.h"
#include "nn/diag/diag_Abort.h"
#include "nn/fs/fs_File.h"
#include "nn/fs/fs_Mount.h"
#include "nn/fs/fs_SaveData.h"
#include "nn/nn_Result.h"
#include "nn/os/os_Cache.h"
#include "types.h"

namespace save {

namespace data {
class Config;
class Pouch;
}

// The name the save data is mounted under ("save"; 0x7100eef1d8 holds it).
extern const char* g_MountName;

// The paths the save thread works on. Written with the data cache flushed, since the thread
// reads them.
struct Paths {
    static const size_t PATH_SIZE = 0x100;

    // Sets the path of the file to work on: `path`, or the base path when it is null.
    void setPath(const char* path) {
        char* dst = strncpy(m_Path, path != nullptr ? path : m_BasePath, PATH_SIZE);
        dst[PATH_SIZE - 1] = '\0';
        nn::os::FlushDataCache(dst, PATH_SIZE);
    }

    // Sets the path of the file a copy reads ("" when `path` is null).
    void setCopyPath(const char* path) {
        char* dst = strncpy(m_CopyPath, path != nullptr ? path : "", PATH_SIZE);
        m_CopyPath[PATH_SIZE - 1] = '\0';
        nn::os::FlushDataCache(dst, PATH_SIZE);
    }

    char m_Path[PATH_SIZE];      // 0x000: the file being worked on
    char m_BasePath[PATH_SIZE];  // 0x100: the save file's path, slot suffix and all
    char m_CopyPath[PATH_SIZE];  // 0x200: the file a copy reads
};

// The task slots of the save thread (what Storage::post fills): three tasks, each with a flag
// that is set while the slot is free.
struct StorageTasks {
    struct Slot {
        std::function<void()> m_Task;
        bool m_Free;  // 0x30
        u8 pad_31[0x40 - 0x31];
    };

    // Whether the save thread has nothing left to do.
    bool isIdle() const { return m_Slots[0].m_Free && m_Slots[1].m_Free && m_Slots[2].m_Free; }

    u8 pad_0[0x230];
    Slot m_Slots[3];  // 0x230
};

// The files of the save mount (its code is the run of functions at 0x710093b514).
class Storage {
public:
    // Runs `task` on the save thread (0x710093b5ac); `untracked` leaves it out of m_Current.
    void post(const std::function<void()>& task, bool untracked);
    // Mounts the save data and opens `path` with nn::fs::OpenMode `mode`, creating the file and
    // its directories when it is opened for writing (0x710093b764).
    void open(const char* path, int mode);
    // Reads and decrypts the open file into `buffer` (`size` bytes); `readSize` is what the
    // decryption gave, 0 when the file was damaged (0x710093b8b4).
    nn::Result read(void* buffer, size_t size, size_t* readSize);
    // Encrypts `size` bytes of `buffer` into the open file (0x710093bb5c).
    void write(const void* buffer, size_t size);
    // Deletes the file `path` (0x710093bdf4).
    nn::Result remove(const char* path);

    void mount() {
        NN_ABORT_UNLESS_RESULT_SUCCESS(m_Result = nn::fs::MountSaveData(g_MountName, m_User));
        m_MountName = g_MountName;
        m_MountNameLength = strlen(g_MountName);
        m_Commit = true;
        m_Unmount = true;
        m_Result = nn::Result();
    }

    // Closes the open file, commits what was written and unmounts.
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

    u8 pad_0[0x18];
    nn::account::Uid m_User;  // 0x18
    StorageTasks* m_Tasks;  // 0x28
    u8 pad_30[0x38 - 0x30];
    nn::Result m_Result;         // 0x38
    u8 pad_3c[0x40 - 0x3c];
    nn::fs::FileHandle m_File;   // 0x40
    u8 pad_48[0x50 - 0x48];
    const char* m_MountName;     // 0x50
    size_t m_MountNameLength;    // 0x58
    bool m_Commit;               // 0x60
    bool m_Unmount;              // 0x61
};

class Manager {
public:
    Paths* m_Paths;      // 0x00
    Storage* m_Storage;  // 0x08
    data::Pouch* m_Pouch;  // 0x10
    data::Config* m_Config;  // 0x18
};

// The save system (0x7102525008). Defined in a unit not decompiled yet.
extern Manager* g_Manager;

}  // namespace save
