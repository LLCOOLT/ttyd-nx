#pragma once

// A script-visible reference to a running effect (script type eft::Handle, 0x18 bytes). It stays
// valid while the effect keeps the id it had when the handle was taken.

#include "eft/effect.h"
#include "types.h"

namespace eft {

class Handle {
public:
    bool isValid() const { return m_Effect != nullptr && m_Effect->m_Id == m_Id; }

    Effect* m_Effect;
    s32 m_Id;
    u8 pad_0c[0x18 - 0xc];
};

}  // namespace eft
