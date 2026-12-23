#pragma once

// The check of the cases the door links set up (RTTI wld::fld::cases::Check_Door).

#include <stddef.h>

#include "wld/fld/cases/obj.h"

namespace wld {
namespace fld {
namespace cases {

class Check_Door : public ObjCheck {
public:
    // The parameters of a door's case (RTTI wld::fld::cases::Check_Door::Param; 0xc bytes, cleared
    // by LinkDoor::entry, 0x710057a0a0).
    struct Param {
        // Set member by member (main's LinkDoor::entry clears 0x8 with a 16-bit store, leaving
        // the padding alone), so no value-initialization.
        u32 pad_0[2] = {};
        bool m_Touching = false;  // 0x8: touched last frame
        u8 m_Entered = 0;         // 0x9: the touch that started at the last change
    };

    void onEntry(Obj* obj) override;               // 0x7100570920
    bool check(Obj* obj, chr::Chr* chr) override;  // 0x71005709ac
};
static_assert(sizeof(Check_Door::Param) == 0xc, "Check_Door::Param layout");
static_assert(offsetof(Check_Door::Param, m_Entered) == 0x9, "Check_Door::Param layout");

}  // namespace cases
}  // namespace fld
}  // namespace wld
