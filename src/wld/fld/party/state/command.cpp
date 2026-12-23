// A partner's Command state (wld::fld::party::state::Command).

#include <cmath>
#include <string.h>

#include <list>
#include <new>

#include "as/context.h"
#include "as/manager.h"
#include "eft/effect.h"
#include "eft/emitter.h"
#include "eft/manager.h"
#include "eft/srt.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "math/angle.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "sys/system.h"
#include "wld/base/model.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/state.h"
#include "wld/fld/party/state_common.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/manager.h"
#include "wld/system.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

namespace {

/** The last partner of the party manager's list (a copy of the list is made), or null. */
inline Party* LastParty() {
    // FAKE: union with std::list<void*> forces a bitcast around getPartyList()'s sret, triggering
    // SROA's foldGEPPhi (`str [x9, #8]!`) and keeping the empty-list back() load (`[sp, #0x18]`).
    union ListStorage {
        std::list<void*> raw;
        std::list<Party*> list;
        ListStorage() {}
        ~ListStorage() {}
    } storage;
    new (&storage.list) std::list<Party*>(g_Wld->m_FldManager->m_PartyManager->getPartyList());
    Party* last = storage.list.back();
    storage.list.~list();
    return last;
}

}  // namespace

Command::Command(const char* name, s32 id) : State(name, id) {}

/** The partner stops where it is and runs its field ability; the other partner turns to Mario. */
void Command::enter(Party* party) {
    player::Player* mario = player::g_Manager->find("mario");
    as::Context* hello = mario->m_PartyEvent.get();
    if (hello != nullptr && hello->m_State == as::Context::STATE_RUNNING) {
        // FAKE: stops EarlyCSE/GVN from hoisting &m_PartyEvent before the serial/state checks
        // (keeps m_Serial loaded from x0 and &m_PartyEvent computed inside).
        player::Player* m = mario;
        FAKE_VALUE(m);
        const as::ContextHandle& event = m->m_PartyEvent;
        as::g_Manager->stopContext(event, true);
        m->m_PartyEvent.reset();
        m->startPartyHelloImmediate();
    }
    party->changeAnime("静止", 0, 0.0f, false, false);
    party->m_MoveSpeed = 0.0f;
    StopJump(party);
    if ((party->m_StyleFlags & chr::STYLE_SLIT_MODE) != 0) {
        party->changeAnime("静止", 0, 0.0f, false, false);
        party->m_SlitModel->setAnime("静止", true);
    }
    party->m_StayTime = 0;
    party->m_StatusFlags |= chr::STATUS_GROUND;
    party->m_HitCheckFlags |= 0x800000;
    party->callParty();
    Party* last = LastParty();
    u32 type = static_cast<u32>(party->m_PartyMemberType);
    if (last != nullptr && last != party && type < 8 && ((1u << type) & 0x8c) != 0) {
        last->m_Target.isSecond = true;
        last->m_Target.first = nullptr;
        last->m_Target.second = player::g_Manager->find("mario");
    }
    math::Vec3 pos = party->m_Position;
    m_StartPos = pos;
    m_HitShapeActive = party->m_HitShape->isEnabled();
    m_OnJin10 = false;
    if (strcmp(pouch::g_PouchData->mapName.c_str(), "jin_10") == 0) {
        m_OnJin10 = true;
    }
}

// The walls a partner is pushed out of (the paper-plane partner also hits the 0x8000000 layer).
#define WALL_MASK(party) ((party)->m_PartyMemberType == pouch::PARTY_NOKOTARO ? 0x0212b6f088318b1fULL : 0x0212b6f080318b1fULL)

/** The first effect of that name, in any category, or null. */
static inline eft::Effect* FindWindbreathEffect() {
    const auto& categories = eft::g_Manager->m_Categories;
    for (size_t c = 0; c < categories.size(); c++) {
        eft::EffectList& effects = categories[c]->m_Effects;
        for (auto it = effects.begin(); it != effects.end(); ++it) {
            if (it->m_Name[0] != '\0' && std::strcmp(it->m_Name, "Eff_chCLDA_FLD_Windbreath") == 0) {
                return &*it;
            }
        }
    }
    return nullptr;
}

// FAKE: `party->m_Position` with its address computed from an integer, so that it is not merged with the
// address of the position's loads (main computes `add x1, x20, #0x30` beside each setPos call).
#define POSITION_BESIDE_CALL(party) \
    (*reinterpret_cast<const math::Vec3*>(reinterpret_cast<uintptr_t>(party) + offsetof(chr::Chr, m_Position)))

/** Pushes the partner out of a wall it moved into, and keeps the carried partners at Mario. */
void Command::postCollision(Party* party) {
    player::Player* mario = player::g_Manager->find("mario");
    if (party->m_HitShape->isEnabled() && m_HitShapeActive) {
        math::Vec3 curPos = party->m_Position;
        math::Vec3 start = m_StartPos;
        if (math::Vec3Static::Distance(start, curPos) > 0.0f) {
            f32 height = party->m_HitHeight;
            math::Vec3 off0;
            off0.set_y(height * 0.3f);
            // The two upper offsets are built after the ray before them.
            f32 y1 = height * 0.6f;
            f32 y2 = height * 0.8f;
            math::Vec3 hitPos;
            bool hit0;
            {
                CollisionSegment hit0Seg;
                hit0Seg.m_Start = start + off0;
                hit0Seg.m_End = curPos + off0;
                CollisionResult hit0Res;
                u64 mask = WALL_MASK(party);
                hit0 = g_CollisionScene->checkSegment(&hit0Res, hit0Seg, nullptr, mask);
                if (hit0) {
                    hitPos = hit0Res.m_Hit.m_Pos;
                }
            }
            math::Vec3 off1(0.0f, y1, 0.0f);
            bool hit1;
            {
                CollisionSegment hit1Seg;
                hit1Seg.m_Start = start + off1;
                hit1Seg.m_End = curPos + off1;
                CollisionResult hit1Res;
                u64 mask = WALL_MASK(party);
                hit1 = g_CollisionScene->checkSegment(&hit1Res, hit1Seg, nullptr, mask);
            }
            math::Vec3 off2(0.0f, y2, 0.0f);
            bool hit2;
            {
                CollisionSegment hit2Seg;
                hit2Seg.m_Start = start + off2;
                hit2Seg.m_End = curPos + off2;
                CollisionResult hit2Res;
                u64 mask = WALL_MASK(party);
                hit2 = g_CollisionScene->checkSegment(&hit2Res, hit2Seg, nullptr, mask);
            }
            bool hitLow = hit0 && hit1;
            if (hit2 && hitLow) {
                math::Vec3 delta = start - hitPos;
                hitPos.set_y(curPos.get_y());
                math::Vec3 start0 = off0 + hitPos;
                math::Vec3 start1 = off1 + hitPos;
                math::Vec3 start2 = off2 + hitPos;
                delta.set_y(0.0f);
                delta.Normalize();
                delta *= party->m_HitWidth;
                math::Vec3 newPos = hitPos;
                f32 angle = -30.0f;
                while (angle <= 30.0f) {
                    math::Vec3 end = hitPos + delta;
                    bool seg0;
                    {
                        CollisionSegment seg0Seg;
                        seg0Seg.m_Start = start0;
                        seg0Seg.m_End = off0 + end;
                        CollisionResult seg0Res;
                        u64 mask = WALL_MASK(party);
                        seg0 = g_CollisionScene->checkSegment(&seg0Res, seg0Seg, nullptr, mask);
                        if (seg0) {
                            newPos = seg0Res.m_Hit.m_Pos;
                        }
                    }
                    bool seg1;
                    {
                        CollisionSegment seg1Seg;
                        seg1Seg.m_Start = start1;
                        seg1Seg.m_End = off1 + end;
                        CollisionResult seg1Res;
                        u64 mask = WALL_MASK(party);
                        seg1 = g_CollisionScene->checkSegment(&seg1Res, seg1Seg, nullptr, mask);
                    }
                    bool seg2;
                    {
                        CollisionSegment seg2Seg;
                        seg2Seg.m_Start = start2;
                        seg2Seg.m_End = off2 + end;
                        CollisionResult seg2Res;
                        u64 mask = WALL_MASK(party);
                        seg2 = g_CollisionScene->checkSegment(&seg2Res, seg2Seg, nullptr, mask);
                    }
                    if (!seg0 || !seg1 || !seg2) {
                        party->m_Position = newPos + delta;
                        party->m_SetPosPrev = party->m_SetPos;
                        math::Vec3 cur = party->m_Position;
                        party->m_SetPos = cur;
                        if (party->m_HitObj != nullptr) {
                            party->m_HitObj->setPos(POSITION_BESIDE_CALL(party));
                        }
                        if (party->m_GroundInfo != nullptr) {
                            party->m_GroundInfo->isResolved = false;
                        }
                        break;
                    }
                    angle += 10.0f;
                    math::RotateDir(delta, angle);
                }
                if (angle > 30.0f) {
                    party->m_Position = newPos;
                    party->m_SetPosPrev = party->m_SetPos;
                    math::Vec3 cur = party->m_Position;
                    party->m_SetPos = cur;
                    if (party->m_HitObj != nullptr) {
                        party->m_HitObj->setPos(POSITION_BESIDE_CALL(party));
                    }
                    if (party->m_GroundInfo != nullptr) {
                        party->m_GroundInfo->isResolved = false;
                    }
                }
            }
        }
    }
    if (party->m_PartyMemberType == pouch::PARTY_CLOUD) {
        f32 rise = 0.0f;
        if (party->m_FollowOffsetPosition.Length() > 0.0f) {
            math::Vec3 pos = party->m_FollowOffsetPosition + mario->m_Position;
            rise = pos.get_y() - party->m_Position.get_y();
            party->m_Position = pos;
        }
        if (eft::Effect* effect = FindWindbreathEffect()) {
            gfx::models::DefaultObj* model = party->m_ModelLoads.m_Model->getCurrentObj();
            if (model != nullptr) {
                gfx::lct::Manager* locators = model->m_Locators;
                s32 bone = gfx::lct::FindBoneIndex(locators->m_Skeleton, "Lct_EF");
                if (bone >= 0 && effect->m_EmitterCount != 0) {
                    math::Vec3 bonePos(locators->m_Skeleton->GetWorldMtxArray()[bone]._m.val[3]);
                    math::Vec3 pos = math::Vec3(0.0f, rise, 0.0f) + bonePos;
                    for (u32 i = 0; i < static_cast<u32>(effect->m_EmitterCount); i++) {
                        if (eft::Emitter* emitter = effect->getEmitter(i)) {
                            auto* translate = emitter->m_Translate;
                            translate->setX(pos.get_x());
                            translate->setY(pos.get_y());
                            translate->setZ(pos.get_z());
                        }
                    }
                }
            }
        }
        party->m_SubOffsetPos.set_y(0.0f);
    }
    if (party->m_PartyMemberType == pouch::PARTY_VIVIAN) {
        npc::Npc* shadow = fld::g_Manager->m_NpcManager->find("カゲ隠れの影");
        if (shadow != nullptr && shadow->isVisible()) {
            math::Vec3 p = mario->m_Position + party->m_FollowOffsetPosition;
            shadow->m_Position = p;
            shadow->m_Direction.setPeraType(0);
            shadow->m_RotOrder = 3;
            if (m_OnJin10) {
                math::Vec3 top = p + math::Vec3(0.0f, 0.1f, 0.0f);
                CollisionSegment seg;
                seg.m_Start = top;
                seg.m_End = p + math::Vec3(0.0f, -1.0f, 0.0f);
                CollisionResult res;
                u64 mask = WALL_MASK(party);
                if (g_CollisionScene->checkSegment(&res, seg, nullptr, mask)) {
                    f32 rx = 90.0f * res.m_Hit.m_Normal.get_z();
                    if (std::fabs(rx) < 45.0f) {
                        f32 rz = -90.0f * res.m_Hit.m_Normal.get_x();
                        if (std::fabs(rz) < 45.0f) {
                            shadow->m_Rot = math::Vec3(rx, 0.0f, rz);
                            if (std::fabs(rx) > 0.0f || std::fabs(rz) > 0.0f) {
                                shadow->m_Position = top;
                            }
                        }
                    }
                }
            }
        }
    }
    if (party->m_PartyMemberType == pouch::PARTY_BARREL && party->m_FollowOffsetPosition.Length() > 0.0f) {
        party->m_Position = party->m_FollowOffsetPosition + mario->m_Position;
        f32 marioAngle = -mario->m_Direction.m_Angle;
        f32 partyAngle = -party->m_Direction.m_Angle;
        partyAngle = std::fmod(std::fmod(partyAngle, 360.0f) + 360.0f, 360.0f) + 0.0f;
        marioAngle = std::fmod(std::fmod(marioAngle, 360.0f) + 360.0f, 360.0f) + 0.0f;
        if (std::fabs(marioAngle - partyAngle) >= 180.0f) {
            if (marioAngle < partyAngle) {
                marioAngle += 360.0f;
            } else {
                marioAngle -= 360.0f;
            }
        }
        f32 diff = marioAngle - partyAngle;
        f32 maxAngle = mario->m_Direction.m_CorrectAngle;
        party->m_2ndRot.set_y(std::fmin(std::fmax(diff, -maxAngle), maxAngle));
    }
    math::Vec3 pos = party->m_Position;
    m_StartPos = pos;
    m_HitShapeActive = party->m_HitShape->isEnabled();
}

/** The other partner targets this one again, unless the system's flag 2 is set. */
void Command::exit(Party* party) {
    party->m_HitCheckFlags &= ~0x800000u;
    Party* last = LastParty();
    if (last != nullptr && last != party && (sys::GetActiveSystemFlags() & 2) == 0) {
        last->m_Target.isSecond = false;
        last->m_Target.first = party;
        last->m_Target.second = nullptr;
    }
}

/** Back to standing once the ability's scripts are over; some grounds cancel it. */
void Command::update(Party* party) {
    if (party->m_HitFootFlag & (1ull << 53)) {
        party->forceCancelAction();
    }
    bool running = player::Player::isRunning(party->m_Command);
    if (player::Player::isRunning(party->m_CancelAction)) {
        running = true;
    }
    if (!(player::GetMario()->m_Flags->action &
          (player::ACTION_VIVIAN_HIDE | player::ACTION_KOURA_ATTACK)) && !running &&
        !player::Player::isRunning(party->m_SubCommand)) {
        party->changeState(STATE_STAY);
    }
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
