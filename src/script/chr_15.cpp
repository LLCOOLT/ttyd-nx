// The script namespace `chr`: how a character's talk animation is driven.

#include "as/context.h"
#include "as/register.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;
using wld::chr::TalkAnim;

/** Takes away a character's special way of changing animations while it speaks. */
static void SetupTalkNone(ChrHandle handle) {
    TalkAnim* talk = handle->m_TalkAnim;
    handle->m_TalkAnim = nullptr;
    delete talk;
    as::Context::current()->done();
}

/** While the character speaks, its animations take turns, each waiting for the one before to end. */
static void SetupTalkWait(ChrHandle handle) {
    TalkAnim* anim = handle.get()->getTalkAnim();
    anim->m_Type = TalkAnim::TYPE_WAIT;
    as::Context::current()->done();
}

/**
 * While the character speaks, its speaking animation is blended in on channel `alphaIndex` within
 * `changeFrame` frames.
 */
static void SetupTalkAlpha(ChrHandle handle, f32 changeFrame, s32 alphaIndex) {
    TalkAnim* anim = handle.get()->getTalkAnim();
    anim->m_ChangeFrame = changeFrame;
    anim->m_Count = 0;
    anim->m_AlphaIndex = alphaIndex;
    anim->m_Type = TalkAnim::TYPE_ALPHA;
    as::Context::current()->done();
}

/**
 * While the character speaks, its speaking animation is blended in on channel `alphaIndex` within
 * `changeFrame` frames, after the one before has ended.
 */
static void SetupTalkAlphaWait(ChrHandle handle, f32 changeFrame, s32 alphaIndex) {
    TalkAnim* anim = handle.get()->getTalkAnim();
    anim->m_ChangeFrame = changeFrame;
    anim->m_Count = 0;
    anim->m_AlphaIndex = alphaIndex;
    anim->m_Type = TalkAnim::TYPE_ALPHA_WAIT;
    as::Context::current()->done();
}

/** Breaks off a character's speaking animation. */
static void CancelTalkAnim(ChrHandle handle) {
    Chr* chr = handle.operator->();
    if (chr->m_TalkAnim != nullptr) {
        chr->m_TalkAnim->cancel(chr);
    }
    as::Context::current()->done();
}

static as::RegisterGlobalFunction s_SetupTalkNone("chr", asFUNCTION(SetupTalkNone), "void SetupTalkNone(Handle handle)");
static as::RegisterGlobalFunction s_SetupTalkWait("chr", asFUNCTION(SetupTalkWait), "void SetupTalkWait(Handle handle)");
static as::RegisterGlobalFunction s_SetupTalkAlpha("chr", asFUNCTION(SetupTalkAlpha), "void SetupTalkAlpha(Handle handle, float change_frame, s32 alpha_index)");
static as::RegisterGlobalFunction s_SetupTalkAlphaWait("chr", asFUNCTION(SetupTalkAlphaWait), "void SetupTalkAlphaWait(Handle handle, float change_frame, s32 alpha_index)");
static as::RegisterGlobalFunction s_CancelTalkAnim("chr", asFUNCTION(CancelTalkAnim), "void CancelTalkAnim(Handle handle)");
