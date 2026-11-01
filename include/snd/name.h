#pragma once

// snd::Name: a name string in the sound library's memory, the base of every named sound object.
// snd::Obj adds the owner. The class names are from RTTI.

#include "snd/fnd/unique_ptr.h"
#include "types.h"

namespace snd {

// The alignment of the sound library's small allocations.
const s32 ALLOC_ALIGNMENT = 0x20;

class Name {
public:
    explicit Name(const char* name);
    virtual ~Name();

    // Copies `name` (an empty name for null).
    virtual void SetName(const char* name);
    virtual const char* GetName() const { return m_Name.get(); }

private:
    fnd::UniquePtr<char> m_Name;
};

class Obj : public Name {
public:
    Obj(void* owner, const char* name);
    ~Obj() override;

private:
    void* m_Owner;
};

}  // namespace snd
