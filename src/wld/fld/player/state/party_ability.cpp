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

// The part a search that finds none returns: m_Active is false.
static collision::hit::ShapeObj MakeEmptyPart() {
    collision::hit::ShapeObj empty;
    empty.m_Active = false;
    return empty;
}

// Whether the partner hides the player now (the part "." of the hit shape is Vivian's, or the
// event says so). FIXME: the part is looked up by 0x71008cbe5c in the part list, which falls back
// to an empty static part.
static bool IsVivianHide(Player* player) {
    // FIXME: the hit shape is a collision::object::ObjRoot whose members are not merged into
    // chr::HitShape yet.
    collision::hit::ShapeObj* part =
        reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape)->m_Shapes.GetShape(".");
    if (part == nullptr) {
        static collision::hit::ShapeObj s_Empty = MakeEmptyPart();
        part = &s_Empty;
    }
    return part->m_Group == PART_GROUP_VIVIAN_HIDE || (player->m_Flags->action & ACTION_NO_ACT) != 0;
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
    f32 time = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate + m_Time;
    m_Time = time;
    f32 y = player->m_Position.get_y();
    // The lowest height of the map: the bottom of the collision scene's mesh.
    f32 bottom = std::shared_ptr<collision::hit::CheckCTree>(g_CollisionScene->m_Scene->m_Tree)
                       ->m_MeshData->m_Scene->m_Mesh.m_Min.get_y();
    if (time >= 180.0f && y < bottom - 5.0f && !g_MoveWork.collideSilhouette) {
        player->m_SetPosPrev = player->m_SetPos;
        player->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        player->m_SetPos = math::Vec3(0.0f, 0.0f, 0.0f);
        if (player->m_HitObj != nullptr) {
            player->m_HitObj->setPos(player->m_Position);
        }
        if (player->m_GroundInfo != nullptr) {
            player->m_GroundInfo->isResolved = false;
        }
        player->m_SystemCtrl->setPosY = player->m_Position.get_y() + player->m_SystemCtrl->setPosOffsetY;
        m_Time = 0.0f;
    }
}

// The shape named `name` that holds `at`; the name's string is the helper's own temporary.
static inline std::string_view FindBox(const char* name, const math::Vec3& at) {
    return fld::g_Manager->m_ColManager->findHitShape(name, at, 0.0f);
}

// 0x71008e2604
void PartyAbility::postCollision(Player* player) {
    if (!IsVivianHide(player)) {
        return;
    }
    u32 status = player->m_StatusFlags;
    std::string_view box;
    {
        math::Vec3 at = math::Vec3(0.0f, player->m_Style->m_HitSize.get_y() * 0.5f, 0.0f) + player->m_Position;


        box = FindBox("BB_Vivian", at);

    }
    if (!box.empty()) {
        m_Anime.assign(box.data(), box.size());
        return;
    }
    if (m_Anime == "") {
        return;
    }
    // Out of the shadow's box: the player is held inside the box last found.
    std::string_view anime(m_Anime.data(), m_Anime.size());
    math::Vec3 center = fld::g_Manager->m_ColManager->getBoundingShapePos(std::string(anime.data(), anime.size()));
    math::Vec3 half = fld::g_Manager->m_ColManager->getBoundingShapeSize(std::string(anime.data(), anime.size()));
    math::Vec3 pos = player->m_Position;
    math::Vec3 minimum = center - half;
    math::Vec3 maximum = center + half;
    f32 x = minimum.get_x() > pos.get_x() ? minimum.get_x() + 0.0f : pos.get_x();
    x = x + 0.0f > maximum.get_x() ? maximum.get_x() : x;
    f32 y = pos.get_y();
    if (status & chr::STATUS_GROUND) {
        y = y >= minimum.get_y() ? y : minimum.get_y();
    }
    y = y > maximum.get_y() ? maximum.get_y() : y;
    f32 z = pos.get_z() < minimum.get_z() ? minimum.get_z() + 0.0f : pos.get_z();
    z = z + 0.0f > maximum.get_z() ? maximum.get_z() : z;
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
