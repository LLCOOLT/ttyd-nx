#pragma once

// The check of the cases the bero links set up (RTTI wld::fld::cases::Check_Bero).

#include "wld/fld/cases/obj.h"

namespace wld {
namespace fld {
namespace cases {

/** The case of a map's edge or stairs: Mario walks into the link. */
class Check_Bero : public ObjCheck {
public:
    bool check(Obj* obj, chr::Chr* chr) override;
};

}  // namespace cases
}  // namespace fld
}  // namespace wld
