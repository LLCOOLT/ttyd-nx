// The player's settings (wld::fld::player::PlayerParam): the accesses the characters and the
// field's cases offer, the Y button's access and the access balloon. They follow the bar grab's
// state in the executable.

#include <cstring>
#include <list>
#include <string_view>

#include "collision/hit/relay_point.h"
#include "pouch/pouch.h"
#include "wld/chr/chr.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/cases/check_hit.h"
#include "wld/fld/handles.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace player {

namespace {

// The entry `type` of the action balloons' table.
const chr::ActionBalloonData* FindActionBalloon(s32 type) {
    const chr::ActionBalloonData* data = static_cast<const chr::ActionBalloonData*>(
        g_Wld->m_ActionBalloonData.getAs<res::ResElf>()->getSymbol("wld::chr::s_actionballoonData"));
    return data != nullptr ? &data[type] : nullptr;
}

}  // namespace

// Whether the player turns towards `chr` to take its access: not for the doors among the mobjs
// ("Mobj_Door..." or the Japanese name), and only for characters that are shown (TODO: the two
// virtual tests at slots 16 and 21).
// 0x71008f5bd4
static bool IsTurnToAccess(chr::Chr* chr) {
    if (chr != nullptr) {
        if (mobj::Mobj* mobj = chr::DynamicCast<mobj::Mobj>(chr)) {
            // TODO: the mobj's name (its data at 0xf48) starting with "Mobj_Door" (or the
            // Japanese door name) gives false.
            static_cast<void>(mobj);
        }
    }
    // TODO: !chr->slot16() || !chr->slot21() (0x80 and 0xa8 of the vtable).
    return true;
}

// Whether `chr` lies in the player's access shape.
// 0x71008f5d9c
static bool IsInAccessShape(Player* player, chr::Chr* chr) {
    // TODO (2.6 KB of vector maths): the test of `chr`'s access box against the player's
    // position and direction.
    static_cast<void>(player);
    static_cast<void>(chr);
    return false;
}

// 0x71008f2ac0
PlayerParam::PlayerParam(Player* player) {
    m_Player = player;
    m_ShellTime = 0.0f;
    m_AccessWaiting = false;
    m_YAccessType = 0;
    m_YAccessFlags = 0;
    m_YAccessBalloon = 0;
    m_YAccessPos = math::Vec3::Zero();
    m_YAccessPosSet = false;
    m_BalloonPos = math::Vec3::Zero();
    m_BalloonWait = false;
    m_BalloonAccess = false;
    m_BalloonTime = 0;
    m_BalloonDelay = 0;
    m_DisableAAccessFromPartyAbility = false;
    m_YAccess = 0;
    m_YAccessSub = 0;
    m_YAccessKeep = false;
    m_BalloonForceOff = false;
}

// Back to the values a field starts with: the balloon waits again, the Y access and the access
// wait are forgotten.
// 0x71008f49f0
void PlayerParam::reset() {
    m_BalloonTime = 0;
    m_BalloonWait = true;
    m_YAccessBalloon = 0;
    m_YAccessPosSet = false;
    m_YAccessPos = math::Vec3::Zero();
    m_BalloonPos = math::Vec3::Zero();
    m_YAccessName = "";
    m_AccessWaiting = false;
    m_SEVariant = "";
    m_YAccess = 0;
    m_YAccessSub = 0;
    m_YAccessKeep = false;
    m_AccessWait = chr::ChrHandle();
}

// The frame's work: the accesses offered are sorted out (those that ended are taken off), the Y
// access's balloon follows, and the access waited for is taken.
// 0x71008f2c40
void PlayerParam::update() {
    // TODO (2.3 KB): the walk over m_AccessList (the ended entries freed), the choice of the
    // nearest access (updateYAccess, requestYAccess, cancelYAccess) and the strings it copies
    // into m_SEVariant and m_YAccessName.
}

// Follows the Y access offered by `chr`: whether it is still offered.
// 0x71008f3584
bool PlayerParam::updateYAccess(chr::Chr* chr) {
    // TODO: while m_YAccess is set and m_AccessWait is valid, the access's position is moved
    // by math::MoveDir from the character; out of range cancelYAccess(chr), else
    // requestYAccess again.
    static_cast<void>(chr);
    return false;
}

// Offers the Y access `name` with the balloon `balloon` at `pos`; false when it cannot be taken
// now or one is offered.
// 0x71008f385c
bool PlayerParam::requestYAccess(std::string_view name, s32 balloon, const math::Vec3* pos) {
    if (!canAccess(balloon) || m_YAccess) {
        return false;
    }
    m_YAccessBalloon = balloon;
    m_YAccess = 1;
    m_YAccessPos = *pos;
    // TODO: the balloon's sub type (ActionBalloonData::subType) goes to 0xd8 and the balloon's
    // position (0x100) is set from the table; the handle at 0xb0 is cleared.
    m_YAccessFlags = FindActionBalloon(balloon)->subType;
    m_YAccessPosSet = false;
    m_BalloonPos = math::Vec3::Zero();
    m_YAccessName = "";
    m_YAccessSub = 1;
    m_SEVariant = std::string(name);
    m_AccessWait = chr::ChrHandle();
    return true;
}

// Whether the access balloon `balloon` can be taken now: no shell time left, the key item of
// the boat's balloons (11, 12, 13) in the pouch, the player free on the ground (no stop, no
// event flags, no edge), not in the plane, the partner's ability or the paper modes.
// 0x71008f39c8
bool PlayerParam::canAccess(s32 balloon) {
    if (m_ShellTime > 0.0f) {
        return false;
    }
    bool ship = false;
    Player* player = m_Player;
    if (balloon == 11) {
        if (pouch::g_PouchData->checkItem("ITEM_KEY_SHIP") < 1 || player->isPeraType(chr::PERA_SHIP)) {
            return false;
        }
    } else if (balloon == 12) {
        if (pouch::g_PouchData->checkItem("ITEM_KEY_SHIP") < 1 || !player->isPeraType(chr::PERA_SHIP)) {
            return false;
        }
        ship = true;
    } else if (balloon == 13) {
        if (pouch::g_PouchData->checkItem("ITEM_KEY_PLANE") < 1) {
            return false;
        }
    }
    if (player->m_Style->m_KeyMask & 0xa) {
        return false;
    }
    if ((player->m_LectureMask | player->m_ModeMask) & 0xa) {
        return false;
    }
    if (player->m_Flags->action & ~0xb000u) {
        return false;
    }
    if (player->m_StopWait->isStop() || player->m_StopWait->request) {
        return false;
    }
    if (!(player->m_StatusFlags & chr::STATUS_GROUND)) {
        return false;
    }
    if (player->isOtotoEdge()) {
        return false;
    }
    State* state = player->m_StateManager->m_Current;
    if (state != nullptr) {
        u32 id = state->m_Id - STATE_PLANE_MODE;
        if (id < 10 && ((0x395u >> id) & 1) != 0) {
            return false;
        }
        if (state->m_Id == STATE_PARTY_ABILITY) {
            return false;
        }
    }
    bool paperOk = balloon == 11 || balloon == 13 || ship;
    // TODO: the partner in its stop state (party state 0xb) and Mario's barrel lift change
    // the answer (from 0x71008f3bf0).
    if (!paperOk && (u32)(player->m_Pera->m_Type - chr::PERA_SLIT) < 2) {
        return false;
    }
    return true;
}

// Takes back the Y access of `chr` when it is the one offered (its name is m_SEVariant).
// 0x71008f3d48
void PlayerParam::cancelYAccess(chr::Chr* chr) {
    if (!m_YAccess) {
        return;
    }
    if (m_SEVariant != chr->m_Name) {
        return;
    }
    m_SEVariant = "";
    m_YAccess = 0;
    if (m_AccessWaiting) {
        m_YAccessBalloon = 0;
        m_YAccessPos = math::Vec3::Zero();
        m_YAccessPosSet = false;
        m_BalloonPos = math::Vec3::Zero();
        m_YAccessName = "";
        m_YAccessKeep = true;
    }
    m_YAccessName = "";
    m_AccessWait = chr::ChrHandle();
}

// Takes the access waited for once the player is free (the partner of type 1 waits for its
// ability).
// 0x71008f3eb8
void PlayerParam::updateAccessWait() {
    if (!canAccess(0) || m_AccessWait.get() == nullptr || !canAccess(0)) {
        return;
    }
    // TODO: with the partner of type 1 (m_Party->0x2610) and isEnablePartyAbility the access
    // waits; else the waited character's access runs and the wait ends.
}

// Whether the action balloon of the access `name` is shown: the Y access named so and hit.
// 0x71008f412c
bool PlayerParam::isActionBalloon(std::string_view name) {
    if (!m_YAccess || m_AccessWait.get() == nullptr) {
        return false;
    }
    if (!isAccessHit(m_Player, m_AccessWait.get())) {
        return false;
    }
    return m_SEVariant == name;
}

// Whether the access `name` is the one offered.
// 0x71008f43b0
bool PlayerParam::hasAccess(std::string_view name) {
    if (!m_YAccess) {
        return false;
    }
    std::string text(name);
    const char* offered = m_SEVariant.empty() ? nullptr : m_SEVariant.c_str();
    if (offered == nullptr || std::strlen(offered) != std::strlen(text.c_str()) ||
        std::strcmp(offered, text.c_str()) != 0) {
        return false;
    }
    // TODO: the tail (from 0x71008f44d4) checks the access wait's character as well.
    return true;
}

// The mobj the player touches in front (the first contact of group 2, else of group 0), or
// none.
// 0x71008f4540
PlayerHandle PlayerParam::getFrontMobj() {
    collision::hit::RelayTable& table = collision::hit::GetRelayTable();
    mobj::Mobj* mobj = nullptr;
    if (collision::hit::RelayPoint* point = table.findKind(2, 0)) {
        mobj = chr::DynamicCast<mobj::Mobj>(cases::ContactChr(point));
    }
    if (mobj == nullptr) {
        if (collision::hit::RelayPoint* point = table.findKind(0, 0)) {
            mobj = chr::DynamicCast<mobj::Mobj>(cases::ContactChr(point));
        }
    }
    // FIXME: the handle is a mobj::MobjHandle (its vtable is the mobj handle's); the header
    // declares a PlayerHandle for the native player::GetFrontMobj.
    return PlayerHandle(mobj::MobjHandle(mobj));
}

// The access balloon: after m_BalloonDelay frames of m_BalloonWait, the balloon of the Y
// access ("Balloon_Y", or "Balloon_A") opens over the player ("Info_Access_Out" closes it).
// 0x71008f46fc
void PlayerParam::updateBalloon() {
    if (!m_BalloonWait) {
        return;
    }
    s32 time = m_BalloonTime++;
    if (time < m_BalloonDelay) {
        return;
    }
    m_BalloonWait = false;
    // TODO: the HUD's balloon (the object at the HUD's 0x60): closed when !m_BalloonAccess,
    // else (in its states 0 or 3) ui::hud::Balloon::open with "Balloon_Y" or "Balloon_A" from
    // the action balloon table, at m_YAccessPos; the model's "Info_Access_Out" animation.
}

// Whether `player` hits the access shape of `chr` ("access", else its "." shape) and faces it.
// 0x71008f4b0c
bool PlayerParam::isAccessHit(Player* player, chr::Chr* chr) {
    if (!canAccess(0)) {
        return false;
    }
    if (!IsTurnToAccess(chr)) {
        return false;
    }
    // TODO (1.9 KB): the shapes "access" and "." of chr's collision object
    // (collision::object::ObjRoot::FindShape), math::MoveDir from the player's direction and
    // the angle limits of chr's Access.
    return IsInAccessShape(player, chr);
}

// Offers the access of the case `name` at its locator `locate`.
// 0x71008f527c
bool PlayerParam::requestAccess(std::string_view name, std::string_view locate, s32 balloon,
                                const math::Vec3* pos, const math::Vec3* prevPos, const char* text) {
    // TODO (820 bytes): updateYAccess, requestYAccess and cancelYAccess on the case's
    // character; the text goes to m_YAccessName.
    static_cast<void>(locate);
    static_cast<void>(prevPos);
    static_cast<void>(text);
    return requestYAccess(name, balloon, pos);
}

// Offers the access of `chr` (chr::Access::update).
// 0x71008f55b0
bool PlayerParam::entryAccess(chr::Chr* chr) {
    // TODO (1 KB): a new AccessEntry for chr in m_AccessList (its locator and name copied),
    // then updateYAccess or requestYAccess with the character's balloon and position.
    return updateYAccess(chr);
}

// Takes back the access a case `name` at `locate` offered: its entries end.
// 0x71008f59a0
void CancelAccess(std::string_view name, std::string_view locate) {
    PlayerParam* param = g_Manager->m_Param;
    for (AccessEntry& entry : param->m_AccessList) {
        if (entry.name == name && entry.locate == locate) {
            entry.ended = true;
        }
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld
