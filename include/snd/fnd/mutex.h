#pragma once

// snd::fnd::Mutex: a recursive nn::os mutex that lives as long as the object.

#include "nn/os/os_Mutex.h"

namespace snd {
namespace fnd {

class Mutex {
public:
    Mutex() { nn::os::InitializeMutex(&m_Mutex, true, 0); }
    ~Mutex() { nn::os::FinalizeMutex(&m_Mutex); }

    void Lock() { nn::os::LockMutex(&m_Mutex); }
    void Unlock() { nn::os::UnlockMutex(&m_Mutex); }

private:
    nn::os::MutexType m_Mutex;
};

}  // namespace fnd
}  // namespace snd
