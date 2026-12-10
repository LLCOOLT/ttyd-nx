#pragma once

// util::DynamicTuple: a tuple of values behind a vtable, so that a list can hold results of
// different kinds (RTTI: util::DynamicTuple::DynamicTupleBase, DynamicTupleCore<Ts...> and the
// util::type_traits::typelist<Ts...> each one names). Every instance in main holds collision
// results (collision::hit::ResultAreaHit, collision::result::ResultMeshHit, wld::col's hammer
// results).

#include <stddef.h>

#include <memory>
#include <tuple>
#include <typeinfo>
#include <utility>

#include "types.h"

namespace util {
namespace type_traits {

template <class... Ts>
struct typelist {};

}  // namespace type_traits

namespace DynamicTuple {

class DynamicTupleBase {
public:
    virtual ~DynamicTupleBase() {}
    // The value of type `type`, or null when the tuple holds none.
    virtual void* Get(const std::type_info& type) = 0;
    virtual const void* Get(const std::type_info& type) const = 0;
    virtual std::unique_ptr<DynamicTupleBase> Clone() const = 0;
    // typeid(util::type_traits::typelist<Ts...>).
    virtual const std::type_info& GetTypeList() const = 0;
    // Whether `other` holds the same types and equal values.
    virtual bool Equals(const DynamicTupleBase* other) const = 0;
    virtual u32 GetCount() const = 0;
};

template <class... Ts>
class DynamicTupleCore : public DynamicTupleBase {
public:
    explicit DynamicTupleCore(const Ts&... values) : m_Values(values...) {}
    virtual ~DynamicTupleCore() {}

    // The value of type `type`: the types are searched in order and the value is read through a
    // table of the Find<I> members (main calls Find<I> through the table: with two or more types
    // the slot index is a phi after the search loop is unrolled, so the call stays indirect).
    virtual void* Get(const std::type_info& type) {
        return GetAt(type, std::index_sequence_for<Ts...>());
    }
    virtual const void* Get(const std::type_info& type) const {
        return GetAt(type, std::index_sequence_for<Ts...>());
    }
    virtual std::unique_ptr<DynamicTupleBase> Clone() const {
        return std::unique_ptr<DynamicTupleBase>(new DynamicTupleCore(*this));
    }
    virtual const std::type_info& GetTypeList() const { return typeid(type_traits::typelist<Ts...>); }
    virtual bool Equals(const DynamicTupleBase* other) const {
        const DynamicTupleCore* core = dynamic_cast<const DynamicTupleCore*>(other);
        return core != nullptr && m_Values == core->m_Values;
    }
    virtual u32 GetCount() const { return 1; }

    std::tuple<Ts...> m_Values;

    // The value in slot I (the instances are 8 bytes in main: the type is not read).
    template <size_t I>
    void* Find(const std::type_info&) {
        return &std::get<I>(m_Values);
    }
    template <size_t I>
    const void* Find(const std::type_info&) const {
        return &std::get<I>(m_Values);
    }

private:
    // The Find<I> of the first slot whose type is `type`, picked by a fold over the slots.
    // FAKE: the slot's Find is called without its (unused) type argument through a pointer of
    // another type: main's call leaves x1 unset (the callee address goes in x1).
    using FindFn = void* (DynamicTupleCore::*)();
    using ConstFindFn = const void* (DynamicTupleCore::*)() const;
    using FindTypeFn = void* (DynamicTupleCore::*)(const std::type_info&);
    using ConstFindTypeFn = const void* (DynamicTupleCore::*)(const std::type_info&) const;
    template <size_t... Is>
    void* GetAt(const std::type_info& type, std::index_sequence<Is...>) {
        FindFn find = nullptr;
        if (!((type == typeid(Ts) ? (find = reinterpret_cast<FindFn>(static_cast<FindTypeFn>(&DynamicTupleCore::Find<Is>)), true)
                                  : false) ||
              ...)) {
            return nullptr;
        }
        return (this->*find)();
    }
    template <size_t... Is>
    const void* GetAt(const std::type_info& type, std::index_sequence<Is...>) const {
        ConstFindFn find = nullptr;
        if (!((type == typeid(Ts)
                   ? (find = reinterpret_cast<ConstFindFn>(
                                 static_cast<ConstFindTypeFn>(&DynamicTupleCore::Find<Is>)), true)
                   : false) ||
              ...)) {
            return nullptr;
        }
        return (this->*find)();
    }

    // The first value of type `type` from slot I on.
    template <size_t I>
    void* Search(const std::type_info& type) {
        if constexpr (I == sizeof...(Ts)) {
            return nullptr;
        } else {
            if (type == typeid(typename std::tuple_element<I, std::tuple<Ts...> >::type)) {
                return Find<I>(type);
            }
            return Search<I + 1>(type);
        }
    }
    template <size_t I>
    const void* Search(const std::type_info& type) const {
        if constexpr (I == sizeof...(Ts)) {
            return nullptr;
        } else {
            if (type == typeid(typename std::tuple_element<I, std::tuple<Ts...> >::type)) {
                return Find<I>(type);
            }
            return Search<I + 1>(type);
        }
    }
};

}  // namespace DynamicTuple
}  // namespace util
