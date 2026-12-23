#pragma once

// sys::proc::Proc (RTTI name): a process, run once a frame by the process manager while exec()
// returns true. Processes form a tree (parent, children, siblings) and sit in one of the
// manager's two run lists. TProc and TProc2 run a std::function.

#include <string.h>

#include <functional>
#include <new>

#include "nn/util/util_IntrusiveList.h"
#include "types.h"

namespace sys {
namespace proc {

class Proc : public nn::util::IntrusiveListBaseNode<Proc> {
public:
    virtual ~Proc();

    // Processes are allocated by the process manager (0x71002e6a14) and freed here.
    // FAKE: possibly real; it keeps the destructor's stores in the deleting destructors.
    static void operator delete(void* ptr) { ::operator delete(ptr); }

    // One frame of the process; false ends it. 0x710023060c.
    virtual bool exec() { return true; }

    const char* m_Name;
    // Run order within the list, lowest first.
    u16 m_Priority;
    u16 m_Group;
    // Frames run so far (a 16-bit counter: exec() increments it with a halfword add).
    u16 m_FrameCount;
    // Cleared with m_FrameCount when the process is allocated; nothing else reads it.
    u16 m_Reserved;
    bool m_IsKilled;
    bool m_IsFirstFrame;
    // Which run list of the manager holds the process (0 or 1).
    s32 m_List;
    Proc* m_Parent;
    Proc* m_FirstChild;
    Proc* m_NextSibling;
    Proc* m_PrevSibling;
    Proc* m_LastChild;
};

// Runs a function that returns whether to go on.
class TProc : public Proc {
public:
    explicit TProc(const std::function<bool()>& function) : m_Function(function) {}
    ~TProc() override;
    bool exec() override { return m_Function ? m_Function() : false; }

    std::function<bool()> m_Function;
};

// Runs a function every frame until killed.
class TProc2 : public Proc {
public:
    explicit TProc2(const std::function<void()>& function) : m_Function(function) {}
    ~TProc2() override;
    bool exec() override {
        if (m_Function) {
            m_Function();
        }
        return true;
    }

    std::function<void()> m_Function;
};

typedef nn::util::IntrusiveList<Proc, nn::util::IntrusiveListBaseNodeTraits<Proc> > ProcList;

// The process manager: two run lists of processes.
// The process manager: owns every Proc, keeps them in a tree and in two run lists, and runs them
// once a frame. New processes become children (or siblings) of m_Current.
class Manager {
public:
    // How Alloc links the new process to m_Current.
    static const u32 LINK_SIBLING = 0x62726F73;  // 'bros'
    static const u32 LINK_CHILD = 0x63686C64;    // 'chld'

    // Allocates `size` bytes for a process and fills in its manager fields (name, priority,
    // tree links); the new process becomes m_Current (0x71002e6a14).
    void* Alloc(size_t size, u32 link);

    // One frame: moves the processes created since the last frame into the first run list by
    // priority, then runs every live one; those whose exec() returns false are released
    // (0x71002e6b4c).
    void exec();

    // Creates a TProc2 that calls `function` every frame, as a child of the current process
    // (0x71002e6ca4).
    TProc2* CreateFunctionChild(const char* name, u16 priority, void (*function)());

    // Creates a T(arg) as a child of the current process, named `name`, and adds it to the
    // second run list.
    template <class T, class Arg>
    T* CreateChild(const char* name, u16 priority, Arg arg) {
        Proc* parent = m_Current;
        m_NextName = name;
        m_NextPriority = priority;
        T* proc = new (Alloc(sizeof(T), LINK_CHILD)) T(arg);
        m_Current = parent;
        m_Lists[1].push_back(*proc);
        return proc;
    }

    // Creates a TProc2 that calls `object->*method()` every frame (the std::function holds a
    // std::__bind of the two lvalues, as main's RTTI names it).
    // Written out rather than through CreateChild: passing the bind by value lets the copy into
    // the std::function share the temporary, and the bound members are then stored before the
    // __func vtable (main stores the vtable first, ui::hud::Manager::Manager).
    template <class T>
    TProc2* CreateMethodChild(const char* name, u16 priority, void (T::*method)(), T* object) {
        Proc* parent = m_Current;
        m_NextName = name;
        m_NextPriority = priority;
        TProc2* proc = new (Alloc(sizeof(TProc2), LINK_CHILD)) TProc2(std::bind(method, object));
        m_Current = parent;
        m_Lists[1].push_back(*proc);
        return proc;
    }

    // The same for a method that tells whether to go on (a TProc).
    template <class T>
    TProc* CreateMethodChild(const char* name, u16 priority, bool (T::*method)(), T* object) {
        Proc* parent = m_Current;
        m_NextName = name;
        m_NextPriority = priority;
        TProc* proc = new (Alloc(sizeof(TProc), LINK_CHILD)) TProc(std::bind(method, object));
        m_Current = parent;
        m_Lists[1].push_back(*proc);
        return proc;
    }

    // Marks `proc` killed when its priority masked by `mask` equals `value` (0, 0: always), and
    // does the same to every process in the run lists whose parent it is (0x71002e6f38).
    bool kill(Proc* proc, u16 mask, u16 value);
    // Releases the children of `proc`, takes it off its run list and out of the tree, and
    // deletes it (0x71002e6e38).
    bool release(Proc* proc);

    // The process with this name in either run list, or null. Defined in proc.cpp and inlined
    // into every caller at link time (no copy in main): its "" is the process unit's, a symbol
    // apart from the caller's own "" (main loads the address again next to a caller's).
    Proc* find(const char* name);

    // The process new ones are linked under.
    Proc* m_Current;
    bool m_IsRunning;
    ProcList m_Lists[2];  // 0x10
    u32 pad_30;
    bool m_ExecResult;
    // Name and priority of the next process Alloc fills in.
    const char* m_NextName;
    u16 m_NextPriority;
};
static_assert(sizeof(Manager) == 0x48, "Manager layout");
static_assert(offsetof(Manager, m_Lists) == 0x10, "Manager layout");

// The manager in use (0x7102525018).
extern Manager* g_Manager;

}  // namespace proc
}  // namespace sys
