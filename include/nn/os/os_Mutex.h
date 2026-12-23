#pragma once

// nn::os::MutexType and its functions from the NintendoSDK (imports from nnSdk), 0x20 bytes. The
// game only passes it to the imports.

namespace nn {
namespace os {

struct ThreadType;

// A typed layout (the field names are not from main). Code that only takes its address sees no
// difference, but a pointer
// computed into it (a thunk's this - 24 landing on _nestCount) keeps an i32 type, as in main.
struct MutexType {
    unsigned char _state;
    bool _isRecursive;
    int _lockLevel;
    int _nestCount;
    ThreadType* _ownerThread;
    union {
        int _mutexImage[1];
        unsigned int _mutex;
    };
};
static_assert(sizeof(MutexType) == 0x20, "MutexType size");

void InitializeMutex(MutexType* mutex, bool recursive, int lockLevel);
void FinalizeMutex(MutexType* mutex);
void LockMutex(MutexType* mutex);
bool TryLockMutex(MutexType* mutex);
void UnlockMutex(MutexType* mutex);

// The SDK's wrapper class, usable with std::lock_guard.
class Mutex {
public:
    explicit Mutex(bool recursive) { InitializeMutex(&m_Mutex, recursive, 0); }
    // FAKE (docs/FAKES.md): internal linkage, so every unit that registers a static mutex's
    // destructor with atexit keeps its own 4-byte copy, as main does (0x7100277174, 0x71003bd1c8).
    __attribute__((internal_linkage)) ~Mutex() { FinalizeMutex(&m_Mutex); }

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
