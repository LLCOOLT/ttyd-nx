// save::Storage and save::Manager: reading and writing the encrypted files of the save data on a thread of their own.

#include <string.h>

#include <stddef.h>

#include <new>

#include "mem/manager.h"
#include "nn/crypto/crypto_Aes256Gcm.h"
#include "save/data/config.h"
#include "save/data/pouch.h"
#include "save/manager.h"

namespace save {

const char* g_MountName = "save";

/**
 * Mounts the save data and opens `path` with nn::fs::OpenMode `mode`, creating the file and its
 * directories when it is opened for writing. Returns the result, which stays in m_Result.
 */
nn::Result Storage::open(const char* path, int mode) {
    mount();
    if (mode & nn::fs::OpenMode_Write) {
        {
            // Create every directory on the way to the file ("save:/" is the mount's root).
            char dir[Paths::PATH_SIZE];
            strcpy(dir, path);
            size_t i = m_MountNameLength + 2;
            size_t length = strlen(path);
            nn::Result result = nn::Result();
            for (; i < length; i++) {
                if (dir[i] == '/') {
                    dir[i] = '\0';
                    result = nn::fs::CreateDirectory(dir);
                    dir[i] = '/';
                    if (nn::fs::IsResultPathAlreadyExists(result)) {
                        result = nn::Result();
                    }
                    m_Result = result;
                }
            }
            if (result.IsFailure()) {
                return m_Result;
            }
        }
        nn::fs::DirectoryEntryType type;
        m_Result = nn::fs::GetEntryType(&type, path);
        if (nn::fs::IsResultPathNotFound(m_Result)) {
            m_Result = nn::fs::CreateFile(path, 0);
        }
        if (m_Result.IsFailure()) {
            return m_Result;
        }
    }
    return m_Result = nn::fs::OpenFile(&m_File, path, mode);
}
namespace {

// The key of the save files' AES-256-GCM encryption.
const char SAVE_KEY[] = "D.&|Sa*~tY!5t.bz.mXK82tKXWm#.uX-";

// A save file: a random IV, then the tag, then the encrypted data.
const size_t IV_SIZE = 0x20;
const size_t MAC_OFFSET = 0x20;
const size_t MAC_SIZE = 0x10;
const size_t HEADER_SIZE = 0x30;

}  // namespace

/** Opens the preselected user and starts the thread that reads and writes; nothing is mounted yet. */
Storage::Storage() : m_UserHandle(), m_User(), m_Tasks(new StorageTasks()), m_Current(nullptr) {
    m_Result = nn::Result();
    m_File.handle = nullptr;
    m_FileTail = 0;
    m_MountName = nullptr;
    m_MountNameLength = 0;
    m_Commit = false;
    m_Unmount = false;
    nn::account::Initialize();
    NN_ABORT_UNLESS(nn::account::TryOpenPreselectedUser(&m_UserHandle));
    NN_ABORT_UNLESS_RESULT_SUCCESS(nn::account::GetUserId(&m_User, m_UserHandle));
}

/**
 * Runs `task` on the save thread in a free slot, which it returns (null when none is free); `untracked`
 * leaves it out of m_Current.
 */
StorageTasks::Slot* Storage::post(const std::function<void()>& task, bool untracked) {
    StorageTasks* tasks = m_Tasks;
    StorageTasks::Slot* slot = &tasks->m_Slots[0];
    if (untracked) {
        if (!slot->m_Free) {
            if (tasks->m_Slots[1].m_Free) {
                slot = &tasks->m_Slots[1];
            } else if (tasks->m_Slots[2].m_Free) {
                slot = &tasks->m_Slots[2];
            } else {
                slot = nullptr;
            }
        }
        if (slot != nullptr) {
            std::function<void()>(task).swap(slot->m_Task);
            slot->m_Free = false;
            nn::os::SendMessageQueue(&tasks->m_Queue, reinterpret_cast<uintptr_t>(slot));
        }
    } else {
        if (!slot->m_Free) {
            if (tasks->m_Slots[1].m_Free) {
                slot = &tasks->m_Slots[1];
            } else if (tasks->m_Slots[2].m_Free) {
                slot = &tasks->m_Slots[2];
            } else {
                slot = nullptr;
            }
        }
        if (slot != nullptr) {
            std::function<void()>(task).swap(slot->m_Task);
            slot->m_Free = false;
            nn::os::SendMessageQueue(&tasks->m_Queue, reinterpret_cast<uintptr_t>(slot));
        }
        m_Current = slot;
    }
    return slot;
}

/**
 * Reads and decrypts the open file into `buffer` (`size` bytes); `readSize` is what the decryption gave,
 * 0 when the file was damaged.
 */
nn::Result Storage::read(void* buffer, size_t size, size_t* readSize) {
    *readSize = 0;
    if (m_Result.IsFailure()) {
        return m_Result;
    }
    u8* file = new u8[size]();
    m_Result = nn::fs::ReadFile(readSize, m_File, 0, file, size);
    if (m_Result.IsSuccess()) {
        u64 mac[2] = {0, 0};
        size_t decrypted = nn::crypto::DecryptAes256Gcm(buffer, size, mac, MAC_SIZE, SAVE_KEY, sizeof(SAVE_KEY) - 1,
                                                        file, IV_SIZE, file + HEADER_SIZE,
                                                        *readSize - HEADER_SIZE, nullptr, 0);
        size_t result = 0;
        if (decrypted == *readSize - HEADER_SIZE) {
            if (std::memcmp(file + MAC_OFFSET, mac, sizeof(mac)) == 0) {
                result = decrypted;
            }
        }
        *readSize = result;
    }
    delete[] file;
    return m_Result;
}

/** Encrypts `size` bytes of `buffer` into the open file. */
nn::Result Storage::write(const void* buffer, size_t size) {
    if (m_Result.IsFailure()) {
        return m_Result;
    }
    size_t fileSize = size + HEADER_SIZE;
    u8* file = new u8[fileSize]();
    nn::crypto::GenerateCryptographicallyRandomBytes(file, IV_SIZE);
    u64* mac = reinterpret_cast<u64*>(file + MAC_OFFSET);
    mac[0] = 0;
    mac[1] = 0;
    if (nn::crypto::EncryptAes256Gcm(file + HEADER_SIZE, size, mac, MAC_SIZE, SAVE_KEY, sizeof(SAVE_KEY) - 1, file,
                                     IV_SIZE, buffer, size, nullptr, 0) == size) {
        m_Result = nn::fs::WriteFile(m_File, 0, file, fileSize,
                                     nn::fs::WriteOption::MakeValue(1));  // flush
        if (m_Result.IsSuccess()) {
            m_Result = nn::fs::SetFileSize(m_File, fileSize);
        }
    }
    delete[] file;
    return m_Result;
}

/** Mounts the save data, deletes the file `path` and unmounts again. */
nn::Result Storage::remove(const char* path) {
    mount();
    m_Result = nn::fs::DeleteFile(path);
    if (m_MountName == g_MountName && m_Commit) {
        nn::fs::Commit(m_MountName);
    }
    if (m_Unmount && m_MountName != nullptr) {
        nn::fs::Unmount(m_MountName);
    }
    m_Commit = false;
    m_Unmount = false;
    m_MountName = nullptr;
    m_MountNameLength = 0;
    return m_Result;
}

/** Starts the save thread with every slot free. */
StorageTasks::StorageTasks() : m_Slots() {
    nn::os::MessageQueueType* queue = &m_Queue;
    memset(&m_Thread, 0, offsetof(StorageTasks, m_QueueBuffer) + sizeof(m_QueueBuffer));
    for (s32 i = 0; i < SLOT_COUNT; i++) {
        m_Slots[i].m_Task = nullptr;
        m_Slots[i].m_Free = true;
    }
    nn::os::InitializeMessageQueue(queue, m_QueueBuffer, SLOT_COUNT);
    void* stack = mem::g_Manager->Alloc(STACK_SIZE, 0x1000, 0);
    u8* oldStack = m_Stack;
    m_Stack = static_cast<u8*>(stack);
    delete[] oldStack;
    NN_ABORT_UNLESS_RESULT_SUCCESS(nn::os::CreateThread(&m_Thread, ThreadFunc, this, m_Stack, STACK_SIZE, 0x1f));
    nn::os::SetThreadCoreMask(&m_Thread, -1, nn::os::GetThreadAvailableCoreMask());
    nn::os::SetThreadName(&m_Thread, "SAVE_Task");
    nn::os::StartThread(&m_Thread);
}

/** The save thread: runs each slot it is sent and frees it, until it is sent null. */
void StorageTasks::ThreadFunc(void* arg) {
    StorageTasks* tasks = static_cast<StorageTasks*>(arg);
    uintptr_t message;
    nn::os::ReceiveMessageQueue(&message, &tasks->m_Queue);
    while (message != 0) {
        Slot* slot = reinterpret_cast<Slot*>(message);
        slot->m_Task();
        slot->m_Free = true;
        nn::os::ReceiveMessageQueue(&message, &tasks->m_Queue);
    }
}

/** Sets up the paths of the save data and the objects that hold it. */
Manager::Manager() {
    Paths* paths = new Paths;
    const char* path = "save:/data00_0.bin";
    paths->setPath(path);
    char* base = strncpy(paths->m_BasePath, path, Paths::PATH_SIZE);
    paths->m_BasePath[Paths::PATH_SIZE - 1] = '\0';
    nn::os::FlushDataCache(base, Paths::PATH_SIZE);
    paths->setCopyPath(path);
    paths->setCopyPath(path);
    m_Paths = paths;
    m_Storage = new Storage();
    m_Pouch = new data::Pouch();
    m_Config = new data::Config();
}

/** The manager's frame task; it does nothing. */
void Manager::main() {}

}  // namespace save
