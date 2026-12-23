#pragma once

// util::PtrHolder<T>. Only the pointer is known.

namespace util {

template <class T>
class PtrHolder {
public:
    T* get() const { return m_Ptr; }

    T* m_Ptr;
};

}  // namespace util
