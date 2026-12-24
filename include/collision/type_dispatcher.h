#pragma once

// util::TypeDispatcher<R, Args...>: a table of functions on pairs of types, filled with addfunc_both and
// addfunc_single and looked up by the std::type_info of both arguments. The names are the original ones. Every
// instance belongs to the collision shapes, so the template lives with them.

#include <algorithm>
#include <functional>
#include <typeinfo>
#include <vector>

#include "types.h"

namespace util {

template <class R, class... Args>
class TypeDispatcher {
public:
    typedef std::function<R(const void*, const void*, Args...)> Function;

    static const u16 INVALID_INDEX = 0xFFFF;

    /** Registers `func` for (T, U) and, with the arguments swapped, for (U, T). */
    template <class T, class U, class... Ts>
    void addfunc_both(R (*func)(const T&, const U&, Ts...)) {
        addtype(typeid(T));
        addtype(typeid(U));
        u16 index = getindex(typeid(T), typeid(U));
        m_Functions[index] = [func](const void* a, const void* b, Args... args) {
            return func(*static_cast<const T*>(a), *static_cast<const U*>(b), args...);
        };
        u16 swapped = getindex(typeid(U), typeid(T));
        if (index != swapped) {
            m_Functions[swapped] = [func](const void* a, const void* b, Args... args) {
                return func(*static_cast<const T*>(b), *static_cast<const U*>(a), args...);
            };
        }
    }

    /** Registers `func` for (T, U) only. */
    template <class T, class U, class... Ts>
    void addfunc_single(R (*func)(const T&, const U&, Ts...)) {
        addtype(typeid(T));
        addtype(typeid(U));
        m_Functions[getindex(typeid(T), typeid(U))] = [func](const void* a, const void* b, Args... args) {
            return func(*static_cast<const T*>(a), *static_cast<const U*>(b), args...);
        };
    }

    /** The function for (a, b), or null. */
    const Function* find(const std::type_info& a, const std::type_info& b) const {
        u16 index = getindex(a, b);
        if (index == INVALID_INDEX || !m_Functions[index]) {
            return nullptr;
        }
        return &m_Functions[index];
    }

private:
    /** Adds a type to the list and grows the table to hold every ordered pair of types. */
    void addtype(const std::type_info& type) {
        if (findtype(type) != m_Types.end()) {
            return;
        }
        m_Types.push_back(&type);
        m_Functions.resize(m_Types.size() * m_Types.size(), Function());
    }

    /** Where `type` stands in the list of types; the end when it is not in it. */
    typename std::vector<const std::type_info*>::const_iterator findtype(const std::type_info& type) const {
        typename std::vector<const std::type_info*>::const_iterator it = m_Types.begin();
        for (; it != m_Types.end(); ++it) {
            if (**it == type) {
                break;
            }
        }
        return it;
    }

    /** The table slot of the pair (a, b): every pair of the first n types lies below n * n. */
    u16 getindex(const std::type_info& a, const std::type_info& b) const {
        typename std::vector<const std::type_info*>::const_iterator ia = findtype(a);
        typename std::vector<const std::type_info*>::const_iterator ib = findtype(b);
        if (ia == m_Types.end() || ib == m_Types.end()) {
            return INVALID_INDEX;
        }
        ptrdiff_t i = ia - m_Types.begin();
        ptrdiff_t j = ib - m_Types.begin();
        ptrdiff_t n = std::max(i, j);
        return i - j + n + n * n;
    }

    std::vector<Function> m_Functions;
    std::vector<const std::type_info*> m_Types;
};

}  // namespace util
