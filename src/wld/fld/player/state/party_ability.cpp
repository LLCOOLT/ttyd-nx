// The partner's ability (wld::fld::player::state::PartyAbility).

#include <cmath>
#include <cstring>
#include <string>

#include "sys/time/manager.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/manager.h"
#include "wld/res/res.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

// Flags::event bit: Vivian hides the player in the shadows.
static const u32 EVENT_VIVIAN_HIDE = 0x200;
// The partner type whose move keeps the player's speed (party::Party::m_PartyMemberType).
static const s32 PARTY_TYPE_KEEP_SPEED = 4;
// The hit part group of the partner that hides the player (Vivian).
static const u32 PART_GROUP_VIVIAN_HIDE = 4;

// The entry `name` of the style table (wld::fld::player::s_playerData); it must exist.
static const PlayerStyle* FindStyle(const char* name) {
    const PlayerStyle* data = static_cast<const PlayerStyle*>(
        g_Wld->m_PlayerData.getAs<res::ResElf>()->getSymbol("wld::fld::player::s_playerData"));
    while (std::strcmp(data->m_Name, name) != 0) {
        data++;
    }
    return data;
}

// The collision object takes the hit size of the style `name`.
static void SetHitObjSize(Player* player, const char* name) {
    math::Vec3 size = FindStyle(name)->m_HitSize;
    chr::HitObj* hit = player->m_HitObj;
    f32 x = size.get_x();
    f32 z = size.get_z();
    hit->baseSize = size;
    hit->size = size;
    hit->maxRadius = x < z ? z : x;
    hit->minRadius = z < x ? z : x;
}

// Whether the partner hides the player now (the part "." of the hit shape is Vivian's, or the
// event says so). FIXME: the part is looked up by 0x71008cbe5c in the part list, which falls back
// to an empty static part.
static bool IsVivianHide(Player* player) {
    chr::HitShape::Part* part = player->m_HitShape->findPart(".");
    return part->group == PART_GROUP_VIVIAN_HIDE || (player->m_Flags->event & EVENT_VIVIAN_HIDE) != 0;
}

// 0x71008e2204
PartyAbility::~PartyAbility() {}

// 0x71008e22c0
void PartyAbility::enter(Player* player) {
    player->m_StatusFlags = (player->m_StatusFlags & 0xffffff78) | chr::STATUS_GROUND;
    player->m_SystemCtrl->shipModeEnded = true;
    if (player->m_Party == nullptr || player->m_Party->m_PartyMemberType != PARTY_TYPE_KEEP_SPEED) {
        player->m_MoveSpeed = 0.0f;
    }
    player->m_Direction.m_CorrectAngle = 0.0f;
    m_Anime = "";
    // The hit size, given back by exit.
    m_StartPos = math::Vec3(player->m_HitWidth, player->m_HitHeight, player->m_HitDepth);
    m_Time = 0.0f;
}

// 0x71008e2350
void PartyAbility::update(Player* player) {
    if (!IsVivianHide(player)) {
        return;
    }
    SetHitObjSize(player, "VivianHideMario");
    player->setHitSize(math::Vec3(player->m_HitWidth, 0.1f, player->m_HitDepth));
    // Three seconds far below the map put the player back.
    m_Time += sys::time::g_TimeManager->m_Timers[1].m_Rate;
    f32 y = player->m_Position.get_y();
    // TODO: the lowest height is the word at 0x184 of the first map of the collision scene (its
    // list at 0x20, held by a shared pointer at 0x28).
    f32 bottom = 0.0f;
    if (m_Time >= 180.0f && y < bottom - 5.0f && !g_MoveWork.collideSilhouette) {
        player->m_SetPosPrev = player->m_SetPos;
        player->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        player->m_SetPos = math::Vec3(0.0f, 0.0f, 0.0f);
        if (player->m_HitObj != nullptr) {
            // TODO: 0x71008fd8e8 places the collision object at the position.
        }
        if (player->m_GroundInfo != nullptr) {
            // TODO: the ground info's first byte is cleared.
        }
        player->m_SystemCtrl->setPosY = player->m_Position.get_y() + player->m_SystemCtrl->setPosOffsetY;
        m_Time = 0.0f;
    }
}

// 0x71008e2604
void PartyAbility::postCollision(Player* player) {
    if (!IsVivianHide(player)) {
        return;
    }
    u32 status = player->m_StatusFlags;
    col::Manager* col = fld::g_Manager->m_ColManager;
    math::Vec3 at(player->m_Position.get_x() + 0.0f,
                  player->m_Position.get_y() + player->m_Style->m_HitSize.get_y() * 0.5f,
                  player->m_Position.get_z() + 0.0f);
    std::string_view box = col->findHitShape("BB_Vivian", at, 0.0f);
    if (!box.empty()) {
        m_Anime.assign(box.data(), box.size());
        return;
    }
    if (m_Anime.empty() && m_Anime.compare("") == 0) {
        return;
    }
    // Out of the shadow's box: the player is held inside the box last found.
    math::Vec3 center = col->getBoundingShapePos(m_Anime);
    math::Vec3 half = col->getBoundingShapeSize(m_Anime);
    math::Vec3 pos = player->m_Position;
    f32 x = std::fmin(std::fmax(pos.get_x(), center.get_x() - half.get_x() + 0.0f),
                      center.get_x() + half.get_x());
    f32 y = pos.get_y();
    if (status & chr::STATUS_GROUND) {
        y = std::fmax(y, center.get_y() - half.get_y());
    }
    y = std::fmin(y, center.get_y() + half.get_y());
    f32 z = std::fmin(std::fmax(pos.get_z(), center.get_z() - half.get_z() + 0.0f),
                      center.get_z() + half.get_z());
    player->m_Position = math::Vec3(x, y, z);
}

// 0x71008e2a34
void PartyAbility::exit(Player* player) {
    player->m_SucceededPartyAbility = true;
    SetHitObjSize(player, "NormalMario");
    player->setHitSize(m_StartPos);
}

PartyAbility::PartyAbility(const char* name, s32 id) : State(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
