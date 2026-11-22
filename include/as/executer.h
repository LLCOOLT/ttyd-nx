#pragma once

// A thread that runs one context at a time for the script manager (its thread is named
// "AS_Executer"). Start-up makes three, one per core, at as::Manager 0x1348. The class name is
// invented (NAME_PROVENANCE.md).

#include "nn/os/os_LightEvent.h"
#include "nn/os/os_Thread.h"
#include "types.h"

namespace as {

class Context;
class Manager;

class Executer {
public:
    static const u64 STACK_SIZE = 0x10000;

    // Starts the thread on core `core` (0x71002fd954).
    Executer(Manager* manager, s32 core);

    // The thread: waits for the event, then runs m_Context once (0x71002fda2c).
    static void run(void* arg);

    Manager* m_Manager = nullptr;
    s32 m_Core = 0;
    // The context to run when the event is signalled; cleared once it has run.
    Context* m_Context = nullptr;
    nn::os::LightEvent m_Event{nn::os::EventClearMode_ManualClear};
    // Set to end the thread.
    bool m_Exit;
    nn::os::ThreadType* m_Thread = nullptr;
    void* m_Stack = nullptr;
};

}  // namespace as
