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
    // FAKE: leaves the members as they are (docs/FAKES.md): eft::EffectTarget's handle is
    // assigned before anything reads it, and main has no store clearing it first.
    struct NoInit {};
    explicit Handle(NoInit) {}

    bool isValid() const { return m_Effect != nullptr && m_Effect->m_Id == m_Id; }
    // The script's opEquals: the same effect object, whatever the ids.
    bool operator==(const Handle& h) const { return m_Effect == h.m_Effect; }

    // FAKE: the same 0x14-byte copy as `*this = h`, written as a 16-byte and a 4-byte piece: a single
    // copy right after the call that returned `h` comes out tail first; main copies it from the
    // start (see docs/FAKES.md).
    void assignInPieces(const Handle& h) {
        __builtin_memcpy(this, &h, 0x10);
        __builtin_memcpy(reinterpret_cast<u8*>(this) + 0x10, reinterpret_cast<const u8*>(&h) + 0x10, 4);
    }

    Effect* m_Effect;
    s32 m_Id;
    // Copied by the script's opAssign (0x14 bytes); the rest of the 0x18 is tail padding.
    u8 pad_0c[0x14 - 0xc];
};

}  // namespace eft
