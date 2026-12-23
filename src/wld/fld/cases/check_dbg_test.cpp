// The check of the cases cases::DbgEntryTest sets up: wld::fld::cases::Check_DbgTest.

#include "script/game.h"

namespace wld {
namespace fld {
namespace cases {

/** Always true: the case fires at once. */
bool Check_DbgTest::check(Obj* obj, chr::Chr* chr) {
    return true;
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
