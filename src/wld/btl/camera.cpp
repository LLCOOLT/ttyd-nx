// The homing modes of the battle camera that BattleCamera::main (src/wld/btl/sub.cpp) calls out
// of line. main lies far from them; they sit after the timing tutor's mark (UIAcrobat), before
// the btl::effect natives.

#include <cstring>

#include "gfx/camera.h"
#include "pouch/pouch.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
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

// The place of a part: its own for a PARTSATTR_Independence part, else its offset from its unit
// (x turned with the unit's move direction).
inline math::Vec3 GetPartsPos(unit::UNITPARTS* parts) {
    bool indep = parts->m_Attribute & unit::PARTSATTR_Independence;
    f32 x = indep ? parts->m_Position.get_x()
                  : parts->m_Unit->m_Position.get_x() + parts->m_Unit->m_FaceDirection * parts->m_OffsetPos.get_x();
    math::Vec3 pos = indep ? parts->m_Position : parts->m_Unit->m_Position + parts->m_OffsetPos;
    pos.set_x(x);
    return pos;
}

// The part `partsId` of the unit `unitId`, null when there is no such unit.
inline unit::UNITPARTS* GetUnitParts(s32 unitId, s32 partsId) {
    unit::BTLUNIT* unit = g_BattleWork->getUnit(unitId);
    if (unit == nullptr) {
        return nullptr;
    }
    return unit->getParts(partsId);
}

// The part with id `id` of `unit`, which has one.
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

// The default face direction of the side of `unit`.
inline f32 GetAllianceDirection(unit::BTLUNIT* unit) {
    return static_cast<f32>(g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection);
}

// How far a unit wider than 24 pulls the camera back.
inline f32 GetWidthPull(unit::BTLUNIT* unit) {
    f32 pull = static_cast<f32>(unit->m_Width) - 24.0f;
    return pull < 0.0f ? 0.0f : pull;
}

}  // namespace

// 0x71008337a8
void BattleCamera::modeHomingUnit(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX,
                                  f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    units[0] = g_BattleWork->getUnit(work->m_HomingUnit[0]);
    if (units[0] == nullptr) {
        setMode(0, 0);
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

// 0x71008339a8
void BattleCamera::modeHomingUnit2(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX,
                                   f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    units[0] = g_BattleWork->getUnit(work->m_HomingUnit[0]);
    units[1] = g_BattleWork->getUnit(work->m_HomingUnit[1]);
    if (units[0] == nullptr || units[1] == nullptr) {
        setMode(0, 0);
        return;
    }
    parts[0] = GetUnitParts(work->m_HomingUnit[0], work->m_HomingParts[0]);
    parts[1] = FindParts(g_BattleWork->getUnit(work->m_HomingUnit[1]), work->m_HomingParts[1]);
    unit::UNITPARTS* hit = parts[1];
    math::Vec3 pos = units[0]->m_Position;
    s32 face = g_BattleWork->m_Alliances[units[1]->m_Belong].m_FaceDirection;
    unit::BTLUNIT* target = units[1];
    f32 hitX = hit->m_Attribute & unit::PARTSATTR_Independence
                   ? hit->m_Position.get_x()
                   : hit->m_Unit->m_Position.get_x() + hit->m_Unit->m_FaceDirection * hit->m_OffsetPos.get_x();
    f32 pull0 = GetWidthPull(units[0]);
    f32 pull1 = GetWidthPull(target);
    f32 homeX = work->m_HomingPos[1].get_x();
    f32 span = homeX - work->m_HomingPos[0].get_x();
    f32 rate = 0.5f;
    if (span != 0.0f) {
        f32 scale = target->m_StatusMg;
        f32 dir = static_cast<f32>(face);
        rate = ((hitX + scale * hit->m_HitBaseOffset.get_x() * dir +
                 scale * hit->m_HitOffset.get_x() * dir) - pos.get_x()) /
               span;
    }
    if (rate > 1.0f) {
        rate = 1.0f;
    }
    if (rate < 0.5f) {
        rate = 0.5f;
    }
    f32 pull = (pull0 + pull1) * -1.5f;
    f32 homeY = work->m_HomingPos[1].get_y();
    f32 x = homeX * (1.0f - rate) + 0.0f;
    f32 lift = (homeY / 80.0f) * (pos.get_y() - homeY);
    f32 zoom = (work->m_Zoom + work->m_Zoom + pull) * (1.0f - rate);
    f32 zdrop = zoom / -10.0f;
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

// 0x7100833ce8
void BattleCamera::modeZoomUnit2(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX,
                                 f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    units[0] = g_BattleWork->getUnit(work->m_HomingUnit[0]);
    units[1] = g_BattleWork->getUnit(work->m_HomingUnit[1]);
    if (units[0] == nullptr || units[1] == nullptr) {
        setMode(0, 0);
        return;
    }
    parts[0] = GetUnitParts(work->m_HomingUnit[0], work->m_HomingParts[0]);
    parts[1] = FindParts(g_BattleWork->getUnit(work->m_HomingUnit[1]), work->m_HomingParts[1]);
    unit::BTLUNIT* target = units[1];
    unit::UNITPARTS* hit = parts[1];
    math::Vec3 pos = units[0]->m_Position;
    s32 face = g_BattleWork->m_Alliances[units[1]->m_Belong].m_FaceDirection;
    math::Vec3 hitPos = GetPartsPos(hit);
    f32 scale = target->m_StatusMg;
    f32 dir = static_cast<f32>(face);
    f32 y0 = hitPos.get_y() + scale * hit->m_HitBaseOffset.get_y();
    f32 hitY = y0 + scale * hit->m_HitOffset.get_y();
    f32 x0 = hitPos.get_x() + scale * hit->m_HitBaseOffset.get_x() * dir;
    f32 hitX = x0 + scale * hit->m_HitOffset.get_x() * dir;
    f32 zoom = work->m_Zoom + work->m_Zoom + GetWidthPull(units[0]) * -1.5f;
    f32 center = (pos.get_y() + hitY) * 0.5f;
    f32 x = (pos.get_x() + hitX) * 0.5f;
    f32 y = center < 0.0f ? 0.0f : (center > 50.0f ? 50.0f : center);
    moveTo(1, 1, x, zoom / -10.0f + (y + 110.0f), 750.0f - zoom, x, zoom / -10.0f + (y + 60.0f), 0.0f - zoom, dX,
           dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(m_ModeName, "かめら　２ゆにっとかんずーむ");
}

// 0x7100833fd0
void BattleCamera::modeHomingParts(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX,
                                   f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    units[0] = g_BattleWork->getUnit(work->m_HomingUnit[0]);
    if (units[0] == nullptr) {
        setMode(0, 0);
        return;
    }
    unit::BTLUNIT* u = g_BattleWork->getUnit(work->m_HomingUnit[0]);
    parts[0] = u != nullptr ? u->getParts(work->m_HomingParts[0]) : nullptr;
    if (parts[0] == nullptr) {
        setMode(0, 0);
        return;
    }
    unit::BTLUNIT* unit = units[0];
    unit::UNITPARTS* part = parts[0];
    s32 face = g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection;
    math::Vec3 pos = GetPartsPos(part);
    f32 scale = unit->m_StatusMg;
    // Main's order: both base offsets, then both hit offsets; the pull is read before the zoom.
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

// 0x710083422c
void BattleCamera::modeHomingParts2(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX,
                                    f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    units[0] = g_BattleWork->getUnit(work->m_HomingUnit[0]);
    units[1] = g_BattleWork->getUnit(work->m_HomingUnit[1]);
    if (units[0] == nullptr || units[1] == nullptr) {
        setMode(0, 0);
        return;
    }
    parts[0] = g_BattleWork->getUnit(work->m_HomingUnit[0])->getParts(work->m_HomingParts[0]);
    parts[1] = g_BattleWork->getUnit(work->m_HomingUnit[1])->getParts(work->m_HomingParts[1]);
    if (parts[0] == nullptr || parts[1] == nullptr) {
        setMode(0, 0);
        return;
    }
    unit::BTLUNIT* target = units[1];
    unit::UNITPARTS* hit = parts[1];
    math::Vec3 from = GetPartsPos(parts[0]);
    f32 hitX = GetPartsPos(hit).get_x();
    f32 dir = GetAllianceDirection(target);
    // Mario on the audience's side counts from no further left than the middle.
    if (units[0]->m_KindId == unit::KIND_ID_MARIO && (g_BattleWork->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) &&
        from.get_x() < 0.0f) {
        from.set_x(0.0f);
    }
    f32 homeX = work->m_HomingPos[1].get_x();
    f32 homeY = work->m_HomingPos[1].get_y();
    f32 span = homeX - work->m_HomingPos[0].get_x();
    if (span == 0.0f) {
        span = 1e-05f;
    }
    f32 rate = ((hitX + hit->m_HitBaseOffset.get_x() * target->m_StatusMg * dir +
                 target->m_StatusMg * hit->m_HitOffset.get_x() * dir) - from.get_x()) /
               span;
    f32 pull = GetWidthPull(units[0]) + GetWidthPull(target);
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
    f32 zoom = (work->m_Zoom + work->m_Zoom + pull * -1.5f) * (1.0f - rate);
    lift += (1.0 - rate) * -20.0;
    f32 eyeY = zoom / -10.0f + (lift + 110.0f);
    f32 atY = zoom / -10.0f + (lift + 40.0f);
    // A part high on the screen lifts the camera.
    math::Vec3 world = from * ui::g_DispScale;
    math::Vec3 screen;
    f32 screenY = 0.0f;
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        screen = math::Vec3(1920.0f * screen.get_x() * 0.5f, 1080.0f * screen.get_y() * 0.5f, 0.0f);
        screenY = screen.get_y();
    }
    f32 x = (1.0f - rate) * homeX + 0.0f;
    if (screenY >= 300.0f) {
        atY += screenY / 10.0f;
        eyeY += screenY / 10.0f;
    }
    if (!work->m_Limit || work->m_ModeReset || work->m_LimitAtY < atY) {
        work->m_LimitEyeY = eyeY;
        work->m_LimitAtY = atY;
    } else {
        eyeY = work->m_LimitEyeY;
        atY = work->m_LimitAtY;
    }
    moveTo(1, 1, x, eyeY, 750.0f - zoom, x, atY, 0.0f - zoom, dX, dY, dZ, dAtX, dAtY, dAtZ);
    work->m_ModeReset = false;
    std::strcpy(m_ModeName, "かめら　２ぱーつかんついび");
}

// 0x71008346f4
void BattleCamera::modeHomingUnitAudience(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts,
                                          f32* dX, f32* dY, f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    units[0] = g_BattleWork->getUnit(work->m_HomingUnit[0]);
    if (units[0] == nullptr) {
        setMode(0, 0);
        return;
    }
    unit::BTLUNIT* unit = g_BattleWork->getUnit(work->m_HomingUnit[0]);
    parts[0] = unit != nullptr ? unit->getParts(work->m_HomingParts[0]) : nullptr;
    if (parts[0] == nullptr) {
        setMode(0, 0);
        return;
    }
    // FIXME: main stores 10 here every frame (what the field means for this mode is not known).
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
    rate = 1.0f - rate;
    f32 rise = (pos.get_y() - work->m_HomingPos[0].get_y()) + -100.0f;
    f32 zoom2 = work->m_Zoom + work->m_Zoom;
    if (rise > 0.0f) {
        rise = 0.0f;
    }
    f32 x = audienceX * rate + 0.0f;
    if (rise <= -30.0f) {
        rise = -30.0f;
    }
    f32 zoom = zoom2 * rate;
    f32 lift = (125.0f - rise) * -rate;
    moveTo(1, 1, x, lift + 110.0f, 750.0f - zoom, x, lift + 60.0f, 0.0f - zoom, dX, dY, dZ, dAtX, dAtY, dAtZ);
    std::strcpy(m_ModeName, "かめら　ゆにっとかんきゃくかんついび");
}

// The opening of a battle entered normally: after a frame the camera moves in from the distance
// of the stage set, and after ten it hands over to the free move back to the view of the stage.
// 0x71008348f4
void BattleCamera::modeEntry(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX, f32* dY,
                             f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    static const f32 s_StageSetDistance[3] = {830.0f, 920.0f, 1000.0f};  // 0x7100d35604
    f32 last = work->m_ModeTimer;
    f32 timer = last + pouch::g_PouchData->fieldTimeStep;
    work->m_ModeTimer = timer;
    if (last < 1.0f && timer >= 1.0f) {
        s64 set = static_cast<s64>(pouch::g_PouchData->batStageSet) - 1;
        f32 z = static_cast<u32>(set) < 3 ? s_StageSetDistance[set] : 717.0f;
        work->m_MoveSpeedLv = 3;
        work->m_ZoomSpeedLv = 3;
        moveTo(1, 1, 0.0f, 109.0f, z, 0.0f, 60.0f, -32.0f, dX, dY, dZ, dAtX, dAtY, dAtZ);
        timer = work->m_ModeTimer;
    }
    if (timer >= 10.0f && last < 10.0f) {
        work->m_ModeTimer = 0.0f;
        if (m_PriLimit < 1) {
            setMode(0, 3);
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

// 0x7100834b70
void BattleCamera::modeMoveTo(BattleCamera* work, unit::BTLUNIT** units, unit::UNITPARTS** parts, f32* dX, f32* dY,
                              f32* dZ, f32* dAtX, f32* dAtY, f32* dAtZ) {
    if (work->m_MoveToCount > 0.0f) {
        // FIXME: main keeps only the low half of the move speed level.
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
        work->m_MoveSpeedLv = 3;
        work->m_ZoomSpeedLv = 3;
        moveTo(0, 0, x, y, z, atX, atY, atZ, dX, dY, dZ, dAtX, dAtY, dAtZ);
        work->m_MoveSpeedLv = moveSpeedLv;
    }
    std::memcpy(m_ModeName, "かめら　ふりー", sizeof("かめら　ふりー"));
}

}  // namespace btl
}  // namespace wld
