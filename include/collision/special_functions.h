#pragma once

// util::type_traits::SpecialFunctions: how to copy, move and destroy a value of one type, as virtual functions, so
// that a buffer can hold any one of several types. The collision objects keep their shape this way; every instance is a
// collision type (the shapes, collision::SMesh, user::HammerShape). Each type has one constant instance.

#include <new>
#include <utility>

namespace util {
namespace type_traits {

/** `dst` and `src` point to values of the type; the Construct functions get raw memory as `dst`. */
class SpecialFunctions {
public:
    virtual void CopyConstruct(void* dst, const void* src) const = 0;
    virtual void MoveConstruct(void* dst, void* src) const = 0;
    virtual void CopyAssign(void* dst, const void* src) const = 0;
    virtual void MoveAssign(void* dst, void* src) const = 0;
    virtual void Destruct(void* p) const = 0;
};

template <class T>
class SpecialFunctionsTemplate : public SpecialFunctions {
public:
    virtual void CopyConstruct(void* dst, const void* src) const { new (dst) T(*static_cast<const T*>(src)); }
    virtual void MoveConstruct(void* dst, void* src) const { new (dst) T(std::move(*static_cast<T*>(src))); }

    /** Copies the T at `src` over the one at `dst`. */
    virtual void CopyAssign(void* dst, const void* src) const {
        *static_cast<T*>(dst) = *static_cast<const T*>(src);
    }

    /** Moves the T at `src` over the one at `dst`. */
    virtual void MoveAssign(void* dst, void* src) const {
        *static_cast<T*>(dst) = std::move(*static_cast<T*>(src));
    }
    virtual void Destruct(void* p) const { static_cast<T*>(p)->~T(); }

    static const SpecialFunctionsTemplate s_Instance;
};

template <class T>
const SpecialFunctionsTemplate<T> SpecialFunctionsTemplate<T>::s_Instance;

}  // namespace type_traits
}  // namespace util
