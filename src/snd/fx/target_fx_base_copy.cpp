// FAKE: this file is not part of the game. It holds one more copy of the virtual functions and the type identity of
// snd::target::FxBase, so that fx/fx_sample.cpp reaches them through a pointer, as in the game.

#include "snd/target/fx_base.h"

/** A constructor call, for which FxBase's vtable and type identity are put into this file. */
snd::target::FxBase* MakeTargetFxBaseCopy() {
    return new snd::target::FxBase();
}
