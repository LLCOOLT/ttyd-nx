// sys::proc: the processes the game runs once a frame, and the manager that keeps them in order.

#include "sys/proc/proc.h"

namespace sys {
namespace proc {

/** Marks the memory as that of a deleted process. */
Proc::~Proc() {
    m_Name = "<<destructed>>";
}

/** Deletes the process and its function. */
TProc::~TProc() {}

/** Deletes the process and its function. */
TProc2::~TProc2() {}

}  // namespace proc
}  // namespace sys

#include "mem/manager.h"

namespace sys {
namespace proc {

/**
 * Allocates `size` bytes for a process and fills in its manager fields (name, priority, tree links); the
 * new process becomes m_Current.
 */
void* Manager::Alloc(size_t size, u32 link) {
    Proc* proc = static_cast<Proc*>(mem::g_Manager->Alloc(size, 0x10, 0));
    proc->m_FrameCount = 0;
    proc->m_Reserved = 0;
    proc->m_IsKilled = false;
    proc->m_IsFirstFrame = true;
    proc->m_List = 1;
    proc->m_Name = m_NextName;
    proc->m_Priority = m_NextPriority;
    proc->m_Group = m_NextPriority >> 8;
    if (link == LINK_CHILD) {
        proc->m_Parent = m_Current;
        proc->m_FirstChild = nullptr;
        proc->m_NextSibling = nullptr;
        proc->m_PrevSibling = nullptr;
        proc->m_LastChild = nullptr;
        if (m_Current != nullptr) {
            if (m_Current->m_FirstChild == nullptr) {
                m_Current->m_LastChild = proc;
                m_Current->m_FirstChild = proc;
            } else {
                m_Current->m_LastChild->m_NextSibling = proc;
                proc->m_PrevSibling = m_Current->m_LastChild;
                m_Current->m_LastChild = proc;
            }
        }
    } else if (link == LINK_SIBLING) {
        proc->m_Parent = m_Current->m_Parent;
        proc->m_FirstChild = nullptr;
        proc->m_NextSibling = nullptr;
        proc->m_LastChild = nullptr;
        if (m_Current->m_Parent != nullptr) {
            proc->m_PrevSibling = m_Current->m_Parent->m_LastChild;
            m_Current->m_Parent->m_LastChild->m_NextSibling = proc;
            m_Current->m_Parent->m_LastChild = proc;
        } else {
            Proc* last = m_Current;
            while (last->m_NextSibling != nullptr) {
                last = last->m_NextSibling;
            }
            proc->m_PrevSibling = last;
            last->m_NextSibling = proc;
        }
    }
    m_Current = proc;
    return proc;
}

/**
 * One frame: moves the processes created since the last frame into the first run list by priority, then runs every
 * live one; those whose exec() returns false are released.
 */
void Manager::exec() {
    m_IsRunning = false;
    // FAKE: the annotation makes the compiler compute the address of the second list by itself, not from the first's.
    ProcList& list1 = *reinterpret_cast<ProcList*>(
        __builtin_annotation(reinterpret_cast<uintptr_t>(this), "fake") +
        offsetof(Manager, m_Lists[1]));
    // New processes wait in the second list; they join the first in priority order.
    while (m_Lists[1].begin() != list1.end()) {
        ProcList::iterator it1 = m_Lists[1].begin();
        Proc& proc = *it1;
        it1.GetNode()->Unlink();
        bool inserted = false;
        for (Proc& other : m_Lists[0]) {
            if (other.m_Priority > proc.m_Priority) {
                m_Lists[0].insert(m_Lists[0].iterator_to(other), proc);
                inserted = true;
                break;
            }
        }
        if (!inserted) {
            m_Lists[0].push_back(proc);
        }
        proc.m_List = 0;
    }
    ProcList::iterator it = m_Lists[0].begin();
    while (it != m_Lists[0].end()) {
        Proc* proc = &*it;
        m_Current = proc;
        if (proc->m_List == 0 && !proc->m_IsKilled) {
            proc->m_IsFirstFrame = false;
            m_ExecResult = true;
            m_ExecResult = m_Current->exec();
            ++m_Current->m_FrameCount;
            if (!m_ExecResult) {
                ++it;
                release(m_Current);
                continue;
            }
        }
        ++it;
    }
    m_Current = nullptr;
}

/** Creates a TProc2 that calls `function` every frame, as a child of the current process. */
TProc2* Manager::CreateFunctionChild(const char* name, u16 priority, void (*function)()) {
    Proc* parent = m_Current;
    m_NextName = name;
    m_NextPriority = priority;
    TProc2* proc = new (Alloc(sizeof(TProc2), LINK_CHILD)) TProc2(std::bind(function));
    m_Current = parent;
    m_Lists[1].push_back(*proc);
    return proc;
}

/** Releases the children of `proc`, takes it off its run list and out of the tree, and deletes it. */
bool Manager::release(Proc* proc) {
    for (Proc* child = proc->m_FirstChild; child != nullptr;) {
        Proc* next = child->m_NextSibling;
        release(child);
        child = next;
    }
    if (proc->m_List == 1) {
        m_Lists[1].erase(m_Lists[1].iterator_to(*proc));
    } else {
        m_Lists[0].erase(m_Lists[0].iterator_to(*proc));
    }
    if (proc->m_Parent != nullptr) {
        if (proc->m_Parent->m_FirstChild == proc) {
            proc->m_Parent->m_FirstChild = proc->m_NextSibling;
        }
        if (proc->m_Parent->m_LastChild == proc) {
            proc->m_Parent->m_LastChild = proc->m_PrevSibling;
        }
    }
    if (proc->m_PrevSibling != nullptr) {
        proc->m_PrevSibling->m_NextSibling = proc->m_NextSibling;
    }
    if (proc->m_NextSibling != nullptr) {
        proc->m_NextSibling->m_PrevSibling = proc->m_PrevSibling;
    }
    delete proc;
    return true;
}

/**
 * Marks `proc` killed when its priority masked by `mask` equals `value` (0, 0: always), and does the
 * same to every process in the run lists whose parent it is.
 */
bool Manager::kill(Proc* proc, u16 mask, u16 value) {
    if ((proc->m_Priority & mask) == value) {
        proc->m_IsKilled = true;
    }
    for (ProcList::iterator it = m_Lists[0].begin(); it != m_Lists[0].end(); ++it) {
        if (it->m_Parent == proc) {
            kill(&*it, mask, value);
        }
    }
    for (ProcList::iterator it = m_Lists[1].begin(); it != m_Lists[1].end(); ++it) {
        if (it->m_Parent == proc) {
            kill(&*it, mask, value);
        }
    }
    return true;
}

/** The first process named `name`, running or waiting to join; null when there is none. */
Proc* Manager::find(const char* name) {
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

}  // namespace proc
}  // namespace sys
