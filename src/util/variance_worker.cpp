// gfx::WorkerPool's thread function.

#include "gfx/task.h"

namespace gfx {

/** A worker's thread: runs the function it is handed until it is woken with none. */
void WorkerPool::WorkerMain(void* arg) {
    Worker* worker = static_cast<Worker*>(arg);
    // FAKE: the member addresses are taken before the null check, so all four are formed in the entry block
    // and the first m_Function load keeps its register base.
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
