#pragma once

// The puni squad manager (RTTI wld::fld::sentai::puni::Manager; vtable 0x7100efc258, destructors
// 0x7100a2df6c, 0x7100a2e000), which moves the characters of the puni system. The field manager
// holds it (wld::fld::Manager::m_PuniManager). Only what the mri natives call is declared; the
// method names are invented.

#include "types.h"

namespace mri {
struct Puni;
}

namespace wld {
namespace fld {
namespace sentai {
namespace puni {

class Manager {
public:
    virtual ~Manager();

    // Moves `puni` by its velocity against the map (0x7100a2e884).
    void move(mri::Puni* puni, s32 mode);
    // Turns `puni` to face the way it moves (0x7100a3003c).
    void turn(mri::Puni* puni);
};

}  // namespace puni
}  // namespace sentai
}  // namespace fld
}  // namespace wld
