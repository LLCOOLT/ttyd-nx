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
    // Called on the fiber after the function returns. Does nothing here.
    virtual void OnFinish();

    // Switches to the fiber; it switches back when it waits or finishes.
    void Resume() { nn::os::SwitchToFiber(&m_Fiber); }
    bool IsAlive() const { return m_IsAlive; }

    // Runs on the fiber: the function, then OnFinish.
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

// The active fibers (0x7102525010; name invented, NAME_PROVENANCE.md).
extern FiberList g_Fibers;

// Resumes every live fiber of `fibers` in turn and deletes the ones that have finished.
void UpdateFibers(FiberList& fibers);

}  // namespace fiber
}  // namespace sys
