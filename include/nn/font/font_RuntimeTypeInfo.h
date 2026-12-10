#pragma once

// nn::font's own type identity (as snd::fnd::RuntimeTypeInfo): each class that takes part keeps one
// function-local static RuntimeTypeInfo pointing to its base class's, made on first use (with a
// guard) and returned by the virtual GetRuntimeTypeInfo (slot 0). Written from the binary: a root
// stores a null parent (nn::font::Font::GetRuntimeTypeInfo, 0x71001b92b0).

namespace nn {
namespace font {
namespace detail {

class RuntimeTypeInfo {
public:
    explicit RuntimeTypeInfo(const RuntimeTypeInfo* parent) : m_Parent(parent) {}

    const RuntimeTypeInfo* m_Parent;
};

}  // namespace detail
}  // namespace font
}  // namespace nn

#define NN_FONT_RUNTIME_TYPEINFO_ROOT()                                                  \
    static const ::nn::font::detail::RuntimeTypeInfo* GetRuntimeTypeInfoStatic() {       \
        static const ::nn::font::detail::RuntimeTypeInfo s_TypeInfo(nullptr);            \
        return &s_TypeInfo;                                                              \
    }                                                                                    \
    virtual const ::nn::font::detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const {      \
        return GetRuntimeTypeInfoStatic();                                               \
    }

#define NN_FONT_RUNTIME_TYPEINFO(base)                                                   \
    static const ::nn::font::detail::RuntimeTypeInfo* GetRuntimeTypeInfoStatic() {       \
        static const ::nn::font::detail::RuntimeTypeInfo s_TypeInfo(                     \
            base::GetRuntimeTypeInfoStatic());                                           \
        return &s_TypeInfo;                                                              \
    }                                                                                    \
    const ::nn::font::detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const override {     \
        return GetRuntimeTypeInfoStatic();                                               \
    }
