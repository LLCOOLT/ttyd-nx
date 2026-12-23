#pragma once

// sys::fiber::Fiber (RTTI name): a function run on its own nn::os fiber and 32 MiB stack.

#include <functional>
#include <list>
#include <memory>

#include "nn/os/os_Fiber.h"
#include "types.h"

namespace sys {
namespace fiber {

class Fiber {
public:
    typedef std::function<void(Fiber*)> Function;

    static const size_t STACK_SIZE = 0x2000000;
    static const size_t STACK_ALIGNMENT = 0x1000;

    explicit Fiber(const Function& function);
    virtual ~Fiber();
    /** Called on the fiber after the function returns. Does nothing here. */
    virtual void OnFinish();

    /** Switches to the fiber; it switches back when it waits or finishes. */
    void Resume() { nn::os::SwitchToFiber(&m_Fiber); }
    bool IsAlive() const { return m_IsAlive; }

    /** Runs on the fiber: the function, then OnFinish. */
    void Run() {
        if (m_Function) {
            m_Function(this);
        }
        OnFinish();
        m_IsAlive = false;
    }

private:
    nn::os::FiberType m_Fiber;
    std::unique_ptr<u8[]> m_Stack;
    Function m_Function;
    bool m_IsAlive;
};

typedef std::list<std::unique_ptr<Fiber>> FiberList;

/** The running fibers (RTTI sys::fiber::Manager, of the frame loop's bind; member names invented). */
class Manager {
public:
    /** Resumes every live fiber in turn and deletes the ones that have finished. */
    void main();

    /**
     * Runs `function` on a new fiber until it first waits. The fiber is kept here while it is
     * alive; one that has already finished is deleted, and the pointer returned is stale.
     */
    template <class F>
    Fiber* create(F function) {
        Fiber* fiber = new Fiber(function);
        fiber->Resume();
        if (fiber->IsAlive()) {
            m_Fibers.emplace_back(fiber);
        } else {
            delete fiber;
        }
        return fiber;
    }

    FiberList m_Fibers;
};

extern Manager* g_Manager;

}  // namespace fiber
}  // namespace sys
