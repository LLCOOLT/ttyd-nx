// FAKE: this file is not part of the game. It is a second place that makes a CTreeWiiU; without it the table of the
// class's virtual functions would be reached in another way than in the original.

#include "global/c_tree_wii_u.h"

/** An empty collision tree. Nothing calls this. */
CTreeWiiU* MakeTreeVtableCopy() {
    return new CTreeWiiU();
}
