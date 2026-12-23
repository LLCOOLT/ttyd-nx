#pragma once

// nn::os::ReaderWriterLockType from the NintendoSDK, 0x30 bytes. The game only passes it to the
// imports.

namespace nn {
namespace os {

struct ReaderWriterLockType {
    unsigned char storage[0x30];
} __attribute__((aligned(8)));

void InitializeReaderWriterLock(ReaderWriterLockType* lock);
void FinalizeReaderWriterLock(ReaderWriterLockType* lock);
void AcquireReadLock(ReaderWriterLockType* lock);
void ReleaseReadLock(ReaderWriterLockType* lock);
void AcquireWriteLock(ReaderWriterLockType* lock);
void ReleaseWriteLock(ReaderWriterLockType* lock);

/**
 * The SDK's wrapper class. lock()/unlock() take the write side, lock_shared()/unlock_shared()
 * the read side, as std::unique_lock and std::shared_lock expect.
 */
class ReaderWriterLock {
public:
    ReaderWriterLock() { InitializeReaderWriterLock(&m_Lock); }
    ~ReaderWriterLock() { FinalizeReaderWriterLock(&m_Lock); }

    void AcquireReadLock() { ::nn::os::AcquireReadLock(&m_Lock); }
    void ReleaseReadLock() { ::nn::os::ReleaseReadLock(&m_Lock); }
    void AcquireWriteLock() { ::nn::os::AcquireWriteLock(&m_Lock); }
    void ReleaseWriteLock() { ::nn::os::ReleaseWriteLock(&m_Lock); }

    void lock_shared() { AcquireReadLock(); }
    void unlock_shared() { ReleaseReadLock(); }
    void lock() { AcquireWriteLock(); }
    void unlock() { ReleaseWriteLock(); }

    ReaderWriterLockType* GetBase() { return &m_Lock; }

private:
    ReaderWriterLock(const ReaderWriterLock&);
    ReaderWriterLock& operator=(const ReaderWriterLock&);

    ReaderWriterLockType m_Lock;
};

}  // namespace os
}  // namespace nn
