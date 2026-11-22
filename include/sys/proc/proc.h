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
    s32 m_FrameCount;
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
    // tree links); the new process becomes m_Current. Not decompiled yet (0x71002e6a14).
    void* Alloc(size_t size, u32 link);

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
    template <class T>
    TProc2* CreateMethodChild(const char* name, u16 priority, void (T::*method)(), T* object) {
        return CreateChild<TProc2>(name, priority, std::bind(method, object));
    }

    void kill(Proc* proc, bool now, bool children);  // 0x71002e6f38
    void release(Proc* proc);                       // 0x71002e6e38

    // The process with this name in either run list, or null.
    Proc* find(const char* name) {
        for (ProcList::iterator it = m_Lists[0].begin(); it != m_Lists[0].end(); ++it) {
            if (strcmp(it->m_Name, name) == 0) {
                return &*it;
            }
        }
        for (ProcList::iterator it = m_Lists[1].begin(); it != m_Lists[1].end(); ++it) {
            if (strcmp(it->m_Name != nullptr ? it->m_Name : "", name) == 0) {
                return &*it;
            }
        }
        return nullptr;
    }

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

// The manager in use (0x7102525018).
extern Manager* g_Manager;

}  // namespace proc
}  // namespace sys
