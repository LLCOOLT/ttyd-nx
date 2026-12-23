// The script namespace `snd::dispos`: the sound set-up of a map.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "pouch/pouch.h"
#include "snd/snd.h"

/** Loads the sounds of the map `name`. */
static void SetupGroup(const as::string& name) {
    snd::dispos::SetupGroup(name.c_str());
    as::Context::current()->done();
}

/** Loads the sounds of the loaded map and waits until they are ready. */
static void SetupGroup() {
    if (as::Context::running()->isFirstCall()) {
        snd::dispos::SetupGroup(pouch::g_PouchData->mapName.c_str());
    }
    bool finished = snd::dispos::IsReadyGroup();
    as::Context* context = as::Context::current();
    if (finished) {
        context->done();
    } else {
        context->wait();
    }
}

/** Plays the music of the map `name`. */
static void PlayBGM(const as::string& name, f32 fade) {
    snd::dispos::PlayBGM(name.c_str(), fade);
    as::Context::current()->done();
}

/** Plays the music of the loaded map. */
static void PlayBGM(f32 fade) {
    snd::dispos::PlayBGM(pouch::g_PouchData->mapName.c_str(), fade);
    as::Context::current()->done();
}

/** Plays the environment music of the map `name`. */
static void PlayEnvBGM(const as::string& name) {
    snd::dispos::PlayEnvBGM(name.c_str());
    as::Context::current()->done();
}

/** Plays the environment music of the loaded map. */
static void PlayEnvBGM() {
    snd::dispos::PlayEnvBGM(pouch::g_PouchData->mapName.c_str());
    as::Context::current()->done();
}

/** Plays the environment sound of the map `name`. */
static void PlayEnv(const as::string& name) {
    snd::dispos::PlayEnv(name.c_str());
    as::Context::current()->done();
}

/** Plays the environment sound of the loaded map. */
static void PlayEnv() {
    snd::dispos::PlayEnv(pouch::g_PouchData->mapName.c_str());
    as::Context::current()->done();
}

/** Plays the wind sound of the map `name`. */
static void PlayWind(const as::string& name) {
    snd::dispos::PlayWind(name.c_str());
    as::Context::current()->done();
}

/** Plays the wind sound of the loaded map. */
static void PlayWind() {
    snd::dispos::PlayWind(pouch::g_PouchData->mapName.c_str());
    as::Context::current()->done();
}

/** Sets up the sound effects bus of the map `name`. */
static void SetupEffect(const as::string& name) {
    snd::dispos::SetupEffect(name.c_str());
    as::Context::current()->done();
}

/** Sets up the sound effects bus of the loaded map. */
static void SetupEffect() {
    snd::dispos::SetupEffect(pouch::g_PouchData->mapName.c_str());
    as::Context::current()->done();
}

/** Sets up the effect sends of the map `name`. */
static void SetupAuxBus(const as::string& name) {
    snd::dispos::SetupAuxBus(name.c_str());
    as::Context::current()->done();
}

/** Sets up the effect sends of the loaded map. */
static void SetupAuxBus() {
    snd::dispos::SetupAuxBus(pouch::g_PouchData->mapName.c_str());
    as::Context::current()->done();
}

/** Sets up the surround sound of the map `name`. */
static void SetupSurround(const as::string& name) {
    snd::dispos::SetupSurround(name.c_str());
    as::Context::current()->done();
}

/** Sets up the surround sound of the loaded map. */
static void SetupSurround() {
    snd::dispos::SetupSurround(pouch::g_PouchData->mapName.c_str());
    as::Context::current()->done();
}

/** Sets up the sound events of the loaded map. */
static void SetupEvent() {
    snd::dispos::SetupEvent(pouch::g_PouchData->mapName.c_str());
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("snd::dispos");
static as::RegisterGlobalFunction s_SetupGroup("snd::dispos", asFUNCTIONPR(SetupGroup, (const as::string&), void), "void SetupGroup(const string& name)");
static as::RegisterGlobalFunction s_SetupGroup2("snd::dispos", asFUNCTIONPR(SetupGroup, (), void), "void SetupGroup()");
static as::RegisterGlobalFunction s_PlayBGM("snd::dispos", asFUNCTIONPR(PlayBGM, (const as::string&, f32), void), "void PlayBGM(const string& name, as_f32 fade=0.0f)");
static as::RegisterGlobalFunction s_PlayBGM2("snd::dispos", asFUNCTIONPR(PlayBGM, (f32), void), "void PlayBGM(as_f32 fade=0.0f)");
static as::RegisterGlobalFunction s_PlayEnvBGM("snd::dispos", asFUNCTIONPR(PlayEnvBGM, (const as::string&), void), "void PlayEnvBGM(const string& name)");
static as::RegisterGlobalFunction s_PlayEnvBGM2("snd::dispos", asFUNCTIONPR(PlayEnvBGM, (), void), "void PlayEnvBGM()");
static as::RegisterGlobalFunction s_PlayEnv("snd::dispos", asFUNCTIONPR(PlayEnv, (const as::string&), void), "void PlayEnv(const string& name)");
static as::RegisterGlobalFunction s_PlayEnv2("snd::dispos", asFUNCTIONPR(PlayEnv, (), void), "void PlayEnv()");
static as::RegisterGlobalFunction s_PlayWind("snd::dispos", asFUNCTIONPR(PlayWind, (const as::string&), void), "void PlayWind(const string& name)");
static as::RegisterGlobalFunction s_PlayWind2("snd::dispos", asFUNCTIONPR(PlayWind, (), void), "void PlayWind()");
static as::RegisterGlobalFunction s_SetupEffect("snd::dispos", asFUNCTIONPR(SetupEffect, (const as::string&), void), "void SetupEffect(const string& name)");
static as::RegisterGlobalFunction s_SetupEffect2("snd::dispos", asFUNCTIONPR(SetupEffect, (), void), "void SetupEffect()");
static as::RegisterGlobalFunction s_SetupAuxBus("snd::dispos", asFUNCTIONPR(SetupAuxBus, (const as::string&), void), "void SetupAuxBus(const string& name)");
static as::RegisterGlobalFunction s_SetupAuxBus2("snd::dispos", asFUNCTIONPR(SetupAuxBus, (), void), "void SetupAuxBus()");
static as::RegisterGlobalFunction s_SetupSurround("snd::dispos", asFUNCTIONPR(SetupSurround, (const as::string&), void), "void SetupSurround(const string& name)");
static as::RegisterGlobalFunction s_SetupSurround2("snd::dispos", asFUNCTIONPR(SetupSurround, (), void), "void SetupSurround()");
static as::RegisterGlobalFunction s_SetupEvent("snd::dispos", asFUNCTION(SetupEvent), "void SetupEvent()");
