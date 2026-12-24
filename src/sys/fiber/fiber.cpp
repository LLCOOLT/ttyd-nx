// sys::fiber: functions that run a piece each frame on a stack of their own (a fiber), and their manager.

#include "sys/fiber/fiber.h"

#include "mem/manager.h"

namespace sys {
namespace fiber {

namespace {

/** The entry point of every fiber. */
nn::os::FiberType* FiberMain(void* argument) {
    static_cast<Fiber*>(argument)->Run();
    return nullptr;
}

}  // namespace

/** Makes a fiber with a stack of its own that will run `function`. */
Fiber::Fiber(const Function& function) : m_Fiber(), m_Stack(), m_Function(function), m_IsAlive(true) {
    m_Stack.reset(static_cast<u8*>(mem::g_Manager->Alloc(STACK_SIZE, STACK_ALIGNMENT, 0)));
    nn::os::InitializeFiber(&m_Fiber, FiberMain, this, m_Stack.get(), STACK_SIZE, 0);
}

/** Frees the fiber and its stack. */
Fiber::~Fiber() {
    nn::os::FinalizeFiber(&m_Fiber);
    m_Stack.reset();
}

/** Called on the fiber after the function returns. Does nothing here. */
void Fiber::OnFinish() {}

/** Resumes every live fiber in turn and deletes the ones that have finished. */
void Manager::main() {
    FiberList::iterator it = m_Fibers.begin();
    while (it != m_Fibers.end()) {
        if ((*it)->IsAlive()) {
            (*it)->Resume();
            ++it;
        } else {
            it = m_Fibers.erase(it);
        }
    }
}

}  // namespace fiber
}  // namespace sys
