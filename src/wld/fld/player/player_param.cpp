// The player's settings (wld::fld::player::PlayerParam): the accesses the characters and the
// field's cases offer, the Y button's access and the access balloon.

#include <algorithm>
#include <cmath>
#include <cstring>
#include <list>
#include <string_view>

#include "collision/hit/relay_point.h"
#include "collision/object/obj_root.h"
#include "collision/shape/shape.h"
#include "fake.h"
#include "gfx/camera.h"
#include "gfx/scene_obj.h"
#include "math/angle.h"
#include "pouch/pouch.h"
#include "ui/hud/balloon.h"
#include "ui/hud/hud.h"
#include "ui/manager.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "wld/chr/chr.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/cases/check_hit.h"
#include "wld/fld/handles.h"
#include "wld/fld/chr_views.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace player {

namespace {

/** The entry `type` of the action balloons' table. */
const chr::ActionBalloonData* FindActionBalloon(u32 type) {
    const chr::ActionBalloonData* data = static_cast<const chr::ActionBalloonData*>(
        g_Wld->m_ActionBalloonData.getAs<res::ResElf>()->getSymbol("wld::chr::s_actionballoonData"));
    return data != nullptr ? &data[type] : nullptr;
}

}  // namespace

/**
 * Whether the access of `chr` can't be taken because `chr` is hidden or inside a closed house. Never for the doors
 * among the mobjs ("Mobj_Door..." or the Japanese name).
 */
// FAKE: noinline, so that it stays a call, as in the game.
__attribute__((noinline)) static bool IsAccessHidden(chr::Chr* chr) {
    mobj::Mobj* mobj = nullptr;
    if (chr != nullptr) {
        const chr::ChrType* type = static_cast<const chr::ChrType*>(chr->getChrType());
        const chr::ChrType* target = mobj::Mobj::GetStaticType();
        mobj = static_cast<mobj::Mobj*>(chr);
        if (type != target) {
            do {
                type = type->m_Parent;
            } while (type != nullptr && type != target);
            if (type == nullptr) {
                mobj = nullptr;
            }
        }
    }
    if (mobj != nullptr) {
        std::string_view id(mobj->m_Data->id);
        if (id.size() >= 9 && (id.compare(0, 9, "Mobj_Door") == 0 || id.compare(0, 9, "家ドア") == 0)) {
            return false;
        }
    }
    return !chr->isVisible() || !chr->isHouseOut();
}

/**
 * The angle the camera looks along, as base::Model::getCameraAngle returns it (the field camera's
 * view angle negated; else the direction from the eye to the point looked at).
 */
static f32 ViewAngle(base::Model* model) {
    if (model->m_CamManager != nullptr) {
        return -model->m_CamManager->current()->m_ViewAngleY;
    }
    const gfx::cam::View* view = model->m_Scene->m_Camera->m_View;
    return math::AngleABf(view->m_Eye.GetX(), view->m_Eye.GetZ(), view->m_At.GetX(), view->m_At.GetZ());
}

/** The inverse of a 4x3 matrix, or zero when it is singular. */
static inline float32x4x4_t InverseMatrix(float32x4x4_t m) {
    using namespace nn::util::neon;
    float32x4_t r1_yzxw = VectorSwizzle(m.val[1], detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t r0_r1 = vmulq_f32(m.val[0], r1_yzxw);
    float32x4_t r2_zxyw = VectorSwizzle(m.val[2], detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t p0 = vmulq_f32(r0_r1, r2_zxyw);
    float32x4_t r1_zxyw = VectorSwizzle(m.val[1], detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t r2_yzxw = VectorSwizzle(m.val[2], detail::SwizzleYZ, detail::SwizzleXW);
    // FAKE: hides r0 from the compiler, so that the product below keeps the order it is written in.
    float32x4_t r0 = m.val[0];
    FAKE_VALUE_FP(r0);
    float32x4_t p1 = vmulq_f32(vmulq_f32(r1_zxyw, r0), r2_yzxw);
    float32x4_t detTerm = vsubq_f32(p0, p1);
    float32x2_t detPair = vpadd_f32(vget_low_f32(detTerm), vget_high_f32(detTerm));
    float32x2_t det2 = vadd_f32(detPair, vdup_lane_f32(detPair, 1));
    float32x4_t det4 = vdupq_lane_f32(det2, 0);

    float32x4_t rcp = vrecpeq_f32(det4);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    float32x4_t rcpStep2 = vrecpsq_f32(rcp, det4);
    rcp = vmulq_f32(rcp, rcpStep2);
    float32x4x4_t t;
    MatrixTranspose4x3(&t, r0, m.val[1], m.val[2]);
    float32x4_t t1_yzxw = VectorSwizzle(t.val[1], detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t t2_zxyw = VectorSwizzle(t.val[2], detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t c0_mul = vmulq_f32(t1_yzxw, t2_zxyw);
    float32x4_t t2_yzxw = VectorSwizzle(t.val[2], detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t t1_zxyw = VectorSwizzle(t.val[1], detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t c0 = vfmsq_f32(c0_mul, t2_yzxw, t1_zxyw);
    float32x4_t row0 = vmulq_f32(rcp, c0);
    float32x4_t t0_yzxw = VectorSwizzle(t.val[0], detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t t0_zxyw = VectorSwizzle(t.val[0], detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t c1 = vfmsq_f32(vmulq_f32(t2_yzxw, t0_zxyw), t0_yzxw, t2_zxyw);
    float32x4_t row1 = vmulq_f32(rcp, c1);
    float32x4_t c2 = vfmsq_f32(vmulq_f32(t1_zxyw, t0_yzxw), t1_yzxw, t0_zxyw);
    float32x4_t row2 = vmulq_f32(rcp, c2);
    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));
    float32x4_t tr = m.val[3];
    float32x4_t row3 = vmulq_laneq_f32(vnegq_f32(row0), tr, 0);
    row3 = vfmsq_laneq_f32(row3, row1, tr, 1);
    row3 = vfmsq_laneq_f32(row3, row2, tr, 2);
    float32x4x4_t inverse;
    inverse.val[0] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row0), isZero));
    inverse.val[1] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row1), isZero));
    inverse.val[2] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row2), isZero));
    inverse.val[3] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row3), isZero));
    return inverse;
}

/** What IsInAccessShape needs to know, by reference, as a lambda would hold it; the last is not read. */
struct AccessShapeContext {
    chr::Chr*& chr;
    const collision::shape::YAOBB*& chrDotBox;
    Player*& player;
    const collision::shape::YAOBB*& chrAccessBox;
};

/**
 * Whether the player stands in a cell of the box of `chr`'s "." shape that `indices` (the 4x4
 * cells around the box, row by row from the -Z side) allows from where it faces: each cell has a bit for
 * each quarter turn of the box's space the player's facing may fall in (1 from 90 to 180 degrees, 2 from 180,
 * 4 from 0 and 8 from 270).
 */
// FAKE: noinline, so that it stays a call, as in the game.
__attribute__((noinline)) static bool IsInAccessShape(const AccessShapeContext& ctx, const s32* indices) {
    const collision::object::ObjRoot* chrObj = ctx.chr->m_HitShape;
    const collision::shape::YAOBB& box = *ctx.chrDotBox;
    math::Mtx43 inverse = chrObj->m_Matrix * box.matrix;
    inverse._m = InverseMatrix(inverse._m);
    math::Vec3 localPos = inverse.Transform(ctx.player->m_Position);
    const math::Vec3 extent = box.extent;

    static const math::Vec3 s_Zero = nn::util::Vector3f::ConstantZero;

    // Which way the player faces on the view's ground plane: along the left or right and the
    // front or back of the paper model.
    chr::Direction& direction = ctx.player->m_Direction;
    math::Vec3 face;
    if (direction.m_PeraType == chr::PeraType_NoFlip_ForPeraDirCheck ||
        direction.m_PeraType == chr::PeraType_HaveBackModel) {
        bool isFront;
        if (chr::PeraCalculator* pera = direction.m_Pera.get()) {
            switch (pera->m_TargetSide) {
            case 0:
            case 1:
            case 4:
                isFront = true;
                break;
            default:
                isFront = false;
                break;
            }
        } else {
            f32 sign = direction.isTargetTurned() ? -1.0f : 1.0f;
            isFront = sign > 0.0f;
        }
        f32 side = direction.isTargetLeft() ? -1.0f : 1.0f;
        f32 front = isFront ? 1.0f : -1.0f;
        face = math::Vec3(side, 0.0f, front);
        math::RotateDir(face, ViewAngle(ctx.player->m_ModelLoads.m_Model.operator->()));
    } else {
        math::Vec3 dir = ctx.player->getDirVec();
        // FAKE: makes no code; the turned vector is stored, though nothing reads it.
        FAKE_ASSUME_NONNEG(reinterpret_cast<intptr_t>(&dir));
        math::RotateDir(dir, -ViewAngle(ctx.player->m_ModelLoads.m_Model.operator->()));
        f32 angle = math::CorrectDeg(math::CalcDir(dir.get_x(), dir.get_z()));
        bool away = true;
        if (angle >= 0.0f && angle < 80.0f) {
            away = false;
        }
        if (angle >= 280.0f && angle <= 360.0f) {
            away = false;
        }
        f32 side = ctx.player->m_Direction.isTargetLeft() ? -1.0f : 1.0f;
        f32 front = away ? 1.0f : -1.0f;
        face = math::Vec3(side, 0.0f, front);
        math::RotateDir(face, ViewAngle(ctx.player->m_ModelLoads.m_Model.operator->()));
    }
    math::Vec3 localDir = inverse.TransformNormal(face);
    f32 facing = math::CorrectDeg(math::CalcDir(localDir.get_x(), localDir.get_z()));

    s32 cell = 10;
    if (extent.get_z() < localPos.get_z()) {
        if (localPos.get_x() > extent.get_x()) {
            cell = 15;
        }
        if (localPos.get_x() >= 0.0f && localPos.get_x() <= extent.get_x()) {
            cell = 14;
        }
        if (localPos.get_x() >= -extent.get_x() && localPos.get_x() < 0.0f) {
            cell = 13;
        }
        if (localPos.get_x() < -extent.get_x()) {
            cell = 12;
        }
    }
    if (localPos.get_z() >= 0.0f && localPos.get_z() <= extent.get_z()) {
        if (localPos.get_x() > extent.get_x()) {
            cell = 11;
        }
        if (localPos.get_x() >= 0.0f && localPos.get_x() <= extent.get_x()) {
            cell = 10;
        }
        if (localPos.get_x() >= -extent.get_x() && localPos.get_x() < 0.0f) {
            cell = 9;
        }
        if (localPos.get_x() < -extent.get_x()) {
            cell = 8;
        }
    }
    if (localPos.get_z() >= -extent.get_z() && localPos.get_z() < 0.0f) {
        if (localPos.get_x() > extent.get_x()) {
            cell = 7;
        }
        if (localPos.get_x() >= 0.0f && localPos.get_x() <= extent.get_x()) {
            cell = 6;
        }
        if (localPos.get_x() >= -extent.get_x() && localPos.get_x() < 0.0f) {
            cell = 5;
        }
        if (localPos.get_x() < -extent.get_x()) {
            cell = 4;
        }
    }
    if (localPos.get_z() < -extent.get_z()) {
        if (localPos.get_x() > extent.get_x()) {
            cell = 3;
        }
        if (localPos.get_x() >= 0.0f && localPos.get_x() <= extent.get_x()) {
            cell = 2;
        }
        if (localPos.get_x() >= -extent.get_x() && localPos.get_x() < 0.0f) {
            cell = 1;
        }
        if (localPos.get_x() < -extent.get_x()) {
            cell = 0;
        }
    }

    u32 mask = (facing >= 0.0f && facing < 90.0f) ? 4 : 1;
    if (facing >= 90.0f && facing < 180.0f) {
        mask = 1;
    }
    if (facing >= 180.0f && facing < 270.0f) {
        mask = 2;
    }
    if (facing >= 270.0f && facing < 360.0f) {
        mask = 8;
    }
    return (indices[cell] & mask) != 0;
}

PlayerParam::PlayerParam(Player* player)
    : m_Player(player),
      m_ShellTime(0.0f),
      m_AccessName(""),
      m_AccessWaiting(false),
      m_YAccessType(0),
      m_YAccessFlags(0),
      m_YAccessBalloon(0),
      m_YAccessPos(math::Vec3::Zero()),
      m_YAccessPosSet(false),
      m_BalloonFollow(false),
      m_BalloonPos(math::Vec3::Zero()),
      m_BalloonWait(false),
      m_BalloonAccess(false),
      m_BalloonTime(0),
      m_BalloonDelay(0),
      m_DisableAAccessFromPartyAbility(false),
      m_YAccess(false),
      m_YAccessNew(false),
      m_YAccessKeep(false),
      m_BalloonForceOff(false),
      m_BalloonShown(false) {}

/**
 * Back to the values a field starts with: the balloon waits again, the Y access and the access
 * wait are forgotten.
 */
void PlayerParam::reset() {
    m_BalloonTime = 0;
    m_BalloonWait = true;
    m_YAccessBalloon = 0;
    m_YAccessPos = math::Vec3::Zero();
    m_YAccessPosSet = false;
    m_BalloonFollow = false;
    m_BalloonPos = math::Vec3::Zero();
    m_NextMonoshiriLabel = "";
    m_AccessWaiting = false;
    m_AccessName = "";
    m_AccessWait = chr::ChrHandle();
    m_YAccess = false;
    m_YAccessNew = false;
    m_YAccessKeep = false;
}

/** The zero position the Y access goes back to. */
static inline const math::Vec3& ZeroPos() {
    static const math::Vec3 s_Zero = nn::util::Vector3f::ConstantZero;
    return s_Zero;
}

/**
 * The frame's work: the accesses offered are sorted out (those that ended are taken off), the Y
 * access's balloon follows, and the access waited for is taken.
 */
void PlayerParam::update() {
    for (AccessEntry& entry : m_AccessList) {
        if (entry.isNew) {
            bool taken;
            if (entry.chr != nullptr) {
                taken = updateYAccess(entry.chr);
            } else {
                taken = requestYAccess(entry.locate, entry.balloon, &entry.pos);
            }
            m_YAccessPosSet = entry.posSet;
            m_BalloonFollow = entry.balloonFollow;
            m_BalloonPos.set_x(entry.balloonPos.get_x());
            m_BalloonPos.set_y(entry.balloonPos.get_y());
            m_BalloonPos.set_z(entry.balloonPos.get_z());
            m_NextMonoshiriLabel = entry.text;
            entry.isNew = false;
            if (!taken) {
                entry.active = false;
            }
        }
        if (!entry.ended && canAccess(entry.balloon)) {
            continue;
        }
        if (entry.chr != nullptr) {
            cancelYAccess(entry.chr);
        } else {
            std::string_view locate = entry.locate;
            if (m_YAccess && std::string_view(m_AccessName) == locate) {
                m_AccessName = "";
                m_YAccess = false;
                if (m_AccessWaiting) {
                    m_YAccessBalloon = 0;
                    m_YAccessPos = ZeroPos();
                    m_YAccessPosSet = false;
                    m_BalloonFollow = false;
                    m_BalloonPos = ZeroPos();
                    m_NextMonoshiriLabel = "";
                    m_YAccessKeep = true;
                }
                m_NextMonoshiriLabel = "";
            }
        }
        entry.ended = false;
        entry.active = false;
    }

    m_AccessList.erase(std::remove_if(m_AccessList.begin(), m_AccessList.end(),
                                      [](const AccessEntry& entry) { return !entry.active; }),
                       m_AccessList.end());

    if (m_AccessWaiting && g_MoveWork.accessBalloonRate > 0.0f) {
        if (m_BalloonFollow) {
            math::Vec3 pos = m_BalloonPos;
            ui::hud::Balloon* balloon = ui::g_Manager->m_Balloon;
            balloon->m_HasOwnPosition = true;
            balloon->m_Pos1 = pos;
        } else if (m_YAccessPosSet) {
            if (chr::Chr* target = m_AccessWait.get()) {
                math::Vec3 diff = target->m_Position - m_Player->m_Position;
                ui::hud::Balloon* balloon = ui::g_Manager->m_Balloon;
                diff.set_y(0.0f);
                math::Vec3 pos = diff * g_MoveWork.accessBalloonRate + target->m_AccessOffsetPos;
                f32 height = target->m_Access != nullptr ? target->m_Access->offset.get_y() : 0.0f;
                math::Vec3 balloonPos = pos + math::Vec3(0.0f, height, 0.0f);
                balloon->m_HasOwnPosition = false;
                balloon->m_Pos1 = balloonPos;
            }
        }
    }

    bool keepMonosiri = false;
    if (canAccess(0) && canAccess(0)) {
        party::Party* party = m_Player->m_Party;
        if (party != nullptr && party->m_PartyMemberType == pouch::PARTY_CHRISTINE &&
            m_Player->isEnablePartyAbility()) {
            as::Context* ctx = party->m_DamageEvent.get();
            keepMonosiri = ctx == nullptr || ctx->m_State != as::Context::STATE_RUNNING;
        }
    }
    if (!keepMonosiri) {
        m_NextMonoshiriLabel = "";
    }

    if (m_MonoshiriChr.get() != m_NextMonoshiriChr.get() || m_MonoshiriLabel != m_NextMonoshiriLabel) {
        if (m_NextMonoshiriChr.get() != nullptr || !m_NextMonoshiriLabel.empty()) {
            // FAKE: the lookup as a function of its own, so that the handle's object is looked up again.
            m_MonoshiriChr.assign(util::GetHandleObject(m_NextMonoshiriChr));
            m_MonoshiriLabel = m_NextMonoshiriLabel;
            math::Vec3 offset(0.0f, -40.0f, 0.0f);
            ui::g_Manager->m_MonosiriBalloon->open("Balloon_X", "", &offset, &m_YAccessPos);
        } else {
            m_MonoshiriChr = chr::ChrHandle();
            m_MonoshiriLabel = "";
            ui::g_Manager->m_MonosiriBalloon->close();
        }
    }

    if (m_ShellTime > 0.0f) {
        m_ShellTime -= m_Player->m_Owner->m_Clock->m_Frames;
    }
}

/** Whether `chrPos` is nearer than `other` to the spot in front of `player`, in XZ. */
static inline bool IsNearer(Player* player, const math::Vec3& chrPos, const math::Vec3& other) {
    math::Vec3 playerPos = player->m_Position;
    f32 width = player->m_HitWidth * 0.5f;
    f32 x = playerPos.get_x();
    f32 z = playerPos.get_z();
    math::MoveDir(x, z, width, player->m_SystemCtrl->moveDir);
    math::Vec3 base(x, 0.0f, z);
    f32 otherDist = math::Vec3Static::XZ_DistanceSquared(other, base);
    f32 dist = math::Vec3Static::XZ_DistanceSquared(chrPos, base);
    return otherDist > dist;
}

/** Offers the access of `chr` as the one the button takes, in place of one lower or farther away; whether it did. */
// FAKE: noinline keeps the call in entryAccess, as in the game.
bool PlayerParam::updateYAccess(chr::Chr* chr) {
    if (m_YAccess) {
        chr::Chr* waitChr = m_AccessWait.get();
        if (waitChr != nullptr) {
            math::Vec3 waitPos = waitChr->m_Position;
            math::Vec3 chrPos = chr->m_Position;
            f32 dy = (chrPos - waitPos).get_y();
            if (dy >= 2.0f || (std::fabs(dy) < 2.0f && IsNearer(m_Player, chrPos, waitPos))) {
                // FAKE: the lookup as a function of its own, so that the handle's object is looked up again.
                cancelYAccess(static_cast<chr::Chr*>(util::GetHandleObject(m_AccessWait)));
            }
        }
    }
    std::string_view name = chr->m_Name;
    const math::Vec3* from;
    s32 balloon;
    if (chr->m_Access != nullptr) {
        balloon = chr->m_Access->balloonType;
        from = &chr->m_Access->offset;
    } else {
        balloon = 0;
        from = &math::Vec3Static::Zero();
    }
    math::Vec3 offset(*from);
    bool taken = requestYAccess(name, balloon, &offset);
    if (taken) {
        m_AccessWait.assign(util::GetRegistered(chr));
    }
    return taken;
}

/**
 * Offers the Y access `name` with the balloon `balloon` at `pos`; false when it cannot be taken
 * now or one is offered.
 */
// FAKE: noinline, so that it stays a call, as in the game.
__attribute__((noinline)) bool PlayerParam::requestYAccess(std::string_view name, s32 balloon, const math::Vec3* pos) {
    if (!canAccess(balloon) || m_YAccess) {
        return false;
    }
    m_YAccessBalloon = balloon;
    m_YAccess = true;
    m_YAccessPos = *pos;
    m_YAccessFlags = FindActionBalloon(balloon)->flags;
    // The position is stored again with its two flags cleared.
    m_YAccessPos = math::Vec3(m_YAccessPos);
    m_YAccessPosSet = false;
    m_BalloonFollow = false;
    m_BalloonPos = math::Vec3::Zero();
    m_NextMonoshiriLabel = "";
    m_YAccessNew = true;
    m_AccessName = name;
    m_AccessWait.reset();
    return true;
}

/**
 * Whether the access balloon `balloon` can be taken now: no shell time left, the key item of
 * the ship's and the plane's balloons in the pouch, the player free on the ground (no stop, no
 * event flags, no edge), not in the plane, the partner's ability or the paper modes.
 */
bool PlayerParam::canAccess(s32 balloon) {
    if (m_ShellTime > 0.0f) {
        return false;
    }
    bool ship = false;
    switch (balloon) {
    case ACTION_BALLOON_TYPE_PLANEMODE:
        if (!(pouch::g_PouchData->checkItem("ITEM_KEY_PLANE") > 0)) {
            return false;
        }
        break;
    case ACTION_BALLOON_TYPE_SHIPMODE_CANCEL:
        if (pouch::g_PouchData->checkItem("ITEM_KEY_SHIP") < 1 || !m_Player->isPeraType(chr::PERA_SHIP)) {
            return false;
        }
        ship = true;
        break;
    case ACTION_BALLOON_TYPE_SHIPMODE:
        if (pouch::g_PouchData->checkItem("ITEM_KEY_SHIP") < 1 || m_Player->isPeraType(chr::PERA_SHIP)) {
            return false;
        }
        break;
    }
    if (m_Player->m_Style->m_KeyMask & KEY_ACCESS) {
        return false;
    }
    if ((m_Player->m_Key.modeMask | m_Player->m_LectureMask) & KEY_ACCESS) {
        return false;
    }
    if (m_Player->m_Flags->action & ~(ACTION_BARREL_MOVE | ACTION_KOURA_ATTACK_RET | ACTION_KOURA_ATTACK_HOLD)) {
        return false;
    }
    if (m_Player->m_StopWait->isStop() || m_Player->m_StopWait->request) {
        return false;
    }
    if (!(m_Player->m_StatusFlags & chr::STATUS_GROUND)) {
        return false;
    }
    if (m_Player->isOtotoEdge()) {
        return false;
    }
    State* state = m_Player->m_StateManager->m_Current;
    if (state != nullptr) {
        switch (state->m_Id) {
        case STATE_PLANE_MODE:
        case STATE_HIP_ATTACK:
        case STATE_KAITEN_HAMMER_START:
        case STATE_JABARA_JUMP:
        case STATE_JABARA_HIT_FALL:
        case STATE_JABARA_GRAB:
            return false;
        default:
            break;
        }
    }
    s32 stateId = m_Player->getStateManager()->m_Current->m_Id;
    if (stateId == STATE_PARTY_ABILITY) {
        return false;
    }
    bool paperOk = balloon == ACTION_BALLOON_TYPE_SHIPMODE || balloon == ACTION_BALLOON_TYPE_PLANEMODE || ship;
    party::Party* party = fld::g_Manager->m_PartyManager->m_Following;
    if (party != nullptr) {
        if (party->m_StateManager->m_Current != nullptr) {
            if (party->m_StateManager->m_Current->m_Id == party::STATE_COMMAND) {
                if (party->m_PartyMemberType == pouch::PARTY_BARREL) {
                    if (!m_Player->isBarrelLift()) {
                        goto check_pera;
                    }
                } else if (party->m_PartyMemberType == pouch::PARTY_NOKOTARO) {
                    if ((m_Player->m_Flags->action & (ACTION_KOURA_ATTACK_RET | ACTION_KOURA_ATTACK_HOLD)) != 0 &&
                        (balloon == ACTION_BALLOON_TYPE_SHIPMODE || balloon == ACTION_BALLOON_TYPE_PLANEMODE)) {
                        goto check_pera;
                    }
                }
                if (!paperOk || m_DisableAAccessFromPartyAbility) {
                    return false;
                }
                goto after_pera;
            }
        }
    }
check_pera:
    if (!paperOk && (u32)(m_Player->m_Pera->m_Type - chr::PERA_SLIT) < 2) {
        return false;
    }
after_pera:
    if (state != nullptr) {
        if (stateId == STATE_KOOPA_BREATH) {
            return false;
        }
        if (stateId == STATE_STAY) {
            state::Stay* stay = static_cast<state::Stay*>(m_Player->m_StateManager->m_States[STATE_STAY].get());
            if (stay != nullptr && stay->m_DangerTime >= 0.0f) {
                return false;
            }
        }
    }
    if (as::Context* ctx = m_Player->m_PartyEvent.get()) {
        if (ctx->m_State == as::Context::STATE_RUNNING) {
            return false;
        }
    }
    if (state != nullptr) {
        switch (stateId) {
        case STATE_STYLE_CHANGE:
        case STATE_SHIP_MODE_START:
        case STATE_SHIP_MODE_END:
        case STATE_SLIT_MODE_START:
        case STATE_SLIT_MODE_END:
        case STATE_ROLL_MODE_START:
        case STATE_ROLL_MODE_END:
            return false;
        default:
            break;
        }
    }
    if (m_BalloonForceOff) {
        return false;
    }
    if (!(ui::hud::g_WinWork.flags & ui::hud::WIN_HIDDEN)) {
        if ((ui::hud::g_WinWork.openStep != 0 && ui::hud::g_WinWork.openStep < 200) ||
            ui::hud::g_WinWork.openRequested) {
            return false;
        }
    }
    if (m_Player->m_DisablePartyAbility) {
        return false;
    }
    return state == nullptr || stateId != STATE_OTOTO;
}

/** Takes back the Y access of `chr` when it is the one offered (its name is m_AccessName). */
void PlayerParam::cancelYAccess(chr::Chr* chr) {
    if (!m_YAccess) {
        return;
    }
    std::string_view name(chr->m_Name);
    if (m_AccessName != name) {
        return;
    }
    m_AccessName = "";
    m_YAccess = false;
    if (m_AccessWaiting) {
        m_YAccessBalloon = 0;
        m_YAccessPos = math::Vec3::Zero();
        m_YAccessPosSet = false;
        m_BalloonFollow = false;
        m_BalloonPos = math::Vec3::Zero();
        m_NextMonoshiriLabel = "";
        m_YAccessKeep = true;
    }
    m_NextMonoshiriLabel = "";
    m_AccessWait = chr::ChrHandle();
}

/**
 * Looks for the character Goombella can tell something about: the one whose access is offered, when it has a help
 * text and she follows and is free. While her damage event runs, the balloon of her tattle is hidden.
 */
void PlayerParam::updateAccessWait() {
    chr::Chr* target = nullptr;
    if (canAccess(0) && m_AccessWait.get() != nullptr) {
        chr::ChrHandle wait = m_AccessWait;
        if (canAccess(0)) {
            party::Party* party = m_Player->m_Party;
            if (party != nullptr && party->m_PartyMemberType == pouch::PARTY_CHRISTINE &&
                m_Player->isEnablePartyAbility()) {
                as::Context* ctx = party->m_DamageEvent.get();
                if (ctx == nullptr || ctx->m_State != as::Context::STATE_RUNNING) {
                    if (wait.get() != nullptr && wait.get()->isVisible() && wait.get()->m_Access != nullptr &&
                        wait.get()->m_Access->balloonType != 0) {
                        // FAKE: hides the serial, so that the lookup below tests it again.
                        FAKE_VALUE(wait.m_Serial);
                        if (!static_cast<chr::Chr*>(wait.util::HandleBase::get())->m_HelpLabel.empty()) {
                            target = wait.get();
                        }
                    }
                }
            }
        }
    }
    m_NextMonoshiriChr.assign(util::GetRegistered(target));
    party::Party* party2 = m_Player->m_Party;
    if (party2 != nullptr) {
        if (as::Context* ctx = party2->m_DamageEvent.get()) {
            if (ctx->m_State == as::Context::STATE_RUNNING) {
                ui::hud::MonosiriBalloon* balloon = ui::g_Manager->m_MonosiriBalloon;
                if (balloon->prepare()) {
                    balloon->m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
                }
            }
        }
    }
}

bool PlayerParam::isYAccessWalk() const {
    bool on = m_YAccess;
    bool walk = (m_YAccessFlags & KEY_ACCESS_NO_JUMP) != 0;
    return on && walk;
}

/**
 * Whether the player uses the access `name` this frame: it is the one offered, its button is pressed and he stands
 * where it can be taken. The menus, the hammer and the jump are then off.
 */
bool PlayerParam::isActionBalloon(std::string_view name) {
    if (!m_YAccess) {
        return false;
    }
    s32 type = m_YAccessType;
    const chr::ActionBalloonData* data = FindActionBalloon(type);
    if (data->accessType == ACCESS_TYPE_MONOSIRI_ONLY) {
        return false;
    }
    bool differs = true;
    u32 flags = FindActionBalloon(type)->flags;
    if ((m_Player->m_Key.disabled & flags) != 0) {
        return false;
    }
    if (m_AccessWait.get() != nullptr && !isAccessHit(m_Player, m_AccessWait.get())) {
        return false;
    }
    if ((m_Player->m_Key.keys.trigger & flags) == 0 || (m_Player->m_Flags->action & ACTION_OTOTO) != 0) {
        return false;
    }
    {
        std::string text(name);
        const char* b = text.c_str();
        bool empty = m_AccessName.empty();
        const char* variant = m_AccessName.c_str();
        const char* a = empty ? nullptr : variant;
        if (a != nullptr && b != nullptr && std::string_view(a) == std::string_view(b)) {
            differs = false;
        }
    }
    // FAKE: keeps the flag a value of its own, so that the text is destroyed in one place, before the test.
    FAKE_VALUE(differs);
    if (differs) {
        return false;
    }
    m_BalloonAccess = true;
    m_Player->m_Key.disabled |= KEYS_MENU | KEY_HAMMER | KEY_JUMP;
    return true;
}

/** Whether the access `name` is the one offered. */
bool PlayerParam::hasAccess(std::string_view name) {
    // FAKE: a number, 0 or 1, that the compiler does not know.
    int same = 0;
    if (!m_YAccess) {
        return false;
    }
    {
        std::string text(name);
        const char* b = text.c_str();
        bool empty = m_AccessName.empty();
        const char* variant = m_AccessName.c_str();
        const char* a = empty ? nullptr : variant;
        if (a != nullptr && b != nullptr && std::string_view(a) == std::string_view(b)) {
            same = 1;
            // FAKE: keeps `same` a value of its own.
            FAKE_VALUE(same);
        }
    }
    FAKE_VALUE(same);
    if (__builtin_expect(!(same & 1), 0)) {
        return false;
    }
    // FAKE: an empty asm, so that the code before and after it is not merged or moved.
    FAKE_BARRIER();
    return true;
}

/** The map object the player touches in front, or else the one under his feet, or none. */
chr::ChrHandle PlayerParam::getFrontMobj() {
    if (collision::hit::RelayPoint* point =
            collision::hit::GetRelayTable().findObjType(collision::hit::HIT_PLACE_FRONT, collision::hit::HITOBJTYPE_MOBJ)) {
        if (mobj::Mobj* mobj = chr::DynamicCast<mobj::Mobj>(cases::ContactChr(point))) {
            return chr::ChrHandle(mobj, util::Handle<chr::Chr>::DeferredTag{});
        }
    }
    if (collision::hit::RelayPoint* point =
            collision::hit::GetRelayTable().findObjType(collision::hit::HIT_PLACE_FOOT, collision::hit::HITOBJTYPE_MOBJ)) {
        if (mobj::Mobj* mobj = chr::DynamicCast<mobj::Mobj>(cases::ContactChr(point))) {
            return chr::ChrHandle(mobj);
        }
    }
    return chr::ChrHandle();
}

/**
 * The access balloon: after m_BalloonDelay frames of m_BalloonWait, the balloon of the Y
 * access ("Balloon_Y", or "Balloon_A") opens over the player ("Info_Access_Out" closes it).
 */
void PlayerParam::updateBalloon() {
    if (m_BalloonWait) {
        s32 time = m_BalloonTime++;
        if (m_BalloonDelay <= time) {
            m_BalloonWait = false;
            ui::hud::Balloon* balloon = ui::g_Manager->m_Balloon;
            if (balloon != nullptr) {
                if (m_BalloonAccess) {
                    if (balloon->m_State == ui::hud::BALLOON_STATE_WAITING ||
                        balloon->m_State == ui::hud::BALLOON_STATE_OPEN) {
                        if (balloon->prepare()) {
                            balloon->m_Model->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
                        }
                        balloon->m_Model->m_AnimSet->play("Info_Access_Out", 2, 0);
                        balloon->m_State = 1;
                    } else {
                        if (balloon->prepare()) {
                            balloon->m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
                        }
                    }
                } else {
                    balloon->close();
                }
            }
            m_BalloonAccess = false;
            m_BalloonShown = false;
        }
    }
    if (m_YAccessKeep) {
        m_BalloonTime = 0;
        m_YAccessKeep = false;
        m_BalloonWait = true;
        m_AccessWaiting = false;
    }
    if (m_YAccessNew) {
        m_BalloonWait = false;
        const char* label = FindActionBalloon(m_YAccessBalloon)->label;
        const chr::ActionBalloonData* data = FindActionBalloon(m_YAccessBalloon);
        if (label != nullptr && label[0] != '\0') {
            bool yButton = (data->flags & (KEY_SHIP_MODE | KEY_PLANE_MODE)) != 0;
            math::Vec3 offset(0.0f, 15.0f, 0.0f);
            ui::g_Manager->m_Balloon->open(yButton ? "Balloon_Y" : "Balloon_A", label,
                                           &offset, &m_YAccessPos);
        }
        s32 balloonType = m_YAccessBalloon;
        m_AccessWaiting = true;
        m_YAccessNew = false;
        m_BalloonShown = true;
        m_YAccessType = balloonType;
    }
    if (!m_YAccess && !m_BalloonWait && m_AccessWaiting) {
        m_YAccessBalloon = 0;
        m_YAccessPos = math::Vec3::Zero();
        m_YAccessPosSet = false;
        m_BalloonFollow = false;
        m_BalloonPos = math::Vec3::Zero();
        m_NextMonoshiriLabel = "";
        m_YAccessKeep = true;
    }
}

/**
 * The cells around a character's box (4x4, row by row from the -Z side) and, for each, the quarter turns the
 * player may face to take the access from it.
 */
struct AccessCells {
    AccessCells(s32 c0, s32 c1, s32 c2, s32 c3, s32 c4, s32 c5, s32 c6, s32 c7, s32 c8, s32 c9, s32 c10, s32 c11,
                s32 c12, s32 c13, s32 c14, s32 c15) {
        sides[0] = c0;
        sides[1] = c1;
        sides[2] = c2;
        sides[3] = c3;
        sides[4] = c4;
        sides[5] = c5;
        sides[6] = c6;
        sides[7] = c7;
        sides[8] = c8;
        sides[9] = c9;
        sides[10] = c10;
        sides[11] = c11;
        sides[12] = c12;
        sides[13] = c13;
        sides[14] = c14;
        sides[15] = c15;
    }

    s32 sides[16];
};

/**
 * isAccessHit for a character with an access box: whether `player` stands at the side of it that the character's
 * kind of access allows, or on top of its first shape.
 */
static inline bool IsAccessBoxHit(chr::Chr* chr, Player* player, const collision::shape::YAOBB* chrAccessBox,
                                  const collision::shape::YAOBB* chrDotBox) {
    bool hit = true;
    bool hasLimit = chr->m_Access != nullptr && chr->m_Access->limitMax > 0.0f;
    s32 dirType = chr->m_AccessDirType;
    if (IsAccessHidden(chr)) {
        return false;
    }
    if (hasLimit) {
        dirType = ACCESS_DIR_TYPE_FRONT;
    }
    AccessShapeContext ctx{chr, chrDotBox, player, chrAccessBox};
    switch (dirType) {
    case ACCESS_DIR_TYPE_AROUND: {
        collision::hit::ShapeObj* base =
            chr->m_HitShape->m_Shapes[0].get();
        if (base->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
            f32 playerY = player->m_Position.get_y();
            base->MarkChanged();
            const collision::shape::YAOBB& box = base->GetShape<collision::shape::YAOBB>();
            if (playerY >= chr->m_Position.get_y() + box.GetCenter().get_y() + box.extent.get_y() * 0.9f) {
                break;
            }
        }
        const AccessCells cells(1, 3, 3, 2, 5, 3, 3, 10, 5, 12, 12, 10, 4, 12, 12, 8);
        hit = IsInAccessShape(ctx, cells.sides);
        break;
    }
    case ACCESS_DIR_TYPE_FRONT_BACK: {
        const AccessCells cells(1, 3, 3, 2, 0, 3, 3, 0, 0, 12, 12, 0, 4, 12, 12, 8);
        hit = IsInAccessShape(ctx, cells.sides);
        break;
    }
    case ACCESS_DIR_TYPE_FRONT:
    case ACCESS_DIR_TYPE_NPC_LIKE:
    default: {
        const AccessCells cells(0, 0, 0, 0, 0, 0, 0, 0, 0, 12, 12, 0, 4, 12, 12, 8);
        hit = IsInAccessShape(ctx, cells.sides);
        break;
    }
    case ACCESS_DIR_TYPE_BACK: {
        const AccessCells cells(1, 3, 3, 2, 0, 3, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0);
        hit = IsInAccessShape(ctx, cells.sides);
        break;
    }
    case ACCESS_DIR_TYPE_LEFT_HAND: {
        const AccessCells cells(0, 0, 0, 2, 0, 0, 10, 10, 0, 0, 10, 10, 0, 0, 0, 8);
        hit = IsInAccessShape(ctx, cells.sides);
        break;
    }
    case ACCESS_DIR_TYPE_RIGHT_HAND: {
        const AccessCells cells(1, 0, 0, 0, 5, 5, 0, 0, 5, 5, 0, 0, 4, 0, 0, 0);
        hit = IsInAccessShape(ctx, cells.sides);
        break;
    }
    case ACCESS_DIR_TYPE_FRONT_BACK_TIGHT: {
        const AccessCells cells(0, 3, 3, 0, 0, 3, 3, 0, 0, 12, 12, 0, 0, 12, 12, 0);
        hit = IsInAccessShape(ctx, cells.sides);
        break;
    }
    case ACCESS_DIR_TYPE_FRONT_TIGHT: {
        const AccessCells cells(0, 0, 0, 0, 0, 0, 0, 0, 0, 12, 12, 0, 0, 12, 12, 0);
        hit = IsInAccessShape(ctx, cells.sides);
        break;
    }
    case ACCESS_DIR_TYPE_BACK_TIGHT: {
        const AccessCells cells(0, 3, 3, 0, 0, 3, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0);
        hit = IsInAccessShape(ctx, cells.sides);
        break;
    }
    case ACCESS_DIR_TYPE_LEFT_HAND_TIGHT: {
        const AccessCells cells(0, 0, 0, 0, 0, 0, 10, 10, 0, 0, 10, 10, 0, 0, 0, 0);
        hit = IsInAccessShape(ctx, cells.sides);
        break;
    }
    case ACCESS_DIR_TYPE_RIGHT_HAND_TIGHT: {
        const AccessCells cells(0, 0, 0, 0, 5, 5, 0, 0, 5, 5, 0, 0, 0, 0, 0, 0);
        hit = IsInAccessShape(ctx, cells.sides);
        break;
    }
    case ACCESS_DIR_TYPE_FRONT_LEFT_RIGHT: {
        const AccessCells cells(0, 0, 0, 0, 5, 5, 10, 10, 5, 12, 12, 10, 4, 12, 12, 8);
        hit = IsInAccessShape(ctx, cells.sides);
        break;
    }
    case ACCESS_DIR_TYPE_AROUND_OMOTE_OK: {
        collision::hit::ShapeObj* base =
            chr->m_HitShape->m_Shapes[0].get();
        if (base->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
            f32 playerY = player->m_Position.get_y();
            base->MarkChanged();
            const collision::shape::YAOBB& box = base->GetShape<collision::shape::YAOBB>();
            if (playerY >= chr->m_Position.get_y() + box.GetCenter().get_y() + box.extent.get_y() * 0.9f) {
                break;
            }
        }
        const AccessCells cells(1, 3, 3, 2, 5, 3, 3, 10, 5, 12, 12, 10, 5, 15, 15, 10);
        hit = IsInAccessShape(ctx, cells.sides);
        break;
    }
    case ACCESS_DIR_TYPE_FRONT_BACK_OMOTE_OK: {
        const AccessCells cells(1, 3, 3, 2, 0, 3, 3, 0, 0, 12, 12, 0, 5, 15, 15, 10);
        hit = IsInAccessShape(ctx, cells.sides);
        break;
    }
    case ACCESS_DIR_TYPE_FRONT_OMOTE_OK: {
        const AccessCells cells(0, 0, 0, 0, 0, 0, 0, 0, 0, 12, 12, 0, 5, 15, 15, 10);
        hit = IsInAccessShape(ctx, cells.sides);
        break;
    }
    }
    return fld::g_Manager->m_PlayerManager->m_Param->canAccess(
               chr->m_Access != nullptr ? chr->m_Access->balloonType : 0) &&
           hit;
}

/** Whether `player` hits the access shape of `chr` ("access", else its "." shape) and faces it. */
bool PlayerParam::isAccessHit(Player* player, chr::Chr* chr) {
    collision::hit::ShapeObj* chrAccess =
        chr->m_HitShape->FindShape("access");
    collision::hit::ShapeObj* playerDot =
        player->m_HitShape->FindShape(".");

    bool hasAccessBox = false;
    if (chrAccess->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
        chrAccess->MarkChanged();
        hasAccessBox = chr->m_AccessDirType != ACCESS_DIR_TYPE_NPC_LIKE;
    }

    bool hit = true;
    if (std::string_view(chrAccess->m_Name) == "access" && std::string_view(playerDot->m_Name) == "." &&
        hasAccessBox) {
        const collision::shape::YAOBB* chrAccessBox = nullptr;
        if (chrAccess->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
            chrAccess->MarkChanged();
            chrAccessBox = &chrAccess->GetShape<collision::shape::YAOBB>();
        }
        collision::hit::ShapeObj* chrDot =
            chr->m_HitShape->FindShape(".");
        const collision::shape::YAOBB* chrDotBox = nullptr;
        if (chrDot->m_ShapeKind == collision::hit::SHAPE_KIND_YAOBB) {
            chrDot->MarkChanged();
            chrDotBox = &chrDot->GetShape<collision::shape::YAOBB>();
        }
        return IsAccessBoxHit(chr, player, chrAccessBox, chrDotBox);
    } else if (std::string_view(chrAccess->m_Name) == "access" && std::string_view(playerDot->m_Name) == "." &&
               !hasAccessBox) {
        if (IsAccessHidden(chr)) {
            return false;
        }
        if (chr->m_Access != nullptr && chr->m_Access->limitMax > 0.0f) {
            f32 limitMax = chr->m_Access->limitMax;
            math::Vec3 diff = player->m_Position - chr->m_Position;
            if (diff.get_x() != 0.0f || diff.get_z() != 0.0f) {
                f32 dx = 0.0f;
                f32 dz = 0.0f;
                // The limit is an arc of limitMax degrees around the direction limitMin.
                math::MoveDir(dx, dz, 1.0f, chr->m_Access->limitMin);
                math::Vec3 facing(dx, 0.0f, dz);
                f32 cosHalf = 0.0f;
                if (limitMax != 180.0f) {
                    diff.Normalize();
                    cosHalf = nn::util::CosEst(nn::util::DegreeToRadian(limitMax * 0.5f));
                }
                hit = !(facing.Dot(diff) < cosHalf);
            }
        }
    } else {
        return false;
    }
    return fld::g_Manager->m_PlayerManager->m_Param->canAccess(
               chr->m_Access != nullptr ? chr->m_Access->balloonType : 0) &&
           hit;
}

/** Offers the access of the case `name` at its locator `locate`; whether it is the one the button takes now. */
bool PlayerParam::requestAccess(std::string_view name, std::string_view locate, s32 balloon,
                                const math::Vec3* pos, const math::Vec3* prevPos, std::string_view text) {
    AccessEntry entry;
    entry.active = true;
    entry.chr = nullptr;
    entry.locate.assign(locate);
    entry.name.assign(name);
    entry.balloon = balloon;
    entry.pos = *pos;
    entry.posSet = false;
    entry.balloonFollow = prevPos != nullptr;
    entry.balloonPos = prevPos != nullptr ? *prevPos : math::Vec3Static::Zero();
    entry.text.assign(text);
    entry.isNew = true;
    m_AccessList.push_back(entry);
    AccessEntry& back = m_AccessList.back();
    bool taken;
    if (back.chr != nullptr) {
        taken = updateYAccess(back.chr);
    } else {
        taken = requestYAccess(back.locate, back.balloon, &back.pos);
    }
    m_YAccessPosSet = back.posSet;
    m_BalloonFollow = back.balloonFollow;
    m_BalloonPos = back.balloonPos;
    m_NextMonoshiriLabel = text;
    back.isNew = false;
    if (!taken) {
        back.active = false;
    }
    return taken;
}

/** Offers the access of `chr` (chr::Access::update); whether it is the one the button takes now. */
bool PlayerParam::entryAccess(chr::Chr* chr) {
    bool isNpc = chr::DynamicCast<npc::Npc>(chr) != nullptr;

    AccessEntry entry;
    entry.active = true;
    entry.chr = chr;
    entry.locate = chr->m_Name;
    entry.name = chr->m_Name;
    const math::Vec3* pos;
    if (chr->m_Access != nullptr) {
        entry.balloon = chr->m_Access->balloonType;
        pos = &chr->m_Access->offset;
    } else {
        entry.balloon = 0;
        pos = &math::Vec3Static::Zero();
    }
    entry.pos = math::Vec3(*pos);
    entry.posSet = isNpc;
    entry.balloonFollow = false;
    entry.balloonPos = math::Vec3Static::Zero();
    entry.isNew = true;

    m_AccessList.push_back(entry);
    AccessEntry& added = m_AccessList.back();

    bool ok;
    if (added.chr != nullptr) {
        ok = updateYAccess(added.chr);
    } else {
        ok = requestYAccess(added.locate, added.balloon, &added.pos);
    }

    m_YAccessPosSet = added.posSet;
    m_BalloonFollow = added.balloonFollow;
    m_BalloonPos = added.balloonPos;
    m_NextMonoshiriLabel = "";
    added.isNew = false;
    if (!ok) {
        added.active = false;
    }
    return ok;
}

/** Whether `text` and `view` are the same. */
static bool SameText(const std::string& text, std::string_view view) {
    if (text.size() != view.size()) {
        return false;
    }
    size_t length = std::min(view.size(), text.size());
    if (length == 0) {
        return true;
    }
    return std::memcmp(text.data(), view.data(), length) == 0;
}

/** Takes back the access a case `name` at `locate` offered: its entries end. */
void CancelAccess(std::string_view name, std::string_view locate) {
    PlayerParam* param = g_Wld->m_FldManager->m_PlayerManager->m_Param.get();
    for (AccessEntry& entry : param->m_AccessList) {
        if (SameText(entry.name, name) && SameText(entry.locate, locate)) {
            entry.ended = true;
        }
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld
