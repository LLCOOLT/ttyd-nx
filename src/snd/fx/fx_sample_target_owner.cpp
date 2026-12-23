// FAKE: this unit is not part of the original. It holds one more copy of snd::target::FxBase's vtable and
// type identity, linked after the one of fx/fx_sample.cpp, so that fx_sample reaches them through the
// global offset table, as the original does.

#include "snd/target/fx_base.h"

/** A constructor call, for which FxBase's vtable and type identity are put into this file. */
snd::target::FxBase* MakeTargetFxBaseCopy() {
    return new snd::target::FxBase();
}
