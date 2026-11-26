#pragma once

// The check of the cases the bero links set up (RTTI wld::fld::cases::Check_Bero).

#include "wld/fld/cases/obj.h"

namespace wld {
namespace fld {
namespace cases {

class Check_Bero : public ObjCheck {
public:
    bool check(Obj* obj, chr::Chr* chr) override;  // 0x710056fe8c
};

}  // namespace cases
}  // namespace fld
}  // namespace wld
