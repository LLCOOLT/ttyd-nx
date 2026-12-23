// FAKE: a second copy of the class's vtable: main reaches snd::target::FxBase's vtable and its RuntimeTypeInfo static
// (and guard) through the GOT inside fx_sample's own copies (GetRuntimeTypeInfo 0x7100868260, FxBase D2
// 0x71008682b4, FxSample ctor 0x71008677cc). Under ThinLTO a definition is dso_local only if every module
// holding a copy is linked no later than the prevailing one; main has another LTO module with these
// copies linked after fx_sample. This unit sorts right after fx/fx_sample and makes the copies. Not part
// of main.

#include "snd/target/fx_base.h"

// A constructor call: clang emits FxBase's vtable, GetRuntimeTypeInfo and its static here.
snd::target::FxBase* MakeTargetFxBaseCopy() {
    return new snd::target::FxBase();
}
