// The script namespace `chr`: emotion balloons ("!" and "?"), sound and effect switches and their
// labels.

#include <cstring>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "eft/effect.h"
#include "eft/emitter.h"
#include "eft/manager.h"
#include "gfx/cam/viewproj.h"
#include "gfx/camera.h"
#include "math/vector.h"
#include "script/game.h"
#include "snd/snd.h"
#include "sys/time/manager.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

// Kept (possibly original): hidden visibility: main reaches these directly, as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

/** Moves the icon that shows a character can be spoken to. */
static void SetBalloonOffset(ChrHandle handle, math::Vec3 offset) {
    math::Vec3 balloonOffset = offset;
    handle->m_TalkableIconOffset = balloonOffset;
    as::Context::current()->done();
}

/** Sets the volume of a character's footsteps. */
static void SetVolumeFootstepSE(ChrHandle handle, f32 vol) {
    handle->m_FootstepSEVolume = vol;
    as::Context::current()->done();
}

/** The volume of a character's footsteps. */
static f32 GetVolumeFootstepSE(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_FootstepSEVolume;
}

/** Sets how muffled a character's footsteps sound. */
static void SetLpfFootstepSE(ChrHandle handle, f32 lpf) {
    handle->m_FootstepSELpf = lpf;
    as::Context::current()->done();
}

/** How muffled a character's footsteps sound. */
static f32 GetLpfFootstepSE(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_FootstepSELpf;
}

/** Turns on a character's own sounds: footsteps, jumping and landing. */
static void EnableSE(ChrHandle handle) {
    handle->m_SE = true;
    handle->m_FootstepSE = true;
    handle->m_FootstepSESub = true;
    handle->m_LandingSE = true;
    handle->m_JumpSE = true;
    as::Context::current()->done();
}

/** Turns off a character's own sounds: footsteps, jumping and landing. */
static void DisableSE(ChrHandle handle) {
    handle->m_SE = false;
    handle->m_FootstepSE = false;
    handle->m_FootstepSESub = false;
    handle->m_LandingSE = false;
    handle->m_JumpSE = false;
    as::Context::current()->done();
}

/**
 * Turns on the effects of a character's footsteps, jumps and landings, and those of the ground it moves on.
 */
static void EnableEffect(ChrHandle handle) {
    handle->m_FootstepEffect = true;
    handle->m_LandingEffect = true;
    handle->m_JumpEffect = true;
    handle->m_MainLoopEffect = true;
    as::Context::current()->done();
}

/**
 * Turns off the effects of a character's footsteps, jumps and landings, and those of the ground it moves on.
 */
static void DisableEffect(ChrHandle handle) {
    handle->m_FootstepEffect = false;
    handle->m_LandingEffect = false;
    handle->m_JumpEffect = false;
    handle->m_MainLoopEffect = false;
    as::Context::current()->done();
}

/** Turns on the sounds and effects of the ground that a character moves on or stands in, such as water. */
static void EnableMainLoopEffect(ChrHandle handle) {
    handle->m_MainLoopEffect = true;
    as::Context::current()->done();
}

/** Turns off the sounds and effects of the ground that a character moves on or stands in, such as water. */
static void DisableMainLoopEffect(ChrHandle handle) {
    handle->m_MainLoopEffect = false;
    as::Context::current()->done();
}

/** Whether a character's footsteps can be heard. */
static bool IsEnabledFootstepSE(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_FootstepSE;
}

/** Turns on the sound of a character's footsteps. */
static void EnableFootstepSE(ChrHandle handle) {
    handle->m_FootstepSE = true;
    handle->m_FootstepSESub = true;
    as::Context::current()->done();
}

/** Turns off the sound of a character's footsteps. */
static void DisableFootstepSE(ChrHandle handle) {
    handle->m_FootstepSE = false;
    handle->m_FootstepSESub = false;
    as::Context::current()->done();
}

/** Whether a character's footsteps leave an effect. */
static bool IsEnabledFootstepEffect(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_FootstepEffect;
}

/** Turns on the effect of a character's footsteps. */
static void EnableFootstepEffect(ChrHandle handle) {
    handle->m_FootstepEffect = true;
    as::Context::current()->done();
}

/** Turns off the effect of a character's footsteps. */
static void DisableFootstepEffect(ChrHandle handle) {
    handle->m_FootstepEffect = false;
    as::Context::current()->done();
}

/** Whether a character's landing can be heard. */
static bool IsEnabledLandingSE(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_LandingSE;
}

/** Turns on the sound of a character's landing. */
static void EnableLandingSE(ChrHandle handle) {
    handle->m_LandingSE = true;
    as::Context::current()->done();
}

/** Turns off the sound of a character's landing. */
static void DisableLandingSE(ChrHandle handle) {
    handle->m_LandingSE = false;
    as::Context::current()->done();
}

/** Whether a character's landing leaves an effect. */
static bool IsEnabledLandingEffect(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_LandingEffect;
}

/** Turns on the effect of a character's landing. */
static void EnableLandingEffect(ChrHandle handle) {
    handle->m_LandingEffect = true;
    as::Context::current()->done();
}

/** Turns off the effect of a character's landing. */
static void DisableLandingEffect(ChrHandle handle) {
    handle->m_LandingEffect = false;
    as::Context::current()->done();
}

/** Whether a character's jump can be heard. */
static bool IsEnabledJumpSE(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_JumpSE;
}

/** Turns on the sound of a character's jump. */
static void EnableJumpSE(ChrHandle handle) {
    handle->m_JumpSE = true;
    as::Context::current()->done();
}

/** Turns off the sound of a character's jump. */
static void DisableJumpSE(ChrHandle handle) {
    handle->m_JumpSE = false;
    as::Context::current()->done();
}

/** Whether a character's jump leaves an effect. */
static bool IsEnabledJumpEffect(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_JumpEffect;
}

/** Turns on the effect of a character's jump. */
static void EnableJumpEffect(ChrHandle handle) {
    handle->m_JumpEffect = true;
    as::Context::current()->done();
}

/** Turns off the effect of a character's jump. */
static void DisableJumpEffect(ChrHandle handle) {
    handle->m_JumpEffect = false;
    as::Context::current()->done();
}

/** Whether a character can be heard going into something such as water. */
static bool IsEnabledInSE(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_InSE;
}

/** Turns on the sound of a character going into something such as water. */
static void EnableInSE(ChrHandle handle) {
    handle->m_InSE = true;
    as::Context::current()->done();
}

/** Turns off the sound of a character going into something such as water. */
static void DisableInSE(ChrHandle handle) {
    handle->m_InSE = false;
    as::Context::current()->done();
}

/** Whether there is an effect when a character goes into something such as water. */
static bool IsEnabledInEffect(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_InEffect;
}

/** Turns on the effect of a character going into something such as water. */
static void EnableInEffect(ChrHandle handle) {
    handle->m_InEffect = true;
    as::Context::current()->done();
}

/** Turns off the effect of a character going into something such as water. */
static void DisableInEffect(ChrHandle handle) {
    handle->m_InEffect = false;
    as::Context::current()->done();
}

/** Whether a character can be heard coming out of something such as water. */
static bool IsEnabledOutSE(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_OutSE;
}

/** Turns on the sound of a character coming out of something such as water. */
static void EnableOutSE(ChrHandle handle) {
    handle->m_OutSE = true;
    as::Context::current()->done();
}

/** Turns off the sound of a character coming out of something such as water. */
static void DisableOutSE(ChrHandle handle) {
    handle->m_OutSE = false;
    as::Context::current()->done();
}

/** Whether there is an effect when a character comes out of something such as water. */
static bool IsEnabledOutEffect(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_OutEffect;
}

/** Turns on the effect of a character coming out of something such as water. */
static void EnableOutEffect(ChrHandle handle) {
    handle->m_OutEffect = true;
    as::Context::current()->done();
}

/** Turns off the effect of a character coming out of something such as water. */
static void DisableOutEffect(ChrHandle handle) {
    handle->m_OutEffect = false;
    as::Context::current()->done();
}

/** Whether a character can be heard moving through something such as water. */
static bool IsEnabledLoopSE(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_LoopSE;
}

/** Turns on the sound of a character moving through something such as water. */
static void EnableLoopSE(ChrHandle handle) {
    handle->m_LoopSE = true;
    as::Context::current()->done();
}

/** Turns off the sound of a character moving through something such as water. */
static void DisableLoopSE(ChrHandle handle) {
    handle->m_LoopSE = false;
    as::Context::current()->done();
}

/** Whether there is an effect while a character is in something such as water. */
static bool IsEnabledLoopEffect(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_LoopEffect;
}

/** Turns on the effects of a character moving or standing in something such as water. */
static void EnableLoopEffect(ChrHandle handle) {
    handle->m_LoopEffect = true;
    handle->m_LoopEffectSub = true;
    as::Context::current()->done();
}

/** Turns off the effects of a character moving or standing in something such as water. */
static void DisableLoopEffect(ChrHandle handle) {
    handle->m_LoopEffect = false;
    handle->m_LoopEffectSub = false;
    as::Context::current()->done();
}

/** Sets the sound of a character's landing. */
static void SetLandingSE(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        std::strcpy(chr->m_LandingSELabel, name);
    }
    as::Context::current()->done();
}

/** Sets the sound of a character going into something such as water. */
static void SetInSE(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        chr->m_InSELabel = name;
    }
    as::Context::current()->done();
}

/** Sets the sound of a character coming out of something such as water. */
static void SetOutSE(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        chr->m_OutSELabel = name;
    }
    as::Context::current()->done();
}

/** Sets the sound of a character moving through something such as water. */
static void SetLoopSE(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        chr->m_LoopSELabel = name;
    }
    as::Context::current()->done();
}

/** Sets the effect of a character's landing. */
static void SetLandingEffect(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        std::strcpy(chr->m_LandingEffectLabel, name);
    }
    as::Context::current()->done();
}

/** Sets the effect of a character going into something such as water. */
static void SetInEffect(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        chr->m_InEffectLabel = name;
    }
    as::Context::current()->done();
}

/** Sets the effect of a character coming out of something such as water. */
static void SetOutEffect(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        chr->m_OutEffectLabel = name;
    }
    as::Context::current()->done();
}

/** Sets the effect of a character moving through something such as water. */
static void SetLoopEffect(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        chr->m_LoopEffectLabel = name;
    }
    as::Context::current()->done();
}

/** Sets the effect of a character standing in something such as water. */
static void SetLoopStopEffect(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        chr->m_LoopStopEffectLabel = name;
    }
    as::Context::current()->done();
}

/** Sets the point of a character's model at which its effects appear. */
static void SetEffectLctName(ChrHandle handle, as::string name) {
    Chr* chr = handle.get();
    chr->m_EffectLctName = name.c_str();
    as::Context::current()->done();
}

/** The sound a character makes when the hammer hits it. */
static as::string GetHammerSE(ChrHandle handle) {
    as::Context::current()->done();
    return as::string(handle.get()->m_HammerSELabel);
}

/** Lets a Bob-omb puff out its breath again and again. */
static void EnableBomBreath(ChrHandle handle) {
    handle->m_BomBreath = true;
    as::Context::current()->done();
}

/** Stops the puffs of a Bob-omb's breath at once. */
static void DisableBomBreath(ChrHandle handle) {
    Chr* chr = handle.operator->();
    chr->m_BomBreath = false;
    if (chr->m_BomBreathEffect.isValid()) {
        eft::g_Manager->killEffect(chr->m_BomBreathEffect.m_Effect);
    }
    as::Context::current()->done();
}

/** The "!" and "?" balloons over a character, with their sound at its position. */
static void PlayEmotionSE(const math::Vec3& p, const char* flagName) {
    snd::fnd::Vec3 pos(p.get_x(), p.get_y(), p.get_z());
    snd::se::PlayPos("", flagName, pos, snd::Fade(0.0f), 0.0f, 1.0f);
}

/** The handle's character, or null once it is gone. */
static inline Chr* LookupChr(const ChrHandle& h) {
    if (h.m_Index == util::HANDLE_INDEX_NONE) {
        return nullptr;
    }
    util::HandleSlot& slot = util::g_HandleSlots[h.m_Type][h.m_Index];
    Chr* object = static_cast<Chr*>(slot.object);
    return slot.serial == h.m_Serial ? object : nullptr;
}

/** Shows an exclamation mark over a character for `frame` frames, with its sound unless `no_sound` is set. */
static inline void ShowBikkuri(ChrHandle handle, wld::chr::EmotionBalloonViewType view, f32 frame, bool no_sound) {
    u32 index = handle.m_Index;
    Chr::bikkuri(LookupChr(handle), view, frame);
    Chr* chr = LookupChr(handle);
    // FAKE: a re-check of the index that only GVN folds. Until then the select keeps SimplifyCFG
    // from dropping the second lookup's empty-handle edge, so the empty handle is threaded into its
    // own block and ends after the call, as in main.
    if (handle.m_Index != index) {
        chr = reinterpret_cast<Chr*>(handle.m_Object);
    }
    math::Vec3 pos = chr->m_Position;
    if (!no_sound) {
        PlayEmotionSE(pos, "SE_SYS_Exclamation");
    }
}

/** Shows a question mark over a character for `frame` frames, with its sound unless `no_sound` is set. */
static inline void ShowHatena(ChrHandle handle, wld::chr::EmotionBalloonViewType view,
                              f32 frame, bool no_sound) {
    u32 index = handle.m_Index;
    Chr::hatena(LookupChr(handle), view, frame);
    Chr* chr = LookupChr(handle);
    // FAKE: a re-check of the index that only GVN folds. Until then the select keeps SimplifyCFG
    // from dropping the second lookup's empty-handle edge, so the empty handle is threaded into its
    // own block and ends after the call, as in main.
    if (handle.m_Index != index) {
        chr = reinterpret_cast<Chr*>(handle.m_Object);
    }
    math::Vec3 pos = chr->m_Position;
    if (!no_sound) {
        PlayEmotionSE(pos, "SE_SYS_Question");
    }
}

/** Shows an exclamation mark over a character for a second. */
static void Bikkuri(ChrHandle handle, bool no_sound) {
    ShowBikkuri(handle, wld::chr::EMOTION_BALLOON_VIEW_NORMAL, 60.0f, no_sound);
    as::Context::current()->done();
}

/** Shows an exclamation mark over a character for half a second. */
static void BikkuriShort(ChrHandle handle, bool no_sound) {
    ShowBikkuri(handle, wld::chr::EMOTION_BALLOON_VIEW_NORMAL, 30.0f, no_sound);
    as::Context::current()->done();
}

/** Shows an exclamation mark over a character for `frame` frames. */
static void BikkuriEx(ChrHandle handle, f32 frame, bool no_sound) {
    ShowBikkuri(handle, wld::chr::EMOTION_BALLOON_VIEW_NORMAL, frame, no_sound);
    as::Context::current()->done();
}

/** Shows an upside-down exclamation mark at a character for a second. */
static void BikkuriUpdiseDown(ChrHandle handle, bool no_sound) {
    ShowBikkuri(handle, wld::chr::EMOTION_BALLOON_VIEW_UPSIDE_DOWN, 60.0f, no_sound);
    as::Context::current()->done();
}

/** Shows an upside-down exclamation mark at a character for half a second. */
static void BikkuriShortUpsideDown(ChrHandle handle, bool no_sound) {
    ShowBikkuri(handle, wld::chr::EMOTION_BALLOON_VIEW_UPSIDE_DOWN, 30.0f, no_sound);
    as::Context::current()->done();
}

/**
 * Shows an exclamation mark over a character for a second in the `deferred` view. Unknown: how that view
 * differs.
 */
static void BikkuriDeferred(ChrHandle handle, bool no_sound) {
    ShowBikkuri(handle, wld::chr::EMOTION_BALLOON_VIEW_DEFERRED, 60.0f, no_sound);
    as::Context::current()->done();
}

/** Shows an exclamation mark over a character for a second, in front of other things. */
static void BikkuriFront(ChrHandle handle, bool no_sound) {
    ShowBikkuri(handle, wld::chr::EMOTION_BALLOON_VIEW_FRONT, 60.0f, no_sound);
    as::Context::current()->done();
}

/** Shows a question mark over a character for a second. */
static void Hatena(ChrHandle handle, bool no_sound) {
    ShowHatena(handle, wld::chr::EMOTION_BALLOON_VIEW_NORMAL, 60.0f, no_sound);
    as::Context::current()->done();
}

/** Shows a question mark over a character for half a second. */
static void HatenaShort(ChrHandle handle, bool no_sound) {
    ShowHatena(handle, wld::chr::EMOTION_BALLOON_VIEW_NORMAL, 30.0f, no_sound);
    as::Context::current()->done();
}

/** Shows an upside-down question mark at a character for a second. */
static void HatenaUpsideDown(ChrHandle handle, bool no_sound) {
    ShowHatena(handle, wld::chr::EMOTION_BALLOON_VIEW_UPSIDE_DOWN, 60.0f, no_sound);
    as::Context::current()->done();
}

/** Shows an upside-down question mark at a character for half a second. */
static void HatenaShortUpsideDown(ChrHandle handle, bool no_sound) {
    ShowHatena(handle, wld::chr::EMOTION_BALLOON_VIEW_UPSIDE_DOWN, 30.0f, no_sound);
    as::Context::current()->done();
}

/** Fades the balloon's effect out (the abort handler of DirectEmotionBalloonCtrl). */
static inline void FadeBalloonEffect(wld::chr::EmotionBalloon* balloon) {
    if (balloon->m_Effect.isValid()) {
        eft::g_Manager->fadeEffect(balloon->m_Effect.m_Effect);
        balloon->m_Effect.m_Effect = nullptr;
    }
}

/**
 * Shows a balloon (0 "!", 1 "?") at `pos` for `frame` frames and waits until it is gone. The balloon lives
 * in the native's work, from the map scripts' allocator.
 */
HIDDEN void DirectEmotionBalloonCtrl(const math::Vec3& pos, wld::chr::EmotionBalloonType type, f32 frame,
                                     bool no_sound, wld::chr::EmotionBalloonViewType view) {
    wld::chr::EmotionBalloon* balloon;
    if (!as::Context::running()->isFirstCall()) {
        balloon = static_cast<wld::chr::EmotionBalloon*>(as::Context::running()->m_NativeWork.getPointer());
    } else {
        balloon = static_cast<wld::chr::EmotionBalloon*>(g_ScriptAllocator.Allocate(sizeof(wld::chr::EmotionBalloon), 0x20));
        new (balloon) wld::chr::EmotionBalloon();
        as::Context::current()->m_NativeWork.setPointer(balloon);
        balloon->start(frame, type, view, false);
        // DirectEmotionBalloonCtrl's $_0: an abort fades the balloon's effect
        // out and frees the work.
        {
            as::Context* context = as::Context::current();
            std::function<void()> onAbort = [balloon]() {
                FadeBalloonEffect(balloon);
                g_ScriptAllocator.Free(balloon);
            };
            context->m_AbortHandler = onAbort;
        }
        if (type == wld::chr::EMOTION_BALLOON_HATENA) {
            if (!no_sound) {
                snd::fnd::Vec3 sePos(pos.get_x(), pos.get_y(), pos.get_z());
                snd::se::PlayPos("", "SE_SYS_Question", sePos, snd::Fade(0.0f), 0.0f, 1.0f);
            }
        } else if (type == wld::chr::EMOTION_BALLOON_BIKKURI) {
            if (!no_sound) {
                snd::fnd::Vec3 sePos(pos.get_x(), pos.get_y(), pos.get_z());
                snd::se::PlayPos("", "SE_SYS_Exclamation", sePos, snd::Fade(0.0f), 0.0f, 1.0f);
            }
        }
    }
    if (balloon->m_Effect.isValid()) {
        eft::Effect* effect = balloon->m_Effect.m_Effect;
        for (u32 i = 0; i < effect->m_EmitterCount; i++) {
            if (eft::Emitter* emitter = effect->getEmitter(i)) {
                emitter->m_Translate->set(pos);
            }
        }
        // Faces the camera of the scene in use.
        gfx::Camera* camera = ::g_Wld->m_GfxObj->getCamera3d();
        if (balloon->m_Effect.isValid()) {
            balloon->setAngle(camera->m_View->m_RotDeg.GetY());
        }
        if (balloon->m_Effect.isValid() && !balloon->m_Deferred) {
            balloon->m_Elapsed += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
            if (balloon->m_Frame < balloon->m_Elapsed && balloon->m_Effect.isValid()) {
                eft::g_Manager->killEffect(balloon->m_Effect.m_Effect);
                balloon->m_Effect.m_Effect = nullptr;
            }
        }
        as::Context::running()->wait();
        return;
    }
    g_ScriptAllocator.Free(balloon);
    as::Context::current()->m_AbortHandler = nullptr;
    as::Context::current()->done();
}

/** Shows an exclamation mark at a point for a second and waits until it is gone. */
static void DirectBikkuriWait(const math::Vec3& pos, bool no_sound) {
    DirectEmotionBalloonCtrl(pos, wld::chr::EMOTION_BALLOON_BIKKURI, 60.0f, no_sound,
                             wld::chr::EMOTION_BALLOON_VIEW_NORMAL);
}

/** Shows an exclamation mark at a point for half a second and waits until it is gone. */
static void DirectBikkuriShortWait(const math::Vec3& pos, bool no_sound) {
    DirectEmotionBalloonCtrl(pos, wld::chr::EMOTION_BALLOON_BIKKURI, 30.0f, no_sound,
                             wld::chr::EMOTION_BALLOON_VIEW_NORMAL);
}

/** Shows a question mark at a point for a second and waits until it is gone. */
static void DirectHatenaWait(const math::Vec3& pos, bool no_sound) {
    DirectEmotionBalloonCtrl(pos, wld::chr::EMOTION_BALLOON_HATENA, 60.0f, no_sound,
                             wld::chr::EMOTION_BALLOON_VIEW_NORMAL);
}

static as::RegisterGlobalFunction s_SetBalloonOffset("chr", asFUNCTION(SetBalloonOffset), "void SetBalloonOffset(Handle handle, math::Vec3 offset)");
static as::RegisterGlobalFunction s_Bikkuri("chr", asFUNCTION(Bikkuri), "void Bikkuri(Handle handle, bool no_sound = false)");
static as::RegisterGlobalFunction s_BikkuriShort("chr", asFUNCTION(BikkuriShort), "void BikkuriShort(Handle handle, bool no_sound = false)");
static as::RegisterGlobalFunction s_BikkuriEx("chr", asFUNCTION(BikkuriEx), "void BikkuriEx(Handle handle, float frame, bool no_sound = false)");
static as::RegisterGlobalFunction s_BikkuriUpdiseDown("chr", asFUNCTION(BikkuriUpdiseDown), "void BikkuriUpdiseDown(Handle handle, bool no_sound = false)");
static as::RegisterGlobalFunction s_BikkuriShortUpsideDown("chr", asFUNCTION(BikkuriShortUpsideDown), "void BikkuriShortUpsideDown(Handle handle, bool no_sound = false)");
static as::RegisterGlobalFunction s_BikkuriDeferred("chr", asFUNCTION(BikkuriDeferred), "void BikkuriDeferred(Handle handle, bool no_sound = false)");
static as::RegisterGlobalFunction s_BikkuriFront("chr", asFUNCTION(BikkuriFront), "void BikkuriFront(Handle handle, bool no_sound = false)");
static as::RegisterGlobalFunction s_Hatena("chr", asFUNCTION(Hatena), "void Hatena(Handle handle, bool no_sound = false)");
static as::RegisterGlobalFunction s_HatenaShort("chr", asFUNCTION(HatenaShort), "void HatenaShort(Handle handle, bool no_sound = false)");
static as::RegisterGlobalFunction s_HatenaUpsideDown("chr", asFUNCTION(HatenaUpsideDown), "void HatenaUpsideDown(Handle handle, bool no_sound = false)");
static as::RegisterGlobalFunction s_HatenaShortUpsideDown("chr", asFUNCTION(HatenaShortUpsideDown), "void HatenaShortUpsideDown(Handle handle, bool no_sound = false)");
static as::RegisterGlobalFunction s_DirectBikkuriWait("chr", asFUNCTION(DirectBikkuriWait), "void DirectBikkuriWait(const math::Vec3& pos, bool no_sound = false)");
static as::RegisterGlobalFunction s_DirectBikkuriShortWait("chr", asFUNCTION(DirectBikkuriShortWait), "void DirectBikkuriShortWait(const math::Vec3& pos, bool no_sound = false)");
static as::RegisterGlobalFunction s_DirectHatenaWait("chr", asFUNCTION(DirectHatenaWait), "void DirectHatenaWait(const math::Vec3& pos, bool no_sound = false)");
static as::RegisterGlobalFunction s_SetVolumeFootstepSE("chr", asFUNCTION(SetVolumeFootstepSE), "void SetVolumeFootstepSE(Handle handle, float vol)");
static as::RegisterGlobalFunction s_GetVolumeFootstepSE("chr", asFUNCTION(GetVolumeFootstepSE), "as_f32 GetVolumeFootstepSE(Handle handle)");
static as::RegisterGlobalFunction s_SetLpfFootstepSE("chr", asFUNCTION(SetLpfFootstepSE), "void SetLpfFootstepSE(Handle handle, float lpf)");
static as::RegisterGlobalFunction s_GetLpfFootstepSE("chr", asFUNCTION(GetLpfFootstepSE), "as_f32 GetLpfFootstepSE(Handle handle)");
static as::RegisterGlobalFunction s_EnableSE("chr", asFUNCTION(EnableSE), "void EnableSE(Handle handle)");
static as::RegisterGlobalFunction s_DisableSE("chr", asFUNCTION(DisableSE), "void DisableSE(Handle handle)");
static as::RegisterGlobalFunction s_EnableEffect("chr", asFUNCTION(EnableEffect), "void EnableEffect(Handle handle)");
static as::RegisterGlobalFunction s_DisableEffect("chr", asFUNCTION(DisableEffect), "void DisableEffect(Handle handle)");
static as::RegisterGlobalFunction s_EnableMainLoopEffect("chr", asFUNCTION(EnableMainLoopEffect), "void EnableMainLoopEffect(Handle handle)");
static as::RegisterGlobalFunction s_DisableMainLoopEffect("chr", asFUNCTION(DisableMainLoopEffect), "void DisableMainLoopEffect(Handle handle)");
static as::RegisterGlobalFunction s_IsEnabledFootstepSE("chr", asFUNCTION(IsEnabledFootstepSE), "bool IsEnabledFootstepSE(Handle handle)");
static as::RegisterGlobalFunction s_EnableFootstepSE("chr", asFUNCTION(EnableFootstepSE), "void EnableFootstepSE(Handle handle)");
static as::RegisterGlobalFunction s_DisableFootstepSE("chr", asFUNCTION(DisableFootstepSE), "void DisableFootstepSE(Handle handle)");
static as::RegisterGlobalFunction s_IsEnabledFootstepEffect("chr", asFUNCTION(IsEnabledFootstepEffect), "bool IsEnabledFootstepEffect(Handle handle)");
static as::RegisterGlobalFunction s_EnableFootstepEffect("chr", asFUNCTION(EnableFootstepEffect), "void EnableFootstepEffect(Handle handle)");
static as::RegisterGlobalFunction s_DisableFootstepEffect("chr", asFUNCTION(DisableFootstepEffect), "void DisableFootstepEffect(Handle handle)");
static as::RegisterGlobalFunction s_IsEnabledLandingSE("chr", asFUNCTION(IsEnabledLandingSE), "bool IsEnabledLandingSE(Handle handle)");
static as::RegisterGlobalFunction s_EnableLandingSE("chr", asFUNCTION(EnableLandingSE), "void EnableLandingSE(Handle handle)");
static as::RegisterGlobalFunction s_DisableLandingSE("chr", asFUNCTION(DisableLandingSE), "void DisableLandingSE(Handle handle)");
static as::RegisterGlobalFunction s_IsEnabledLandingEffect("chr", asFUNCTION(IsEnabledLandingEffect), "bool IsEnabledLandingEffect(Handle handle)");
static as::RegisterGlobalFunction s_EnableLandingEffect("chr", asFUNCTION(EnableLandingEffect), "void EnableLandingEffect(Handle handle)");
static as::RegisterGlobalFunction s_DisableLandingEffect("chr", asFUNCTION(DisableLandingEffect), "void DisableLandingEffect(Handle handle)");
static as::RegisterGlobalFunction s_IsEnabledJumpSE("chr", asFUNCTION(IsEnabledJumpSE), "bool IsEnabledJumpSE(Handle handle)");
static as::RegisterGlobalFunction s_EnableJumpSE("chr", asFUNCTION(EnableJumpSE), "void EnableJumpSE(Handle handle)");
static as::RegisterGlobalFunction s_DisableJumpSE("chr", asFUNCTION(DisableJumpSE), "void DisableJumpSE(Handle handle)");
static as::RegisterGlobalFunction s_IsEnabledJumpEffect("chr", asFUNCTION(IsEnabledJumpEffect), "bool IsEnabledJumpEffect(Handle handle)");
static as::RegisterGlobalFunction s_EnableJumpEffect("chr", asFUNCTION(EnableJumpEffect), "void EnableJumpEffect(Handle handle)");
static as::RegisterGlobalFunction s_DisableJumpEffect("chr", asFUNCTION(DisableJumpEffect), "void DisableJumpEffect(Handle handle)");
static as::RegisterGlobalFunction s_IsEnabledInSE("chr", asFUNCTION(IsEnabledInSE), "bool IsEnabledInSE(Handle handle)");
static as::RegisterGlobalFunction s_EnableInSE("chr", asFUNCTION(EnableInSE), "void EnableInSE(Handle handle)");
static as::RegisterGlobalFunction s_DisableInSE("chr", asFUNCTION(DisableInSE), "void DisableInSE(Handle handle)");
static as::RegisterGlobalFunction s_IsEnabledInEffect("chr", asFUNCTION(IsEnabledInEffect), "bool IsEnabledInEffect(Handle handle)");
static as::RegisterGlobalFunction s_EnableInEffect("chr", asFUNCTION(EnableInEffect), "void EnableInEffect(Handle handle)");
static as::RegisterGlobalFunction s_DisableInEffect("chr", asFUNCTION(DisableInEffect), "void DisableInEffect(Handle handle)");
static as::RegisterGlobalFunction s_IsEnabledOutSE("chr", asFUNCTION(IsEnabledOutSE), "bool IsEnabledOutSE(Handle handle)");
static as::RegisterGlobalFunction s_EnableOutSE("chr", asFUNCTION(EnableOutSE), "void EnableOutSE(Handle handle)");
static as::RegisterGlobalFunction s_DisableOutSE("chr", asFUNCTION(DisableOutSE), "void DisableOutSE(Handle handle)");
static as::RegisterGlobalFunction s_IsEnabledOutEffect("chr", asFUNCTION(IsEnabledOutEffect), "bool IsEnabledOutEffect(Handle handle)");
static as::RegisterGlobalFunction s_EnableOutEffect("chr", asFUNCTION(EnableOutEffect), "void EnableOutEffect(Handle handle)");
static as::RegisterGlobalFunction s_DisableOutEffect("chr", asFUNCTION(DisableOutEffect), "void DisableOutEffect(Handle handle)");
static as::RegisterGlobalFunction s_IsEnabledLoopSE("chr", asFUNCTION(IsEnabledLoopSE), "bool IsEnabledLoopSE(Handle handle)");
static as::RegisterGlobalFunction s_EnableLoopSE("chr", asFUNCTION(EnableLoopSE), "void EnableLoopSE(Handle handle)");
static as::RegisterGlobalFunction s_DisableLoopSE("chr", asFUNCTION(DisableLoopSE), "void DisableLoopSE(Handle handle)");
static as::RegisterGlobalFunction s_IsEnabledLoopEffect("chr", asFUNCTION(IsEnabledLoopEffect), "bool IsEnabledLoopEffect(Handle handle)");
static as::RegisterGlobalFunction s_EnableLoopEffect("chr", asFUNCTION(EnableLoopEffect), "void EnableLoopEffect(Handle handle)");
static as::RegisterGlobalFunction s_DisableLoopEffect("chr", asFUNCTION(DisableLoopEffect), "void DisableLoopEffect(Handle handle)");
static as::RegisterGlobalFunction s_SetLandingSE("chr", asFUNCTION(SetLandingSE), "void SetLandingSE(Handle handle, string label)");
static as::RegisterGlobalFunction s_SetInSE("chr", asFUNCTION(SetInSE), "void SetInSE(Handle handle, string label)");
static as::RegisterGlobalFunction s_SetOutSE("chr", asFUNCTION(SetOutSE), "void SetOutSE(Handle handle, string label)");
static as::RegisterGlobalFunction s_SetLoopSE("chr", asFUNCTION(SetLoopSE), "void SetLoopSE(Handle handle, string label)");
static as::RegisterGlobalFunction s_SetLandingEffect("chr", asFUNCTION(SetLandingEffect), "void SetLandingEffect(Handle handle, string label)");
static as::RegisterGlobalFunction s_SetInEffect("chr", asFUNCTION(SetInEffect), "void SetInEffect(Handle handle, string label)");
static as::RegisterGlobalFunction s_SetOutEffect("chr", asFUNCTION(SetOutEffect), "void SetOutEffect(Handle handle, string label)");
static as::RegisterGlobalFunction s_SetLoopEffect("chr", asFUNCTION(SetLoopEffect), "void SetLoopEffect(Handle handle, string label)");
static as::RegisterGlobalFunction s_SetLoopStopEffect("chr", asFUNCTION(SetLoopStopEffect), "void SetLoopStopEffect(Handle handle, string label)");
static as::RegisterGlobalFunction s_SetEffectLctName("chr", asFUNCTION(SetEffectLctName), "void SetEffectLctName(Handle handle, string name)");
static as::RegisterGlobalFunction s_GetHammerSE("chr", asFUNCTION(GetHammerSE), "string GetHammerSE(Handle handle)");
static as::RegisterGlobalFunction s_EnableBomBreath("chr", asFUNCTION(EnableBomBreath), "void EnableBomBreath(Handle handle)");
static as::RegisterGlobalFunction s_DisableBomBreath("chr", asFUNCTION(DisableBomBreath), "void DisableBomBreath(Handle handle)");
