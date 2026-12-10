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

// FAKE: CheckCTree's area hits (0x7100217e40, not decompiled yet) store points with this
// SpecialFunctionsTemplate; until they are, an explicit instantiation emits its members.
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::Point>;


// FAKE: CheckCTree's area hits (not decompiled yet) are stored in these tuples; until they are, an
// explicit instantiation emits the members.
template class util::DynamicTuple::DynamicTupleCore<collision::hit::ResultAreaHit>;

// FAKE: the same for the mesh hits' tuples (every member of the instance has an out-of-line copy in main).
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

// ---- the hit records' results ------------------------------------------------------------------

// 0x7100221910
const std::string& HitInfo::getMeshName() const {
    const result::ResultMeshHit* mesh = GetResult<result::ResultMeshHit>();
    if (mesh != nullptr) {
        return mesh->node;
    }
    static const std::string s_Empty;
    return s_Empty;
}

// 0x71002219ac
s32 HitInfo::getType() const {
    const ResultAreaHit* area = GetResult<ResultAreaHit>();
    if (area != nullptr) {
        return area->m_Type;
    }
    return GetResult<result::ResultMeshHit>() != nullptr ? HIT_TYPE_MESH : HIT_TYPE_SHAPE;
}

// 0x7100221a24
const std::string& HitInfo::getName() const {
    const ResultAreaHit* area = GetResult<ResultAreaHit>();
    if (area != nullptr) {
        return area->m_Name;
    }
    if (m_Self != nullptr && m_Self->m_Group == 0x200) {
        return m_Self->m_Name;
    }
    if (m_Other != nullptr && m_Other->m_Owner != nullptr) {
        return m_Other->m_Owner->m_Name;
    }
    static const std::string s_Empty;
    return s_Empty;
}

// ---- the map checks ----------------------------------------------------------------------------

// The name of what `contact` hit: a part of the scene's mesh or a mesh of the model.
static const char* GetContactName(const CCollisionScene* scene, const walker::HitContactData& contact) {
    if (contact.m_Mesh == -1) {
        return scene->GetFacePartName(contact.m_Face);
    }
    if (contact.m_Mesh < -1) {
        return nullptr;
    }
    return scene->GetMesh(contact.m_Mesh)->GetName();
}

// Whether the "mesh" shape of `obj` is a SMesh that holds `data`.
static bool HoldsMeshData(object::ObjRoot* obj, const std::shared_ptr<mesh::MeshData>& data) {
    ShapeObj* shape = obj->FindShape("mesh");
    if (shape->m_ShapeKind != 0) {
        return false;
    }
    ShapeObj* meshShape = obj->FindShape("mesh");
    meshShape->MarkChanged();
    std::shared_ptr<mesh::MeshData> held = meshShape->GetShape<SMesh>().data.lock();
    return held == data;
}

// The object name of a model mesh (the std::string at CMeshWiiU + 0x1b0, not mapped in its header).
static const std::string& GetMeshObjectName(const CMeshWiiU* mesh) {
    return *reinterpret_cast<const std::string*>(reinterpret_cast<const u8*>(mesh) + 0x1b0);
}

// 0x710021f864
void CheckCTree::entryMeshHit(wld::chr::Chr* chr, object::ObjRoot* mesh, const char* name, HitPlace place,
                              u64 attribute, u32 word, const nn::util::Float3& pos, const nn::util::Float3& normal,
                              std::vector<result::ResultPair>& results) {
    ShapeObj* self = reinterpret_cast<object::ObjRoot*>(chr->m_HitShape)->FindShape(".");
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
    std::unique_ptr<util::DynamicTuple::DynamicTupleBase> tuple(
        new util::DynamicTuple::DynamicTupleCore<result::ResultMeshHit, result::ResultHitPlace>(hit, hitPlace));
    result::ResultPair pair;
    pair.m_Self = self;
    pair.m_Other = other;
    pair.m_Word10 = 0;
    pair.m_Word18 = 0;
    pair.m_Result = tuple->Clone();
    results.push_back(std::move(pair));
}

// 0x710021fb38
void CheckCTree::searchAndEntryMeshHit(wld::chr::Chr* chr, const HitContactList& contacts,
                                       std::function<HitPlace(const walker::HitContactData&)> place,
                                       std::vector<result::ResultPair>& results) const {
    std::vector<object::ObjRoot*>& objects = ::g_Wld->m_ShapeObjManager->m_Objects;
    for (const walker::HitContactData* it = contacts.begin(); it != contacts.end(); ++it) {
        const walker::HitContactData& contact = *it;
        HitPlace hitPlace = place(contact);
        // FAKE: stands in for the fourth lambda main numbers before the single-contact overload's $_4
        // (the lookups below take three); what it is in the original is unknown. See docs/FAKES.md.
        auto enter = [&](object::ObjRoot* obj, const char* name) {
            entryMeshHit(chr, obj, name, hitPlace, contact.m_Attribute, contact.m_Word08, contact.m_Pos,
                         contact.m_Normal, results);
        };
        std::vector<object::ObjRoot*>::iterator found;
        const char* name;
        if (contact.m_Mesh >= 0) {
            // A model mesh with an object name is entered for the object of that name.
            CMeshWiiU* mesh = m_MeshData->m_Scene->GetMesh(contact.m_Mesh);
            const char* objectName = GetMeshObjectName(mesh).c_str();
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
        } else {
            found = std::find_if(objects.begin(), objects.end(), [this](object::ObjRoot* obj) {
                return HoldsMeshData(obj, m_MeshData);
            });
        }
        if (found == objects.end()) {
            continue;
        }
        name = GetContactName(m_MeshData->m_Scene.get(), contact);
    entry:
        enter(*found, name);
    }
}

// 0x710021ff94
void CheckCTree::searchAndEntryMeshHit(wld::chr::Chr* chr, const walker::HitContactData& contact, HitPlace place,
                                       std::vector<result::ResultPair>& results) const {
    HitContactList contacts;
    contacts.m_Data = &contact;
    contacts.m_Count = 1;
    searchAndEntryMeshHit(chr, contacts, [place](const walker::HitContactData&) { return place; }, results);
}

// 0x710022000c
void CheckCTree::_checkWaterSurface(wld::chr::Chr* chr, bool react) const {
    wld::fld::player::Player* player = wld::chr::DynamicCast<wld::fld::player::Player>(chr);
    wld::chr::HitObj* hitObj = chr->m_HitObj;
    f32 height = hitObj->offsetY + (hitObj->size.get_y() + hitObj->size.get_y());
    math::Vec3 end(0.0f, height, 0.0f);
    if (player->m_Pera->m_Type == wld::chr::PERA_ROLL) {
        end.set_y(std::fmax(height, 4.2f));
    }
    if (player->m_Koopa2D || player->m_Pera->m_Type == wld::chr::PERA_BACKGROUND) {
        end.set_y(end.get_y() + std::fmax(player->m_SetPos.get_y() - player->m_Position.get_y(), 0.0f));
    }
    end = hitObj->pos + end;
    math::Vec3 start = hitObj->pos.get_y() < chr->m_SetPos.get_y() ? hitObj->pos : chr->m_SetPos;
    if (!chr->isCheckMapWaterSurface()) {
        chr->m_SurfaceFound = false;
        chr->m_OnSurface = false;
        return;
    }

    CFaceHitQuery query;
    query.m_Info.m_Mesh = -2;
    u64 exclude = chr->getCollisionMask() & ~0x0020000080000000ULL;
    HitSegmentMeshes(end, start, &query, nullptr, m_MeshData->m_Scene.get(), false, exclude,
                     0x0020000080000000ULL, nullptr, nullptr);
    if (query.m_Info.m_Mesh < -1) {
        chr->m_SurfaceFound = false;
        chr->m_OnSurface = false;
        return;
    }

    f32 depth = vgetq_lane_f32(query.m_Pos._v, 1) - hitObj->pos.get_y();
    math::Vec3 move(0.0f, 0.0f, 0.0f);
    if (query.m_Info.m_Mesh != -1) {
        const CCollisionScene* scene = m_MeshData->m_Scene.get();
        CMeshWiiU* mesh = scene->GetMesh(query.m_Info.m_Mesh);
        if (const math::Mtx43* motion = static_cast<const math::Mtx43*>(mesh->GetWork())) {
            move = scene->GetMesh(query.m_Info.m_Mesh)->m_Matrix.Transform(motion->get_axis_w());
        }
    }

    f32 threshold = (player->m_Koopa2D && player->getKoopa2DLevel() == 3) ? 8.0f : 0.0f;
    if (depth >= threshold) {
        chr->m_SurfaceFound = true;
        chr->m_OnSurface = false;
        chr->m_SurfaceHeight = depth;
        chr->m_SurfaceMaterial = static_cast<u8>(query.m_Info.m_PartWord);
        chr->m_SurfaceMove = move;
    } else if (chr->m_SurfaceFound) {
        chr->m_SurfaceFound = false;
        chr->m_OnSurface = true;
        chr->m_SurfaceHeight = depth;
        chr->m_SurfaceMaterial = static_cast<u8>(query.m_Info.m_PartWord);
        chr->m_SurfaceMove = move;
    } else {
        chr->m_SurfaceFound = false;
        chr->m_OnSurface = false;
    }
    if (react) {
        u32 mat = query.m_Info.m_PartWord;
        if (mat == 99 && player->m_Pera->m_Type != wld::chr::PERA_SHIP) {
            player->startWaterFall();
        }
        if ((query.m_Info.m_Attribute & (1ULL << 53)) != 0) {
            player->startAbyssFall();
        }
        if (mat == 24) {
            player->startLavaFall();
        }
    }
}

// 0x71002203c0
void CheckCTree::_checkMap(wld::chr::Chr* chr, std::vector<result::ResultPair>& results) const {
    if (chr == nullptr) {
        return;
    }
    wld::fld::player::Player* player = wld::chr::DynamicCast<wld::fld::player::Player>(chr);
    u64 exclude = chr->getCollisionMask();
    wld::chr::HitObj* hitObj = chr->m_HitObj;
    if (g_CollisionParam.m_DisablePlayerMapHit && player != nullptr) {
        hitObj->setPos(chr->m_Position);
        return;
    }
    if (!reinterpret_cast<object::ObjRoot*>(chr->m_HitShape)->m_Enabled ||
        !reinterpret_cast<object::ObjRoot*>(chr->m_HitShape)->m_Active) {
        hitObj->setPos(chr->m_Position);
        _checkWaterSurface(chr, false);
        return;
    }

    f32 dt = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    if (hitObj->extraExcludeTime > 0.0f) {
        hitObj->extraExcludeTime = fmaxf(hitObj->extraExcludeTime - dt, 0.0f);
    }

    hitObj->begin(chr->m_Position, m_MeshData->m_Scene.get(), 0, dt);
    hitObj->walk(m_MeshData->m_Tree.get(), m_MeshData->m_Scene.get(), exclude);
    hitObj->pos.set_y(math::TruncateToPow2(hitObj->pos.get_y(), -16));
    chr->m_Position.set_x(hitObj->pos.get_x());
    chr->m_Position.set_y(hitObj->pos.get_y());
    chr->m_Position.set_z(hitObj->pos.get_z());

    if (!hitObj->m_Rising && !hitObj->m_Airborne) {
        wld::chr::HitObj::Contact bestContact{};
        f32 targetY = chr->m_Position.get_y() + chr->m_HitOffsetPos.get_y();
        f32 bestDist = FLT_MAX;
        bool foundContact = false;
        s32 bestIdx = 0;
        for (s32 i = 0; i < hitObj->contactCount; i++) {
            const wld::chr::HitObj::Contact& contact = hitObj->contacts[i];
            if (contact.part == 0) {
                continue;
            }
            f32 dist = std::fabs(contact.pos.get_y() - targetY);
            if (dist < bestDist) {
                if (hitObj->floors.count < hitObj->floors.capacity) {
                    wld::chr::MapContact& mc = hitObj->floors.data[hitObj->floors.count++];
                    mc.info = contact.info;
                    mc.pos = contact.pos;
                    mc.normal = contact.normal;
                }
                foundContact = true;
                bestDist = dist;
                bestIdx = i;
            }
        }
        if (foundContact) {
            bestContact = hitObj->contacts[bestIdx];
            chr->m_HitFootFlag = bestContact.attribute;
            chr->m_HitFootMaterials[0] = static_cast<u8>(bestContact.faceWord);
            chr->m_HitFootMaterials[1] = static_cast<u8>(bestContact.faceWord);
        }
        const CCollisionScene* scene = m_MeshData->m_Scene.get();
        std::vector<object::ObjRoot*>& objects = ::g_Wld->m_ShapeObjManager->m_Objects;
        std::vector<object::ObjRoot*>::iterator found = std::find_if(
            objects.begin(), objects.end(),
            [this](object::ObjRoot* obj) { return HoldsMeshData(obj, m_MeshData); });
        if (found != objects.end()) {
            const char* contactName = nullptr;
            if (bestContact.info.m_Mesh == -1) {
                contactName = scene->GetFacePartName(bestContact.info.m_PartWord);
            } else if (bestContact.info.m_Mesh >= 0) {
                contactName = scene->GetMesh(bestContact.info.m_Mesh)->GetName();
            }
            nn::util::Float3 pos{bestContact.pos.get_x(), bestContact.pos.get_y(), bestContact.pos.get_z()};
            nn::util::Float3 normal{bestContact.normal.get_x(), bestContact.normal.get_y(),
                                    bestContact.normal.get_z()};
            entryMeshHit(chr, *found, contactName, HIT_PLACE_FLOOR, bestContact.attribute,
                         static_cast<u32>(bestContact.faceWord), pos, normal, results);
        }
    } else {
        if (hitObj->floors.count > 0) {
            f32 targetY = chr->m_Position.get_y() + chr->m_HitOffsetPos.get_y();
            f32 bestDist = FLT_MAX;
            s32 bestIdx = -1;
            for (u64 i = 0; i < hitObj->floors.count; i++) {
                const wld::chr::MapContact& floor = hitObj->floors.data[i];
                if (floor.info.m_Mesh < -1) {
                    continue;
                }
                f32 dist = std::fabs(floor.pos.get_y() - targetY);
                if (dist < bestDist) {
                    bestDist = dist;
                    bestIdx = static_cast<s32>(i);
                }
            }
            if (bestIdx >= 0) {
                HitContactList list;
                list.m_Data = reinterpret_cast<const walker::HitContactData*>(&hitObj->floors.data[bestIdx]);
                list.m_Count = 1;
                searchAndEntryMeshHit(
                    chr, list,
                    [player](const walker::HitContactData&) -> HitPlace {
                        if (player == nullptr) {
                            return static_cast<HitPlace>(0);
                        }
                        wld::fld::player::PlayerStateManager* stateMgr = player->getStateManager();
                        wld::base::State<wld::fld::player::Player>* current = stateMgr->m_Current;
                        if (player->m_Koopa2D) {
                            if (current == nullptr || current->m_Id != wld::fld::player::STATE_HIP_ATTACK) {
                                return static_cast<HitPlace>(0);
                            }
                            const auto* hipAttack = static_cast<const wld::fld::player::state::HipAttack*>(
                                stateMgr->m_States[wld::fld::player::STATE_HIP_ATTACK].get());
                            if (hipAttack->m_Step == 1 || hipAttack->m_Step == 2) {
                                return static_cast<HitPlace>(0x15);
                            }
                            if (hipAttack->m_Step != 3) {
                                return static_cast<HitPlace>(0);
                            }
                            if (hipAttack->m_Time <= 50) {
                                return static_cast<HitPlace>(0x15);
                            }
                            return static_cast<HitPlace>(0);
                        }
                        if (current == nullptr || current->m_Id != wld::fld::player::STATE_HIP_ATTACK) {
                            return static_cast<HitPlace>(0);
                        }
                        if ((player->m_StatusFlags & wld::chr::STATUS_FALL) != 0) {
                            return static_cast<HitPlace>(0x15);
                        }
                        return static_cast<HitPlace>(0);
                    },
                    results);
                searchAndEntryMeshHit(
                    chr, list, [](const walker::HitContactData&) -> HitPlace { return HIT_PLACE_FLOOR; }, results);
            }
        }

        HitContactList wallsList;
        wallsList.m_Data = reinterpret_cast<const walker::HitContactData*>(hitObj->walls.data);
        wallsList.m_Count = static_cast<s32>(hitObj->walls.count);
        searchAndEntryMeshHit(
            chr, wallsList, [](const walker::HitContactData&) -> HitPlace { return static_cast<HitPlace>(2); },
            results);
        searchAndEntryMeshHit(
            chr, wallsList, [](const walker::HitContactData&) -> HitPlace { return static_cast<HitPlace>(8); },
            results);

        chr->m_HitMapFlag = 0;
        for (u64 i = 0; i < hitObj->walls.count; i++) {
            chr->m_HitMapFlag |= hitObj->walls.data[i].info.m_Attribute;
        }

        HitContactList ceilingsList;
        ceilingsList.m_Data = reinterpret_cast<const walker::HitContactData*>(hitObj->ceilings.data);
        ceilingsList.m_Count = static_cast<s32>(hitObj->ceilings.count);
        searchAndEntryMeshHit(
            chr, ceilingsList,
            [chr](const walker::HitContactData&) -> HitPlace {
                return static_cast<HitPlace>(chr->m_HitObj->headBlocked ? 0x13 : 1);
            },
            results);
        searchAndEntryMeshHit(
            chr, ceilingsList, [](const walker::HitContactData&) -> HitPlace { return static_cast<HitPlace>(9); },
            results);
    }

    _checkWaterSurface(chr, true);

    auto updateTimer = [](bool cond, s32& timer) {
        if (cond) {
            timer = 150;
        } else if (timer > 0) {
            timer--;
        }
    };
    updateTimer(hitObj->stuckInWalls, g_CollisionParam.m_StuckInWallsTimer);
    updateTimer(hitObj->stuckWater, g_CollisionParam.m_StuckWaterTimer);
    updateTimer(hitObj->stuckKind15, g_CollisionParam.m_StuckKind15Timer);
    updateTimer(hitObj->wallWater, g_CollisionParam.m_WallWaterTimer);
    updateTimer(hitObj->wallKind15, g_CollisionParam.m_WallKind15Timer);
}

}  // namespace hit
}  // namespace collision
