// The script namespace `chr`: a character's sound effects and footsteps.

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

namespace snd {
// The script type snd::VoiceHandle (not mapped yet).
class VoiceHandle;
}  // namespace snd

#define HIDDEN __attribute__((visibility("hidden")))

// FAKE: natives not decompiled yet, declared for their registration records.
HIDDEN snd::VoiceHandle PlaySE(ChrHandle, as::string, f32);
HIDDEN snd::VoiceHandle PlaySE(ChrHandle, as::string, as::string, f32);
HIDDEN snd::VoiceHandle PlaySE(ChrHandle, as::string, f32, f32);
HIDDEN snd::VoiceHandle PlaySE(ChrHandle, as::string, as::string, f32, f32);
HIDDEN void StopSE(ChrHandle);
HIDDEN void StopSE(ChrHandle, as::string);
HIDDEN void SetVolumeSE(ChrHandle, f32, f32);
HIDDEN void SetActorVolumeSE(ChrHandle, f32, f32);
HIDDEN void SetSoundSignalAddName(ChrHandle, as::string);
HIDDEN void SetSoundSignalCtrlNameNoPlay(ChrHandle, as::string, bool);
HIDDEN void StopSoundSignal(ChrHandle, f32);
HIDDEN void EnableSoundSignal(ChrHandle);
HIDDEN void DisableSoundSignal(ChrHandle);
HIDDEN void PlayJump(ChrHandle);
HIDDEN void PlayLanding(ChrHandle);
HIDDEN void PlayLandingSE(ChrHandle);
HIDDEN void EnableHidingSE(ChrHandle);
HIDDEN void DisableHidingSE(ChrHandle);
HIDDEN void StopAllSE(ChrHandle, f32);
HIDDEN void SoundTriggerSetString(ChrHandle, as::string);
HIDDEN bool IsFootstepsTiming(ChrHandle);

static as::RegisterGlobalFunction s_PlaySE("chr", asFUNCTIONPR(PlaySE, (ChrHandle, as::string, f32), snd::VoiceHandle), "snd::VoiceHandle PlaySE(Handle handle, ::string flagname, f32 vol=1.0f)");
static as::RegisterGlobalFunction s_PlaySE2("chr", asFUNCTIONPR(PlaySE, (ChrHandle, as::string, as::string, f32), snd::VoiceHandle), "snd::VoiceHandle PlaySE(Handle handle, ::string name, ::string flagname, f32 vol=1.0f)");
static as::RegisterGlobalFunction s_PlaySE3("chr", asFUNCTIONPR(PlaySE, (ChrHandle, as::string, f32, f32), snd::VoiceHandle), "snd::VoiceHandle PlaySE(Handle handle, ::string flagname, f32 vol, f32 fade)");
static as::RegisterGlobalFunction s_PlaySE4("chr", asFUNCTIONPR(PlaySE, (ChrHandle, as::string, as::string, f32, f32), snd::VoiceHandle), "snd::VoiceHandle PlaySE(Handle handle, ::string name, ::string flagname, f32 vol, f32 fade)");
static as::RegisterGlobalFunction s_StopSE("chr", asFUNCTIONPR(StopSE, (ChrHandle), void), "void StopSE(Handle handle)");
static as::RegisterGlobalFunction s_StopSE2("chr", asFUNCTIONPR(StopSE, (ChrHandle, as::string), void), "void StopSE(Handle handle, ::string name)");
static as::RegisterGlobalFunction s_SetVolumeSE("chr", asFUNCTION(SetVolumeSE), "void SetVolumeSE(Handle handle, float vol, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetActorVolumeSE("chr", asFUNCTION(SetActorVolumeSE), "void SetActorVolumeSE(Handle handle, float vol, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetSoundSignalAddName("chr", asFUNCTION(SetSoundSignalAddName), "void SetSoundSignalAddName(Handle handle, ::string name)");
static as::RegisterGlobalFunction s_SetSoundSignalCtrlNameNoPlay("chr", asFUNCTION(SetSoundSignalCtrlNameNoPlay), "void SetSoundSignalCtrlNameNoPlay(Handle handle, ::string name, bool v)");
static as::RegisterGlobalFunction s_StopSoundSignal("chr", asFUNCTION(StopSoundSignal), "void StopSoundSignal(Handle handle, float fade)");
static as::RegisterGlobalFunction s_EnableSoundSignal("chr", asFUNCTION(EnableSoundSignal), "void EnableSoundSignal(Handle handle)");
static as::RegisterGlobalFunction s_DisableSoundSignal("chr", asFUNCTION(DisableSoundSignal), "void DisableSoundSignal(Handle handle)");
static as::RegisterGlobalFunction s_PlayJump("chr", asFUNCTION(PlayJump), "void PlayJump(Handle handle)");
static as::RegisterGlobalFunction s_PlayLanding("chr", asFUNCTION(PlayLanding), "void PlayLanding(Handle handle)");
static as::RegisterGlobalFunction s_PlayLandingSE("chr", asFUNCTION(PlayLandingSE), "void PlayLandingSE(Handle handle)");
static as::RegisterGlobalFunction s_EnableHidingSE("chr", asFUNCTION(EnableHidingSE), "void EnableHidingSE(Handle handle)");
static as::RegisterGlobalFunction s_DisableHidingSE("chr", asFUNCTION(DisableHidingSE), "void DisableHidingSE(Handle handle)");
static as::RegisterGlobalFunction s_StopAllSE("chr", asFUNCTION(StopAllSE), "void StopAllSE(Handle handle, float fade)");
static as::RegisterGlobalFunction s_SoundTriggerSetString("chr", asFUNCTION(SoundTriggerSetString), "void SoundTriggerSetString(Handle handle, ::string str)");
static as::RegisterGlobalFunction s_IsFootstepsTiming("chr", asFUNCTION(IsFootstepsTiming), "bool IsFootstepsTiming(Handle handle)");
