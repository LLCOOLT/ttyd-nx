// gfx::WorkerPool's thread function: a unit of its own in main, between util/variance's throw stubs
// (0x71002f123c, 0x71002f1250) and its own __throw_bad_function_call stub (0x71002f12f0).

#include "gfx/task.h"

namespace gfx {

// 0x71002f125c
void WorkerPool::WorkerMain(void* arg) {
    Worker* worker = static_cast<Worker*>(arg);
    // The member addresses are taken before the null check, so all four are formed in the
    // entry block and the first m_Function load keeps its register base. See docs/FAKES.md.
    nn::os::LightEventType* start = &worker->m_Start.m_Event;
    nn::os::LightEventType* idle = &worker->m_Idle.m_Event;
    const WorkerFunction** function = &worker->m_Function;
    std::atomic<int>** counter = &worker->m_Counter;
    if (worker == nullptr) {
        return;
    }
    for (;;) {
        nn::os::WaitLightEvent(start);
        if (*function == nullptr) {
            break;
        }
        (**function)(*counter);
        *function = nullptr;
        *counter = nullptr;
        nn::os::SignalLightEvent(idle);
    }
}

}  // namespace gfx
