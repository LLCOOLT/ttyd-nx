#pragma once

// The check of the cases the pipe links set up (RTTI wld::fld::cases::Check_Dokan).

#include <stddef.h>

#include "wld/fld/cases/obj.h"

namespace wld {
namespace fld {
namespace cases {

/** The case of a pipe: Mario goes down on it, or walks into one on its side. */
class Check_Dokan : public ObjCheck {
public:
    /**
     * The parameters of a pipe's case (RTTI wld::fld::cases::Check_Dokan::Param; filled in by
     * LinkDokan::entry).
     */
    struct Param {
        s32 m_LinkType;    // 0x00: the link's LINK_TYPE_*
        f32 m_Direction;   // 0x04: LinkNode::getDirection
        char m_Kind[0x20];  // 0x08: the link's kind, cut to 31 bytes
    };

    bool check(Obj* obj, chr::Chr* chr) override;

    /** The down pipes ("土管：下", "背景土管：下"): the access over the pipe. */
    static bool _checkDown(Obj* obj, chr::Chr* chr);
    /** The side pipes ("土管：横"): the player walks into the pipe facing its direction. */
    bool _checkSide(Obj* obj, chr::Chr* chr);
};
static_assert(sizeof(Check_Dokan::Param) == 0x28, "Check_Dokan::Param layout");
static_assert(offsetof(Check_Dokan::Param, m_Kind) == 0x8, "Check_Dokan::Param layout");

}  // namespace cases
}  // namespace fld
}  // namespace wld
