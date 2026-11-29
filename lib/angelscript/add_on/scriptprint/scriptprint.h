// TTYD: added file. A game add-on that registers put(), printf() and sprintf() for the scripts.
// Its name is not known: the code sits between scriptbuilder and scriptstdstring in `main` and
// reports no __FILE__. In the shipped game the put() functions are empty and printf() formats
// its arguments without printing them.

#ifndef SCRIPTPRINT_H
#define SCRIPTPRINT_H

#ifndef ANGELSCRIPT_H
// Avoid having to inform include path if header is already include before
#include <angelscript.h>
#endif

BEGIN_AS_NAMESPACE

void RegisterScriptPrint(asIScriptEngine *engine);
void RegisterScriptPrint_Native(asIScriptEngine *engine);
void RegisterScriptPrint_Generic(asIScriptEngine *engine);

END_AS_NAMESPACE

#endif
