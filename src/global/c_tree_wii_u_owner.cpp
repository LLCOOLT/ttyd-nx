// FAKE: main reaches CTreeWiiU's vtable through the GOT even in its own unit. Under ThinLTO a definition is
// dso_local only if every module holding a copy of it is linked no later than the prevailing one (lld drops
// FinalDefinitionInLinkageUnit for the later ones); main has an available_externally copy (an inlined `new
// CTreeWiiU()`) in a module linked after c_tree_wii_u. This unit sorts right after c_tree_wii_u and makes
// that copy. Not part of main.

#include "global/c_tree_wii_u.h"

CTreeWiiU* MakeTreeVtableCopy() {
    return new CTreeWiiU();
}
