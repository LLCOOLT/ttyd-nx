#pragma once

// The check of the cases the door links set up (RTTI wld::fld::cases::Check_Door).

#include <stddef.h>

#include "wld/fld/cases/obj.h"

namespace wld {
namespace fld {
namespace cases {

/** The case of a door: Mario pushes it. */
class Check_Door : public ObjCheck {
public:
    /**
     * The parameters of a door's case (RTTI wld::fld::cases::Check_Door::Param; 0xc bytes, cleared
     * by LinkDoor::entry).
     */
    struct Param {
        u32 reserved_0[2] = {};
        bool m_Touching = false;  // 0x8: touched last frame
        u8 m_Entered = 0;         // 0x9: the touch that started at the last change
    };

    void onEntry(Obj* obj) override;
    bool check(Obj* obj, chr::Chr* chr) override;
};
static_assert(sizeof(Check_Door::Param) == 0xc, "Check_Door::Param layout");
static_assert(offsetof(Check_Door::Param, m_Entered) == 0x9, "Check_Door::Param layout");

}  // namespace cases
}  // namespace fld
}  // namespace wld
