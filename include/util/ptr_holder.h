#pragma once

// util::PtrHolder<T> (in main's lambda RTTI, e.g. the DecalRendererOnOcclusion constructor's
// parameter): a pointer to an object owned elsewhere, passed by value in a register. Only the
// pointer is known.

namespace util {

template <class T>
class PtrHolder {
public:
    T* get() const { return m_Ptr; }

    T* m_Ptr;
};

}  // namespace util
