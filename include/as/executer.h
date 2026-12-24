#pragma once

// A thread that runs one context at a time for the script manager (its thread is named
// "AS_Executer"). Start-up makes three, one per core (as::Manager::m_Executers). The class name is
// invented (docs/NAME_PROVENANCE.md).

#include "mem/manager.h"
#include "nn/os/os_LightEvent.h"
#include "nn/os/os_Thread.h"
#include "types.h"

namespace as {

class Context;
class Manager;

class Executer {
public:
    static const u64 STACK_SIZE = 0x10000;

    // The heap the executers, their threads and stacks come from (as::SCRIPT_HEAP).
    static const s32 HEAP = 4;

    /** Starts the thread on core `core`. */
    Executer(Manager* manager, s32 core);
    /**
     * Only the event is finalized here; as::Manager::finalize ends the thread and frees it and
     * its stack first (DestroyExecuter, src/as/context.cpp).
     */
    ~Executer() = default;

    /** The thread: waits for the event, then runs m_Context once. */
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
