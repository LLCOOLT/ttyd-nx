// The script namespace `chr`: characters that follow another character or one of its locators.

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/lct/locator.h"
#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "math/vec3.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

namespace wld {
namespace chr {
/**
 * Makes `chr` follow `target` with a FollowParam of these fields (src/wld/chr/chr.cpp; declared here because
 * wld/chr/chr.h is wide).
 */
void FollowChr(Chr* chr, const ChrHandle& target, const char* locator, bool keepRelative, bool ignoreHit);
}  // namespace chr
}  // namespace wld

/** The origin the locator positions start from when a bone is missing. */
static inline const math::Vec3& ZeroPos() {
    return math::Vec3Static::Zero();
}

/**
 * The world position of the bone `name` of the model `chr` shows, in `pos`; false when the skeleton has no
 * such bone.
 */
static inline bool GetBonePos(Chr* chr, const char* name, math::Vec3* pos) {
    gfx::lct::Manager* locators = chr->m_ModelLoads.m_Model->getObj()->m_Locators;
    s32 boneIndex = locators->findBoneIndex(name);
    if (boneIndex < 0 || boneIndex >= locators->m_Skeleton->GetBoneCount()) {
        return false;
    }
    const nn::util::MatrixRowMajor4x3fType* worlds = locators->m_Skeleton->GetWorldMtxArray();
    if (worlds == nullptr) {
        return false;
    }
    *pos = math::Vec3(worlds[boneIndex]._m.val[3]);
    return true;
}

// Places `chr` so that its locator `my_lct` sits on `target`'s locator `target_lct` (or on the
// target's position when `target_lct` is empty).
#define PlaceOnLocator(handle, my_lct, target, target_lct)              \
    do {                                                                \
        math::Vec3 offset = ZeroPos();                                  \
        Chr* chr = (handle).get();                                      \
        math::Vec3 bone;                                                \
        if (GetBonePos(chr, (my_lct), &bone)) {                         \
            offset = bone;                                              \
            offset -= (handle)->m_Position;                             \
        }                                                               \
        math::Vec3 goal = ZeroPos();                                    \
        if ((target_lct) == nullptr || (target_lct)[0] == '\0') {       \
            goal = (target)->m_Position;                                \
        } else if (GetBonePos((target), (target_lct), &bone)) {         \
            goal = bone;                                                \
        }                                                               \
        Chr* self = (handle).operator->();                              \
        self->m_Position = goal - offset;                               \
    } while (0)

/**
 * Makes a character follow the point `lct_name` of another one. It keeps its distance with `keep_relative`,
 * and does not turn with it with `only_translate`.
 */
static void SetFollow(ChrHandle handle, ChrHandle target, const as::string& lct_name, bool keep_relative,
                      bool only_translate) {
    wld::chr::FollowChr(handle.get(), target, lct_name.c_str(), keep_relative, only_translate);
    as::Context::current()->done();
}

/** Makes a character follow another one, keeping its distance if `keep_relative` is set. */
static void SetFollow(ChrHandle handle, ChrHandle target, bool keep_relative) {
    wld::chr::FollowChr(handle.unchecked(), target, nullptr, keep_relative, false);
    as::Context::current()->done();
}

/**
 * Moves the character so its locator `my_lct` meets the target's `target_lct` first, then follows that
 * locator.
 */
static void SetFollow(ChrHandle handle, const as::string& my_lct, ChrHandle target, const as::string& target_lct,
                      bool only_translate) {
    handle.unchecked()->updateAttached();
    target.unchecked()->updateAttached();
    PlaceOnLocator(handle, my_lct.c_str(), target.get(), target_lct.c_str());
    wld::chr::FollowParam param;
    param.locator = target_lct.c_str();
    param.keepRelative = true;
    param.posRelative = only_translate;
    param.moveOnly = only_translate;
    handle.unchecked()->setFollow(target, param);
    as::Context::current()->done();
}

/**
 * Moves the character so its locator `my_lct` meets the locator `target_lct` of the field's map first, then
 * follows that locator.
 */
static void SetFollow(ChrHandle handle, const as::string& my_lct, const as::string& target_lct, bool keep_relative,
                      bool only_translate) {
    handle.unchecked()->updateAttached();
    Chr* gmap = wld::fld::gmap::g_Manager->getGmap();
    gmap->updateAttached();
    {
        math::Vec3 offset = ZeroPos();
        Chr* chr = handle.get();
        math::Vec3 bone;
        if (GetBonePos(chr, my_lct.c_str(), &bone)) {
            offset = bone;
            offset -= handle->m_Position;
        }
        math::Vec3 goal = ZeroPos();
        if (target_lct.c_str() == nullptr || target_lct.c_str()[0] == '\0') {
            goal = gmap->m_Position;
        } else if (GetBonePos(gmap, target_lct.c_str(), &bone)) {
            goal = bone;
        }
        handle->m_Position = goal - offset;
    }
    wld::chr::FollowParam param;
    param.locator = target_lct.c_str();
    param.keepRelative = keep_relative;
    param.posRelative = only_translate;
    param.moveOnly = only_translate;
    handle.get()->setFollow(ChrHandle(gmap), param);
    as::Context::current()->done();
}

/** Gives the character's model its fade component, so a followed character's fade reaches it. */
static void ForceEnableFollowFade(ChrHandle handle) {
    gfx::models::DefaultObj* model = handle->m_ModelLoads.m_Model->getCurrentObj();
    model->addComponent<gfx::ModelFadeComponent>()->attach(model);
    as::Context::current()->done();
}

/** Puts a following character exactly on what it follows, without any distance or turn of its own. */
static void ClearRelativeFollowMtx(ChrHandle handle) {
    wld::chr::Ride* ride = handle->m_Ride;
    ride->relativeMtx = math::Mtx43::Identity();
    as::Context::current()->done();
}

/** Puts a following character at the point of what it follows, but keeps the way it is turned. */
static void ClearRelativeFollowTranslate(ChrHandle handle) {
    handle->m_Ride->relativeMtx.SetTranslate(math::Vec3Static::Zero());
    as::Context::current()->done();
}

/** Lets the character go of what it follows and drops the matrix its model was given. */
static void ClearFollow(ChrHandle handle) {
    Chr* chr = handle.operator->();
    if (chr->m_Ride != nullptr) {
        chr->m_Ride->detach();
        chr->m_FollowFlags &= ~0x4000000u;
        wld::base::Model* model = chr->m_ModelLoads.m_Model.operator->();
        model->getSrt().m_IsMatrixSet = false;
        model->getSrt().m_KeepMatrix = false;
        chr->updateRide();
        chr->m_HitResultFlags &= ~0x1000000u;
    }
    as::Context::current()->done();
}

/**
 * Makes a character follow another one so that its own point `my_lct` sits on it. With `only_translate` it
 * does not turn with it.
 */
static void SetFollow(ChrHandle handle, const as::string& my_lct, ChrHandle target, bool only_translate) {
    SetFollow(handle, my_lct, target, as::string(""), only_translate);
}

/** Lets a following character stay visible while the one it follows is hidden, or not. */
static void SetIgnoreVisibleOfFollow(ChrHandle handle, bool ignore) {
    if (wld::chr::Ride* follow = handle->m_Ride) {
        follow->ignoreVisible = ignore;
    }
    as::Context::current()->done();
}

/** Lets a following character still collide with the map, or not. */
static void SetIgnoreHitOfFollow(ChrHandle handle, bool ignore) {
    if (wld::chr::Ride* follow = handle->m_Ride) {
        follow->keepHitMap = ignore;
    }
    as::Context::current()->done();
}

static as::RegisterGlobalFunction s_SetFollow("chr", asFUNCTIONPR(SetFollow, (ChrHandle, ChrHandle, const as::string&, bool, bool), void), "void SetFollow(Handle handle, Handle target, const ::string& lct_name, bool keep_relative=false, bool only_translate=false)");
static as::RegisterGlobalFunction s_SetFollow2("chr", asFUNCTIONPR(SetFollow, (ChrHandle, ChrHandle, bool), void), "void SetFollow(Handle handle, Handle target, bool keep_relative=false)");
static as::RegisterGlobalFunction s_SetFollow3("chr", asFUNCTIONPR(SetFollow, (ChrHandle, const as::string&, ChrHandle, const as::string&, bool), void), "void SetFollow(Handle handle, const ::string& my_lct, Handle target, const ::string& target_lct, bool only_translate=false)");
static as::RegisterGlobalFunction s_SetFollow4("chr", asFUNCTIONPR(SetFollow, (ChrHandle, const as::string&, ChrHandle, bool), void), "void SetFollow(Handle handle, const ::string& my_lct, Handle target, bool only_translate=false)");
static as::RegisterGlobalFunction s_SetFollow5("chr", asFUNCTIONPR(SetFollow, (ChrHandle, const as::string&, const as::string&, bool, bool), void), "void SetFollow(Handle handle, const ::string& my_lct, const ::string& target_lct, bool keep_relative=false, bool only_translate=false)");
static as::RegisterGlobalFunction s_SetIgnoreVisibleOfFollow("chr", asFUNCTION(SetIgnoreVisibleOfFollow), "void SetIgnoreVisibleOfFollow(Handle handle, bool ignore)");
static as::RegisterGlobalFunction s_SetIgnoreHitOfFollow("chr", asFUNCTION(SetIgnoreHitOfFollow), "void SetIgnoreHitOfFollow(Handle handle, bool ignore)");
static as::RegisterGlobalFunction s_ForceEnableFollowFade("chr", asFUNCTION(ForceEnableFollowFade), "void ForceEnableFollowFade(Handle handle)");
static as::RegisterGlobalFunction s_ClearRelativeFollowMtx("chr", asFUNCTION(ClearRelativeFollowMtx), "void ClearRelativeFollowMtx(Handle handle)");
static as::RegisterGlobalFunction s_ClearRelativeFollowTranslate("chr", asFUNCTION(ClearRelativeFollowTranslate), "void ClearRelativeFollowTranslate(Handle handle)");
static as::RegisterGlobalFunction s_ClearFollow("chr", asFUNCTION(ClearFollow), "void ClearFollow(Handle handle)");
