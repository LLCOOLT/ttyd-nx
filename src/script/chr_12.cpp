// The script namespace `chr`: a character's name, position, scale, flags and house.

#include <string>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "nn/util/util_MathTypes.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;


/** The name of a character. */
static as::string GetName(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return as::string(chr->m_Name);
}

/** The id of a character, which says what it is; empty when it has none. */
static as::string GetID(ChrHandle handle) {
    as::Context::current()->done();
    return as::string(handle->getId() != nullptr ? handle->getId() : "");
}

/** Whether a character still exists. */
static bool IsValidHandle(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr != nullptr;
}

/** Where a character stood at first. */
static const math::Vec3& GetFirstPos(ChrHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_FirstPos;
}

/** Where a character stood at first; the same as GetFirstPos. */
static const math::Vec3& _GetFirstPos(const ChrHandle& handle) {
    as::Context::current()->done();
    return handle.get()->m_FirstPos;
}

/** Moves a character to a point that also becomes its first position. */
static void SetFirstPos(ChrHandle handle, math::Vec3& pos) {
    as::Context::current()->done();
    handle->setPos(pos.get_x(), pos.get_y(), pos.get_z());
    Chr* chr = handle.operator->();
    if (chr->m_GroundInfo != nullptr) {
        chr->m_GroundInfo->isResolved = false;
    }
    if (chr->m_HitObj != nullptr) {
        chr->m_HitObj->isResolved = false;
    }
    chr->m_GroundHitIndex = -1;
}

/** The direction a character faced at first, in degrees. */
static f32 GetFirstDir(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_FirstDir;
}

/** Turns a character to a direction that also becomes its first one. */
static void SetFirstDir(ChrHandle handle, f32 dir) {
    as::Context::current()->done();
    Chr* chr = handle.operator->();
    chr->m_Dir = dir;
    chr->m_FirstDir = dir;
}

/** The position of a character. */
static math::Vec3 GetPos(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Position;
}

/** The position of a character before its last movement. */
static math::Vec3 GetPrevPos(ChrHandle handle) {
    as::Context::current()->done();
    Chr* chr = handle.operator->();
    return chr->m_Position - chr->m_MoveVec;
}

/** How far a character moved in the last frame. */
static math::Vec3 GetMoveVec(ChrHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_MoveVec;
}

/** The x position of a character. */
static f32 GetPosX(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Position.get_x();
}

/** The y position of a character. */
static f32 GetPosY(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Position.get_y();
}

/** The z position of a character. */
static f32 GetPosZ(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Position.get_z();
}

/** Puts a character at a point. The way there is not checked for walls. */
static void SetPos(ChrHandle handle, const math::Vec3& pos) {
    Chr* chr = handle.get();
    if (chr != nullptr) {
        chr->m_Position = pos;
        chr->m_SetPos = chr->m_Position;
        chr->m_SetPosPrev = chr->m_SetPos;
        chr->markPositionChanged();
        if (chr->m_GroundInfo != nullptr) {
            chr->m_GroundInfo->isResolved = false;
        }
        if (chr->m_HitObj != nullptr) {
            chr->m_HitObj->isResolved = false;
        }
        chr->m_GroundHitIndex = -1;
        if (wld::chr::HitObj* hit = chr->m_HitObj) {
            hit->pos = pos;
            hit->prevPos = pos;
        }
        chr->updateAttached();
    }
    as::Context::current()->done();
}

/** Sets the x position of a character. */
static void SetPosX(ChrHandle handle, f32 x) {
    Chr* chr = handle.unchecked();
    chr->m_SetPosPrev.set_x(x);
    chr->m_SetPos.set_x(x);
    chr->m_Position.set_x(x);
    chr->markPositionChanged();
    if (wld::chr::HitObj* hit = chr->m_HitObj) {
        hit->pos.set_x(x);
        hit->prevPos.set_x(x);
    }
    chr->updateAttached();
    as::Context::current()->done();
}

/** Sets the y position of a character. */
static void SetPosY(ChrHandle handle, f32 y) {
    Chr* chr = handle.unchecked();
    chr->m_SetPosPrev.set_y(y);
    chr->m_SetPos.set_y(y);
    chr->m_Position.set_y(y);
    chr->markPositionChanged();
    if (wld::chr::HitObj* hit = chr->m_HitObj) {
        hit->pos.set_y(y);
        hit->prevPos.set_y(y);
    }
    chr->updateAttached();
    as::Context::current()->done();
}

/** Sets the z position of a character. */
static void SetPosZ(ChrHandle handle, f32 z) {
    Chr* chr = handle.operator->();
    chr->m_SetPosPrev.set_z(z);
    chr->m_SetPos.set_z(z);
    chr->m_Position.set_z(z);
    chr->markPositionChanged();
    if (wld::chr::HitObj* hit = chr->m_HitObj) {
        hit->pos.set_z(z);
        hit->prevPos.set_z(z);
    }
    chr->updateAttached();
    as::Context::current()->done();
}

/**
 * Sets the position of a character, but nothing that depends on it, such as the ground under it or what is
 * attached to it.
 */
static void SetPos_Fast(ChrHandle handle, const math::Vec3& pos) {
    handle->m_Position = pos;
    as::Context::current()->done();
}

/** Sets the x position of a character, but nothing that depends on it. */
static void SetPosX_Fast(ChrHandle handle, f32 x) {
    handle->m_Position.set_x(x);
    as::Context::current()->done();
}

/** Sets the y position of a character, but nothing that depends on it. */
static void SetPosY_Fast(ChrHandle handle, f32 y) {
    handle->m_Position.set_y(y);
    as::Context::current()->done();
}

/** Sets the z position of a character, but nothing that depends on it. */
static void SetPosZ_Fast(ChrHandle handle, f32 z) {
    handle->m_Position.set_z(z);
    as::Context::current()->done();
}

/** The size of a character. */
static math::Vec3 GetScale(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Scale;
}

/** The size of a character along the x axis. */
static f32 GetScaleX(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Scale.get_x();
}

/** The size of a character along the y axis. */
static f32 GetScaleY(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Scale.get_y();
}

/** The size of a character along the z axis. */
static f32 GetScaleZ(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Scale.get_z();
}

/** Sets the size of a character. */
static void SetScale(ChrHandle handle, const math::Vec3& scale) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_Scale = scale;
}

/** Sets the size of a character along the x axis. */
static void SetScaleX(ChrHandle handle, f32 x) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_Scale.set_x(x);
}

/** Sets the size of a character along the y axis. */
static void SetScaleY(ChrHandle handle, f32 y) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_Scale.set_y(y);
}

/** Sets the size of a character along the z axis. */
static void SetScaleZ(ChrHandle handle, f32 z) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_Scale.set_z(z);
}

/** Sets the position, rotation and size of a character's model by a matrix. */
static void SetMatrix(ChrHandle handle, const math::Mtx43& matrix) {
    ChrHandle target = handle;
    Chr* chr = target.get();
    as::Context::current()->done();
    chr->m_ModelLoads.m_Model->getSrt().setWorldMatrix(matrix);
}

/** One of the values that the game's own scripts keep for a character. */
static as::Variable& GetPrivWork(ChrHandle handle, s32 no) {
    as::Context::current()->done();
    return *handle->m_Works[no];
}

/** One of the values that a map's scripts keep for a character. */
static as::Variable& GetWork(ChrHandle handle, s32 no) {
    as::Context::current()->done();
    return *handle->m_Works[no + wld::chr::PRIV_WORK_COUNT];
}

/** Sets how near the camera a character starts to fade out. */
static void SetCameraFadeNear(ChrHandle handle, f32 dist) {
    handle->m_CameraFadeNear = dist;
    as::Context::current()->done();
}

/** How near the camera a character starts to fade out. */
static f32 GetCameraFadeNear(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_CameraFadeNear;
}

/** Sets the value `name` in all materials of a character that have it. */
static void SetMaterialParam(ChrHandle handle, as::string name, const math::Vec3& v) {
    nn::g3d::ModelObj* model = &handle->m_ModelLoads.m_Model->getCurrentObj()->m_G3dModel;
    const char* paramName = name.c_str();
    s32 count = model->GetMaterialCount();
    math::Vec3 value = v;
    for (s32 i = 0; i < count; i++) {
        nn::g3d::MaterialObj* material = model->GetMaterial(i);
        s32 index = material->FindShaderParamIndex(paramName);
        if (index >= 0) {
            nn::util::VectorStore(static_cast<nn::util::Float3*>(material->EditShaderParam(index)), value);
        }
    }
}

/** Sets the value `name` in all materials of a character that have it. */
static void SetMaterialParam(ChrHandle handle, as::string name, f32 v) {
    nn::g3d::ModelObj* model = &handle->m_ModelLoads.m_Model->getCurrentObj()->m_G3dModel;
    const char* paramName = name.c_str();
    s32 count = model->GetMaterialCount();
    for (s32 i = 0; i < count; i++) {
        nn::g3d::MaterialObj* material = model->GetMaterial(i);
        s32 index = material->FindShaderParamIndex(paramName);
        if (index >= 0) {
            *static_cast<f32*>(material->EditShaderParam(index)) = v;
        }
    }
}

/** Whether any of a character's state flags `flg` (STATUS_*) is set. */
static bool StatusFlgCheck(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    return (handle->m_StatusFlags & flg) != 0;
}

/** Sets state flags of a character (STATUS_*). */
static void StatusFlgOn(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    handle->m_StatusFlags |= flg;
}

/** Clears state flags of a character (STATUS_*). */
static void StatusFlgOff(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    handle->m_StatusFlags &= ~flg;
}

/** Whether a character has any of the properties `flg` (ATTR_*). */
static bool AttributeFlgCheck(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    return (handle->m_AttributeFlags & flg) != 0;
}

/** Gives a character properties (ATTR_*). */
static void AttributeFlgOn(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    handle->m_AttributeFlags |= flg;
}

/** Takes properties from a character (ATTR_*). */
static void AttributeFlgOff(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    handle->m_AttributeFlags &= ~flg;
}

/** Whether any of a character's reaction flags `flg` is set. */
static bool ReactionFlgCheck(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    return (handle->m_ReactionFlags & flg) != 0;
}

/** Sets reaction flags of a character. */
static void ReactionFlgOn(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    handle->m_ReactionFlags |= flg;
}

/** Clears reaction flags of a character. */
static void ReactionFlgOff(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    handle->m_ReactionFlags &= ~flg;
}

/** Starts counting what the player does: turning, hammering and jumping. A character can react to it. */
static void EnableGetPlayerAction(ChrHandle handle) {
    as::Context::current()->done();
    Chr* chr = handle.operator->();
    chr->m_GetPlayerAction = true;
    chr->m_PlayerActionCounts[1] = 0;
    chr->m_PlayerActionCounts[0] = 0;
    chr->m_PlayerActionCounts[2] = 0;
    chr->m_PlayerActionCounts[8] = 0;
    chr->m_PlayerActionCounts[6] = 0;
    chr->m_PlayerActionCounts[7] = 0;
}

/** Stops counting what the player does. */
static void DisableGetPlayerAction(ChrHandle handle) {
    as::Context::current()->done();
    Chr* chr = handle.operator->();
    chr->m_GetPlayerAction = false;
    chr->m_PlayerActionCounts[0] = 0;
    chr->m_PlayerActionCounts[1] = 0;
    chr->m_PlayerActionCounts[7] = 0;
    chr->m_PlayerActionCounts[2] = 0;
    chr->m_PlayerActionCounts[6] = 0;
    chr->m_PlayerActionCounts[8] = 0;
}

/**
 * How often the player has turned round or pressed a direction in quick succession. The count goes back to 0
 * after a pause.
 */
static s32 GetPlayerDirCount(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_PlayerActionCounts[wld::chr::PLAYER_ACTION_DIR];
}

/** How often the player has used the hammer in quick succession. The count goes back to 0 after a pause. */
static s32 GetPlayerHammerCount(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_PlayerActionCounts[wld::chr::PLAYER_ACTION_HAMMER];
}

/** How often the player has jumped in quick succession. The count goes back to 0 after a pause. */
static s32 GetPlayerJumpCount(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_PlayerActionCounts[wld::chr::PLAYER_ACTION_JUMP];
}

/** The width of a character as it is drawn. */
static f32 GetRenderWidth(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_RenderWidth;
}

/** The height of a character as it is drawn. */
static f32 GetRenderHeight(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_RenderHeight;
}

/** The depth of a character as it is drawn. */
static f32 GetRenderDepth(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_RenderDepth;
}

/** The width, height and depth of a character as it is drawn. */
static math::Vec3 GetRenderSize(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return math::Vec3(chr->m_RenderWidth, chr->m_RenderHeight, chr->m_RenderDepth);
}

/** The house a character is in, empty when it is outside. */
static as::string GetHouseId(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return as::string(chr->m_HouseId.c_str());
}

/** Notes which house a character is in, so that it is shown and hidden with that house. */
static void SetHouseId(ChrHandle handle, as::string houseId) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->setHouseId(houseId.c_str());
}

/** How many doors now hold a character for its house. Guess: from the name. */
static s32 GetHouseDoorRefCnt(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HouseDoorRefCnt;
}

/** Sets how many doors now hold a character for its house. Guess: from the name. */
static void SetHouseDoorRefCnt(ChrHandle handle, s32 cnt) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_HouseDoorRefCnt = cnt;
}

/** The message that says what a character or thing is for. */
static as::string GetHelpLabel(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return as::string(chr->m_HelpLabel.c_str());
}

/** Sets the message that says what a character or thing is for. */
static void SetHelpLabel(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->setHelpLabel(label.c_str());
}

/** Takes a character out of its house and shows it with what is outside. */
static void SetHouseOut(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->setHouseId("");
    chr->setHouseOut();
    chr->m_HouseDoorRefCnt = 0;
}

/** Keeps a character from fading out near the camera, or lets it again. */
static void SetDisableUseDistErase(ChrHandle handle, bool flag) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_DisableUseDistErase = flag;
}

/**
 * Makes a character fade out while Mario is inside the map object `parentId`, instead of when it is near the
 * camera.
 */
static void SetDistEraseParent(ChrHandle handle, as::string parentId) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    if (const char* id = parentId.c_str()) {
        chr->m_DistEraseParent = id;
    }
}

/** Pushes a character away when it overlaps with the player. */
static void EnableCorrectOverlapPlayer(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_CorrectOverlapPlayer = true;
}

/** Lets a character overlap with the player. */
static void DisableCorrectOverlapPlayer(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_CorrectOverlapPlayer = false;
}

/** Pushes a character away when it overlaps with the partner. */
static void EnableCorrectOverlapParty(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_CorrectOverlapParty = true;
}

/** Lets a character overlap with the partner. */
static void DisableCorrectOverlapParty(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_CorrectOverlapParty = false;
}

static as::RegisterGlobalFunction s_GetName("chr", asFUNCTION(GetName), "string GetName(Handle handle)");
static as::RegisterGlobalFunction s_GetID("chr", asFUNCTION(GetID), "string GetID(Handle handle)");
static as::RegisterGlobalFunction s_IsValidHandle("chr", asFUNCTION(IsValidHandle), "bool IsValidHandle(Handle handle)");
static as::RegisterGlobalFunction s_GetFirstPos("chr", asFUNCTION(GetFirstPos), "const math::Vec3& GetFirstPos(Handle handle)");
static as::RegisterGlobalFunction s__GetFirstPos("chr", asFUNCTION(_GetFirstPos), "const math::Vec3& _GetFirstPos(const Handle& handle)");
static as::RegisterGlobalFunction s_SetFirstPos("chr", asFUNCTION(SetFirstPos), "void SetFirstPos(Handle handle, math::Vec3 & pos)");
static as::RegisterGlobalFunction s_GetFirstDir("chr", asFUNCTION(GetFirstDir), "f32 GetFirstDir(Handle handle)");
static as::RegisterGlobalFunction s_SetFirstDir("chr", asFUNCTION(SetFirstDir), "void SetFirstDir(Handle handle, f32 dir)");
static as::RegisterGlobalFunction s_GetPos("chr", asFUNCTION(GetPos), "math::Vec3 GetPos(Handle handle)");
static as::RegisterGlobalFunction s_GetPrevPos("chr", asFUNCTION(GetPrevPos), "math::Vec3 GetPrevPos(Handle handle)");
static as::RegisterGlobalFunction s_GetMoveVec("chr", asFUNCTION(GetMoveVec), "math::Vec3 GetMoveVec(Handle handle)");
static as::RegisterGlobalFunction s_GetPosX("chr", asFUNCTION(GetPosX), "as_f32 GetPosX(Handle handle)");
static as::RegisterGlobalFunction s_GetPosY("chr", asFUNCTION(GetPosY), "as_f32 GetPosY(Handle handle)");
static as::RegisterGlobalFunction s_GetPosZ("chr", asFUNCTION(GetPosZ), "as_f32 GetPosZ(Handle handle)");
static as::RegisterGlobalFunction s_SetPos("chr", asFUNCTION(SetPos), "void SetPos(Handle handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetPosX("chr", asFUNCTION(SetPosX), "void SetPosX(Handle handle, f32 x)");
static as::RegisterGlobalFunction s_SetPosY("chr", asFUNCTION(SetPosY), "void SetPosY(Handle handle, f32 y)");
static as::RegisterGlobalFunction s_SetPosZ("chr", asFUNCTION(SetPosZ), "void SetPosZ(Handle handle, f32 z)");
static as::RegisterGlobalFunction s_SetPos_Fast("chr", asFUNCTION(SetPos_Fast), "void SetPos_Fast(Handle handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetPosX_Fast("chr", asFUNCTION(SetPosX_Fast), "void SetPosX_Fast(Handle handle, f32 x)");
static as::RegisterGlobalFunction s_SetPosY_Fast("chr", asFUNCTION(SetPosY_Fast), "void SetPosY_Fast(Handle handle, f32 y)");
static as::RegisterGlobalFunction s_SetPosZ_Fast("chr", asFUNCTION(SetPosZ_Fast), "void SetPosZ_Fast(Handle handle, f32 z)");
static as::RegisterGlobalFunction s_GetScale("chr", asFUNCTION(GetScale), "math::Vec3 GetScale(Handle handle)");
static as::RegisterGlobalFunction s_GetScaleX("chr", asFUNCTION(GetScaleX), "as_f32 GetScaleX(Handle handle)");
static as::RegisterGlobalFunction s_GetScaleY("chr", asFUNCTION(GetScaleY), "as_f32 GetScaleY(Handle handle)");
static as::RegisterGlobalFunction s_GetScaleZ("chr", asFUNCTION(GetScaleZ), "as_f32 GetScaleZ(Handle handle)");
static as::RegisterGlobalFunction s_SetScale("chr", asFUNCTION(SetScale), "void SetScale(Handle handle, const math::Vec3& scale)");
static as::RegisterGlobalFunction s_SetScaleX("chr", asFUNCTION(SetScaleX), "void SetScaleX(Handle handle, f32 x)");
static as::RegisterGlobalFunction s_SetScaleY("chr", asFUNCTION(SetScaleY), "void SetScaleY(Handle handle, f32 y)");
static as::RegisterGlobalFunction s_SetScaleZ("chr", asFUNCTION(SetScaleZ), "void SetScaleZ(Handle handle, f32 z)");
static as::RegisterGlobalFunction s_SetMatrix("chr", asFUNCTION(SetMatrix), "void SetMatrix(Handle handle, const math::Mtx43& matrix)");
static as::RegisterGlobalFunction s_GetPrivWork("chr", asFUNCTION(GetPrivWork), "as::Variable& GetPrivWork(Handle handle, int no)");
static as::RegisterGlobalFunction s_GetWork("chr", asFUNCTION(GetWork), "as::Variable& GetWork(Handle handle, int no)");
static as::RegisterGlobalFunction s_SetCameraFadeNear("chr", asFUNCTION(SetCameraFadeNear), "void SetCameraFadeNear(Handle handle, float dist)");
static as::RegisterGlobalFunction s_GetCameraFadeNear("chr", asFUNCTION(GetCameraFadeNear), "float GetCameraFadeNear(Handle handle)");
static as::RegisterGlobalFunction s_SetMaterialParam("chr", asFUNCTIONPR(SetMaterialParam, (ChrHandle, as::string, const math::Vec3&), void), "void SetMaterialParam(Handle handle, string name, const math::Vec3& v)");
static as::RegisterGlobalFunction s_SetMaterialParam_2("chr", asFUNCTIONPR(SetMaterialParam, (ChrHandle, as::string, f32), void), "void SetMaterialParam(Handle handle, string name, float v)");
static as::RegisterGlobalFunction s_StatusFlgCheck("chr", asFUNCTION(StatusFlgCheck), "bool StatusFlgCheck( Handle handle,uint32_t flg)");
static as::RegisterGlobalFunction s_StatusFlgOn("chr", asFUNCTION(StatusFlgOn), "void StatusFlgOn( Handle handle,uint32_t flg)");
static as::RegisterGlobalFunction s_StatusFlgOff("chr", asFUNCTION(StatusFlgOff), "void StatusFlgOff( Handle handle,uint32_t flg)");
static as::RegisterGlobalFunction s_AttributeFlgCheck("chr", asFUNCTION(AttributeFlgCheck), "bool AttributeFlgCheck( Handle handle,uint32_t flg)");
static as::RegisterGlobalFunction s_AttributeFlgOn("chr", asFUNCTION(AttributeFlgOn), "void AttributeFlgOn( Handle handle,uint32_t flg)");
static as::RegisterGlobalFunction s_AttributeFlgOff("chr", asFUNCTION(AttributeFlgOff), "void AttributeFlgOff( Handle handle,uint32_t flg)");
static as::RegisterGlobalFunction s_ReactionFlgCheck("chr", asFUNCTION(ReactionFlgCheck), "bool ReactionFlgCheck( Handle handle,uint32_t flg)");
static as::RegisterGlobalFunction s_ReactionFlgOn("chr", asFUNCTION(ReactionFlgOn), "void ReactionFlgOn( Handle handle,uint32_t flg)");
static as::RegisterGlobalFunction s_ReactionFlgOff("chr", asFUNCTION(ReactionFlgOff), "void ReactionFlgOff( Handle handle,uint32_t flg)");
static as::RegisterGlobalFunction s_EnableGetPlayerAction("chr", asFUNCTION(EnableGetPlayerAction), "void EnableGetPlayerAction(Handle handle)");
static as::RegisterGlobalFunction s_DisableGetPlayerAction("chr", asFUNCTION(DisableGetPlayerAction), "void DisableGetPlayerAction(Handle handle)");
static as::RegisterGlobalFunction s_GetPlayerDirCount("chr", asFUNCTION(GetPlayerDirCount), "int GetPlayerDirCount(Handle handle)");
static as::RegisterGlobalFunction s_GetPlayerHammerCount("chr", asFUNCTION(GetPlayerHammerCount), "int GetPlayerHammerCount(Handle handle)");
static as::RegisterGlobalFunction s_GetPlayerJumpCount("chr", asFUNCTION(GetPlayerJumpCount), "int GetPlayerJumpCount(Handle handle)");
static as::RegisterGlobalFunction s_GetRenderWidth("chr", asFUNCTION(GetRenderWidth), "as_f32 GetRenderWidth(Handle handle)");
static as::RegisterGlobalFunction s_GetRenderHeight("chr", asFUNCTION(GetRenderHeight), "as_f32 GetRenderHeight(Handle handle)");
static as::RegisterGlobalFunction s_GetRenderDepth("chr", asFUNCTION(GetRenderDepth), "as_f32 GetRenderDepth(Handle handle)");
static as::RegisterGlobalFunction s_GetRenderSize("chr", asFUNCTION(GetRenderSize), "math::Vec3 GetRenderSize(Handle handle)");
static as::RegisterGlobalFunction s_GetHouseId("chr", asFUNCTION(GetHouseId), "string GetHouseId(Handle handle)");
static as::RegisterGlobalFunction s_SetHouseId("chr", asFUNCTION(SetHouseId), "void SetHouseId(Handle handle, string houseId)");
static as::RegisterGlobalFunction s_GetHouseDoorRefCnt("chr", asFUNCTION(GetHouseDoorRefCnt), "as_s32 GetHouseDoorRefCnt(Handle handle)");
static as::RegisterGlobalFunction s_SetHouseDoorRefCnt("chr", asFUNCTION(SetHouseDoorRefCnt), "void SetHouseDoorRefCnt(Handle handle, as_s32 cnt)");
static as::RegisterGlobalFunction s_GetHelpLabel("chr", asFUNCTION(GetHelpLabel), "string GetHelpLabel(Handle handle)");
static as::RegisterGlobalFunction s_SetHelpLabel("chr", asFUNCTION(SetHelpLabel), "void SetHelpLabel(Handle handle, string label)");
static as::RegisterGlobalFunction s_SetHouseOut("chr", asFUNCTION(SetHouseOut), "void SetHouseOut(Handle handle)");
static as::RegisterGlobalFunction s_SetDisableUseDistErase("chr", asFUNCTION(SetDisableUseDistErase), "void SetDisableUseDistErase(Handle handle, bool flag)");
static as::RegisterGlobalFunction s_SetDistEraseParent("chr", asFUNCTION(SetDistEraseParent), "void SetDistEraseParent(Handle handle, string parentId)");
static as::RegisterGlobalFunction s_EnableCorrectOverlapPlayer("chr", asFUNCTION(EnableCorrectOverlapPlayer), "void EnableCorrectOverlapPlayer(Handle handle)");
static as::RegisterGlobalFunction s_DisableCorrectOverlapPlayer("chr", asFUNCTION(DisableCorrectOverlapPlayer), "void DisableCorrectOverlapPlayer(Handle handle)");
static as::RegisterGlobalFunction s_EnableCorrectOverlapParty("chr", asFUNCTION(EnableCorrectOverlapParty), "void EnableCorrectOverlapParty(Handle handle)");
static as::RegisterGlobalFunction s_DisableCorrectOverlapParty("chr", asFUNCTION(DisableCorrectOverlapParty), "void DisableCorrectOverlapParty(Handle handle)");
