// The script namespace `fade`: the screen fades of each channel (fade::Manager).

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "fade/fade.h"
#include "math/vector.h"
#include "script/game.h"

using fade::g_Manager;

/** Whether a fade is under way on channel `ch`. */
static bool IsRun(s32 ch) {
    as::Context::current()->done();
    fade::Fade* fade = g_Manager->getFade(ch);
    return fade != nullptr ? !fade->isEnd() : false;
}

/** Whether the fade of channel `ch` is over, or there is none. */
static bool IsEnd(s32 ch) {
    as::Context::current()->done();
    fade::Fade* fade = g_Manager->getFade(ch);
    return fade != nullptr ? fade->isEnd() : true;
}

/** Whether channel `ch` has a fade, finished or not. */
static bool IsExec(s32 ch) {
    as::Context::current()->done();
    return g_Manager->getFade(ch) != nullptr;
}

/** Waits until the fade of channel `ch` is over. */
static void WaitFade(s32 ch) {
    fade::Fade* fade = g_Manager->getFade(ch);
    bool running = fade != nullptr ? !fade->isEnd() : false;
    as::Context* context = as::Context::current();
    if (running) {
        context->wait();
    } else {
        context->done();
    }
}

/** Ends the fade of channel `ch` at once. */
static void Clear(s32 ch) {
    g_Manager->clear(ch);
    as::Context::current()->done();
}

/** Takes away what the fade of channel `ch` draws, but keeps the fade. */
static void Hide(s32 ch) {
    fade::Manager* manager = g_Manager;
    if (manager->getFade(ch) != nullptr && manager->getFade(ch)->getSub() != nullptr) {
        manager->getFade(ch)->getSub()->kill();
    }
    as::Context::current()->done();
}

/** Fades the screen to black within `msec` milliseconds, around the point `center`. */
static void Fadeout(s32 ch, s32 msec, math::Vec3 center) {
    g_Manager->runOrNext(ch, "black_out", msec, center);
    as::Context::current()->done();
}

/** Fades the screen in from black within `msec` milliseconds, around the point `center`. */
static void Fadein(s32 ch, s32 msec, math::Vec3& center) {
    g_Manager->runOrNext(ch, "black_in", msec, center);
    as::Context::current()->done();
}

/** Runs the fade `name` within `msec` milliseconds, around the point `center`. */
static void Run(s32 ch, const as::string& name, s32 msec, math::Vec3 center) {
    g_Manager->runOrNext(ch, name.c_str(), msec, center);
    as::Context::current()->done();
}

/** Chooses the fade that the next fade on channel `ch` is replaced with. */
static void NextRun(s32 ch, const as::string& name, s32 msec) {
    g_Manager->setNextRun(ch, name.c_str(), msec);
    as::Context::current()->done();
}

/** How long the fade of channel `ch` takes. */
static f32 GetFadeLength(s32 ch) {
    fade::Fade* fade = g_Manager->getFade(ch);
    return fade != nullptr ? fade->getTime() : 0.0f;
}

/** Lets the fade of channel `ch` skip to its end. */
static void cancel(s32 ch) {
    fade::Fade* fade = g_Manager->getFade(ch);
    if (fade != nullptr) {
        fade->skip();
    }
}

/** Whether the model fade of channel `ch` still runs its first animation. */
static bool isLoop(s32 ch) {
    fade::Fade* fade = g_Manager->getFade(ch);
    return fade != nullptr ? fade->isLoop() : false;
}

/** Sets the point around which the fade of channel `ch` runs. */
static void SetCenter(s32 ch, math::Vec3 center) {
    fade::Fade* fade = g_Manager->getFade(ch);
    if (fade != nullptr) {
        fade->setCenter(reinterpret_cast<const f32*>(&center));
    }
    as::Context::current()->done();
}

/** Whether no fade covers the screen. */
static bool isBright() {
    return g_Manager->isBright();
}

/** Whether channel `ch` does not cover the screen. */
static bool isBright(s32 ch) {
    fade::Fade* fade = g_Manager->getFade(ch);
    if (fade == nullptr || (fade->m_Type == fade::FADE_TYPE_IN && fade->isEnd())) {
        return true;
    }
    return false;
}

/** The name of the fade on channel `ch`, empty when there is none. */
static as::string getName(s32 ch) {
    fade::Fade* fade = g_Manager->getFade(ch);
    if (fade != nullptr) {
        return as::string(fade->m_Name.c_str());
    }
    return as::string("");
}

/** Keeps the "now loading" sign away the next time the game loads behind a fade. */
static void DisableNextNowLoading() {
    g_Manager->m_NoNowLoading = true;
    as::Context::current()->done();
}

/** The script API. */
static as::RegisterGlobalProperty s_CH_Field("fade", "const as_s32 CH_Field", &fade::CH_Field);
static as::RegisterGlobalProperty s_CH_System("fade", "const as_s32 CH_System", &fade::CH_System);
static as::RegisterGlobalProperty s_CH_Cinema("fade", "const as_s32 CH_Cinema", &fade::CH_Cinema);
static as::RegisterGlobalProperty s_CH_Skip("fade", "const as_s32 CH_Skip", &fade::CH_Skip);
static as::RegisterGlobalProperty s_CH_Event("fade", "const as_s32 CH_Event", &fade::CH_Event);
static as::RegisterGlobalProperty s_CH_Max("fade", "const as_s32 CH_Max", &fade::CH_Max);
static as::RegisterGlobalProperty s_FADE_TIME_SLOW("fade", "int FADE_TIME_SLOW", &fade::FADE_TIME_SLOW);
static as::RegisterGlobalProperty s_FADE_TIME_NORMAL("fade", "int FADE_TIME_NORMAL", &fade::FADE_TIME_NORMAL);
static as::RegisterGlobalProperty s_FADE_TIME_FAST("fade", "int FADE_TIME_FAST", &fade::FADE_TIME_FAST);
static as::RegisterGlobalProperty s_FADE_TIME_VERY_FAST("fade", "int FADE_TIME_VERY_FAST", &fade::FADE_TIME_VERY_FAST);
static as::RegisterGlobalProperty s_FADE_TIME_IMMEDIATE("fade", "int FADE_TIME_IMMEDIATE", &fade::FADE_TIME_IMMEDIATE);
static as::RegisterGlobalFunction s_IsRun("fade", asFUNCTION(IsRun), "bool IsRun(int ch)");
static as::RegisterGlobalFunction s_IsEnd("fade", asFUNCTION(IsEnd), "bool IsEnd(int ch)");
static as::RegisterGlobalFunction s_IsExec("fade", asFUNCTION(IsExec), "bool IsExec(int ch)");
static as::RegisterGlobalFunction s_WaitFade("fade", asFUNCTION(WaitFade), "void WaitFade(int ch)");
static as::RegisterGlobalFunction s_Clear("fade", asFUNCTION(Clear), "void Clear(int ch)");
static as::RegisterGlobalFunction s_Hide("fade", asFUNCTION(Hide), "void Hide(int ch)");
static as::RegisterGlobalFunction s_Fadeout("fade", asFUNCTION(Fadeout), "void Fadeout(int ch, int msec, math::Vec3 center = math::Vec3())");
static as::RegisterGlobalFunction s_Fadein("fade", asFUNCTION(Fadein), "void Fadein(int ch, int msec, math::Vec3& center = math::Vec3())");
static as::RegisterGlobalFunction s_Run("fade", asFUNCTION(Run), "void Run(int ch, const string& name, int msec, math::Vec3 center = math::Vec3(0.0f, 0.0f, 0.0f))");
static as::RegisterGlobalFunction s_NextRun("fade", asFUNCTION(NextRun), "void NextRun(int ch, const string& name, int msec)");
static as::RegisterGlobalFunction s_GetFadeLength("fade", asFUNCTION(GetFadeLength), "as_f32 GetFadeLength(int ch)");
static as::RegisterGlobalFunction s_cancel("fade", asFUNCTION(cancel), "void cancel(int ch)");
static as::RegisterGlobalFunction s_isLoop("fade", asFUNCTION(isLoop), "bool isLoop(int ch)");
static as::RegisterGlobalFunction s_SetCenter("fade", asFUNCTION(SetCenter), "void SetCenter(int ch, math::Vec3 center)");
static as::RegisterGlobalFunction s_isBright("fade", asFUNCTIONPR(isBright, (), bool), "bool isBright()");
static as::RegisterGlobalFunction s_isBright2("fade", asFUNCTIONPR(isBright, (s32), bool), "bool isBright(int ch)");
static as::RegisterGlobalFunction s_getName("fade", asFUNCTION(getName), "string getName(int ch)");
static as::RegisterGlobalFunction s_DisableNextNowLoading("fade", asFUNCTION(DisableNextNowLoading), "void DisableNextNowLoading()");
