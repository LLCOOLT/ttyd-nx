// The script namespace `snd::def`: the sound data's named numbers.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "snd/data/data.h"

/** The sound setting `name` as a number, 0 when there is none. */
static f32 GetDefineValue(const as::string& name) {
    const snd::data::DefineData* data = snd::data::GetDefineData(name.c_str());
    f32 value = data != nullptr ? data->value.f : 0.0f;
    as::Context::current()->done();
    return value;
}

static as::RegisterNamespace s_Namespace("snd::def");
static as::RegisterGlobalFunction s_GetDefineValue("snd::def", asFUNCTION(GetDefineValue), "as_f32 GetDefineValue(const string& name)");
