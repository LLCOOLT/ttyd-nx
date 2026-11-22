#pragma once

// as::ProxyAS (RTTI name): the game's implementation of AngelScript's as::IProxy. Start-up
// (0x71002f3700) creates it for the script manager and installs it with as::SetProxy; the
// manager keeps a pointer to it in as::g_ProxyAS. Each script thread keeps its index in the
// proxy's thread-local slot.

#include "as_proxy.h"
#include "nn/os/os_ThreadLocalStorage.h"
#include "types.h"

namespace as {

class Manager;

class ProxyAS : public IProxy {
public:
    ~ProxyAS() override;

    void Lock() override;
    void Unlock() override;
    long GetTick() override;
    int GetMilliSeconds(long tick) override;
    int GetMicroSeconds(long tick) override;
    void Sleep(int milliSeconds) override;
    // The AngelScript context of the script the calling thread runs, or null.
    void* GetCurrentContextData() override;
    int GetThreadIndex() override;
    void SetFlags() override;
    void Printf(const char* format, ...) override;

    Manager* m_Manager;
    nn::os::TlsSlot m_ThreadIndexSlot;
    // The number of script threads that took an index: the next one's index.
    s32 m_ThreadCount;
};

}  // namespace as
