#pragma once

// wld::chr::KindCast: DynamicCast written with one `return nullptr` for a null `chr` and for a
// node of another class, as the managers' remove functions have it (their null test goes to the
// block that zeroes the result; DynamicCast's early return lets the compiler reuse the null
// pointer instead).

#include "wld/chr/chr.h"

namespace wld {
namespace chr {

/** `chr` as a T when its class is T or derives from it, else null. */
template <class T>
inline T* KindCast(Chr* chr) {
    if (chr != nullptr) {
        const ChrType* type = static_cast<const ChrType*>(chr->getDefaultParam());
        const ChrType* target = T::GetStaticType();
        if (type == target) {
            return static_cast<T*>(chr);
        }
        do {
            type = type->m_Parent;
        } while (type != nullptr && type != target);
        if (type != nullptr) {
            return static_cast<T*>(chr);
        }
    }
    return nullptr;
}

}  // namespace chr
}  // namespace wld
