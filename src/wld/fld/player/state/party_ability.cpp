// The partner's ability (wld::fld::player::state::PartyAbility).

#include <cmath>
#include <cstring>
#include <string>

#include "collision/hit/check_c_tree.h"
#include "collision/hit/shape_obj.h"
#include "collision/mesh/mesh_data.h"
#include "collision/object/obj_root.h"
#include "global/c_collision_scene.h"
#include "script/game.h"
#include "sys/time/manager.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/chr_views.h"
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

// The partner type whose move keeps the player's speed (party::Party::m_PartyMemberType).
static const s32 PARTY_TYPE_KEEP_SPEED = 4;
// The hit part group of the partner that hides the player (Vivian).
static const u32 PART_GROUP_VIVIAN_HIDE = 4;

/** The entry `name` of the style table (wld::fld::player::s_playerData); it must exist. */
static const PlayerStyle* FindStyle(const char* name) {
    const PlayerStyle* data = static_cast<const PlayerStyle*>(
        g_Wld->m_PlayerData.getAs<res::ResElf>()->getSymbol("wld::fld::player::s_playerData"));
    while (std::strcmp(data->m_Name, name) != 0) {
        data++;
    }
    return data;
}

/** The collision object takes the hit size of the style `name`. */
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

/** The part a search that finds none returns: m_Active is false. */
static collision::hit::ShapeObj MakeEmptyPart() {
    collision::hit::ShapeObj empty;
    empty.m_Active = false;
    return empty;
}

/**
 * Whether the partner hides the player now (the part "." of the hit shape is Vivian's, or the
 * event says so).
 */
static bool IsVivianHide(Player* player) {
    collision::hit::ShapeObj* part = player->m_HitShape->m_Shapes.GetShape(".");
    if (part == nullptr) {
        static collision::hit::ShapeObj s_Empty = MakeEmptyPart();
        part = &s_Empty;
    }
    return part->m_Group == PART_GROUP_VIVIAN_HIDE || (player->m_Flags->action & ACTION_VIVIAN_HIDE) != 0;
}

PartyAbility::~PartyAbility() {}

/** A partner's ability has started: Mario stands still, except for the partner who lets him run on. */
void PartyAbility::enter(Player* player) {
    player->m_StatusFlags = (player->m_StatusFlags & ~(chr::STATUS_AIR_MASK | chr::STATUS_AIRBORNE)) |
        chr::STATUS_GROUND;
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

/** Hidden by Vivian, Mario is flat; three seconds far below the map put him back to its origin. */
void PartyAbility::update(Player* player) {
    if (!IsVivianHide(player)) {
        return;
    }
    SetHitObjSize(player, "VivianHideMario");
    player->setHitSize(math::Vec3(player->m_HitWidth, 0.1f, player->m_HitDepth));
    // Three seconds far below the map put the player back.
    f32 time = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate + m_Time;
    m_Time = time;
    f32 y = player->m_Position.get_y();
    // The lowest height of the map: the bottom of the collision scene's mesh.
    f32 bottom = std::shared_ptr<collision::hit::CheckCTree>(g_CollisionScene->m_Scene->m_Tree)
                       ->m_MeshData->m_Scene->m_Mesh.m_Min.get_y();
    if (time >= 180.0f && y < bottom - 5.0f && !g_MoveWork.fallProof) {
        player->m_SetPosPrev = player->m_SetPos;
        player->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        player->m_SetPos = math::Vec3(0.0f, 0.0f, 0.0f);
        if (player->m_HitObj != nullptr) {
            player->m_HitObj->setPos(player->m_Position);
        }
        if (player->m_GroundInfo != nullptr) {
            player->m_GroundInfo->isResolved = false;
        }
        player->m_SystemCtrl->setPosY = player->m_Position.get_y() + player->m_SystemCtrl->floorOffset.get_y();
        m_Time = 0.0f;
    }
}

/** Hidden by Vivian, Mario stays inside the last "BB_Vivian" box he was in. */
void PartyAbility::postCollision(Player* player) {
    if (!IsVivianHide(player)) {
        return;
    }
    u32 status = player->m_StatusFlags;
    f32 offset = player->m_Style->m_HitSize.get_y() * 0.5f;
    std::string_view box =
        fld::g_Manager->m_ColManager->findHitShape("BB_Vivian", math::Vec3(0.0f, offset, 0.0f) + player->m_Position, 0.0f);
    std::string& last = m_Anime;
    if (!box.empty()) {
        last.assign(box.data(), box.size());
        return;
    }
    if (last == "") {
        return;
    }
    // Out of the shadow's box: the player is held inside the box last found.
    std::string_view anime(last.data(), last.size());
    math::Vec3 center = fld::g_Manager->m_ColManager->getBoundingShapePos(std::string(anime.data(), anime.size()));
    math::Vec3 half = fld::g_Manager->m_ColManager->getBoundingShapeSize(std::string(anime.data(), anime.size()));
    math::Vec3 pos = player->m_Position;
    f32 y = pos.get_y();
    f32 z = pos.get_z();
    bool ground = (status & chr::STATUS_GROUND) != 0;
    f32 cx = center.get_x();
    f32 hx = half.get_x();
    f32 minX = cx - hx;
    f32 x = minX > pos.get_x() ? minX + 0.0f : pos.get_x();
    f32 maxX = cx + hx;
    x = x + 0.0f > maxX ? maxX : x;
    if (ground && y < center.get_y() - half.get_y()) {
        y = center.get_y() - half.get_y();
    }
    f32 maxY = center.get_y() + half.get_y();
    y = y > maxY ? maxY : y;
    f32 minZ = center.get_z() - half.get_z();
    z = z < minZ ? minZ + 0.0f : z;
    z = z + 0.0f > center.get_z() + half.get_z() ? center.get_z() + half.get_z() : z;
    player->m_Position = math::Vec3(x, y, z);
}

/** The ability is over: Mario has his plain size. */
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
