// The modes of the battle camera (BattleCamera::main in src/wld/btl/sub.cpp calls them).

#include <cstring>

#include "gfx/camera.h"
#include "pouch/pouch.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
#include "wld/btl/camera/constants.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "script/game.h"
#include "wld/btl/unit/parts.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {

namespace {

/**
 * The place of a part: its own for a PARTSATTR_Independence part, else its offset from its unit
 * (x turned with the unit's move direction).
 */
inline math::Vec3 GetPartsPos(unit::UNITPARTS* parts) {
    bool indep = parts->m_Attribute & unit::PARTSATTR_Independence;
    f32 x = indep ? parts->m_Position.get_x()
                  : parts->m_Unit->m_Position.get_x() + parts->m_Unit->m_FaceDirection * parts->m_OffsetPos.get_x();
    math::Vec3 pos = indep ? parts->m_Position : parts->m_Unit->m_Position + parts->m_OffsetPos;
    pos.set_x(x);
    return pos;
}

/** The part `partsId` of the unit `unitId`, null when there is no such unit. */
inline unit::UNITPARTS* GetUnitParts(s32 unitId, s32 partsId) {
    unit::BTLUNIT* unit = g_BattleWork->getUnit(unitId);
    if (unit == nullptr) {
        return nullptr;
    }
    return unit->getParts(partsId);
}

/** The part with id `id` of `unit`, which has one. */
inline unit::UNITPARTS* FindParts(unit::BTLUNIT* unit, s32 id) {
    unit::UNITPARTS* parts = unit->m_Parts;
    if (id < 0 || parts->m_Next == nullptr) {
        return parts;
    }
    while (parts->getId() != id) {
        parts = parts->m_Next;
    }
    return parts;
}

/** The place of a part as GetPartsPos gives it, worked out one component at a time. */
inline math::Vec3 GetPartsPosXYZ(unit::UNITPARTS* parts) {
    f32 x, y, z;
    if (parts->m_Attribute & unit::PARTSATTR_Independence) {
        x = parts->m_Position.get_x();
        y = parts->m_Position.get_y();
        z = parts->m_Position.get_z();
    } else {
        unit::BTLUNIT* unit = parts->m_Unit;
        f32 px = unit->m_Position.get_x();
        f32 py = unit->m_Position.get_y();
        f32 pz = unit->m_Position.get_z();
        f32 ox = parts->m_OffsetPos.get_x();
        f32 oy = parts->m_OffsetPos.get_y();
        f32 oz = parts->m_OffsetPos.get_z();
        s32 face = unit->m_FaceDirection;
        x = px + face * ox;
        y = py + oy;
        z = pz + oz;
    }
    return math::Vec3(x, y, z);
}

/** Where `world` shows on the 1920x1080 screen (counted from its middle), zero when it isn't on it. */
inline math::Vec3 GetScreenPos(const math::Vec3& world) {
    math::Vec3 screen;
    math::Vec3 place;
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        place = math::Vec3(1920.0f * screen.get_x() * 0.5f, 1080.0f * screen.get_y() * 0.5f, 0.0f);
    }
    return place;
}

/** Part `partsId` of unit `unitId` of `battleWork`. */
inline unit::UNITPARTS* FindUnitParts(BattleWork* battleWork, s32 unitId, s32 partsId) {
    return FindParts(battleWork->getUnit(unitId), partsId);
}

/** The default face direction of the side of `unit`. */
inline f32 GetAllianceDirection(unit::BTLUNIT* unit) {
    return static_cast<f32>(g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection);
}

/** How far a unit wider than 24 pulls the camera back. */
inline f32 GetWidthPull(unit::BTLUNIT* unit) {
    f32 pull = static_cast<f32>(unit->m_Width) - 24.0f;
    return pull < 0.0f ? 0.0f : pull;
}

}  // namespace

void BattleCamera::modeHomingUnit(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX,
                                  f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    units[0] = g_BattleWork->getUnit(work->m_HomingUnit[0]);
    if (units[0] == nullptr) {
        setMode(camera::BTLCAM_PRI_NORMAL, camera::BTL_CAMERA_MODE_DEFAULT);
        return;
    }
    parts[0] = GetUnitParts(work->m_HomingUnit[0], work->m_HomingParts[0]);
    unit::BTLUNIT* unit = units[0];
    s32 unitH = unit->m_Height;
    math::Vec3 pos = unit->m_Position;
    f32 h = (static_cast<f32>(unitH) - 50.0f) * 0.5f;
    f32 height = pos.get_y() + h;
    f32 pull = GetWidthPull(unit);
    f32 zoom = work->m_Zoom + pull * -1.5f;
    f32 lift = zoom / -9.0f;
    f32 y = height;
    if (y > 100.0f) {
        y = 100.0f;
    }
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) {
        if (height < -20.0f) {
            y = -20.0f;
        }
    } else {
        if (height < 0.0f) {
            y = 0.0f;
        }
    }
    f32 eyeY = y + 110.0f + lift;
    f32 atY = y + 60.0f + lift;
    if (atY > 100.0f) {
        atY = 100.0f;
    }
    if (eyeY > 100.0f) {
        eyeY = 100.0f;
    }
    f32 x = unit->m_Position.get_x();
    moveTo(1, 1, x, eyeY, 750.0f - zoom, x, atY, 0.0f - zoom, dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(m_ModeName, "かめら　ゆにっとついび");
}

void BattleCamera::modeHomingUnit2(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX,
                                   f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    units[0] = g_BattleWork->getUnit(work->m_HomingUnit[0]);
    units[1] = g_BattleWork->getUnit(work->m_HomingUnit[1]);
    if (units[0] == nullptr || units[1] == nullptr) {
        setMode(camera::BTLCAM_PRI_NORMAL, camera::BTL_CAMERA_MODE_DEFAULT);
        return;
    }
    parts[0] = GetUnitParts(work->m_HomingUnit[0], work->m_HomingParts[0]);
    parts[1] = FindUnitParts(g_BattleWork, work->m_HomingUnit[1], work->m_HomingParts[1]);
    unit::UNITPARTS* hit = parts[1];
    math::Vec3 pos = units[0]->m_Position;
    s32 face = g_BattleWork->m_Alliances[units[1]->m_Belong].m_FaceDirection;
    unit::BTLUNIT* target = units[1];
    f32 hitX = hit->m_Attribute & unit::PARTSATTR_Independence
                   ? hit->m_Position.get_x()
                   : hit->m_Unit->m_Position.get_x() + hit->m_Unit->m_FaceDirection * hit->m_OffsetPos.get_x();
    f32 pull0 = static_cast<f32>(units[0]->m_Width) - 24.0f;
    f32 pull1 = static_cast<f32>(target->m_Width) - 24.0f;
    pull0 = pull0 < 0.0f ? 0.0f : pull0;
    pull1 = pull1 < 0.0f ? 0.0f : pull1;
    f32 homeX = work->m_HomingPos[1].get_x();
    f32 span = homeX - work->m_HomingPos[0].get_x();
    f32 rate = 0.5f;
    if (span != 0.0f) {
        f32 scale = target->m_StatusMg;
        f32 dir = static_cast<f32>(face);
        rate = ((hitX + scale * hit->m_HitBaseOffset.get_x() * dir +
                 scale * hit->m_HitOffset.get_x() * dir) -
                pos.get_x()) /
               span;
    }
    if (rate > 1.0f) {
        rate = 1.0f;
    }
    if (rate < 0.5f) {
        rate = 0.5f;
    }
    f32 homeY = work->m_HomingPos[1].get_y();
    f32 lift = (homeY / 80.0f) * (pos.get_y() - homeY);
    f32 inv = 1.0f - rate;
    f32 zoom = (work->m_Zoom + work->m_Zoom + (pull0 + pull1) * -1.5f) * inv;
    f32 zdrop = zoom / -10.0f;
    f32 x = homeX * inv + 0.0f;
    if (lift > 100.0f) {
        lift = 100.0f;
    }
    if (lift < 0.0f) {
        lift = 0.0f;
    }
    lift += (1.0 - rate) * -20.0;
    moveTo(1, 1, x, zdrop + (lift + 110.0f), 750.0f - zoom, x, zdrop + (lift + 60.0f), 0.0f - zoom, dX,
           dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(m_ModeName, "かめら　２ゆにっとかんついび");
}

void BattleCamera::modeZoomUnit2(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX,
                                 f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    units[0] = g_BattleWork->getUnit(work->m_HomingUnit[0]);
    units[1] = g_BattleWork->getUnit(work->m_HomingUnit[1]);
    if (units[0] == nullptr || units[1] == nullptr) {
        setMode(camera::BTLCAM_PRI_NORMAL, camera::BTL_CAMERA_MODE_DEFAULT);
        return;
    }
    parts[0] = GetUnitParts(work->m_HomingUnit[0], work->m_HomingParts[0]);
    parts[1] = FindUnitParts(g_BattleWork, work->m_HomingUnit[1], work->m_HomingParts[1]);
    unit::BTLUNIT* target = units[1];
    unit::UNITPARTS* hit = parts[1];
    math::Vec3 pos = units[0]->m_Position;
    s32 face = g_BattleWork->m_Alliances[units[1]->m_Belong].m_FaceDirection;
    math::Vec3 hitPos = GetPartsPos(hit);
    f32 scale = target->m_StatusMg;
    f32 dir = static_cast<f32>(face);
    f32 py = hitPos.get_y();
    f32 x0 = hitPos.get_x() + scale * hit->m_HitBaseOffset.get_x() * dir;
    f32 y0 = py + scale * hit->m_HitBaseOffset.get_y();
    f32 hitX = x0 + scale * hit->m_HitOffset.get_x() * dir;
    f32 hitY = y0 + scale * hit->m_HitOffset.get_y();
    f32 pull = GetWidthPull(units[0]);
    f32 zoom = work->m_Zoom + work->m_Zoom + pull * -1.5f;
    f32 center = (pos.get_y() + hitY) * 0.5f;
    f32 lift = zoom / -10.0f;
    f32 y = center < 0.0f ? 0.0f : (center > 50.0f ? 50.0f : center);
    f32 x = (pos.get_x() + hitX) * 0.5f;
    moveTo(1, 1, x, lift + (y + 110.0f), 750.0f - zoom, x, lift + (y + 60.0f), 0.0f - zoom, dX,
           dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(m_ModeName, "かめら　２ゆにっとかんずーむ");
}

void BattleCamera::modeHomingParts(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX,
                                   f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    units[0] = g_BattleWork->getUnit(work->m_HomingUnit[0]);
    if (units[0] == nullptr) {
        setMode(camera::BTLCAM_PRI_NORMAL, camera::BTL_CAMERA_MODE_DEFAULT);
        return;
    }
    unit::BTLUNIT* u = g_BattleWork->getUnit(work->m_HomingUnit[0]);
    parts[0] = u != nullptr ? u->getParts(work->m_HomingParts[0]) : nullptr;
    if (parts[0] == nullptr) {
        setMode(camera::BTLCAM_PRI_NORMAL, camera::BTL_CAMERA_MODE_DEFAULT);
        return;
    }
    unit::BTLUNIT* unit = units[0];
    unit::UNITPARTS* part = parts[0];
    s32 face = g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection;
    math::Vec3 pos = GetPartsPos(part);
    f32 scale = unit->m_StatusMg;
    // Where the part is hit.
    f32 py = pos.get_y();
    f32 x0 = pos.get_x() + scale * part->m_HitBaseOffset.get_x() * static_cast<f32>(face);
    f32 h0 = py + scale * part->m_HitBaseOffset.get_y();
    f32 x = x0 + scale * part->m_HitOffset.get_x() * static_cast<f32>(face);
    f32 height = h0 + scale * part->m_HitOffset.get_y() +
                 (static_cast<f32>(unit->m_Height) - 50.0f) * 0.5f;
    f32 pull = GetWidthPull(unit);
    f32 zoom = work->m_Zoom + pull * -1.5f;
    f32 zoomY = zoom / -9.0f;
    f32 y = height < 0.0f ? 0.0f : (height > 100.0f ? 100.0f : height);
    moveTo(1, 1, x, y + 110.0f + zoomY, 750.0f - zoom, x, y + 60.0f + zoomY, 0.0f - zoom, dX, dY, dZ,
           dAtX, dAtY, dAtZ);
    std::strcpy(m_ModeName, "かめら　ぱーつついび");
}

void BattleCamera::modeHomingParts2(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX,
                                    f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    units[0] = g_BattleWork->getUnit(work->m_HomingUnit[0]);
    units[1] = g_BattleWork->getUnit(work->m_HomingUnit[1]);
    if (units[0] == nullptr || units[1] == nullptr) {
        setMode(camera::BTLCAM_PRI_NORMAL, camera::BTL_CAMERA_MODE_DEFAULT);
        return;
    }
    parts[0] = GetUnitParts(work->m_HomingUnit[0], work->m_HomingParts[0]);
    parts[1] = GetUnitParts(work->m_HomingUnit[1], work->m_HomingParts[1]);
    if (parts[0] == nullptr || parts[1] == nullptr) {
        setMode(camera::BTLCAM_PRI_NORMAL, camera::BTL_CAMERA_MODE_DEFAULT);
        return;
    }
    unit::UNITPARTS* hit = parts[1];
    math::Vec3 from = GetPartsPosXYZ(parts[0]);
    unit::BTLUNIT* target = units[1];
    s32 face = g_BattleWork->m_Alliances[target->m_Belong].m_FaceDirection;
    f32 hitX = GetPartsPos(hit).get_x();
    hitX = hitX + hit->m_HitBaseOffset.get_x() * target->m_StatusMg * static_cast<f32>(face) +
           target->m_StatusMg * hit->m_HitOffset.get_x() * static_cast<f32>(face);
    // In a first-attack battle, Mario's part counts from no further left than the middle.
    if (units[0]->m_KindId == UNITKIND_MARIO && (g_BattleWork->m_BattleFlags & BATTLEFLAG_FIRST_ATTACK) &&
        from.get_x() < 0.0f) {
        from.set_x(0.0f);
    }
    f32 homeX = work->m_HomingPos[1].get_x();
    f32 homeY = work->m_HomingPos[1].get_y();
    f32 span = homeX - work->m_HomingPos[0].get_x();
    f32 pull = GetWidthPull(units[0]) + GetWidthPull(target);
    if (span == 0.0f) {
        span = 1e-05f;
    }
    f32 rate = (hitX - from.get_x()) / span;
    if (rate > 1.0f) {
        rate = 1.0f;
    }
    f32 lift = (homeY / 80.0f) * (from.get_y() - homeY);
    if (rate < 0.5f) {
        rate = 0.5f;
    }
    if (lift > 100.0f) {
        lift = 100.0f;
    }
    if (lift < 0.0f) {
        lift = 0.0f;
    }
    f32 zoom = work->m_Zoom + work->m_Zoom;
    lift += (1.0 - rate) * -20.0;
    zoom = (zoom + pull * -1.5f) * (1.0f - rate);
    f32 eyeY = zoom / -10.0f + (lift + 110.0f);
    f32 x = (1.0f - rate) * homeX + 0.0f;
    f32 eyeZ = 750.0f - zoom;
    f32 atY = zoom / -10.0f + (lift + 40.0f);
    f32 atZ = 0.0f - zoom;
    f32 screenY = GetScreenPos(from * ui::g_DispScale).get_y();
    if (screenY >= 300.0f) {
        eyeY += screenY / 10.0f;
        atY += screenY / 10.0f;
    }
    if (!work->m_Limit || work->m_ModeReset || atY > work->m_LimitAtY) {
        work->m_LimitEyeY = eyeY;
        work->m_LimitAtY = atY;
    } else {
        eyeY = work->m_LimitEyeY;
        atY = work->m_LimitAtY;
    }
    moveTo(1, 1, x, eyeY, eyeZ, x, atY, atZ, dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(m_ModeName, "かめら　２ぱーつかんついび");
    work->m_ModeReset = false;
}

void BattleCamera::modeHomingUnitAudience(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts,
                                          f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    units[0] = g_BattleWork->getUnit(work->m_HomingUnit[0]);
    if (units[0] == nullptr) {
        setMode(camera::BTLCAM_PRI_NORMAL, camera::BTL_CAMERA_MODE_DEFAULT);
        return;
    }
    unit::BTLUNIT* unit = g_BattleWork->getUnit(work->m_HomingUnit[0]);
    parts[0] = unit != nullptr ? unit->getParts(work->m_HomingParts[0]) : nullptr;
    if (parts[0] == nullptr) {
        setMode(camera::BTLCAM_PRI_NORMAL, camera::BTL_CAMERA_MODE_DEFAULT);
        return;
    }
    // Unknown: 10 is stored here every frame; nothing in this mode reads it.
    work->m_HomingAudience = 10;
    const math::Vec3& pos = units[0]->m_Position;
    f32 audienceX = work->m_HomingPos[1].get_x();
    f32 span = audienceX - work->m_HomingPos[0].get_x();
    f32 rate = 0.5f;
    if (span != 0.0f) {
        rate = (audienceX - pos.get_x()) / span;
    }
    if (rate > 1.0f) {
        rate = 1.0f;
    }
    if (rate < 0.5f) {
        rate = 0.5f;
    }
    if (rate > 1.0f) {
        rate = 1.0f;
    }
    if (rate < 0.5f) {
        rate = 0.5f;
    }
    f32 dy = pos.get_y() - work->m_HomingPos[0].get_y();
    f32 zoom2 = work->m_Zoom + work->m_Zoom;
    rate = 1.0f - rate;
    f32 rise = dy + -100.0f;
    if (rise > 0.0f) {
        rise = 0.0f;
    }
    f32 x = audienceX * rate + 0.0f;
    if (rise <= -30.0f) {
        rise = -30.0f;
    }
    f32 negRate = -rate;
    f32 diffY = 125.0f - rise;
    f32 zoom = zoom2 * rate;
    f32 lift = diffY * negRate;
    moveTo(1, 1, x, lift + 110.0f, 750.0f - zoom, x, lift + 60.0f, 0.0f - zoom, dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(m_ModeName, "かめら　ゆにっとかんきゃくかんついび");
}

/**
 * The opening of a battle entered normally: after a frame the camera moves in from the distance of the stage
 * set, and after ten it hands over to the free move back to the view of the stage.
 */
void BattleCamera::modeEntry(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX, f32* dY,
                             f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    static const f32 s_StageSetDistance[3] = {830.0f, 920.0f, 1000.0f};
    f32 last = work->m_ModeTimer;
    f32 timer = last + pouch::g_PouchData->fieldTimeStep;
    work->m_ModeTimer = timer;
    if (last < 1.0f && timer >= 1.0f) {
        s64 set = static_cast<s64>(pouch::g_PouchData->batStageSet) - 1;
        f32 z = static_cast<u32>(set) < 3 ? s_StageSetDistance[set] : 717.0f;
        work->m_MoveSpeedLv = camera::CAMERA_SPEEDLV_WARP;
        work->m_ZoomSpeedLv = camera::CAMERA_SPEEDLV_WARP;
        moveTo(1, 1, 0.0f, 109.0f, z, 0.0f, 60.0f, -32.0f, dX, dY, dZ, dAtX, dAtY, dAtZ);
        timer = work->m_ModeTimer;
    }
    if (timer >= 10.0f && last < 10.0f) {
        work->m_ModeTimer = 0.0f;
        if (m_PriLimit < 1) {
            setMode(camera::BTLCAM_PRI_NORMAL, camera::BTL_CAMERA_MODE_FREE);
            m_MoveToStartEye.set_x(g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->m_View->m_Eye.GetX() / ui::g_DispScale);
            m_MoveToStartEye.set_y(g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->m_View->m_Eye.GetY() / ui::g_DispScale);
            m_MoveToStartEye.set_z(g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->m_View->m_Eye.GetZ() / ui::g_DispScale);
            m_MoveToEye = math::Vec3(m_DefaultPos[0], m_DefaultPos[1], m_DefaultPos[2]);
            m_MoveToStartAt.set_x(g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->m_View->m_At.GetX() / ui::g_DispScale);
            m_MoveToStartAt.set_y(g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->m_View->m_At.GetY() / ui::g_DispScale);
            m_MoveToStartAt.set_z(g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->m_View->m_At.GetZ() / ui::g_DispScale);
            m_MoveToAt = math::Vec3(m_DefaultAt[0], m_DefaultAt[1], m_DefaultAt[2]);
            m_MoveToFrame = 120;
            m_MoveToType = 4;
            m_MoveToCount = 120.0f;
        }
    }
    std::strcpy(m_ModeName, "かめら　ふつうにはいった");
}

void BattleCamera::modeMoveTo(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX, f32* dY,
                              f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    if (work->m_MoveToCount > 0.0f) {
        s32 moveSpeedLv = static_cast<s16>(work->m_MoveSpeedLv);
        f32 count = work->m_MoveToCount - pouch::g_PouchData->fieldTimeStep;
        if (count < 0.0f) {
            count = 0.0f;
        }
        work->m_MoveToCount = count;
        f32 x = IntplValue(work->m_MoveToStartEye.get_x(), work->m_MoveToEye.get_x(), work->m_MoveToType,
                           work->m_MoveToFrame - static_cast<s32>(work->m_MoveToCount), work->m_MoveToFrame, false);
        f32 y = IntplValue(work->m_MoveToStartEye.get_y(), work->m_MoveToEye.get_y(), work->m_MoveToType,
                           work->m_MoveToFrame - static_cast<s32>(work->m_MoveToCount), work->m_MoveToFrame, false);
        f32 z = IntplValue(work->m_MoveToStartEye.get_z(), work->m_MoveToEye.get_z(), work->m_MoveToType,
                           work->m_MoveToFrame - static_cast<s32>(work->m_MoveToCount), work->m_MoveToFrame, false);
        f32 atX = IntplValue(work->m_MoveToStartAt.get_x(), work->m_MoveToAt.get_x(), work->m_MoveToType,
                             work->m_MoveToFrame - static_cast<s32>(work->m_MoveToCount), work->m_MoveToFrame, false);
        f32 atY = IntplValue(work->m_MoveToStartAt.get_y(), work->m_MoveToAt.get_y(), work->m_MoveToType,
                             work->m_MoveToFrame - static_cast<s32>(work->m_MoveToCount), work->m_MoveToFrame, false);
        f32 atZ = IntplValue(work->m_MoveToStartAt.get_z(), work->m_MoveToAt.get_z(), work->m_MoveToType,
                             work->m_MoveToFrame - static_cast<s32>(work->m_MoveToCount), work->m_MoveToFrame, false);
        work->m_MoveSpeedLv = camera::CAMERA_SPEEDLV_WARP;
        work->m_ZoomSpeedLv = camera::CAMERA_SPEEDLV_WARP;
        moveTo(0, 0, x, y, z, atX, atY, atZ, dX, dY, dZ, dAtX, dAtY, dAtZ);
        work->m_MoveSpeedLv = moveSpeedLv;
    }
    std::memcpy(m_ModeName, "かめら　ふりー", sizeof("かめら　ふりー"));
}

/**
 * The view of the whole stage from the front. (The names of this and the modes below are made after
 * m_ModeName.)
 */
void CameraModeDefault(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    camera->moveTo(1, 1, work->m_DefaultPos[0], work->m_DefaultPos[1], work->m_DefaultPos[2], work->m_DefaultAt[0], work->m_DefaultAt[1],
                   work->m_DefaultAt[2], dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(work->m_ModeName, "かめら　でふぉると");
}

/** The default view of the stage, moved closer by the camera's zoom. */
void CameraModeDefaultZoom(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    f32 zoom = work->m_Zoom;
    camera->moveTo(1, 1, work->m_DefaultPos[0], work->m_DefaultPos[1], work->m_DefaultPos[2] - zoom * 0.5f,
                   work->m_DefaultAt[0], work->m_DefaultAt[1], work->m_DefaultAt[2] - zoom * 0.5f,
                   dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(work->m_ModeName, "かめら　でふぉるとズーム");
}

/** The view for choosing a target: the whole stage from the front. */
void CameraModeCursor(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    camera->moveTo(1, 1, 0.0f, 160.0f, 750.0f, 0.0f, 110.0f, 0.0f, dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(work->m_ModeName, "かめら　かーそるがうえに");
}

/** Holds the camera still where it was when the mode began. */
void CameraModeFix(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    if (work->m_ModeReset) {
        work->m_MoveToStartEye = math::Vec3(g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->m_View->m_Eye) / ui::g_DispScale;
        work->m_MoveToEye = math::Vec3(g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->m_View->m_At) / ui::g_DispScale;
    }
    camera->moveTo(0, 0, work->m_MoveToStartEye.get_x(), work->m_MoveToStartEye.get_y(), work->m_MoveToStartEye.get_z(),
                   work->m_MoveToEye.get_x(), work->m_MoveToEye.get_y(), work->m_MoveToEye.get_z(), dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(work->m_ModeName, "かめら　ふぃっくす");
    work->m_ModeReset = false;
}

/** Looks at the stage from behind, towards the audience. */
void CameraModeStageBack(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    camera->moveTo(1, 1, 0.0f, 110.0f, -750.0f, 0.0f, 60.0f, 0.0f, dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(work->m_ModeName, "かめら　ぶたいうら");
}

/** Looks at the stage from behind and high up. */
void CameraModeStageBack2(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    camera->moveTo(1, 1, 0.0f, 400.0f, -617.0f, 0.0f, 60.0f, 0.0f, dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(work->m_ModeName, "かめら　ぶたいうら２");
}

/** Backs away until the audience is in view; the bigger the stage set, the farther. */
void CameraModeAudience(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    static const f32 s_StageSetDistance[3] = {830.0f, 920.0f, 1000.0f};
    s64 set = static_cast<s64>(pouch::g_PouchData->batStageSet) - 1;
    f32 z = static_cast<u32>(set) < 3 ? s_StageSetDistance[set] : 717.0f;
    camera->moveTo(1, 1, 0.0f, 109.0f, z, 0.0f, 60.0f, -32.0f, dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(work->m_ModeName, "かめら　かんきゃく");
}

/** Looks down at the chosen audience member from the front and above. */
void CameraModeAudienceZoom(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    AudienceMember* member = &g_BattleWork->m_Audience->m_Members[work->m_HomingAudience];
    f32 x = member->m_Position.get_x();
    f32 z = member->m_Position.get_z();
    camera->moveTo(1, 0, x, 200.0f, z + 400.0f, x, 0.0f, z, dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(work->m_ModeName, "かめら　かんきゃくずーむついび");
}

/** Follows the chosen audience member close up. */
void CameraModeHomingAudience(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    AudienceMember* member = &g_BattleWork->m_Audience->m_Members[work->m_HomingAudience];
    u32 kind = member->m_Kind;
    camera->moveTo(1, 0,
                   member->m_Position.get_x(),
                   (member->m_Position.get_y() + g_AudienceKindParams[kind].m_ItemOffsetY) + 49.0f,
                   member->m_Position.get_z() + 200.0f,
                   member->m_Position.get_x(),
                   (member->m_Position.get_y() + g_AudienceKindParams[kind].m_ItemOffsetY),
                   member->m_Position.get_z(),
                   dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(work->m_ModeName, "かめら　かんきゃくついび");
}

/** The view while the audience throws things: the stage and the front rows. */
void CameraModeAudienceThrow(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    camera->moveTo(1, 0, 0.0f, 79.0f, 717.0f, 0.0f, 30.0f, -32.0f, dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(work->m_ModeName, "かめら　かんきゃくものなげ");
}

/** Moves in quickly on the middle of the stage. Guess: for an entry that went well. */
void CameraModeEntryGood(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    work->m_MoveSpeedLv = camera::CAMERA_SPEEDLV_WARP;
    work->m_ZoomSpeedLv = camera::CAMERA_SPEEDLV_WARP;
    camera->moveTo(1, 1, 0.0f, 110.0f, 500.0f, 0.0f, 60.0f, 0.0f, dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(work->m_ModeName, "かめら　うまくはいった");
}

/** Moves in quickly on Mario's side of the stage. Guess: for an entry that went badly. */
void CameraModeEntryBad(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    work->m_MoveSpeedLv = camera::CAMERA_SPEEDLV_WARP;
    work->m_ZoomSpeedLv = camera::CAMERA_SPEEDLV_WARP;
    camera->moveTo(1, 1, -100.0f, 110.0f, 500.0f, -100.0f, 60.0f, 0.0f, dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(work->m_ModeName, "かめら　だめにはいった");
}

/**
 * The victory view: close on Mario, or on the middle between him and his partner (a little lower in
 * BTL_CAMERA_MODE_WIN2).
 */
void CameraModeWin(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    unit::BTLUNIT* party = g_BattleWork->getParty();
    f32 x, y, z;
    if (party != nullptr) {
        f32 mx = mario->m_HomePosition.get_x();
        f32 my = mario->m_HomePosition.get_y();
        f32 mz = mario->m_HomePosition.get_z();
        f32 px = party->m_HomePosition.get_x();
        f32 py = party->m_HomePosition.get_y();
        f32 pz = party->m_HomePosition.get_z();
        x = (mx + px) * 0.5f;
        y = (my + py) * 0.5f;
        z = (mz + pz) * 0.5f;
        if (work->m_Mode == camera::BTL_CAMERA_MODE_WIN2) {
            y -= 20.0f;
        }
    } else {
        x = mario->m_HomePosition.get_x();
        y = mario->m_HomePosition.get_y();
        z = mario->m_HomePosition.get_z();
    }
    camera->moveTo(0, 1, x, y + 100.0f, z + 350.0f, x, y + 50.0f, 0.0f, dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(work->m_ModeName, "かめら　しょうり");
}

/** The defeat mode: leaves the camera where it is. */
void CameraModeLose(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    std::strcpy(work->m_ModeName, "かめら　はいぼく");
}

/** The view while running away: Mario's side of the stage. */
void CameraModeEscape(BattleCamera* camera, BattleCamera* work, f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    work->m_MoveSpeedLv = camera::CAMERA_SPEEDLV_FAST;
    work->m_ZoomSpeedLv = camera::CAMERA_SPEEDLV_FAST;
    camera->moveTo(1, 1, -100.0f, 100.0f, 400.0f, -100.0f, 50.0f, 0.0f, dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(work->m_ModeName, "かめら　にげてる");
}

}  // namespace btl
}  // namespace wld
