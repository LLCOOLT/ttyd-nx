#include "sys/fiber/fiber.h"

#include "mem/manager.h"

namespace sys {
namespace fiber {

namespace {

// The entry point of every fiber.
nn::os::FiberType* FiberMain(void* argument) {
    static_cast<Fiber*>(argument)->Run();
    return nullptr;
}

}  // namespace

Fiber::Fiber(const Function& function) : m_Fiber(), m_Stack(), m_Function(function), m_IsAlive(true) {
    m_Stack.reset(static_cast<u8*>(mem::g_Manager->Alloc(STACK_SIZE, STACK_ALIGNMENT, 0)));
    nn::os::InitializeFiber(&m_Fiber, FiberMain, this, m_Stack.get(), STACK_SIZE, 0);
}

Fiber::~Fiber() {
    nn::os::FinalizeFiber(&m_Fiber);
    m_Stack.reset();
}

void Fiber::OnFinish() {}

void UpdateFibers(FiberList& fibers) {
    FiberList::iterator it = fibers.begin();
    while (it != fibers.end()) {
        if ((*it)->IsAlive()) {
            (*it)->Resume();
            ++it;
        } else {
            it = fibers.erase(it);
        }
    }
}

}  // namespace fiber
}  // namespace sys
