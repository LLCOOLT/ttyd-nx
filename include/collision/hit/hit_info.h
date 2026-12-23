#pragma once

// A hit record of a collision object (RTTI: collision::hit::HitInfoUnit, 0x28 bytes): which of the
// object's shapes touched which other shape, the state of the contact and what the hit test found
// (a util::DynamicTuple: a ResultAreaHit, a ResultMeshHit, ...). Each object keeps a pool of them
// (util::FastAllocMini<HitInfoUnit, 0>) with the list of those in use (HitInfoList). The names
// HitInfo and HitInfoList are invented (NAME_PROVENANCE.md); HitInfo comes from the
// std::function<bool(const HitInfo&)> the field's queries pass.

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "collision/dynamic_tuple.h"
#include "collision/fast_alloc.h"
#include "types.h"

namespace collision {
namespace hit {

struct ShapeObj;

// The states a contact goes through each frame (HitInfoList::update).
enum HitState {
    HIT_STATE_NONE = 0,
    HIT_STATE_ENTER = 1,
    HIT_STATE_STAY = 2,
    HIT_STATE_LEAVE = 3,
    HIT_STATE_DEAD = 4,  // removed by update
};

// What ResultAreaHit::m_Type and getType tell apart.
enum HitType {
    HIT_TYPE_SHAPE = 1,  // no result of its own
    HIT_TYPE_MESH = 2,   // a ResultMeshHit
};

// A record's hit result: owned like a unique_ptr, cloned when the record is copied.
class HitResultPtr {
public:
    using pointer = util::DynamicTuple::DynamicTupleBase*;

    HitResultPtr() : m_Ptr() {}
    HitResultPtr(const HitResultPtr& other) : m_Ptr(other.m_Ptr != nullptr ? other.m_Ptr->Clone() : nullptr) {}

    HitResultPtr& operator=(std::unique_ptr<util::DynamicTuple::DynamicTupleBase>&& ptr) {
        m_Ptr = std::move(ptr);
        return *this;
    }
    pointer get() const { return m_Ptr.get(); }
    pointer operator->() const { return m_Ptr.get(); }
    bool operator==(std::nullptr_t) const { return m_Ptr == nullptr; }
    bool operator!=(std::nullptr_t) const { return m_Ptr != nullptr; }

    std::unique_ptr<util::DynamicTuple::DynamicTupleBase> m_Ptr;
};

// A contact without its frame flag (0x20 bytes): what HitInfoList::entry copies a record into
// before taking a slot. The copy is defaulted: main copies the shapes, state and group as one
// 0x18-byte block, then clones the result.
class HitContact {
public:
    HitContact() : m_Self(nullptr), m_Other(nullptr), m_State(HIT_STATE_NONE), m_Group(0), m_Result() {}

    ShapeObj* m_Self;       // 0x00
    ShapeObj* m_Other;      // 0x08
    s32 m_State;            // 0x10: HitState
    u32 m_Group;            // 0x14
    HitResultPtr m_Result;  // 0x18

    // The result of type T, or null.
    template <class T>
    const T* GetResult() const {
        if (m_Result == nullptr) {
            return nullptr;
        }
        return static_cast<const T*>(m_Result->Get(typeid(T)));
    }

    // The name of the area, of the own shape when it is in group 0x200, or of the other shape's
    // object; "" when there is none (0x7100221a24).
    const std::string& getName() const;
};
static_assert(sizeof(HitContact) == 0x20, "HitContact layout");

struct ResultAreaHit;

// Defined in check_c_tree.cpp, the only module that keeps typeid(ResultAreaHit): main reads that
// typeinfo directly there (getType, getName) and through the GOT everywhere else (the thin link
// imports this function into RelayTable and the player's state manager).
template <>
const ResultAreaHit* HitContact::GetResult<ResultAreaHit>() const;

class HitInfo : public HitContact {
public:
    HitInfo() : HitContact(), m_Updated(false) {}
    HitInfo(const HitContact& contact) : HitContact(contact), m_Updated(true) {}

    // The same two shapes in the same group with an equal result (or both without one).
    bool IsSame(const HitContact& other) const {
        if (m_Self != other.m_Self || m_Other != other.m_Other || m_Group != other.m_Group) {
            return false;
        }
        const util::DynamicTuple::DynamicTupleBase* result = m_Result.get();
        const util::DynamicTuple::DynamicTupleBase* otherResult = other.m_Result.get();
        if (result == nullptr) {
            return otherResult == nullptr;
        }
        if (otherResult == nullptr) {
            return false;
        }
        return result->GetTypeList() == otherResult->GetTypeList() && result->Equals(otherResult);
    }

    // The name of the mesh part hit, or "" (0x7100221910).
    const std::string& getMeshName() const;
    // ResultAreaHit::m_Type, or HIT_TYPE_MESH / HIT_TYPE_SHAPE (0x71002219ac).
    s32 getType() const;
    bool m_Updated;  // 0x20: entered again this frame
};
static_assert(sizeof(HitInfo) == 0x28, "HitInfo layout");
static_assert(offsetof(HitInfo, m_Updated) == 0x20, "HitInfo layout");

class HitInfoUnit : public HitInfo {
public:
    HitInfoUnit(const HitContact& contact) : HitInfo(contact) {}
};
static_assert(sizeof(HitInfoUnit) == 0x28, "HitInfoUnit layout");

// The pool of an object's hit records and the records in use (ObjRoot::m_HitInfos).
class HitInfoList {
public:
    static const u32 UNIT_MAX = 0xc0;

    HitInfoList() { m_Alloc.Initialize(UNIT_MAX, 0x20); }
    ~HitInfoList();  // 0x7100221af0

    // Adds `info`, or marks the record of the same contact as entered again (0x7100221c50).
    void entry(const HitContact& info);
    // Moves every record on to its next state and removes the dead ones (0x7100221f60).
    void update();
    // The first record `pred` accepts, or null (0x7100222110).
    const HitInfo* find(std::function<bool(const HitInfo&)> pred) const;
    // The records in use (inlined at the link).
    const std::vector<HitInfoUnit*>& getUnits() const;

    util::FastAllocMini<HitInfoUnit, 0> m_Alloc;  // 0x00
    std::vector<HitInfoUnit*> m_Units;           // 0x28
};
static_assert(sizeof(HitInfoList) == 0x40, "HitInfoList layout");

}  // namespace hit
}  // namespace collision
