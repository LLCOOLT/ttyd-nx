#include "sys/proc/proc.h"

namespace sys {
namespace proc {

Proc::~Proc() { m_Name = "<<destructed>>"; }

TProc::~TProc() {}

TProc2::~TProc2() {}

}  // namespace proc
}  // namespace sys

#include "mem/manager.h"

namespace sys {
namespace proc {

// 0x71002e6a14
void* Manager::Alloc(size_t size, u32 link) {
    Proc* proc = static_cast<Proc*>(mem::g_Manager->Alloc(size, 0x10, 0));
    proc->m_FrameCount = 0;
    proc->m_IsKilled = false;
    proc->m_IsFirstFrame = true;
    proc->m_List = 1;
    proc->m_Name = m_NextName;
    proc->m_Priority = m_NextPriority;
    proc->m_Group = m_NextPriority >> 8;
    if (link == LINK_SIBLING) {
        proc->m_Parent = m_Current->m_Parent;
        proc->m_FirstChild = nullptr;
        proc->m_NextSibling = nullptr;
        proc->m_LastChild = nullptr;
        Proc* parent = m_Current->m_Parent;
        if (parent == nullptr) {
            Proc* last = m_Current;
            while (last->m_NextSibling != nullptr) {
                last = last->m_NextSibling;
            }
            proc->m_PrevSibling = last;
            last->m_NextSibling = proc;
        } else {
            proc->m_PrevSibling = parent->m_LastChild;
            parent->m_LastChild->m_NextSibling = proc;
            parent->m_LastChild = proc;
        }
    } else if (link == LINK_CHILD) {
        Proc* parent = m_Current;
        proc->m_NextSibling = nullptr;
        proc->m_PrevSibling = nullptr;
        proc->m_LastChild = nullptr;
        proc->m_Parent = parent;
        proc->m_FirstChild = nullptr;
        if (parent != nullptr) {
            if (parent->m_FirstChild == nullptr) {
                parent->m_LastChild = proc;
                parent->m_FirstChild = proc;
            } else {
                parent->m_LastChild->m_NextSibling = proc;
                proc->m_PrevSibling = parent->m_LastChild;
                parent->m_LastChild = proc;
            }
        }
    }
    m_Current = proc;
    return proc;
}

// 0x71002e6b4c
void Manager::exec() {
    m_IsRunning = false;
    // New processes wait in the second list; they join the first in priority order.
    while (!m_Lists[1].empty()) {
        Proc& proc = m_Lists[1].front();
        m_Lists[1].pop_front();
        ProcList::iterator it = m_Lists[0].begin();
        for (; it != m_Lists[0].end(); ++it) {
            if (proc.m_Priority < it->m_Priority) {
                break;
            }
        }
        m_Lists[0].insert(it, proc);
        proc.m_List = 0;
    }
    ProcList::iterator it = m_Lists[0].begin();
    while (it != m_Lists[0].end()) {
        Proc* proc = &*it;
        m_Current = proc;
        if (proc->m_List == 0 && !proc->m_IsKilled) {
            proc->m_IsFirstFrame = false;
            m_ExecResult = true;
            m_ExecResult = proc->exec();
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

// 0x71002e6ca4
TProc2* Manager::CreateFunctionChild(const char* name, u16 priority, void (*function)()) {
    Proc* parent = m_Current;
    m_NextName = name;
    m_NextPriority = priority;
    TProc2* proc = new (Alloc(sizeof(TProc2), LINK_CHILD)) TProc2(std::bind(function));
    m_Current = parent;
    m_Lists[1].push_back(*proc);
    return proc;
}

// 0x71002e6e38
bool Manager::release(Proc* proc) {
    for (Proc* child = proc->m_FirstChild; child != nullptr;) {
        Proc* next = child->m_NextSibling;
        release(child);
        child = next;
    }
    ProcList& list = proc->m_List == 1 ? m_Lists[1] : m_Lists[0];
    list.erase(list.iterator_to(*proc));
    if (Proc* parent = proc->m_Parent) {
        if (parent->m_FirstChild == proc) {
            parent->m_FirstChild = proc->m_NextSibling;
        }
        if (parent->m_LastChild == proc) {
            parent->m_LastChild = proc->m_PrevSibling;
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

// 0x71002e6f38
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

}  // namespace proc
}  // namespace sys
