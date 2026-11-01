// The script namespace `mov`: movie playback (webm files) and movie textures on characters.
//
// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and data/
// lto_symbols.txt gives them stand-ins: the registration records take their addresses with
// adrp/add, as from this file.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "script/game.h"

#define HIDDEN __attribute__((visibility("hidden")))

static void Setup() {
    as::Context::current()->done();
}

static void Unset() {
    as::Context::current()->done();
}

HIDDEN bool Playback(const as::string& webm, bool disableAudio);

HIDDEN bool IsPlaying();

HIDDEN void Stop();

HIDDEN void SetTarget(u64& work, const as::string& textureName);

HIDDEN void AddRenderingTarget(wld::chr::ChrHandle handle, const as::string& textureName);

HIDDEN void RemoveRenderingTarget(wld::chr::ChrHandle handle, const as::string& textureName);

HIDDEN void Prepare(const as::string& webm, bool chromakeyMask);

HIDDEN void PrepareBackground(const as::string& webm);

HIDDEN void Start(const as::string& webm);

HIDDEN void Stop(const as::string& webm);

HIDDEN void StartAndPause(const as::string& webm);

HIDDEN void Restart(const as::string& webm);

HIDDEN bool CanStartRendering(const as::string& webm);

HIDDEN void Preload(const as::string& webm);

HIDDEN bool isReadyPreload(const as::string& webm);

HIDDEN bool isReadyPreloadAll();

HIDDEN void SetVolume(f32 vol);

// The script API.
static as::RegisterGlobalFunction s_Setup("mov", asFUNCTION(Setup), "void Setup()");
static as::RegisterGlobalFunction s_Unset("mov", asFUNCTION(Unset), "void Unset()");
static as::RegisterGlobalFunction s_Playback("mov", asFUNCTION(Playback), "bool Playback(const string &webm, bool disable_audio)");
static as::RegisterGlobalFunction s_IsPlaying("mov", asFUNCTION(IsPlaying), "bool IsPlaying()");
static as::RegisterGlobalFunction s_Stop("mov", asFUNCTIONPR(Stop, (), void), "void Stop()");
static as::RegisterGlobalFunction s_SetTarget("mov", asFUNCTION(SetTarget), "void SetTarget(as_u64& work, const string& texture_name)");
static as::RegisterGlobalFunction s_AddRenderingTarget("mov", asFUNCTION(AddRenderingTarget), "void AddRenderingTarget(chr::Handle handle, const string& texture_name)");
static as::RegisterGlobalFunction s_RemoveRenderingTarget("mov", asFUNCTION(RemoveRenderingTarget), "void RemoveRenderingTarget(chr::Handle handle, const string& texture_name)");
static as::RegisterGlobalFunction s_Prepare("mov", asFUNCTION(Prepare), "void Prepare(const string& webm, bool chromakey_mask)");
static as::RegisterGlobalFunction s_PrepareBackground("mov", asFUNCTION(PrepareBackground), "void PrepareBackground(const string &webm)");
static as::RegisterGlobalFunction s_Start("mov", asFUNCTION(Start), "void Start(const string& webm)");
static as::RegisterGlobalFunction s_Stop2("mov", asFUNCTIONPR(Stop, (const as::string&), void), "void Stop(const string& webm)");
static as::RegisterGlobalFunction s_StartAndPause("mov", asFUNCTION(StartAndPause), "void StartAndPause(const string& webm)");
static as::RegisterGlobalFunction s_Restart("mov", asFUNCTION(Restart), "void Restart(const string& webm)");
static as::RegisterGlobalFunction s_CanStartRendering("mov", asFUNCTION(CanStartRendering), "bool CanStartRendering(const string& webm)");
static as::RegisterGlobalFunction s_Preload("mov", asFUNCTION(Preload), "void Preload(const string& webm)");
static as::RegisterGlobalFunction s_isReadyPreload("mov", asFUNCTION(isReadyPreload), "bool isReadyPreload(const string& webm)");
static as::RegisterGlobalFunction s_isReadyPreloadAll("mov", asFUNCTION(isReadyPreloadAll), "bool isReadyPreloadAll()");
static as::RegisterGlobalFunction s_SetVolume("mov", asFUNCTION(SetVolume), "void SetVolume(float vol)");
