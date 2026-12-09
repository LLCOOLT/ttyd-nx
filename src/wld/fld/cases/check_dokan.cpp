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
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace cases {

// By the pipe's kind; an up pipe only reads its contact.
// 0x710057001c
bool Check_Dokan::check(Obj* obj, chr::Chr* chr) {
    player::Player* player = chr::DynamicCast<player::Player>(chr);
    if ((player->m_Flags->event & 0x2086) != 0) {
        return false;
    }
    Param* param = obj->m_Param.m_Ptr != nullptr ? obj->m_Param.get<Param>() : nullptr;
    const char* kind = param->m_Kind;
    if (strcmp(kind, "土管：上") == 0) {
        if (collision::hit::RelayPoint* point = _isHit(obj, chr)) {
            point->getPlace();
        }
        return false;
    }
    if (strcmp(kind, "土管：下") != 0 &&
        (strcmp(kind, "土管：横") == 0 || strcmp(kind, "背景土管：下") != 0)) {
        return _checkSide(obj, chr);
    }
    return _checkDown(obj, chr);
}

// The partner's access contact (group 13) takes the pipe; else the access over the pipe is
// offered while the player stands on it (group 0), and the pipe is kept as the player's.
// 0x7100570218
bool Check_Dokan::_checkDown(Obj* obj, chr::Chr* chr) {
    player::PlayerParam* param = player::g_Manager->m_Param.get();
    std::string_view name(obj->m_Name);
    bool current = param->m_DokanCaseName == name;
    const char* locate = obj->m_Locate;
    collision::hit::RelayPoint* point = collision::hit::GetRelayTable().find(0xd, chr, locate);
    if (point != nullptr && (point->m_Flags & 0x22) != 0) {
        return true;
    }
    point = collision::hit::GetRelayTable().find(0, chr, locate);
    if (point == nullptr) {
        player::CancelAccess(std::string_view(obj->m_Name), std::string_view(obj->m_Locate));
        if (current) {
            player::g_Manager->m_Param->m_DokanCaseName.assign("");
        }
        return false;
    }
    u32 flags = point->m_Flags;
    param = player::g_Manager->m_Param.get();
    bool empty = param->m_SEVariant.empty();
    const char* cur = param->m_SEVariant.c_str();
    if (empty || cur == nullptr) {
        if ((flags & collision::hit::RELAY_FLAG_STAY) != 0 && !current) {
            std::string_view name(obj->m_Name);
            std::string_view locate(obj->m_Locate);
            g_Wld->m_FldManager->m_PlayerManager->m_Param->requestAccess(name, locate, 8, &obj->m_Pos, nullptr, std::string_view(""));
        }
    } else {
        if (current) {
            param->m_DokanCaseName.assign("");
        }
        if ((flags & collision::hit::RELAY_FLAG_LEAVE) != 0 || !player::g_Manager->m_Param->canAccess(8)) {
            player::CancelAccess(std::string_view(obj->m_Name), std::string_view(obj->m_Locate));
        }
    }
    return false;
}

// 0x7100570510
bool Check_Dokan::_checkSide(Obj* obj, chr::Chr* chr) {
    collision::hit::RelayPoint* point = _isHit(obj, chr);
    if (point == nullptr) {
        return false;
    }
    Param* param = obj->m_Param.m_Ptr != nullptr ? obj->m_Param.get<Param>() : nullptr;
    player::Player* player = static_cast<player::Player*>(chr);
    s32 peraType = player->m_Pera->m_Type;
    if (peraType == 4) {
        return false;
    }
    u32 hitFlags = point->m_Flags;
    player::State* state = player->m_StateManager->m_Current;
    if (state != nullptr && (static_cast<u32>(state->m_Id) & ~1u) == 0x1c) {
        return false;
    }
    if (peraType == 3) {
        return false;
    }
    if (state != nullptr && (static_cast<u32>(state->m_Id) & ~1u) == 0x1a) {
        return false;
    }
    party::Party* party = player->m_Party;
    if (party != nullptr && party->m_PartyMemberType == 4) {
        as::Context* cmd = party->m_Command.get();
        bool cmdActive = cmd != nullptr && cmd->m_State == as::Context::STATE_RUNNING;
        as::Context* cancel = party->m_CancelAction.get();
        if (cancel != nullptr && cancel->m_State == as::Context::STATE_RUNNING) {
            cmdActive = true;
        }
        player::Player* mario = player::g_Manager->find("mario");
        if ((mario->m_Flags->action & 0xa00) != 0) {
            return false;
        }
        if (cmdActive) {
            return false;
        }
    }
    if ((hitFlags & collision::hit::RELAY_FLAG_STAY) != 0 && (player->m_StatusFlags & 1) != 0) {
        if ((player->m_Flags->action | 0x8000) != 0x8000) {
            return false;
        }
        f32 sx = player->m_HitOffsetY;
        f32 sy = player->m_HitOffsetZ;
        if (0.0625f <= sx * sx + sy * sy) {
            f32 dir = math::AngleABf(0.0f, 0.0f, sx, -sy) + player->getCameraAngle();
            dir = math::WrapDeg(dir, dir);
            f32 diff = fabsf(dir - param->m_Direction);
            if (diff > 180.0f) {
                diff = 360.0f - diff;
            }
            if (diff <= 45.0f) {
                if (3.0f <= player->m_SystemCtrl->dokanFrame) {
                    player->m_SystemCtrl->dokanFrame = 0.0f;
                    return true;
                }
                col::Manager* colMgr = fld::g_Manager->m_ColManager;
                if (colMgr->isExistBoundingShape(obj->m_Locate)) {
                    math::Vec3 shapePos = colMgr->getBoundingShapePos(obj->m_Locate);
                    f32 px = player->m_Position.get_x();
                    f32 pz = player->m_Position.get_z();
                    if (shapePos.get_x() > px + 0.25f) {
                        px += 0.25f;
                    } else if (shapePos.get_x() < px - 0.25f) {
                        px -= 0.25f;
                    }
                    if (shapePos.get_z() > pz + 0.25f) {
                        pz += 0.25f;
                    } else if (shapePos.get_z() < pz - 0.25f) {
                        pz -= 0.25f;
                    }
                    player->m_Position.set_x(px);
                    player->m_Position.set_z(pz);
                }
                player->m_SystemCtrl->dokanFrame += 1.0f;
                return false;
            }
        }
    }
    player->m_SystemCtrl->dokanFrame = 0.0f;
    return false;
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
