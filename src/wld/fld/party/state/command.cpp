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

// The last partner of the party manager's list (a copy of the list is made), or null.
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

// The partner stops where it is and runs its field ability; the other partner turns to Mario.
// 0x7100571f28
void Command::enter(Party* party) {
    player::Player* mario = player::g_Manager->find("mario");
    as::Context* hello = mario->m_PartyEvent.get();
    if (hello != nullptr && hello->m_State == as::Context::STATE_RUNNING) {
        // FAKE: (docs/FAKES.md) stops EarlyCSE/GVN from hoisting &m_PartyEvent before the
        // serial/state checks (keeps m_Serial loaded from x0 and &m_PartyEvent computed inside).
        player::Player* m = mario;
        FAKE_VALUE(m);
        const as::ContextHandle& event = m->m_PartyEvent;
        as::g_Manager->stopContext(event, true);
        m->m_PartyEvent.reset();
        m->startPartyHelloImmediate();
    }
    party->changeAnime("静止", 0.0f, 0, false, false);
    party->m_MoveSpeed = 0.0f;
    StopJump(party);
    if ((party->m_StyleFlags & 0x200) != 0) {
        party->changeAnime("静止", 0.0f, 0, false, false);
        party->m_SlitModel->setAnime("静止", true);
    }
    party->m_StayTime = 0;
    party->m_StatusFlags |= 1;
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

// 0x7100572414
// The walls a partner is pushed out of (the paper-plane partner also hits the 0x8000000 layer).
#define WALL_MASK(party) ((party)->m_PartyMemberType == 2 ? 0x0212b6f088318b1fULL : 0x0212b6f080318b1fULL)

void Command::postCollision(Party* party) {
    player::Player* mario = player::g_Manager->find("mario");
    if (party->m_HitShape->isEnabled() && m_HitShapeActive && math::Vec3Static::Distance(m_StartPos, party->m_Position) > 0.0f) {
        f32 height = party->m_HitHeight;
        math::Vec3 off0(0.0f, height * 0.3f, 0.0f);
        math::Vec3 off1(0.0f, height * 0.6f, 0.0f);
        math::Vec3 off2(0.0f, height * 0.8f, 0.0f);
        math::Vec3 hitPos;
        bool hit0;
        {
            CollisionResult hit0Res;
            hit0 = g_CollisionScene->checkSegment(&hit0Res, CollisionSegment(m_StartPos + off0, party->m_Position + off0), nullptr, WALL_MASK(party));
            if (hit0) {
                hitPos = hit0Res.m_Hit.m_Pos;
            }
        }
        bool hit1;
        {
            CollisionResult hit1Res;
            hit1 = g_CollisionScene->checkSegment(&hit1Res, CollisionSegment(m_StartPos + off1, party->m_Position + off1), nullptr, WALL_MASK(party));
        }
        bool hit2;
        {
            CollisionResult hit2Res;
            hit2 = g_CollisionScene->checkSegment(&hit2Res, CollisionSegment(m_StartPos + off2, party->m_Position + off2), nullptr, WALL_MASK(party));
        }
        if (hit0 && hit1 && hit2) {
            math::Vec3 delta = m_StartPos - hitPos;
            delta.set_y(0.0f);
            delta.Normalize();
            delta = delta * party->m_HitWidth;
            math::Vec3 baseDelta = delta;
            math::Vec3 basePos(hitPos.get_x(), party->m_Position.get_y(), hitPos.get_z());
            f32 angle = -30.0f;
            do {
                bool seg0;
                {
                    CollisionResult seg0Res;
                    seg0 = g_CollisionScene->checkSegment(&seg0Res, CollisionSegment(basePos + off0, hitPos + delta + off0), nullptr, WALL_MASK(party));
                    if (seg0) {
                        hitPos = seg0Res.m_Hit.m_Pos;
                    }
                }
                bool seg1;
                {
                    CollisionResult seg1Res;
                    seg1 = g_CollisionScene->checkSegment(&seg1Res, CollisionSegment(basePos + off1, hitPos + delta + off1), nullptr, WALL_MASK(party));
                }
                bool seg2;
                {
                    CollisionResult seg2Res;
                    seg2 = g_CollisionScene->checkSegment(&seg2Res, CollisionSegment(basePos + off2, hitPos + delta + off2), nullptr, WALL_MASK(party));
                }
                if (!seg0 || !seg1 || !seg2) {
                    party->m_Position = m_StartPos + delta;
                    party->m_SetPosPrev = party->m_SetPos;
                    party->m_SetPos = party->m_Position;
                    if (party->m_HitObj != nullptr) {
                        party->m_HitObj->setPos(party->m_Position);
                    }
                    if (party->m_GroundInfo != nullptr) {
                        party->m_GroundInfo->isResolved = false;
                    }
                    break;
                }
                angle += 10.0f;
                f32 rad = angle * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
                f32 s = std::sin(rad);
                f32 c = std::cos(rad);
                delta.set_x(c * baseDelta.get_x() - s * baseDelta.get_z());
                delta.set_z(s * baseDelta.get_x() + c * baseDelta.get_z());
            } while (angle <= 30.0f);
            if (angle > 30.0f) {
                party->m_Position = hitPos;
                party->m_SetPosPrev = party->m_SetPos;
                party->m_SetPos = party->m_Position;
                if (party->m_HitObj != nullptr) {
                    party->m_HitObj->setPos(party->m_Position);
                }
                if (party->m_GroundInfo != nullptr) {
                    party->m_GroundInfo->isResolved = false;
                }
            }
        }
    }
    if (party->m_PartyMemberType == 5) {
        math::Vec3 effOffset(0.0f, 0.0f, 0.0f);
        if (party->m_FollowOffsetPosition.Length() > 0.0f) {
            f32 oldY = party->m_Position.get_y();
            party->m_Position = party->m_FollowOffsetPosition + mario->m_Position;
            effOffset.set_y(party->m_Position.get_y() - oldY);
        }
        const auto& categories = eft::g_Manager->m_Categories;
        for (size_t c = 0; c < categories.size(); c++) {
            eft::EffectList& effects = categories[c]->m_Effects;
            // An iterator, not a range-for: main keeps the strcmp call.
            for (auto it = effects.begin(); it != effects.end(); ++it) {
                if (it->m_Name[0] != '\0' && std::strcmp(it->m_Name, "Eff_chCLDA_FLD_Windbreath") == 0) {
                    eft::Effect& effect = *it;
                    gfx::models::DefaultObj* model = party->m_ModelLoads.m_Model->getObj();
                    if (model != nullptr) {
                        gfx::lct::Manager* locators = model->m_Locators;
                        s32 bone = gfx::lct::FindBoneIndex(locators->m_Skeleton, "Lct_EF");
                        if (bone >= 0 && effect.m_EmitterCount != 0) {
                            math::Vec3 pos = math::Vec3(locators->m_Skeleton->GetWorldMtxArray()[bone]._m.val[3]) + effOffset;
                            for (u32 i = 0; i < static_cast<u32>(effect.m_EmitterCount); i++) {
                                if (static_cast<s32>(i) < effect.m_EmitterCount && effect.m_Emitters[i] != nullptr) {
                                    eft::Emitter* emitter = effect.m_Emitters[i];
                                    emitter->m_Translate->setX(pos.get_x());
                                    emitter->m_Translate->setY(pos.get_y());
                                    emitter->m_Translate->setZ(pos.get_z());
                                }
                            }
                        }
                    }
                    // The first effect of that name only, in every category.
                    goto windbreath_done;
                }
            }
        }
    }
windbreath_done:
    party->m_SubOffsetPos.set_y(0.0f);
    if (party->m_PartyMemberType == 6) {
        npc::Npc* shadow = npc::g_Manager->find("カゲ隠れの影");
        if (shadow != nullptr && shadow->isVisible()) {
            shadow->m_Position = mario->m_Position + party->m_FollowOffsetPosition;
            shadow->m_Direction.setPeraType(0);
            shadow->m_RotOrder = 3;
            if (m_OnJin10) {
                CollisionResult res;
                u64 mask = party->m_PartyMemberType == 2 ? 0x0212b6f088318b1fULL : 0x0212b6f080318b1fULL;
                math::Vec3 p = shadow->m_Position;
                if (g_CollisionScene->checkSegment(&res, CollisionSegment(p + math::Vec3(0.0f, 0.1f, 0.0f), p + math::Vec3(0.0f, -1.0f, 0.0f)), nullptr, mask)) {
                    f32 rx = 90.0f * res.m_Hit.m_Normal.get_z();
                    if (std::fabs(rx) < 45.0f) {
                        f32 rz = -90.0f * res.m_Hit.m_Normal.get_x();
                        if (std::fabs(rz) < 45.0f) {
                            shadow->m_Rot = math::Vec3(rx, 0.0f, rz);
                            if (rx != 0.0f || rz != 0.0f) {
                                shadow->m_Position = res.m_Hit.m_Pos;
                            }
                        }
                    }
                }
            }
        }
    }
    if (party->m_PartyMemberType == 3 && party->m_FollowOffsetPosition.Length() > 0.0f) {
        party->m_Position = party->m_FollowOffsetPosition + mario->m_Position;
        f32 marioAngle = std::fmod(std::fmod(-mario->m_Direction.m_Angle + 360.0f, 360.0f) + 0.0f, 360.0f);
        f32 partyAngle = std::fmod(std::fmod(-party->m_Direction.m_Angle + 360.0f, 360.0f) + 0.0f, 360.0f);
        f32 diff = marioAngle - partyAngle;
        if (std::fabs(diff) >= 180.0f) {
            diff += diff < 0.0f ? 360.0f : -360.0f;
        }
        f32 maxAngle = mario->m_Direction.m_CorrectAngle;
        party->m_2ndRot.set_y(std::fmin(std::fmax(diff, -maxAngle), maxAngle));
    }
    math::Vec3 pos = party->m_Position;
    m_StartPos = pos;
    m_HitShapeActive = party->m_HitShape->isEnabled();
}

// The other partner targets this one again, unless the system's flag 2 is set.
// 0x7100572e0c
void Command::exit(Party* party) {
    party->m_HitCheckFlags &= ~0x800000u;
    Party* last = LastParty();
    if (last != nullptr && last != party && (sys::GetActiveSystemFlags() & 2) == 0) {
        last->m_Target.isSecond = false;
        last->m_Target.first = party;
        last->m_Target.second = nullptr;
    }
}

void Command::update(Party* party) {
    if (party->m_HitFootFlag & (1ull << 53)) {
        party->forceCancelAction();
    }
    bool running = player::Player::isRunning(party->m_Command);
    if (player::Player::isRunning(party->m_CancelAction)) {
        running = true;
    }
    if (!(player::GetMario()->m_Flags->action & (player::ACTION_NO_ACT | player::ACTION_PARTY_NO_CALL)) && !running &&
        !player::Player::isRunning(party->m_SubCommand)) {
        party->changeState(STATE_STAY);
    }
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
