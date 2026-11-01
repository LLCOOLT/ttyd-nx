// The script namespace `chr`: a character's name, position, scale, flags and house.

#include <string>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

// FAKE: kept alive until the registration records are decompiled.
#define NATIVE __attribute__((used)) static

NATIVE as::string GetName(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return as::string(chr->m_Name);
}

NATIVE as::string GetID(ChrHandle handle) {
    as::Context::current()->done();
    return as::string(handle->getId() != nullptr ? handle->getId() : "");
}

NATIVE bool IsValidHandle(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr != nullptr;
}

NATIVE const math::Vec3& GetFirstPos(ChrHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_FirstPos;
}

NATIVE const math::Vec3& _GetFirstPos(const ChrHandle& handle) {
    as::Context::current()->done();
    return handle.get()->m_FirstPos;
}

NATIVE void SetFirstPos(ChrHandle handle, math::Vec3& pos) {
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

NATIVE f32 GetFirstDir(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_FirstDir;
}

NATIVE void SetFirstDir(ChrHandle handle, f32 dir) {
    as::Context::current()->done();
    Chr* chr = handle.operator->();
    chr->m_Dir = dir;
    chr->m_FirstDir = dir;
}

NATIVE math::Vec3 GetPos(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Position;
}

NATIVE math::Vec3 GetPrevPos(ChrHandle handle) {
    as::Context::current()->done();
    Chr* chr = handle.operator->();
    return chr->m_Position - chr->m_MoveVec;
}

NATIVE math::Vec3 GetMoveVec(ChrHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_MoveVec;
}

NATIVE f32 GetPosX(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Position.get_x();
}

NATIVE f32 GetPosY(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Position.get_y();
}

NATIVE f32 GetPosZ(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Position.get_z();
}

NATIVE void SetPos(ChrHandle handle, const math::Vec3& pos) {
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

NATIVE void SetPosX(ChrHandle handle, f32 x) {
    Chr* chr = handle.operator->();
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

NATIVE void SetPosY(ChrHandle handle, f32 y) {
    Chr* chr = handle.operator->();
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

NATIVE void SetPosZ(ChrHandle handle, f32 z) {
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

NATIVE void SetPos_Fast(ChrHandle handle, const math::Vec3& pos) {
    handle->m_Position = pos;
    as::Context::current()->done();
}

NATIVE void SetPosX_Fast(ChrHandle handle, f32 x) {
    handle->m_Position.set_x(x);
    as::Context::current()->done();
}

NATIVE void SetPosY_Fast(ChrHandle handle, f32 y) {
    handle->m_Position.set_y(y);
    as::Context::current()->done();
}

NATIVE void SetPosZ_Fast(ChrHandle handle, f32 z) {
    handle->m_Position.set_z(z);
    as::Context::current()->done();
}

NATIVE math::Vec3 GetScale(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Scale;
}

NATIVE f32 GetScaleX(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Scale.get_x();
}

NATIVE f32 GetScaleY(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Scale.get_y();
}

NATIVE f32 GetScaleZ(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Scale.get_z();
}

NATIVE void SetScale(ChrHandle handle, const math::Vec3& scale) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_Scale = scale;
}

NATIVE void SetScaleX(ChrHandle handle, f32 x) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_Scale.set_x(x);
}

NATIVE void SetScaleY(ChrHandle handle, f32 y) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_Scale.set_y(y);
}

NATIVE void SetScaleZ(ChrHandle handle, f32 z) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_Scale.set_z(z);
}

NATIVE as::Variable& GetPrivWork(ChrHandle handle, s32 no) {
    as::Context::current()->done();
    return *handle->m_Works[no];
}

NATIVE as::Variable& GetWork(ChrHandle handle, s32 no) {
    as::Context::current()->done();
    return *handle->m_Works[no + wld::chr::PRIV_WORK_COUNT];
}

NATIVE void SetCameraFadeNear(ChrHandle handle, f32 dist) {
    handle->m_CameraFadeNear = dist;
    as::Context::current()->done();
}

NATIVE f32 GetCameraFadeNear(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_CameraFadeNear;
}

NATIVE bool StatusFlgCheck(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    return (handle->m_StatusFlags & flg) != 0;
}

NATIVE void StatusFlgOn(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    handle->m_StatusFlags |= flg;
}

NATIVE void StatusFlgOff(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    handle->m_StatusFlags &= ~flg;
}

NATIVE bool AttributeFlgCheck(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    return (handle->m_AttributeFlags & flg) != 0;
}

NATIVE void AttributeFlgOn(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    handle->m_AttributeFlags |= flg;
}

NATIVE void AttributeFlgOff(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    handle->m_AttributeFlags &= ~flg;
}

NATIVE bool ReactionFlgCheck(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    return (handle->m_ReactionFlags & flg) != 0;
}

NATIVE void ReactionFlgOn(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    handle->m_ReactionFlags |= flg;
}

NATIVE void ReactionFlgOff(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    handle->m_ReactionFlags &= ~flg;
}

NATIVE void EnableGetPlayerAction(ChrHandle handle) {
    as::Context::current()->done();
    Chr* chr = handle.operator->();
    chr->m_GetPlayerAction = true;
    chr->m_PlayerActionCounts[2] = 0;
    chr->m_PlayerActionCounts[8] = 0;
    chr->m_PlayerActionCounts[0] = 0;
    chr->m_PlayerActionCounts[1] = 0;
    chr->m_PlayerActionCounts[6] = 0;
    chr->m_PlayerActionCounts[7] = 0;
}

NATIVE void DisableGetPlayerAction(ChrHandle handle) {
    as::Context::current()->done();
    Chr* chr = handle.operator->();
    chr->m_GetPlayerAction = false;
    chr->m_PlayerActionCounts[2] = 0;
    chr->m_PlayerActionCounts[8] = 0;
    chr->m_PlayerActionCounts[0] = 0;
    chr->m_PlayerActionCounts[1] = 0;
    chr->m_PlayerActionCounts[6] = 0;
    chr->m_PlayerActionCounts[7] = 0;
}

NATIVE s32 GetPlayerDirCount(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_PlayerActionCounts[wld::chr::PLAYER_ACTION_DIR];
}

NATIVE s32 GetPlayerHammerCount(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_PlayerActionCounts[wld::chr::PLAYER_ACTION_HAMMER];
}

NATIVE s32 GetPlayerJumpCount(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_PlayerActionCounts[wld::chr::PLAYER_ACTION_JUMP];
}

NATIVE f32 GetRenderWidth(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_RenderWidth;
}

NATIVE f32 GetRenderHeight(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_RenderHeight;
}

NATIVE f32 GetRenderDepth(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_RenderDepth;
}

NATIVE math::Vec3 GetRenderSize(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return math::Vec3(chr->m_RenderWidth, chr->m_RenderHeight, chr->m_RenderDepth);
}

NATIVE as::string GetHouseId(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return as::string(chr->m_HouseId.c_str());
}

NATIVE void SetHouseId(ChrHandle handle, as::string houseId) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->setHouseId(houseId.c_str());
}

NATIVE s32 GetHouseDoorRefCnt(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HouseDoorRefCnt;
}

NATIVE void SetHouseDoorRefCnt(ChrHandle handle, s32 cnt) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_HouseDoorRefCnt = cnt;
}

NATIVE as::string GetHelpLabel(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return as::string(chr->m_HelpLabel.c_str());
}

NATIVE void SetHelpLabel(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->setHelpLabel(label.c_str());
}

NATIVE void SetHouseOut(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->setHouseId("");
    chr->setHouseOut();
    chr->m_HouseDoorRefCnt = 0;
}

NATIVE void SetDisableUseDistErase(ChrHandle handle, bool flag) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_DisableUseDistErase = flag;
}

NATIVE void SetDistEraseParent(ChrHandle handle, as::string parentId) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    if (const char* id = parentId.c_str()) {
        chr->m_DistEraseParent = id;
    }
}

NATIVE void EnableCorrectOverlapPlayer(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_CorrectOverlapPlayer = true;
}

NATIVE void DisableCorrectOverlapPlayer(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_CorrectOverlapPlayer = false;
}

NATIVE void EnableCorrectOverlapParty(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_CorrectOverlapParty = true;
}

NATIVE void DisableCorrectOverlapParty(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_CorrectOverlapParty = false;
}
