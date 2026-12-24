// FAKE: this file is not part of the game. A second place that makes a CTreeWiiU has the linker reach its vtable
// through a pointer everywhere, as in the game.

#include "global/c_tree_wii_u.h"

/** An empty collision tree. Nothing calls this. */
CTreeWiiU* MakeTreeVtableCopy() {
    return new CTreeWiiU();
}
