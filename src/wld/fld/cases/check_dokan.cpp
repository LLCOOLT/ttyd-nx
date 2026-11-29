// The check of the cases the pipe links set up: wld::fld::cases::Check_Dokan.

#include "wld/fld/cases/check_dokan.h"

#include <string.h>

#include <string_view>

#include "collision/hit/relay_point.h"
#include "wld/fld/manager.h"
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
    player::PlayerParam* param = player::g_Manager->m_Param;
    std::string_view name(obj->m_Name, strlen(obj->m_Name));
    std::string_view locate(obj->m_Locate, strlen(obj->m_Locate));
    bool current = param->m_DokanCaseName.size() == name.size() &&
                   (name.empty() || memcmp(param->m_DokanCaseName.data(), name.data(), name.size()) == 0);
    collision::hit::RelayTable& table = collision::hit::GetRelayTable();
    collision::hit::RelayPoint* point = table.find(0xd, 0, obj->m_Locate);
    if (point != nullptr && (point->m_Flags & 0x22) != 0) {
        return true;
    }
    point = table.find(0, 0, obj->m_Locate);
    if (point == nullptr) {
        player::CancelAccess(name, locate);
        if (current) {
            player::g_Manager->m_Param->m_DokanCaseName.assign("");
        }
        return false;
    }
    u32 flags = point->m_Flags;
    param = player::g_Manager->m_Param;
    if (param->m_SEVariant.empty()) {
        if ((flags & collision::hit::RELAY_FLAG_STAY) != 0 && !current) {
            g_Wld->m_FldManager->m_PlayerManager->m_Param->requestAccess(name, locate, 8, &obj->m_Pos, nullptr, "");
        }
    } else {
        if (current) {
            param->m_DokanCaseName.assign("");
        }
        if ((flags & collision::hit::RELAY_FLAG_LEAVE) != 0 || !player::g_Manager->m_Param->canAccess(8)) {
            player::CancelAccess(name, locate);
        }
    }
    return false;
}

// 0x7100570510
bool Check_Dokan::_checkSide(Obj* obj, chr::Chr* chr) {
    if (_isHit(obj, chr) == nullptr) {
        return false;
    }
    Param* param = obj->m_Param.m_Ptr != nullptr ? obj->m_Param.get<Param>() : nullptr;
    (void)param;
    // TODO: the 1 KB body. Known from the draft: no entry while the player's object at 0xc90 is
    // in state 3 or 4, its current state (0xff8 + 0x28) is 0x1a-0x1d, or (with the partner at
    // 0x10a0 in state 4) a partner script runs or Mario's action flags 0x0a are set. With the
    // stay bit of the contact and the player's flag at 0x984, and no action flag other than
    // 0x8000: the stick (0xfcc, 0xfd0) out of its dead zone (0.0625) gives an angle that, with
    // the camera's (0x7100415ac0), must be within 45 degrees of the pipe's direction
    // (Param::m_Direction). After 3 frames (the count at SystemCtrl + 0x1fc) the case runs;
    // before, the player is pulled at most 0.25 a frame towards the pipe's rail point
    // (fld::Manager + 0x48, 0x71003db250 and 0x71003db6d4 by the case's locator).
    return false;
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
