#pragma once

// as::util::notice::Manager (RTTI name), script type util::notice::Manager: lists of script
// callbacks by notice type, called in priority order when a notice of that type is sent.

#include <vector>

#include "types.h"
#include "as/handle.h"

class asIScriptFunction;

namespace as {
namespace util {
namespace notice {

// Priority levels, script constants `util::notice::PriorityLevel_*`. Callbacks of a higher
// level (a lower value) are called first.
const s32 PriorityLevel_Highest = 0;
const s32 PriorityLevel_High = 1;
const s32 PriorityLevel_Normal = 2;
const s32 PriorityLevel_Low = 3;
const s32 PriorityLevel_Lowest = 4;

class Manager {
public:
    /** One registered callback. It holds a reference to the script function. */
    struct Entry {
        /** Takes over the caller's reference to `func`. */
        Entry(u32 id, s32 priority, asIScriptFunction* func) : id(id), priority(priority), func(func) {}
        Entry(const Entry& other);
        Entry& operator=(const Entry& other);
        ~Entry();

        u32 id;
        s32 priority;
        asIScriptFunction* func;
    };

    /** The order the callbacks of a level are called in. */
    enum NoticeOrder {
        NoticeOrder_Ascending = 0,
        NoticeOrder_Descending = 1,
    };

    /** The callbacks of one notice type. */
    struct Type {
        Type() : counter(0) {}
        Type(const Type& other) = default;
        Type& operator=(const Type& other) = default;

        // The counter part of the last id given out.
        u32 counter;
        std::vector<Entry> entries;
    };

    Manager();
    virtual ~Manager();

    /** Script constructor and destructor (asCALL_CDECL_OBJLAST). */
    static void Construct(Manager* self);
    static void Destruct(Manager* self);

    /**
     * Adds `func` to the callbacks of `type`, at `index` or at the end, and returns its id (0 on
     * failure). Takes over the caller's reference to `func`.
     */
    u32 AddFunc(s32 type, asIScriptFunction* func, s32 priority_level);
    u32 AddFuncInsert(s32 type, s32 index, asIScriptFunction* func, s32 priority_level);
    /**
     * The `func` forms search the entries [begin_index, begin_index + num_index), all of them
     * after begin_index when num_index is negative.
     */
    bool RemoveFunc(s32 type, asIScriptFunction* func, s32 begin_index, s32 num_index);
    bool RemoveID(s32 type, u32 id);
    bool RemoveIndex(s32 type, s32 index);
    bool RemoveTypeAll(s32 type);
    bool RemoveAll();
    bool SetPriorityFunc(s32 type, asIScriptFunction* func, s32 priority_level, s32 begin_index, s32 num_index);
    bool SetPriorityID(s32 type, u32 id, s32 priority_level);
    bool SetPriorityIndex(s32 type, s32 index, s32 priority_level);
    s32 GetIndex(s32 type, asIScriptFunction* func, s32 begin_index, s32 num_index);
    s32 GetIndex(s32 type, u32 id);
    asIScriptFunction* GetFunc(s32 type, s32 index);
    asIScriptFunction* GetFunc(s32 type, u32 id);
    u32 GetID(s32 type, asIScriptFunction* func, s32 begin_index, s32 num_index);
    u32 GetID(s32 type, s32 index);
    s32 Size();
    s32 TypeSize(s32 type);
    bool Notice(s32 type, s32 begin_index, s32 num_index);
    bool NoticeAscending(s32 type, s32 begin_index, s32 num_index);
    bool NoticeDescending(s32 type, s32 begin_index, s32 num_index);

    /**
     * Calls the callbacks of `type` level by level, each level in the given index order. A native
     * that waits: each callback runs in its own context, and the next one starts once it has ended.
     */
    bool NoticeInOrder(s32 type, NoticeOrder order, s32 begin_index, s32 num_index);

    // Number of notice types, script property `TypeMax`.
    s32 TypeMax;

private:
    bool HasType(s32 type) const { return type >= 0 && static_cast<u32>(type) < m_Types.size(); }
    /** Whether `id` was given out for `type`. */
    bool IsTypeID(s32 type, u32 id) const { return id != 0 && (id & m_TypeMask) >> m_TypeShift == static_cast<u32>(type); }

    // An id is a counter and the type, each masked and shifted into place.
    u32 m_CounterMask;
    u32 m_TypeMask;
    u32 m_CounterShift;
    u32 m_TypeShift;
    u32 pad_1C;
    // The state of the notice in progress (NoticeInOrder).
    s32 m_NoticeState;
    s32 m_NoticeStep;
    bool m_NoticeLevelValid;
    s32 m_NoticeLevel;
    s32 m_NoticeIndex;
    s32 m_NoticeBegin;
    s32 m_NoticeNum;
    // The context running the callback of the notice in progress.
    as::ContextHandle m_NoticeContext;
    Type* m_NoticeType;
    std::vector<Type> m_Types;
};

}  // namespace notice
}  // namespace util
}  // namespace as
