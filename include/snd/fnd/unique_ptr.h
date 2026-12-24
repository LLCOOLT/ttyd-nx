#pragma once

// snd::fnd::UniquePtr<T>: an owning pointer to an object in the sound library's memory. Deleting
// destroys the object and returns its memory to snd::g_ProxyMem.

#include "snd/proxy.h"

namespace snd {
namespace fnd {

/** Destroys an object and gives its memory back to the sound heap. */
template <typename T>
inline void Delete(T* ptr) {
    ptr->~T();
    snd::Free(ptr);
}

template <typename T>
class UniquePtr {
public:
    UniquePtr() : m_Ptr(nullptr) {}
    explicit UniquePtr(T* ptr) : m_Ptr(ptr) {}
    ~UniquePtr() { reset(nullptr); }

    T* get() const { return m_Ptr; }
    T* operator->() const { return m_Ptr; }
    T& operator*() const { return *m_Ptr; }
    T& operator[](size_t index) const { return m_Ptr[index]; }

    /** Destroys the object; with `ptr`, owns that one from then on. */
    void reset() {
        if (m_Ptr != nullptr) {
            T* ptr = m_Ptr;
            m_Ptr = nullptr;
            Delete(ptr);
        }
    }

    void reset(T* ptr) {
        T* old = m_Ptr;
        m_Ptr = ptr;
        if (old != nullptr) {
            Delete(old);
        }
    }

private:
    T* m_Ptr;
};

}  // namespace fnd
}  // namespace snd
