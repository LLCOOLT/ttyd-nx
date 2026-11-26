#pragma once

// A script-visible reference to a running effect (script type eft::Handle, 0x18 bytes). It stays
// valid while the effect keeps the id it had when the handle was taken.

#include "eft/effect.h"
#include "types.h"

namespace eft {

class Handle {
public:
    // The script's constructor. Declaring it makes the class non-POD for layout, so copies by
    // assignment move only the 0x14 bytes of members (the script's opAssign).
    Handle() : m_Effect(nullptr), m_Id(0) {}
    Handle(Effect* effect, s32 id) : m_Effect(effect), m_Id(id) {}

    bool isValid() const { return m_Effect != nullptr && m_Effect->m_Id == m_Id; }
    // The script's opEquals: the same effect object, whatever the ids.
    bool operator==(const Handle& h) const { return m_Effect == h.m_Effect; }

    Effect* m_Effect;
    s32 m_Id;
    // Copied by the script's opAssign (0x14 bytes); the rest of the 0x18 is tail padding.
    u8 pad_0c[0x14 - 0xc];
};

}  // namespace eft
