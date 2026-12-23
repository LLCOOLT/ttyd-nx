#pragma once

// snd::fnd::RuntimeTypeInfo: the sound library's own type identity, as in NintendoWare: each class
// that takes part keeps one static RuntimeTypeInfo that points to its base class's, and returns it
// from a virtual GetRuntimeTypeInfo. The statics live in inline functions, so they are made on
// first use (with a guard) and shared by every unit.

#include "types.h"

namespace snd {
namespace fnd {

class RuntimeTypeInfo {
public:
    explicit RuntimeTypeInfo(const RuntimeTypeInfo* parent) : m_Parent(parent) {}

    /** Whether this type is `type` or derives from it. */
    bool IsDerivedFrom(const RuntimeTypeInfo* type) const {
        const RuntimeTypeInfo* info = this;
        while (info != nullptr) {
            if (info == type) {
                return true;
            }
            info = info->m_Parent;
        }
        return false;
    }

    const RuntimeTypeInfo* m_Parent;
};

}  // namespace fnd
}  // namespace snd

// The type identity members of a class with no base in the scheme, and of a class derived from
// `base`.
#define SND_RUNTIME_TYPEINFO_ROOT()                                                \
    static const ::snd::fnd::RuntimeTypeInfo* GetRuntimeTypeInfoStatic() {         \
        static const ::snd::fnd::RuntimeTypeInfo s_TypeInfo(nullptr);              \
        return &s_TypeInfo;                                                        \
    }                                                                              \
    virtual const ::snd::fnd::RuntimeTypeInfo* GetRuntimeTypeInfo() const {        \
        return GetRuntimeTypeInfoStatic();                                         \
    }

#define SND_RUNTIME_TYPEINFO(base)                                                 \
    static const ::snd::fnd::RuntimeTypeInfo* GetRuntimeTypeInfoStatic() {         \
        static const ::snd::fnd::RuntimeTypeInfo s_TypeInfo(                       \
            base::GetRuntimeTypeInfoStatic());                                     \
        return &s_TypeInfo;                                                        \
    }                                                                              \
    const ::snd::fnd::RuntimeTypeInfo* GetRuntimeTypeInfo() const override {       \
        return GetRuntimeTypeInfoStatic();                                         \
    }
