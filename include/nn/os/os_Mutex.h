#pragma once

// nn::os::MutexType and its functions from the NintendoSDK (imports from nnSdk), 0x20 bytes. The
// game only passes it to the imports.

namespace nn {
namespace os {

struct MutexType {
    unsigned char storage[0x20];
} __attribute__((aligned(8)));

void InitializeMutex(MutexType* mutex, bool recursive, int lockLevel);
void FinalizeMutex(MutexType* mutex);
void LockMutex(MutexType* mutex);
bool TryLockMutex(MutexType* mutex);
void UnlockMutex(MutexType* mutex);

// The SDK's wrapper class, usable with std::lock_guard.
class Mutex {
public:
    explicit Mutex(bool recursive) { InitializeMutex(&m_Mutex, recursive, 0); }
    ~Mutex() { FinalizeMutex(&m_Mutex); }

    void Lock() { LockMutex(&m_Mutex); }
    bool TryLock() { return TryLockMutex(&m_Mutex); }
    void Unlock() { UnlockMutex(&m_Mutex); }

    void lock() { Lock(); }
    bool try_lock() { return TryLock(); }
    void unlock() { Unlock(); }

    MutexType* GetBase() { return &m_Mutex; }

private:
    Mutex(const Mutex&);
    Mutex& operator=(const Mutex&);

    MutexType m_Mutex;
};

}  // namespace os
}  // namespace nn
