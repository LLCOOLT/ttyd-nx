// The script namespace `chr`: showing and hiding a character, its distance hide and where its
// model is drawn.

#include "as/context.h"
#include "as/register.h"
#include "math/vector.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/fld/player/manager.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

/** Hides a character. */
static void Hide(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->hide();
    }
    as::Context::current()->done();
}

/** Shows a character. */
static void Show(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->show();
    }
    as::Context::current()->done();
}

/** Hides a character for the game itself, as houses do. It does not touch what Hide and Show have set. */
static void SystemHide(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->clearHouseOut();
    }
    as::Context::current()->done();
}

/** Shows a character for the game itself, as houses do. It does not touch what Hide and Show have set. */
static void SystemShow(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->setHouseOut();
    }
    as::Context::current()->done();
}

/** Whether a character's model is shown. */
static bool IsShow(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_ModelLoads.m_Model->m_Visible;
}

/**
 * Tells apart what hides a character: `visible` is what Show and Hide have set, `houseOut` what SystemShow
 * and SystemHide have set.
 */
static void GetAdvancedShowParam(ChrHandle handle, bool& visible, bool& houseOut) {
    visible = handle->isVisible();
    houseOut = handle->isHouseOut();
    as::Context::current()->done();
}

/** Lets the effects of a character appear even while it is hidden. */
static void EnableForceShowEffect(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->m_ForceShowEffect = true;
    }
    as::Context::current()->done();
}

/** Lets the effects of a character appear only while it is shown. */
static void DisableForceShowEffect(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->m_ForceShowEffect = false;
    }
    as::Context::current()->done();
}

/** Lets a character be hidden while it is far away. */
static void EnableDistanceHide(ChrHandle handle) {
    handle->m_DisableDistanceHide = false;
    as::Context::current()->done();
}

/** Keeps a character from being hidden while it is far away. */
static void DisableDistanceHide(ChrHandle handle) {
    handle->m_DisableDistanceHide = true;
    as::Context::current()->done();
}

/** Whether a character is hidden because it is far away. */
static bool IsDistanceHide(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_DistanceHidden;
}

/** Sets how far away a character has to be to be hidden. */
static void SetDistanceHideLength(ChrHandle handle, f32 length) {
    handle->m_DistanceHideLength = length;
    as::Context::current()->done();
}

/** Sets how far a character is drawn from its position. */
static void SetDispOffsetPos(ChrHandle handle, const math::Vec3& pos) {
    wld::fld::player::Player* mario = wld::fld::player::GetMario();
    Chr* chr = handle.get();
    if (mario == chr) {
        mario->m_SystemCtrl->dispOffsetPos = pos;
    } else {
        chr->m_DispOffsetPos = pos;
    }
    as::Context::current()->done();
}

static as::RegisterGlobalFunction s_Hide("chr", asFUNCTION(Hide), "void Hide(Handle handle)");
static as::RegisterGlobalFunction s_Show("chr", asFUNCTION(Show), "void Show(Handle handle)");
static as::RegisterGlobalFunction s_SystemHide("chr", asFUNCTION(SystemHide), "void SystemHide(Handle handle)");
static as::RegisterGlobalFunction s_SystemShow("chr", asFUNCTION(SystemShow), "void SystemShow(Handle handle)");
static as::RegisterGlobalFunction s_IsShow("chr", asFUNCTION(IsShow), "bool IsShow(Handle handle)");
static as::RegisterGlobalFunction s_GetAdvancedShowParam("chr", asFUNCTION(GetAdvancedShowParam), "void GetAdvancedShowParam(Handle handle, bool &is_normal_show, bool &is_system_show)");
static as::RegisterGlobalFunction s_EnableForceShowEffect("chr", asFUNCTION(EnableForceShowEffect), "void EnableForceShowEffect(Handle handle)");
static as::RegisterGlobalFunction s_DisableForceShowEffect("chr", asFUNCTION(DisableForceShowEffect), "void DisableForceShowEffect(Handle handle)");
static as::RegisterGlobalFunction s_EnableDistanceHide("chr", asFUNCTION(EnableDistanceHide), "void EnableDistanceHide(Handle handle)");
static as::RegisterGlobalFunction s_DisableDistanceHide("chr", asFUNCTION(DisableDistanceHide), "void DisableDistanceHide(Handle handle)");
static as::RegisterGlobalFunction s_IsDistanceHide("chr", asFUNCTION(IsDistanceHide), "bool IsDistanceHide(Handle handle)");
static as::RegisterGlobalFunction s_SetDistanceHideLength("chr", asFUNCTION(SetDistanceHideLength), "void SetDistanceHideLength(Handle handle, f32 len)");
static as::RegisterGlobalFunction s_SetDispOffsetPos("chr", asFUNCTION(SetDispOffsetPos), "void SetDispOffsetPos(Handle handle, const math::Vec3& offset)");
