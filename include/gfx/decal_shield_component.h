#pragma once

// gfx::DecalShieldComponent (RTTI name). Only the destructor is written; the other slots are the
// base's. Member names are invented (NAME_PROVENANCE.md).

#include <string>
#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class DecalShieldComponent : public ModelComponent {
public:
    // One entry of m_Entries (0x28 bytes).
    struct Entry {
        u8 pad_0[0x10];
        std::vector<std::string> m_Names;  // 0x10
    };

    ~DecalShieldComponent() override;  // 0x71009f0d68

    u8 pad_8[0x10 - 0x8];
    std::vector<Entry> m_Entries;  // 0x10
};

}  // namespace gfx
