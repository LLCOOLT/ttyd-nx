// collision::hit::CollisionStep: one frame of the collision between the collision objects
// (0x71008d7c0c-0x71008db2b4), and the filing of a shape in the map's cell grid.

#include "collision/hit/collision_step.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <list>
#include <memory>
#include <utility>

#include "collision/dbg/debug_flag.h"
#include "fake.h"
#include "collision/hit/shape_visit.h"
#include "pouch/pouch.h"
#include "wld/chr/chr.h"
#include "wld/col/hammer_hit.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "script/game.h"

// The movement against the map of a character (0x7100214700, in math/vec3.cpp): whether its upper and
// lower sides and its sides are tested, `mask` the mask of what it hits.
void MoveOnCollision(wld::chr::Chr* chr, bool upper, bool lower, bool side, u64 mask, bool flag5,
                     bool flag6, bool flag7, bool flag8, bool flag9, bool flag10,
                     std::vector<collision::result::ResultPair>& results);
// The area hits of the player in the map's scene and tree (0x7100217e40).
void EntryPlayerAreaHit(wld::fld::player::Player* player, CCollisionScene* scene, CTreeWiiU* tree);

namespace {

using collision::hit::ShapeObj;
using collision::object::ObjRoot;

// An object takes part in the tests while it is enabled and active (no object: always).
inline bool IsOwnerActive(const ObjRoot& obj) { return obj.m_Enabled && obj.m_Active; }
inline bool IsActive(const ObjRoot* obj) { return obj == nullptr || IsOwnerActive(*obj); }

// A shape takes part while it and its object are enabled and active.
inline bool IsActive(const ShapeObj* shape) {
    return IsActive(shape->m_Owner) && shape->m_Enabled && shape->m_Active;
}

// Whether `a` reacts to `b` (as HitShapeObj and EntryHit test it).
inline bool CanHit(const ShapeObj& a, const ShapeObj& b) {
    bool groups = a.m_Owner == nullptr || b.m_Owner == nullptr || (a.m_Owner->m_CollideMask & b.m_Owner->m_Group) != 0;
    bool active = (a.m_Owner == nullptr || IsOwnerActive(*a.m_Owner)) && a.m_Enabled && a.m_Active &&
                  (b.m_Owner == nullptr || IsOwnerActive(*b.m_Owner)) && b.m_Enabled && b.m_Active;
    bool mask = (a.m_CollideMask & b.m_Group) != 0;
    return groups && (active ? mask : false);
}

// ResultPair::m_Pos holds the hit position the pair tests give, as a math::Vec3's bytes.
inline math::Vec3 PairPos(const collision::result::ResultPair& pair) {
    math::Vec3 pos;
    std::memcpy(&pos, &pair.m_Pos, sizeof(pos));
    return pos;
}
inline void SetPairPos(collision::result::ResultPair& pair, const math::Vec3& pos) {
    std::memcpy(&pair.m_Pos, &pos, sizeof(pos));
}

// The character is moved and reacts this frame: it neither follows its hit shape nor is moved by
// its owner, and no battle runs.
// FIXME: the pouch's byte 0x49a5 is the one mapped as gameoverNoCheck.
inline bool IsMovable(const wld::chr::Chr* chr) {
    return chr != nullptr && !chr->m_FollowsHit && !chr->m_MoveByOwner && !wld::fld::g_Manager->m_InBattle &&
           !pouch::g_PouchData->gameoverNoCheck;
}

// The index of the first cell of `level` in the grid's cell list (1 + 4 + 16 + ... before it).
inline s32 LevelStart(s32 level) { return ~(-1 << (level * 2)) / 3; }

// The cells of the box from `min` to `max` in `grid`, packed as GetCell takes them (the high and the
// low one along the first axis, then along the second): the form of CCollisionScene::BuildFaceLists' copy.
inline u32 CalcBoxCode(const CollisionMap::ObjTree& grid, const math::Vec3& min, const math::Vec3& max) {
    math::Vec3 hi = max - grid.m_Min;
    math::Vec3 lo = min - grid.m_Min;
    f32 minA;
    f32 maxA;
    f32 sizeA;
    f32 sizeB;
    s32 axisB;
    if (grid.m_Plane == 2) {
        maxA = hi.get_z();
        minA = lo.get_z();
        // FAKE (docs/FAKES.md): main reads the size with one `ldr q` and lane moves.
        float32x4_t size = grid.m_Size._v;
        FAKE_KEEP_VECTOR(size);
        sizeA = vgetq_lane_f32(size, 2);
        sizeB = vgetq_lane_f32(size, 1);
        axisB = 1;
    } else if (grid.m_Plane == 1) {
        maxA = hi.get_x();
        minA = lo.get_x();
        sizeA = grid.m_Size.get_x();
        sizeB = grid.m_Size.get_y();
        axisB = 1;
    } else {
        maxA = hi.get_x();
        minA = lo.get_x();
        sizeA = grid.m_Size.get_x();
        sizeB = grid.m_Size.get_z();
        axisB = 2;
    }
    f32 maxB = hi._v[axisB];
    f32 minB = lo._v[axisB];
    sizeA = sizeA == 0.0f ? 0.01f : sizeA;
    sizeB = sizeB == 0.0f ? 0.01f : sizeB;
    f32 width = static_cast<f32>(static_cast<s32>(grid.m_Width));
    f32 last = width - 1.0f;
    f32 cellMaxA = std::fmin(std::fmax(maxA / sizeA * width, 0.0f), last);
    f32 cellMinA = std::fmin(std::fmax(minA / sizeA * width, 0.0f), last);
    f32 cellMaxB = std::fmin(std::fmax(maxB / sizeB * width, 0.0f), last);
    f32 cellMinB = std::fmin(std::fmax(minB / sizeB * width, 0.0f), last);
    u32 codeMaxA = static_cast<u8>(cellMaxA);
    u32 codeMinA = static_cast<u8>(cellMinA);
    u32 codeMaxB = static_cast<u8>(cellMaxB);
    u32 codeMinB = static_cast<u8>(cellMinB);
    return codeMinB << 24 | codeMaxB << 16 | codeMinA << 8 | codeMaxA;
}

// FIXME: CollisionMap::ObjTree has CCollisionScene::FaceLists's layout, and main looks its cells
// up with FaceLists's own functions; the two are probably one class.
inline const CCollisionScene::FaceLists& AsFaceLists(const CollisionMap::ObjTree& grid) {
    return reinterpret_cast<const CCollisionScene::FaceLists&>(grid);
}

// The smallest cell of `grid` the box from `min` to `max` is in.
inline CCollisionScene::FaceLists::Cell FindCell(const CollisionMap::ObjTree& grid, const math::Vec3& min,
                                                 const math::Vec3& max) {
    u32 code = CalcBoxCode(grid, min, max);
    return AsFaceLists(grid).GetCell(reinterpret_cast<const u8*>(&code));
}

// Whether `chr` is set up and not being removed.
inline bool IsSetUp(const wld::chr::Chr& chr) {
    return chr.m_ExistState != wld::chr::EXIST_STATE_REMOVED && chr.m_StateReady;
}

// The characters of `manager` that are set up and not being removed, as `T`s (null for another
// class).
template <class T>
std::list<T*> ActiveCharacters(wld::chr::Manager* manager) {
    std::list<T*> list;
    for (wld::chr::Chr& chr : manager->m_ChrList) {
        if (IsSetUp(chr)) {
            list.push_back(wld::chr::DynamicCast<T>(&chr));
        }
    }
    return list;
}

// Whether the character is tested against the map: it checks it, or is in or on water.
inline bool TestsMap(wld::chr::Chr* chr) { return chr->isCheckToHitMap() || chr->m_SurfaceFound || chr->m_OnSurface; }

}  // namespace

// Not a function of its own in main: the number of cells of a map grid with `depth` levels below the whole map.
// Inlined at link time into CollisionMap::setTree (src/math/vec3.cpp), its only caller.
// FAKE: defined in this file so that setTree's count is a constant only after the first value-range pass (docs/FAKES.md).
u32 CountGridCells(u32 depth) {
    u32 count = 0;
    u32 level = 1;
    for (u32 i = 0; i <= depth; i++) {
        count += level;
        level *= 4;
    }
    return count;
}

// 0x71008db944
void CollisionMap::ObjTree::entry(const math::Vec3& min, const math::Vec3& max, collision::hit::ShapeObj* shape) {
    s32 index = AsFaceLists(*this).GetCellIndex(min, max);
    m_Cells[index].push_back(shape);
}

namespace collision {
namespace hit {

// The positions are updated by follow depth, so that a character is moved after what it rides.
// 0x71008d7c0c
void CollisionStep::updatePositions() {
    if (dbg::g_DebugFlag.m_NoUpdatePosition) {
        return;
    }
    std::vector<std::pair<u32, object::ObjRoot*>> order;
    for (object::ObjRoot* obj : m_Objects) {
        if (obj == nullptr || obj->m_User == nullptr) {
            order.emplace_back(0u, obj);
        } else {
            order.emplace_back(static_cast<wld::chr::Chr*>(obj->m_User)->getFollowDepth(0), obj);
        }
    }
    std::sort(order.begin(), order.end());
    for (const auto& entry : order) {
        wld::chr::Chr* chr = static_cast<wld::chr::Chr*>(entry.second->m_User);
        if (chr != nullptr) {
            chr->updatePosition(entry.second);
        }
    }
}

// Every pair of shapes, or the grid's.
static void CheckAllShapes(CollisionStep* step, u32 flags, u32 gridFlags) {
    if (!dbg::g_DebugFlag.m_UseShapeGrid || step->m_Grid == nullptr) {
        VisitShapePairs(step, flags);
    } else {
        step->checkShapes(gridFlags);
    }
}

// Files the active shapes in the emptied grid by their bounding spheres in the world.
static void EntryGrid(CollisionStep* step) {
    if (step->m_Grid == nullptr) {
        return;
    }
    for (auto& cell : step->m_Grid->m_Cells) {
        cell.clear();
    }
    for (ShapeObj* shape : step->m_Shapes) {
        if (!IsActive(shape)) {
            continue;
        }
        math::Vec3 center = shape->m_Owner->m_Matrix.Transform(shape->m_HitPos);
        f32 radius = shape->m_HitDistance;
        math::Vec3 extent(radius, radius, radius);
        step->m_Grid->entry(center - extent, center + extent, shape);
    }
}

// entryResults(false), which main inlines into run: the characters are moved out of what they hit.
inline void EntryPositionResults(CollisionStep* step) {
    for (result::ResultPair& pair : step->m_Results) {
        ShapeObj* self = pair.m_Self;
        ShapeObj* other = pair.m_Other;
        if ((self->m_Owner->m_CollideMask & other->m_Owner->m_Group) == 0) {
            continue;
        }
        wld::chr::Chr* chr = static_cast<wld::chr::Chr*>(self->m_Owner->m_User);
        if (IsMovable(chr) && (chr->m_HitShape->group & 1) != 0) {
            math::Vec3 push = PairPos(pair);
            const wld::chr::Chr* otherChr = static_cast<const wld::chr::Chr*>(other->m_Owner->m_User);
            if (otherChr != nullptr && otherChr->m_HitCorrect == 0) {
                push = math::Vec3();
            }
            chr->m_Position = chr->m_Position + push;
        }
        EntryHit(pair.m_Self, pair.m_Other, pair.m_Result, true);
    }
    step->m_Results.clear();
}

// Empties the step's lists.
inline void ClearLists(CollisionStep* step) {
    step->m_Meshes.clear();
    step->m_Shapes.clear();
    step->m_Hammers.clear();
    step->m_Results.clear();
}

// Every shape of the step's objects.
inline void CollectAllShapes(CollisionStep::ShapeList& all, const CollisionStep* step) {
    for (object::ObjRoot* obj : step->m_Objects) {
        for (auto& shape : obj->m_Shapes) {
            all.push_back(shape.get());
        }
    }
}

// 0x71008d7ed8
void CollisionStep::run() {
    ClearLists(this);
    if (!m_Objects.empty()) {
        ShapeList all;
        CollectAllShapes(all, this);
        for (ShapeObj* shape : all) {
            if (!IsActive(shape)) {
                continue;
            }
            u8 category = SHAPE_CATEGORY_NONE;
            u8* out = &category;
            COLLISION_VISIT_SHAPE(GetShapeCategory, shape->m_ShapeKind, shape->m_Shape, &out);
            // A shape of no category goes with the plain ones (main tests for each of the three).
            if (category == SHAPE_CATEGORY_MESH) {
                m_Meshes.push_back(shape);
            } else if (category == SHAPE_CATEGORY_SHAPE) {
                m_Shapes.push_back(shape);
            } else if (category == SHAPE_CATEGORY_HAMMER) {
                m_Hammers.push_back(shape);
            } else {
                m_Shapes.push_back(shape);
            }
        }
    }
    EntryGrid(this);
    if (!dbg::g_DebugFlag.m_NoShapeHit) {
        CheckAllShapes(this, CHECK_FLAG_POSITION, CHECK_FLAG_TEST | CHECK_FLAG_POSITION);
        EntryPositionResults(this);
    }
    // The characters' map tests: the partners, the NPCs and the items are moved against the map,
    // the partners also through the map's tree when the player's height is not moved.
    {
        std::list<wld::fld::party::Party*> parties =
            ActiveCharacters<wld::fld::party::Party>(wld::fld::g_Manager->m_PartyManager);
        for (wld::fld::party::Party* chr : parties) {
            if (!TestsMap(chr)) {
                continue;
            }
            if (!dbg::g_DebugFlag.m_NoPlayerHeight) {
                MoveOnCollision(chr, chr->isCheckToHitMapUpper(), chr->isCheckToHitMapLower(),
                                chr->isCheckToHitMapSide(), chr->getCollisionMask(), true,
                                false, false, false, chr->isCheckMapWaterSurface(), !chr->isCheckMapAdhere(),
                                m_Results);
            } else {
                std::shared_ptr<CheckCTree> tree = GetMapTree();
                if (tree != nullptr) {
                    tree->_checkMap(chr, m_Results);
                }
            }
        }
    }
    {
        std::list<wld::fld::npc::Npc*> npcs =
            ActiveCharacters<wld::fld::npc::Npc>(wld::fld::g_Manager->m_NpcManager);
        for (wld::fld::npc::Npc* chr : npcs) {
            if (chr->m_Position.get_y() <= -1000.0f) {
                continue;
            }
            if (!TestsMap(chr)) {
                continue;
            }
            u64 mask = (chr->m_HitCheckFlags & wld::chr::CHECK_FLG_COLLISION_BOUND) == 0 ? 0x0210b6c084318b15
                                                                                      : 0x021196f084318b1f;
            MoveOnCollision(chr, chr->isCheckToHitMapUpper(), chr->isCheckToHitMapLower(),
                            chr->isCheckToHitMapSide(), mask, false, false, false,
                            (chr->m_MapCheckFlags & wld::fld::npc::MAP_CHECK_LOWER_POS_HIGH) != 0,
                            chr->isCheckMapWaterSurface(), !chr->isCheckMapAdhere(), m_Results);
        }
    }
    {
        std::list<wld::fld::item::Item*> items =
            ActiveCharacters<wld::fld::item::Item>(wld::fld::g_Manager->m_ItemManager);
        for (wld::fld::item::Item* chr : items) {
            if (!TestsMap(chr)) {
                continue;
            }
            MoveOnCollision(chr, chr->isCheckToHitMapUpper(), chr->isCheckToHitMapLower(),
                            chr->isCheckToHitMapSide(), 0x0210b6c080298b1d, false, false,
                            true, false, chr->isCheckMapWaterSurface(), !chr->isCheckMapAdhere(), m_Results);
        }
    }
    {
        std::list<wld::fld::player::Player*> players =
            ActiveCharacters<wld::fld::player::Player>(wld::fld::g_Manager->m_PlayerManager);
        for (std::list<wld::fld::player::Player*>::iterator it = players.begin(); it != players.end(); ++it) {
            if (!dbg::g_DebugFlag.m_NoItemMapHit) {
                wld::fld::player::Player* chr = *it;
                std::shared_ptr<CheckCTree> tree = GetMapTree();
                if (tree != nullptr) {
                    tree->_checkMap(chr, m_Results);
                }
            }
        }
    }
    entryResults(true);
    checkMeshes(CHECK_FLAG_POSITION);
    if (!dbg::g_DebugFlag.m_NoUpdatePosition) {
        for (object::ObjRoot* obj : m_Objects) {
            wld::chr::Chr* chr = static_cast<wld::chr::Chr*>(obj->m_User);
            if (IsMovable(chr)) {
                chr->updateHitAfter();
            }
        }
    }
    EntryGrid(this);
    if (!dbg::g_DebugFlag.m_NoItemMapHit) {
        std::shared_ptr<CheckCTree> tree = GetMapTree();
        if (tree != nullptr) {
            wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
            if (mario != nullptr) {
                EntryPlayerAreaHit(mario, tree->m_MeshData->m_Scene.get(), tree->m_MeshData->m_Tree.get());
            }
        }
    }
    if (!dbg::g_DebugFlag.m_NoShapeHit) {
        CheckAllShapes(this, CHECK_FLAG_SECOND, CHECK_FLAG_TEST | CHECK_FLAG_SECOND);
        entryResults(true);
    }
    checkMeshes(CHECK_FLAG_SECOND);
}

static bool CanObjectsMeet(const ShapeObj* a, const ShapeObj* b);

// The shapes in the cells of `grid` the box from `min` to `max` is in.
static void CollectShapes(CollisionStep::ShapeList& candidates, const CollisionMap::ObjTree& grid,
                          const math::Vec3& min, const math::Vec3& max) {
    CCollisionScene::FaceLists::Cell cell = FindCell(grid, min, max);
    candidates.reserve(0x400);
    // The shapes of the cells above the one, of the cell, and of the cells below it.
    for (s32 level = cell.m_Level, index = cell.m_Index; level > 0;) {
        level--;
        index >>= 2;
        const auto& list = grid.m_Cells[LevelStart(level) + index];
        for (auto* shape : list) {
            ShapeObj* candidate = static_cast<ShapeObj*>(shape);
            candidates.push_back(candidate);
        }
    }
    {
        const auto& list = grid.m_Cells[LevelStart(cell.m_Level) + cell.m_Index];
        for (auto* shape : list) {
            ShapeObj* candidate = static_cast<ShapeObj*>(shape);
            candidates.push_back(candidate);
        }
    }
    s32 first = cell.m_Index;
    s32 end = cell.m_Index + 1;
    for (s32 level = cell.m_Level; level < static_cast<s32>(grid.m_Depth);) {
        level++;
        first <<= 2;
        end <<= 2;
        for (s32 i = first; i < end; i++) {
            const auto& list = grid.m_Cells[LevelStart(level) + i];
            for (auto* shape : list) {
                ShapeObj* candidate = static_cast<ShapeObj*>(shape);
                candidates.push_back(candidate);
            }
        }
    }
}

// 0x71008d9338
void CollisionStep::checkMeshes(u32 flags) {
    if (dbg::g_DebugFlag.m_NoShapeHit) {
        return;
    }
    bool second = (flags & CHECK_FLAG_SECOND) != 0;
    if (dbg::g_DebugFlag.m_UseShapeGrid && m_Grid != nullptr) {
        // The shapes of the grid's cells the hammer's bounding sphere is in.
        for (ShapeObj* hammer : m_Hammers) {
            CollisionMap::ObjTree* grid = m_Grid;
            math::Vec3 center = hammer->m_Owner->m_Matrix.Transform(hammer->m_HitPos);
            f32 radius = hammer->m_HitDistance;
            math::Vec3 extent(radius, radius, radius);
            ShapeList candidates;
            CollectShapes(candidates, *grid, center - extent, center + extent);
            // Those that can meet the hammer, then the meshes that can.
            ShapeList others;
            for (ShapeObj* shape : candidates) {
                if (CanObjectsMeet(hammer, shape)) {
                    others.push_back(shape);
                }
            }
            for (ShapeObj* mesh : m_Meshes) {
                if (CanObjectsMeet(hammer, mesh)) {
                    others.push_back(mesh);
                }
            }
            void* shape = hammer->m_Shape;
            if (second) {
                HammerContext context = {hammer, &others, this};
                COLLISION_VISIT_SHAPE(CheckHitMeshB, hammer->m_ShapeKind, shape, &context);
            } else {
                HammerContext context = {hammer, &others, this};
                COLLISION_VISIT_SHAPE(CheckHitMeshA, hammer->m_ShapeKind, shape, &context);
            }
        }
    } else {
        // Every shape and mesh.
        ShapeList others;
        for (ShapeObj* shape : m_Shapes) {
            others.push_back(shape);
        }
        for (ShapeObj* mesh : m_Meshes) {
            others.push_back(mesh);
        }
        for (ShapeObj* hammer : m_Hammers) {
            void* shape = hammer->m_Shape;
            if (second) {
                HammerContext context = {hammer, &others, this};
                COLLISION_VISIT_SHAPE(CheckHitMeshD, hammer->m_ShapeKind, shape, &context);
            } else {
                HammerContext context = {hammer, &others, this};
                COLLISION_VISIT_SHAPE(CheckHitMeshC, hammer->m_ShapeKind, shape, &context);
            }
        }
    }
    entryResults(second);
}

// The shapes of the grid's cells from the root to the cell being visited, by group: the shapes
// whose mask has the group, and the shapes whose highest group bit it is. The lists start with
// a null entry; m_*Start is where the cell being visited began adding.
struct GroupLists {
    CollisionStep::ShapeList m_Masked;
    size_t m_MaskedStart;
    CollisionStep::ShapeList m_Grouped;
    size_t m_GroupedStart;
};

// The lists of every group (a constructor of its own: main clears them as one block).
struct AllGroupLists {
    GroupLists m_Groups[32];
    AllGroupLists() : m_Groups() {}
};

static inline bool IsObjOn(const object::ObjRoot& obj) { return obj.m_Enabled && obj.m_Active; }

// Whether the objects of `a` and `b` can meet: two different enabled objects with shapes whose
// world spheres (one unit apart at most) overlap, `b`'s groups in `a`'s mask.
static bool CanObjectsMeet(const ShapeObj* a, const ShapeObj* b) {
    const object::ObjRoot* oa = a->m_Owner;
    const object::ObjRoot* ob = b->m_Owner;
    if (oa == ob) {
        return false;
    }
    u32 hit = oa->m_CollideMask & ob->m_Group;
    if (hit == 0 && (ob->m_CollideMask & oa->m_Group) == 0) {
        return false;
    }
    if (!IsObjOn(*oa) || !IsObjOn(*ob)) {
        return false;
    }
    if (oa->m_Shapes.empty() || ob->m_Shapes.empty()) {
        return false;
    }
    math::Vec3 centerA = oa->m_PrevBoundsCenter;
    f32 radiusA = oa->m_PrevBoundsRadius;
    math::Vec3 centerB = ob->m_PrevBoundsCenter;
    f32 radiusB = ob->m_PrevBoundsRadius + 1.0f;
    math::Vec3 d = centerB - centerA;
    f32 reach = radiusA + radiusB;
    return d.LengthSquared() < reach * reach && hit != 0;
}

// The zero bits above the highest set bit of `v`: 32 for 0.
static inline s32 CountLeadingZeros(u32 v) {
    if (v == 0) {
        return 32;
    }
    s32 zeros = 0;
    if ((v & 0xffff0000) == 0) {
        zeros += 16;
        v <<= 16;
    }
    if ((v & 0xff000000) == 0) {
        zeros += 8;
        v <<= 8;
    }
    if ((v & 0xf0000000) == 0) {
        zeros += 4;
        v <<= 4;
    }
    if ((v & 0xc0000000) == 0) {
        zeros += 2;
        v <<= 2;
    }
    if ((v & 0x80000000) == 0) {
        zeros += 1;
    }
    return zeros;
}

// A depth-first walk of the grid's cells; each cell's shapes are tested against those of the
// cell and of the cells above it.
// 0x71008da048
void CollisionStep::checkShapes(u32 flags) {
    const u32 GROUPS = 32;
    union UninitVec3 {
        math::Vec3 v;
        UninitVec3() {}
    } u;
    math::Vec3& pos = u.v;
    AllGroupLists all;
    GroupLists (&lists)[GROUPS] = all.m_Groups;
    for (u32 g = 0; g < GROUPS; g++) {
        lists[g].m_Masked.push_back(nullptr);
        lists[g].m_Grouped.push_back(nullptr);
    }
    bool position = (flags & CHECK_FLAG_POSITION) != 0;
    math::Vec3* posPtr = position ? &pos : nullptr;
    s32 index = 0;
    s32 level = 0;
    for (;;) {
        for (GroupLists& l : lists) {
            l.m_MaskedStart = static_cast<s32>(l.m_Masked.size());
            l.m_GroupedStart = static_cast<s32>(l.m_Grouped.size());
        }
        s32 cellIndex = LevelStart(level) + index;
        const auto& cell = m_Grid->m_Cells[cellIndex];
        for (auto* obj : cell) {
            ShapeObj* shape = static_cast<ShapeObj*>(obj);
            u32 group = shape->m_Group;
            for (u32 g = 0; g < GROUPS; g++) {
                u32 bit = 1u << g;
                if ((bit & shape->m_CollideMask) != 0 &&
                    (!position || (static_cast<u32>(shape->m_HitIndices[2]) & bit) != 0)) {
                    lists[g].m_Masked.push_back(shape);
                }
            }
            s32 zeros = CountLeadingZeros(group);
            if (zeros < 32) {
                s64 high = 31 - static_cast<s64>(zeros);
                if (!position || (static_cast<u32>(shape->m_HitIndices[3]) & group) != 0) {
                    lists[high].m_Grouped.push_back(shape);
                }
            }
        }
        // The new pairs of each group: a shape added by this cell against all, an older one
        // against the new ones only.
        if ((flags & CHECK_FLAG_TEST) != 0) {
            for (u32 g = 0; g < GROUPS; g++) {
                const CollisionStep::ShapeList& masked = lists[g].m_Masked;
                const CollisionStep::ShapeList& grouped = lists[g].m_Grouped;
                for (size_t i = 1; i < masked.size(); i++) {
                    size_t maskedStart = lists[g].m_MaskedStart;
                    size_t groupedStart = lists[g].m_GroupedStart;
                    size_t j = i < maskedStart ? groupedStart : 1;
                    ShapeObj* other = masked[i];
                    for (; j < grouped.size(); j++) {
                        ShapeObj* self = grouped[j];
                        // FAKE: the probability and FAKE_USE_VOLATILE (docs/FAKES.md): main's allocator counts the
                        // block of the exact test as more frequent, and keeps the flags in a register there.
                        if (__builtin_expect_with_probability(!CanObjectsMeet(other, self), 0, 0.65)) {
                            continue;
                        }
                        FAKE_USE_VOLATILE(flags);
                        pos = math::Vec3();
                        if (!HitShapeObj(*self, *other, self->m_Owner->m_Matrix, other->m_Owner->m_Matrix, posPtr)) {
                            continue;
                        }
                        if (position) {
                            if ((self->m_HitIndices[2] & other->m_Group) == 0) {
                                continue;
                            }
                            // FAKE: keeps each mask test an and+cbz.
                            u32 m2 = static_cast<u32>(other->m_HitIndices[3]) & self->m_Group;
                            FAKE_VALUE(m2);
                            if (m2 == 0) {
                                continue;
                            }
                            u32 m3 = static_cast<u32>(other->m_HitIndices[2]) & self->m_Group;
                            FAKE_VALUE(m3);
                            if (m3 == 0) {
                                continue;
                            }
                            u32 m4 = static_cast<u32>(self->m_HitIndices[3]) & other->m_Group;
                            FAKE_VALUE(m4);
                            if (m4 == 0) {
                                continue;
                            }
                            result::ResultPair pair;
                            pair.m_Self = self;
                            pair.m_Other = other;
                            *reinterpret_cast<float32x4_t*>(&pair.m_Pos) = vsetq_lane_f32(0.0f, pos._v, 3);
                            m_Results.push_back(pair);
                        } else {
                            result::ResultPair pair;
                            pair.m_Self = self;
                            pair.m_Other = other;
                            SetPairPos(pair, math::Vec3());
                            m_Results.push_back(pair);
                        }
                    }
                }
            }
        }
        // Down to the first sub-cell, or on to the next cell, back up past the last ones.
        if (static_cast<s32>(m_Grid->m_Depth) > level) {
            level++;
            index <<= 2;
        } else {
            for (;;) {
                // The cell's shapes leave the lists again.
                const auto& done = m_Grid->m_Cells[LevelStart(level) + index];
                for (auto it = done.rbegin(); it != done.rend(); ++it) {
                    ShapeObj* shape = static_cast<ShapeObj*>(*it);
                    for (u32 g = 0; g < GROUPS; g++) {
                        if (lists[g].m_Masked.back() == shape) {
                            lists[g].m_Masked.pop_back();
                        }
                        if (lists[g].m_Grouped.back() == shape) {
                            lists[g].m_Grouped.pop_back();
                        }
                    }
                }
                if (index % 4 != 3) {
                    break;
                }
                index /= 4;
                level--;
            }
            index++;
        }
        if (level == 0 && index != 0) {
            return;
        }
    }
}

// 0x71008db668
void CollisionStep::entryResults(bool both) {
    for (result::ResultPair& pair : m_Results) {
        ShapeObj* self = pair.m_Self;
        ShapeObj* other = pair.m_Other;
        if (both) {
            bool selfHits = CanHit(*self, *other);
            bool otherHits = CanHit(*other, *self);
            if (selfHits) {
                EntryHit(self, other, pair.m_Result, false);
            }
            if (otherHits) {
                EntryHit(pair.m_Other, pair.m_Self, pair.m_Result, false);
            }
            continue;
        }
        if ((self->m_Owner->m_CollideMask & other->m_Owner->m_Group) == 0) {
            continue;
        }
        // The character of `self` is pushed out of `other` by the hit position, unless the
        // character of `other` has no correction.
        wld::chr::Chr* chr = static_cast<wld::chr::Chr*>(self->m_Owner->m_User);
        if (IsMovable(chr) && (chr->m_HitShape->group & 1) != 0) {
            math::Vec3 push = PairPos(pair);
            const wld::chr::Chr* otherChr = static_cast<const wld::chr::Chr*>(other->m_Owner->m_User);
            if (otherChr != nullptr && otherChr->m_HitCorrect == 0) {
                push = math::Vec3();
            }
            chr->m_Position = chr->m_Position + push;
        }
        // The pair is read again (the character's position may share its memory).
        EntryHit(pair.m_Self, pair.m_Other, pair.m_Result, true);
    }
    m_Results.clear();
}

// 0x71008db1d8
void CollisionStep::checkPair(ShapeObj* a, ShapeObj* b, u32 flags) {
    if ((flags & CHECK_FLAG_TEST) == 0) {
        return;
    }
    bool position = (flags & CHECK_FLAG_POSITION) != 0;
    union UninitVec3 {
        math::Vec3 v;
        UninitVec3() {}
    } u;
    math::Vec3* posPtr = position ? &u.v : nullptr;
    const auto* ownerA = a->m_Owner;
    u.v._v = vdupq_n_f32(0.0f);
    const auto& matB = b->m_Owner->m_Matrix;
    const auto& matA = ownerA->m_Matrix;
    if (!HitShapeObj(*a, *b, matA, matB, posPtr)) {
        return;
    }
    if (position) {
        // Both must take the other in by their hit indices 2 and 3 (the masks of the position
        // tests).
        if (__builtin_expect((a->m_HitIndices[2] & b->m_Group) == 0, 0)) {
            return;
        }
        u32 m2 = static_cast<u32>(b->m_HitIndices[3]) & a->m_Group;
        asm("" : "+r"(m2));
        if (__builtin_expect(m2 == 0, 0)) {
            return;
        }
        u32 m3 = static_cast<u32>(b->m_HitIndices[2]) & a->m_Group;
        asm("" : "+r"(m3));
        if (__builtin_expect(m3 == 0, 0)) {
            return;
        }
        u32 m4 = static_cast<u32>(a->m_HitIndices[3]) & b->m_Group;
        asm("" : "+r"(m4));
        if (__builtin_expect(m4 == 0, 0)) {
            return;
        }
        result::ResultPair pair;
        pair.m_Self = a;
        pair.m_Other = b;
        *reinterpret_cast<float32x4_t*>(&pair.m_Pos) = vsetq_lane_f32(0.0f, u.v._v, 3);
        m_Results.push_back(pair);
    } else {
        result::ResultPair pair;
        SetPairPos(pair, math::Vec3());
        pair.m_Self = a;
        pair.m_Other = b;
        m_Results.push_back(pair);
    }
    // Two push_back calls (SimplifyCFG merges them afterwards): with one, the unit's only use gets the
    // inliner's single-use bonus and push_back is inlined; main calls its copy.
}

}  // namespace hit
}  // namespace collision
