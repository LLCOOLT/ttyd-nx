// The check of the cases the pipe links set up: wld::fld::cases::Check_Dokan.

#include "wld/fld/cases/check_dokan.h"

#include <math.h>
#include <string.h>

#include <string>
#include <string_view>

#include "as/context.h"
#include "collision/hit/relay_point.h"
#include "math/angle.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/cases/check_hit.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/constants.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace cases {

/** By the pipe's kind; an up pipe only reads its contact. */
bool Check_Dokan::check(Obj* obj, chr::Chr* chr) {
    player::Player* player = chr::DynamicCast<player::Player>(chr);
    // FAKE: keeps the path of a character that is no player, which reads through a null pointer; the compiler would
    // drop it.
    FAKE_BARRIER_VOLATILE();
    if ((player->m_Flags->event & (player::EVENT_FIELD_STOP | player::EVENT_ITEMGET | player::EVENT_EXIT | player::EVENT_ENTER)) != 0) {
        return false;
    }
    Param* param = obj->m_Param.get<Param>();
    const char* kind = param->m_Kind;
    if (strcmp(kind, "土管：上") == 0) {
        if (collision::hit::RelayPoint* point = _isHit(obj, player)) {
            point->getObjType();
        }
        return false;
    }
    if (strcmp(kind, "土管：下") != 0 &&
        (strcmp(kind, "土管：横") == 0 || strcmp(kind, "背景土管：下") != 0)) {
        return _checkSide(obj, player);
    }
    return _checkDown(obj, player);
}

/**
 * A pipe to stand on: pressing the button takes it. Until then its "enter" balloon is offered while the player stands
 * on it, and taken back when he leaves.
 */
bool Check_Dokan::_checkDown(Obj* obj, chr::Chr* chr) {
    player::PlayerParam* param = player::g_Manager->m_Param.get();
    std::string_view name(obj->m_Name);
    bool current = param->m_DokanCaseName == name;
    const char* locate = obj->m_Locate;
    collision::hit::RelayPoint* point = collision::hit::GetRelayTable().find(collision::hit::HIT_PLACE_BUTTON, chr, locate);
    if (point != nullptr && (point->m_Flags & CONTACT_BEGAN) != 0) {
        return true;
    }
    point = collision::hit::GetRelayTable().find(collision::hit::HIT_PLACE_FOOT, chr, locate);
    if (point == nullptr) {
        player::CancelAccess(std::string_view(obj->m_Name), std::string_view(obj->m_Locate));
        if (current) {
            player::g_Manager->m_Param->m_DokanCaseName.assign("");
        }
        return false;
    }
    u32 flags = point->m_Flags;
    param = player::g_Manager->m_Param.get();
    bool empty = param->m_AccessName.empty();
    const char* cur = param->m_AccessName.c_str();
    if (empty || cur == nullptr) {
        if ((flags & collision::hit::RELAY_FLAG_STAY) != 0 && !current) {
            std::string_view name(obj->m_Name);
            std::string_view locate(obj->m_Locate);
            g_Wld->m_FldManager->m_PlayerManager->m_Param->requestAccess(name, locate, ACTION_BALLOON_TYPE_IN, &obj->m_Pos, nullptr, std::string_view(""));
        }
    } else {
        if (current) {
            param->m_DokanCaseName.assign("");
        }
        if ((flags & collision::hit::RELAY_FLAG_LEAVE) != 0 || !player::g_Manager->m_Param->canAccess(ACTION_BALLOON_TYPE_IN)) {
            player::CancelAccess(std::string_view(obj->m_Name), std::string_view(obj->m_Locate));
        }
    }
    return false;
}

bool Check_Dokan::_checkSide(Obj* obj, chr::Chr* chr) {
    collision::hit::RelayPoint* point = _isHit(obj, chr);
    if (point == nullptr) {
        return false;
    }
    Param* param = obj->m_Param.get<Param>();
    player::Player* player = static_cast<player::Player*>(chr);
    s32 peraType = player->m_Pera->m_Type;
    if (peraType == chr::PERA_ROLL) {
        return false;
    }
    u32 hitFlags = point->m_Flags;
    player::State* state = player->m_StateManager->m_Current;
    if (state != nullptr && (static_cast<u32>(state->m_Id) & ~1u) == player::STATE_ROLL_MODE_START) {
        return false;
    }
    if (peraType == chr::PERA_SLIT) {
        return false;
    }
    if (state != nullptr) {
        // FAKE: keeps this test apart from the one of the roll mode's states; the two would become one range test.
        FAKE_BARRIER_VOLATILE();
        if ((static_cast<u32>(state->m_Id) & ~1u) == player::STATE_SLIT_MODE_START) {
            return false;
        }
    }
    party::Party* party = player->m_Party;
    if (party != nullptr && party->m_PartyMemberType == pouch::PARTY_YOSHI) {
        as::Context* cmd = party->m_Command.get();
        bool cmdActive = cmd != nullptr && cmd->m_State == as::Context::STATE_RUNNING;
        as::Context* cancel = party->m_CancelAction.get();
        if (cancel != nullptr && cancel->m_State == as::Context::STATE_RUNNING) {
            cmdActive = true;
        }
        player::Player* mario = player::g_Manager->find("mario");
        if ((mario->m_Flags->action & (player::ACTION_VIVIAN_HIDE | player::ACTION_KOURA_ATTACK)) != 0) {
            return false;
        }
        if (cmdActive) {
            return false;
        }
    }
    if ((hitFlags & collision::hit::RELAY_FLAG_STAY) == 0 || (player->m_StatusFlags & chr::STATUS_GROUND) == 0) {
        player->m_SystemCtrl->dokanFrame = 0.0f;
        return false;
    }
    switch (player->m_Flags->action) {
    case 0:
    case player::ACTION_BARREL_MOVE:
        break;
    default:
        return false;
    }
    f32 sx = player->m_Key.keys.stickX;
    f32 sy = player->m_Key.keys.stickY;
    if (sx * sx + sy * sy < 0.0625f) {
        player->m_SystemCtrl->dokanFrame = 0.0f;
        return false;
    }
    f32 dir = math::AngleABf(0.0f, 0.0f, sx, -sy) + player->getCameraAngle();
    // BUG: the result is thrown away, and the angle is wrapped around itself, which leaves it as it is: the one used
    // below is never wrapped.
    math::WrapDeg(dir, dir);
    f32 diff = fabsf(dir - param->m_Direction);
    if (diff > 180.0f) {
        diff = 360.0f - diff;
    }
    if (diff > 45.0f) {
        player->m_SystemCtrl->dokanFrame = 0.0f;
        return false;
    }
    if (player->m_SystemCtrl->dokanFrame < 3.0f) {
        // Step towards the pipe's bounding shape until the entry delay is over.
        if (fld::g_Manager->m_ColManager->isExistBoundingShape(obj->m_Locate)) {
            math::Vec3 shapePos = fld::g_Manager->m_ColManager->getBoundingShapePos(obj->m_Locate);
            math::Vec3 pos = player->m_Position;
            if (shapePos.get_x() > pos.get_x() + 0.25f) {
                pos.set_x(pos.get_x() + 0.25f);
            } else if (shapePos.get_x() < pos.get_x() - 0.25f) {
                pos.set_x(pos.get_x() - 0.25f);
            }
            if (shapePos.get_z() > pos.get_z() + 0.25f) {
                pos.set_z(pos.get_z() + 0.25f);
            } else if (shapePos.get_z() < pos.get_z() - 0.25f) {
                pos.set_z(pos.get_z() - 0.25f);
            }
            player->m_Position = pos;
        }
        player->m_SystemCtrl->dokanFrame += 1.0f;
        return false;
    }
    player->m_SystemCtrl->dokanFrame = 0.0f;
    return true;
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
