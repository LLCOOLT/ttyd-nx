// The script namespace `snd::evt`: sound events.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "snd/snd.h"

/** Sets the sound event flag `flag_name`. */
static void SetEventValue(const as::string& flag_name, s32 val) {
    snd::evt::SetEventValue(flag_name.c_str(), val);
    as::Context::current()->done();
}

/** The value of the sound event flag `flag_name`. */
static s32 GetEventValue(const as::string& flag_name) {
    s32 result = snd::evt::GetEventValue(flag_name.c_str());
    as::Context::current()->done();
    return result;
}

/** Runs the sound event `event` and gives its handle. */
static snd::EventHandle Run(const as::string& event) {
    snd::EventHandle result = snd::evt::Run(event.c_str());
    as::Context::current()->done();
    return result;
}

static as::RegisterNamespace s_Namespace("snd::evt");
static as::RegisterGlobalFunction s_SetEventValue("snd::evt", asFUNCTION(SetEventValue), "void SetEventValue(const string& flag_name, as_s32 val)");
static as::RegisterGlobalFunction s_GetEventValue("snd::evt", asFUNCTION(GetEventValue), "as_s32 GetEventValue(const string& flag_name)");
static as::RegisterGlobalFunction s_Run("snd::evt", asFUNCTION(Run), "EventHandle Run(const string& event)");
