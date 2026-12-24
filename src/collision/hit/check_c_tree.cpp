// The collision checks of characters against the map's octree (collision::hit::CheckCTree) and the
// results of the hit records.

#include "collision/hit/check_c_tree.h"

#include <algorithm>
#include <cmath>
#include <cfloat>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "collision/dbg/debug_flag.h"
#include "collision/dynamic_tuple.h"
#include "collision/hit/hit_info.h"
#include "collision/hit/shape_obj.h"
#include "collision/hit/shape_obj_manager.h"
#include "collision/object/obj_root.h"
#include "global/c_collision_scene.h"
#include "math/angle.h"
#include "sys/time/manager.h"
#include "wld/chr/chr.h"
#include "wld/fld/player/hammer.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/manager.h"
#include "collision/hit/result_area_hit.h"
#include "collision/shape/shape.h"
#include "collision/special_functions.h"

// Kept (possibly original): an explicit instantiation emits the members of the SpecialFunctionsTemplate that
// CheckCTree's area hits store points with.
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::Point>;

// Kept (possibly original): the same for the mesh hits' tuples: the original has a copy of every member.
template class util::DynamicTuple::DynamicTupleCore<collision::result::ResultMeshHit, collision::result::ResultHitPlace>;
template void* util::DynamicTuple::DynamicTupleCore<collision::result::ResultMeshHit,
                                                    collision::result::ResultHitPlace>::Find<0>(const std::type_info&);
template void* util::DynamicTuple::DynamicTupleCore<collision::result::ResultMeshHit,
                                                    collision::result::ResultHitPlace>::Find<1>(const std::type_info&);
template const void* util::DynamicTuple::DynamicTupleCore<
    collision::result::ResultMeshHit, collision::result::ResultHitPlace>::Find<0>(const std::type_info&) const;
template const void* util::DynamicTuple::DynamicTupleCore<
    collision::result::ResultMeshHit, collision::result::ResultHitPlace>::Find<1>(const std::type_info&) const;

namespace collision {

namespace hit {

/** The name of the mesh part hit, or "". */
const std::string& HitInfo::getMeshName() const {
    const result::ResultMeshHit* mesh = GetResult<result::ResultMeshHit>();
    const std::string* name = &mesh->node;
    if (mesh == nullptr) {
        static const std::string s_Empty;
        name = &s_Empty;
    }
    return *name;
}

/** The area hit in the contact's result, or null when it holds another kind of result or none. */
template <>
const ResultAreaHit* HitContact::GetResult<ResultAreaHit>() const {
    if (m_Result == nullptr) {
        return nullptr;
    }
    return static_cast<const ResultAreaHit*>(m_Result->Get(typeid(ResultAreaHit)));
}

/** The kind of thing touched (HIT_TYPE_*): an area's own type, a mesh, or a shape when there is no result. */
s32 HitInfo::getType() const {
    const ResultAreaHit* area = GetResult<ResultAreaHit>();
    if (area != nullptr) {
        return area->m_Type;
    }
    return GetResult<result::ResultMeshHit>() != nullptr ? HIT_TYPE_MESH : HIT_TYPE_SHAPE;
}

/**
 * The name of the area, of the own shape when it is an area (SHAPE_GROUP_AREA), or of the other shape's object; ""
 * when there is none.
 */
const std::string& HitContact::getName() const {
    const ResultAreaHit* area = GetResult<ResultAreaHit>();
    if (area != nullptr) {
        return area->m_Name;
    }
    if (m_Self != nullptr && m_Self->m_Group == SHAPE_GROUP_AREA) {
        return m_Self->m_Name;
    }
    if (m_Other != nullptr && m_Other->m_Owner != nullptr) {
        return m_Other->m_Owner->m_Name;
    }
    static const std::string s_Empty;
    return s_Empty;
}

/** The name of what `contact` hit: a part of the scene's mesh or a mesh of the model; null for neither. */
static inline const char* GetContactName(const CCollisionScene* scene, const walker::HitContactData& contact) {
    if (static_cast<u16>(contact.m_Mesh) == 0xffff) {
        return scene->GetFacePartName(contact.m_Face);
    }
    if (contact.m_Mesh < 0) {
        return nullptr;
    }
    return scene->GetMesh(contact.m_Mesh)->GetName();
}

/** Whether the "mesh" shape of `obj` is a SMesh that holds `data`. */
static bool HoldsMeshData(object::ObjRoot* obj, const std::shared_ptr<mesh::MeshData>& data) {
    ShapeObj* shape = obj->FindShape("mesh");
    if (shape->m_ShapeKind != SHAPE_KIND_SMESH) {
        return false;
    }
    ShapeObj* meshShape = obj->FindShape("mesh");
    meshShape->MarkChanged();
    std::shared_ptr<mesh::MeshData> held = meshShape->GetShape<SMesh>().data.lock();
    return held == data;
}

/** Tests against the mesh `meshData`. */
CheckCTree::CheckCTree(const std::shared_ptr<mesh::MeshData>& meshData) : m_MeshData(meshData) {}

/**
 * Adds a ResultPair of `chr`'s shape "." and `mesh`'s shape "mesh" with a ResultMeshHit named `name` and
 * the place `place` to `results`.
 */
void CheckCTree::entryMeshHit(wld::chr::Chr* chr, object::ObjRoot* mesh, const char* name, HitPlace place,
                              u64 attribute, u32 word, const nn::util::Float3& pos, const nn::util::Float3& normal,
                              std::vector<result::ResultPair>& results) {
    ShapeObj* self = chr->m_HitShape->FindShape(".");
    ShapeObj* other = mesh->FindShape("mesh");
    result::ResultMeshHit hit;
    hit.pos._v = vsetq_lane_f32(0.0f, vld1q_f32(&pos.x), 3);
    hit.normal._v = vsetq_lane_f32(0.0f, vld1q_f32(&normal.x), 3);
    hit.face = 0;
    hit.flags = attribute;
    hit.attribute = word;
    hit.node.assign(name);
    result::ResultHitPlace hitPlace;
    hitPlace.m_Place = place;
    result::ResultPair pair;
    pair.m_Self = self;
    pair.m_Other = other;
    pair.m_Result.reset(
        new util::DynamicTuple::DynamicTupleCore<result::ResultMeshHit, result::ResultHitPlace>(hit, hitPlace));
    results.push_back(pair);
}

/** Enters the mesh hit of every contact, with the place `place` gives it. */
void CheckCTree::searchAndEntryMeshHit(wld::chr::Chr* chr, const HitContactList& contacts,
                                       std::function<HitPlace(const walker::HitContactData&)> place,
                                       std::vector<result::ResultPair>& results) const {
    std::vector<object::ObjRoot*>& objects = ::g_Wld->m_ShapeObjManager->m_Objects;
    for (const walker::HitContactData* it = contacts.begin(); it != contacts.end(); ++it) {
        const walker::HitContactData& contact = *it;
        HitPlace hitPlace = place(contact);
        // FAKE: a lambda where a call would do: the numbers in the names of this file's lambdas show that the game
        // has one more here. Unknown: what it was.
        auto enter = [&](object::ObjRoot* obj, const char* name) {
            entryMeshHit(chr, obj, name, hitPlace, contact.m_Attribute, contact.m_PartWord, contact.m_Pos,
                         contact.m_Normal, results);
        };
        std::vector<object::ObjRoot*>::iterator found;
        const char* name;
        if (contact.m_Mesh >= 0) {
            // A model mesh with an object name is entered for the object of that name.
            CMeshWiiU* mesh = m_MeshData->m_Scene->GetMesh(contact.m_Mesh);
            const char* objectName = mesh->m_ObjectName.c_str();
            const char* meshName = mesh->GetName();
            if (*objectName != '\0') {
                found = std::find_if(objects.begin(), objects.end(), [objectName](object::ObjRoot* obj) {
                    std::string_view name(objectName);
                    return obj->m_Name.size() == name.size() && std::string_view(obj->m_Name) == name;
                });
                if (found == objects.end()) {
                    continue;
                }
                name = meshName;
                goto entry;
            }
            // One without, for the object that holds this mesh data.
            found = std::find_if(objects.begin(), objects.end(), [this](object::ObjRoot* obj) {
                return HoldsMeshData(obj, m_MeshData);
            });
            if (found == objects.end()) {
                continue;
            }
        } else {
            found = std::find_if(objects.begin(), objects.end(), [this](object::ObjRoot* obj) {
                return HoldsMeshData(obj, m_MeshData);
            });
            if (found == objects.end()) {
                continue;
            }
        }
        name = GetContactName(m_MeshData->m_Scene.get(), contact);
    entry:
        enter(*found, name);
    }
}

/** Enters the mesh hit of the one contact, with the place `place`. */
void CheckCTree::searchAndEntryMeshHit(wld::chr::Chr* chr, const walker::HitContactData& contact, HitPlace place,
                                       std::vector<result::ResultPair>& results) const {
    HitContactList contacts;
    contacts.m_Data = &contact;
    contacts.m_Count = 1;
    searchAndEntryMeshHit(chr, contacts, [place](const walker::HitContactData&) { return place; }, results);
}

/**
 * Looks for a water surface between Mario's feet and his head (higher for the giant Bowser and for some paper
 * states) and fills his surface fields: whether he is in it or on it, how deep, its material and its motion. With
 * `react` he falls into deep water, an abyss or lava.
 */
void CheckCTree::_checkWaterSurface(wld::chr::Chr* chr, bool react) const {
    wld::fld::player::Player* player = wld::chr::DynamicCast<wld::fld::player::Player>(chr);
    wld::chr::HitObj* hitObj = chr->m_HitObj;
    s32 pera = player->m_Pera->m_Type;
    f32 height = (hitObj->size.get_y() + hitObj->size.get_y()) + hitObj->offsetY;
    math::Vec3 move(0.0f, 0.0f, 0.0f);
    math::Vec3 offset(0.0f, height, 0.0f);
    if (pera == wld::chr::PERA_ROLL) {
        offset.set_y(std::fmax(height, 4.2f));
    }
    if (player->m_Koopa2D || pera == wld::chr::PERA_BACKGROUND) {
        f32 extra = std::fmax(player->m_SetPos.get_y() - player->m_Position.get_y(), 0.0f);
        offset.set_y(offset.get_y() + extra);
    }
    math::Vec3 pos = hitObj->pos;
    math::Vec3 end = pos + offset;
    math::Vec3 start = pos.get_y() < chr->m_SetPos.get_y() ? hitObj->pos : chr->m_SetPos;
    SegmentHit hit;
    if (chr->isCheckMapWaterSurface()) {
        const u64 surfaces = COL_FLAG_ABYSS | COL_FLAG_IGNORE_WATERSURFACE;
        u64 exclude = chr->getCollisionMask() & ~surfaces;
        HitSegmentMeshes(&end, &start, reinterpret_cast<CFaceHitQuery*>(&hit), m_MeshData->m_Tree.get(),
                         m_MeshData->m_Scene.get(), false, exclude, surfaces, nullptr, nullptr);
        u16 meshIndex = hit.m_Mesh;
        if (static_cast<s16>(meshIndex) >= -1) {
            f32 surfaceY = hit.m_Pos.get_y();
            f32 hitY = hitObj->pos.get_y();
            if (meshIndex != 0xffff) {
                CMeshWiiU* mesh = m_MeshData->m_Scene->GetMesh(meshIndex);
                if (const math::Mtx43* motion = static_cast<const math::Mtx43*>(mesh->GetWork())) {
                    // FAKE: always true (a mesh index is far below 0x7fff); decides which of the two GetMesh
                    // calls widens the index.
                    __builtin_assume(static_cast<s16>(meshIndex) < 0x7fff);
                    math::Mtx43 mtx = m_MeshData->m_Scene->GetMesh(meshIndex)->m_Matrix;
                    move = mtx.Transform(motion->get_axis_w());
                }
            }
            f32 depth = surfaceY - hitY;

            f32 threshold = 0.0f;
            if (player->m_Koopa2D) {
                threshold = player->getKoopa2DLevel() == 3 ? 8.0f : 0.0f;
            }
            if (!(threshold <= depth)) {
                bool found = chr->m_SurfaceFound;
                chr->m_SurfaceFound = false;
                if (!found) {
                    chr->m_OnSurface = false;
                    goto react_to_surface;
                }
                chr->m_OnSurface = true;
            } else {
                chr->m_SurfaceFound = true;
                chr->m_OnSurface = false;
            }
            chr->m_SurfaceHeight = depth;
            chr->m_SurfaceMaterial = static_cast<u8>(hit.m_PartWord);
            chr->m_SurfaceMove = move;
        react_to_surface:
            if (react) {
                u32 material = hit.m_PartWord;
                if (material == MATERIAL_WATERDEEP && player->m_Pera->m_Type != wld::chr::PERA_SHIP) {
                    player->startWaterFall();
                }
                if ((hit.m_Attribute & COL_FLAG_ABYSS) != 0) {
                    player->startAbyssFall();
                }
                if (material == MATERIAL_LAVA) {
                    player->startLavaFall();
                }
            }
            return;
        }
    }
    chr->m_SurfaceFound = false;
    chr->m_OnSurface = false;
}

/** Enters the face of `contact` in `floors` unless the buffer is full. */
static inline void AddFloor(wld::chr::ContactList<wld::chr::MapContact>& floors,
                            const wld::chr::HitObj::Contact& contact) {
    s32 capacity = floors.capacity;
    if (floors.count == static_cast<u64>(static_cast<s64>(capacity))) {
        return;
    }
    const CFaceHitQuery::FaceInfo& info = contact.info;
    s32 index = static_cast<s32>(floors.count++);
    CFaceHitQuery::FaceInfo& to = floors.data[index].info;
    wld::chr::MapContact& mc = floors.data[index];
    to = info;
    mc.pos = contact.pos;
    mc.normal = contact.normal;
}

/** Puts the walker at `p` and forgets what it touched, as HitObj::setPos does. */
// FAKE: a copy of wld::chr::HitObj::setPos, so that it is inlined here although setPos is noinline.
static inline void ResetHitObj(wld::chr::HitObj* hitObj, math::Vec3 p) {
    hitObj->pos = p;
    hitObj->nextPos = p;
    hitObj->startPos = p;
    hitObj->pos = p;
    hitObj->updateProbes();
    hitObj->isResolved = false;
    hitObj->clearPushes();
    hitObj->pushCount = 0;
    hitObj->prevPos = hitObj->pos;
    for (s32 i = 0; i < hitObj->contactCount; i++) {
        hitObj->contacts[i].reset();
    }
    hitObj->groundContact.reset();
}

/**
 * Moves `chr` (Mario, or a partner in a debug mode) from where its walker stands to its new position against the map,
 * and enters what it stands on, runs into and bumps its head on in `results`. For Mario the debug flag
 * m_NoPlayerMapHit, and for both a switched-off shape, only put the walker at the position.
 */
void CheckCTree::_checkMap(wld::chr::Chr* chr, std::vector<result::ResultPair>& results) const {
    wld::fld::player::Player* player = wld::chr::DynamicCast<wld::fld::player::Player>(chr);
    u64 exclude = chr->getCollisionMask();
    wld::chr::HitObj* hitObj = chr->m_HitObj;
    if (dbg::g_DebugFlag.m_NoPlayerMapHit && player != nullptr) {
        ResetHitObj(hitObj, chr->m_Position);
        return;
    }
    if (!chr->m_HitShape->m_Enabled ||
        !chr->m_HitShape->m_Active) {
        ResetHitObj(hitObj, chr->m_Position);
        _checkWaterSurface(chr, false);
        return;
    }

    if (hitObj->extraExcludeTime > 0.0f) {
        hitObj->extraExcludeTime = std::max(
            hitObj->extraExcludeTime - sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate, 0.0f);
    }

    math::Vec3 move(nn::util::neon::VectorMaskW((chr->m_Position - hitObj->pos)._v));
    f32 rate = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    hitObj->begin(hitObj->pos + move, m_MeshData->m_Scene.get(), 0, rate);
    dbg::g_DebugFlag.m_NearFaceLimit = dbg::g_DebugFlag.m_NearFaceLimitBase;
    hitObj->walk(m_MeshData->m_Tree.get(), m_MeshData->m_Scene.get(), exclude);
    hitObj->pos.set_y(math::TruncateToPow2(hitObj->pos.get_y(), -16));
    hitObj = chr->m_HitObj;
    chr->m_Position.set_x(hitObj->pos.get_x());
    chr->m_Position.set_y(hitObj->pos.get_y());
    chr->m_Position.set_z(hitObj->pos.get_z());

    bool airborne = hitObj->m_Airborne;
    bool rising = hitObj->m_Rising;
    // FAKE: the probability keeps `results` on the stack from here to the floors' search.
    if (__builtin_expect_with_probability(!airborne && !rising, 1, 0.6)) {
        wld::chr::HitObj::Contact bestContact;
        CFaceHitQuery::FaceInfo& bestInfo = bestContact.info;
        f32 targetY = (chr->m_Position + chr->m_HitOffsetPos).get_y();
        bool foundContact = false;
        u32 i = 0;
        s32 bestIdx = 0;
        f32 bestDist = FLT_MAX;
        f32 dist;
        // The nearest contact in height.
        // FAKE: a loop written with gotos, its test at the bottom.
        goto test;
    body:
        if (!hitObj->contacts[static_cast<s32>(i)].hit) {
            i++;
            goto test;
        }
        dist = std::fabs(hitObj->contacts[static_cast<s32>(i)].pos.get_y() - targetY);
        if (!(dist < bestDist)) {
            i++;
            goto test;
        }
        AddFloor(hitObj->floors, hitObj->contacts[static_cast<s32>(i)]);
        foundContact = true;
        bestDist = dist;
        bestIdx = static_cast<s32>(i);
        i++;
    test:
        if (i < static_cast<u32>(hitObj->contactCount)) {
            goto body;
        }
        if (foundContact) {
            bestContact = hitObj->contacts[bestIdx];
            chr->m_HitFootFlag = bestInfo.m_Attribute;
            chr->m_HitFootMaterials[1] = static_cast<u8>(bestInfo.m_PartAndFace);
            chr->m_HitFootMaterials[0] = static_cast<u8>(bestInfo.m_PartAndFace);
        }
        std::vector<object::ObjRoot*>& objects = ::g_Wld->m_ShapeObjManager->m_Objects;
        std::vector<object::ObjRoot*>::iterator found = std::find_if(
            objects.begin(), objects.end(),
            [this](object::ObjRoot* obj) { return HoldsMeshData(obj, m_MeshData); });
        if (found != objects.end()) {
            const char* name = GetContactName(m_MeshData->m_Scene.get(),
                                              reinterpret_cast<const walker::HitContactData&>(bestContact.info));
            entryMeshHit(chr, *found, name, HIT_PLACE_ONGROUND, bestContact.attribute,
                         static_cast<u32>(bestContact.faceWord),
                         reinterpret_cast<const nn::util::Float3&>(bestContact.pos),
                         reinterpret_cast<const nn::util::Float3&>(bestContact.normal), results);
        }
    }

    {
        math::Vec3 chrPos = chr->m_Position;
        const walker::HitContactData* floors =
            reinterpret_cast<const walker::HitContactData*>(chr->m_HitObj->floors.begin());
        s32 count = static_cast<s32>(chr->m_HitObj->floors.count);
        // FAKE: always true; keeps the load of the position above this branch.
        __builtin_assume(exclude != ~0ull);
        if (count > 0) {
            f32 targetY = chrPos.get_y() + chr->m_HitOffsetPos.get_y();
            f32 bestDist = FLT_MAX;
            s32 bestIdx = -1;
            for (s32 i = 0; i < count; i++) {
                if (floors[i].m_Mesh < -1) {
                    continue;
                }
                f32 dist = std::fabs(floors[i].m_Pos.y - targetY);
                if (dist < bestDist) {
                    bestDist = dist;
                    bestIdx = i;
                }
            }
            if (bestIdx != -1) {
                HitContactList list;
                list.m_Data = &floors[bestIdx];
                list.m_Count = 1;
                searchAndEntryMeshHit(
                    chr, list,
                    [player](const walker::HitContactData&) -> HitPlace {
                        if (player == nullptr) {
                            return HIT_PLACE_FOOT;
                        }
                        bool koopa = player->m_Koopa2D;
                        wld::fld::player::PlayerStateManager* stateMgr = player->getStateManager();
                        wld::base::State<wld::fld::player::Player>* current = stateMgr->m_Current;
                        if (koopa) {
                            if (current == nullptr || current->m_Id != wld::fld::player::STATE_HIP_ATTACK) {
                                return HIT_PLACE_FOOT;
                            }
                            const auto* hipAttack = static_cast<const wld::fld::player::state::HipAttack*>(
                                stateMgr->m_States[wld::fld::player::STATE_HIP_ATTACK].get());
                            if (hipAttack->m_Step != wld::fld::player::state::HIP_ATTACK_STEP_FALL &&
                                hipAttack->m_Step != wld::fld::player::state::HIP_ATTACK_STEP_LAND &&
                                (hipAttack->m_Step != wld::fld::player::state::HIP_ATTACK_STEP_WAIT ||
                                 hipAttack->m_Time > 50)) {
                                return HIT_PLACE_FOOT;
                            }
                        } else {
                            if (current == nullptr || current->m_Id != wld::fld::player::STATE_HIP_ATTACK) {
                                return HIT_PLACE_FOOT;
                            }
                            if ((player->m_StatusFlags & wld::chr::STATUS_FALL) == 0) {
                                return HIT_PLACE_FOOT;
                            }
                        }
                        return HIT_PLACE_HIPATTACK;
                    },
                    results);
                searchAndEntryMeshHit(
                    chr, list, [](const walker::HitContactData&) -> HitPlace { return HIT_PLACE_ONGROUND; }, results);
            }
        }
    }

    HitContactList wallsList;
    wallsList.m_Data = reinterpret_cast<const walker::HitContactData*>(chr->m_HitObj->walls.begin());
    wallsList.m_Count = static_cast<s32>(chr->m_HitObj->walls.count);
    searchAndEntryMeshHit(
        chr, wallsList, [](const walker::HitContactData&) -> HitPlace { return HIT_PLACE_FRONT; }, results);
    searchAndEntryMeshHit(
        chr, wallsList, [](const walker::HitContactData&) -> HitPlace { return HIT_PLACE_ONWALL; }, results);

    chr->m_HitMapFlag = 0;
    if (wallsList.m_Count != 0) {
        const walker::HitContactData* wall = wallsList.begin();
        const walker::HitContactData* end = wallsList.end();
        do {
            chr->m_HitMapFlag |= wall->m_Attribute;
        } while (++wall != end);
    }

    HitContactList& ceilingsList = wallsList;
    ceilingsList.m_Data = reinterpret_cast<const walker::HitContactData*>(chr->m_HitObj->ceilings.begin());
    ceilingsList.m_Count = static_cast<s32>(chr->m_HitObj->ceilings.count);
    searchAndEntryMeshHit(
        chr, ceilingsList,
        [chr](const walker::HitContactData&) -> HitPlace {
            return chr->m_HitObj->headBlocked ? HIT_PLACE_PRESSED : HIT_PLACE_HEAD;
        },
        results);
    searchAndEntryMeshHit(
        chr, ceilingsList, [](const walker::HitContactData&) -> HitPlace { return HIT_PLACE_ONCEIL; },
        results);

    _checkWaterSurface(chr, true);

    auto updateTimer = [](bool cond, s32& timer) {
        if (cond) {
            timer = 150;
        } else if (timer > 0) {
            timer--;
        }
    };
    wld::chr::HitObj* obj = chr->m_HitObj;
    updateTimer(obj->stuckInWalls, dbg::g_DebugFlag.m_StuckInWallsTimer);
    updateTimer(obj->stuckWater, dbg::g_DebugFlag.m_StuckWaterTimer);
    updateTimer(obj->stuckKind15, dbg::g_DebugFlag.m_StuckKind15Timer);
    updateTimer(obj->wallWater, dbg::g_DebugFlag.m_WallWaterTimer);
    updateTimer(obj->wallKind15, dbg::g_DebugFlag.m_WallKind15Timer);
}

}  // namespace hit
}  // namespace collision
