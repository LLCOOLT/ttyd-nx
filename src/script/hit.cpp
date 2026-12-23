// The script namespace `hit`: collision tests, the hammer's hits and the safety zones.

#include <cstring>

#include "fake.h"

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/hit_info.h"
#include "collision/hit/relay_point.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "global/c_collision_scene.h"
#include "script/game.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

using wld::fld::player::GetMario;

// Script constants (registered by address).
static const s32 HIT_PLACE_NONE = -1;
static const s32 HIT_PLACE_FOOT = 0;
static const s32 HIT_PLACE_HEAD = 1;
static const s32 HIT_PLACE_FRONT = 2;
static const s32 HIT_PLACE_BACK = 3;
static const s32 HIT_PLACE_ONGROUND = 7;
static const s32 HIT_PLACE_ONWALL = 8;
static const s32 HIT_PLACE_ONCEIL = 9;
static const s32 HIT_PLACE_STAMP = 10;
static const s32 HIT_PLACE_KNOCKUP = 11;
static const s32 HIT_PLACE_ACCESS_RANGE = 12;
static const s32 HIT_PLACE_BUTTON = 13;
static const s32 HIT_PLACE_BUTTON_FRONT = 14;
static const s32 HIT_PLACE_HAMMER = 15;
static const s32 HIT_PLACE_HAMMER_IMPACT_RANGE = 16;
static const s32 HIT_PLACE_HAMMER_SHAKE_RANGE = 17;
static const s32 HIT_PLACE_HAMMER_KAITEN = 18;
static const s32 HIT_PLACE_PRESSED = 19;
static const s32 HIT_PLACE_ALL_FOOT = 20;
static const s32 HIT_PLACE_HIPATTACK = 21;
static const s32 HIT_PLACE_HIPATTACK_IMPACT_RANGE = 22;
static const s32 HIT_PLACE_HIPATTACK_SHAKE_RANGE = 23;
static const s32 HIT_PLACE_JABARAJUMP_HEAD = 24;
static const s32 HIT_PLACE_KOOPABREATH = 25;
static const s32 HIT_PLACE_KOURAHIT = 26;
static const s32 HIT_PLACE_NOKOTAROHIT = 27;
static const s32 HIT_PLACE_WINDHIT = 28;
static const s32 HIT_PLACE_BLASTHIT = 29;
static const s32 HIT_PLACE_KOOPA2D_BODYHIT = 30;
static const s32 HIT_PLACE_KOOPA2D_HEADHIT = 31;
static const s32 HITOBJTYPE_NOOBJ = -1;
static const s32 HITOBJTYPE_MOBJ = 0;
static const s32 HITOBJTYPE_NPC = 1;
static const s32 HITOBJTYPE_ENEMY = 2;
static const s32 HITOBJTYPE_ITEM = 3;
static const s32 HITOBJTYPE_PARTY = 4;
static const s32 HITOBJTYPE_MAP = 5;
static const s32 HITOBJTYPE_AREA = 6;
static const u64 COL_FLAG_IGNORE_TOMEI = 1ull << 1;
static const u64 COL_FLAG_IGNORE_KAKURE = 1ull << 21;
static const u64 COL_FLAG_IGNORE_WATERSURFACE = 1ull << 31;
static const u64 COL_FLAG_IGNORE_OUTLINE = 1ull << 36;
static const u64 COL_FLAG_IGNORE_PLAYER_MASK = 0x210b6e080110b1dull;
static const u64 COL_FLAG_IGNORE_HAMMER_MASK = 0x211b6f000118b1bull;
static const u64 COL_FLAG_IGNORE_NPC_MASK = 0x210b6c084318b15ull;
static const u64 COL_FLAG_IGNORE_NPCWEAPON_MASK = 0x21196f084318b1full;
static const u64 COL_FLAG_IGNORE_PARTY_MASK = 0x212b6e080318b0dull;
static const u64 COL_FLAG_IGNORE_ITEM_MASK = 0x210b6c080298b1dull;
static const s32 COL_MATERIAL_PLAIN = 0;
static const s32 COL_MATERIAL_TURF = 1;
static const s32 COL_MATERIAL_GRASS = 2;
static const s32 COL_MATERIAL_GRASS2 = 3;
static const s32 COL_MATERIAL_STONE = 4;
static const s32 COL_MATERIAL_WOOD = 5;
static const s32 COL_MATERIAL_WOODPLATE = 6;
static const s32 COL_MATERIAL_METAL = 7;
static const s32 COL_MATERIAL_METALPLATE = 8;
static const s32 COL_MATERIAL_SAND = 9;
static const s32 COL_MATERIAL_WATER = 10;
static const s32 COL_MATERIAL_ICE = 11;
static const s32 COL_MATERIAL_SNOW = 12;
static const s32 COL_MATERIAL_CLOTHTHICK = 13;
static const s32 COL_MATERIAL_GRAVEL = 14;
static const s32 COL_MATERIAL_CONCRETETUBE = 15;
static const s32 COL_MATERIAL_FLOWER = 16;
static const s32 COL_MATERIAL_LEAF = 17;
static const s32 COL_MATERIAL_SOIL = 18;
static const s32 COL_MATERIAL_GLASS = 19;
static const s32 COL_MATERIAL_PAPERTAPE = 20;
static const s32 COL_MATERIAL_HOLE = 21;
static const s32 COL_MATERIAL_TATAMI = 22;
static const s32 COL_MATERIAL_POTTERY = 23;
static const s32 COL_MATERIAL_LAVA = 24;
static const s32 COL_MATERIAL_REALSOIL = 25;
static const s32 COL_MATERIAL_REALICE = 26;
static const s32 COL_MATERIAL_REALWATER = 27;
static const s32 COL_MATERIAL_OIL = 28;
static const s32 COL_MATERIAL_WATERSHALLOW = 29;
static const s32 COL_MATERIAL_TREE = 30;
static const s32 COL_MATERIAL_TREESLIM = 31;
static const s32 COL_MATERIAL_PAMPASGRASS = 32;
static const s32 COL_MATERIAL_SQUIDINK = 33;
static const s32 COL_MATERIAL_TREEBIG = 34;
static const s32 COL_MATERIAL_BUSH = 35;
static const s32 COL_MATERIAL_WIRE = 36;
static const s32 COL_MATERIAL_STONEPROCESS = 37;
static const s32 COL_MATERIAL_CLOTH = 38;
static const s32 COL_MATERIAL_GOLD = 39;
static const s32 COL_MATERIAL_MUD = 40;
static const s32 COL_MATERIAL_THORN = 41;
static const s32 COL_MATERIAL_MAGICCIRCLE = 42;
static const s32 COL_MATERIAL_SOILHARD = 43;
static const s32 COL_MATERIAL_PLASTIC = 44;
static const s32 COL_MATERIAL_CARDBOARD = 45;
static const s32 COL_MATERIAL_METALCHAIN = 46;
static const s32 COL_MATERIAL_CLOTHHARD = 47;
static const s32 COL_MATERIAL_CLOTHSOFT = 48;
static const s32 COL_MATERIAL_PAPER = 49;
static const s32 COL_MATERIAL_PAPERTHICK = 50;
static const s32 COL_MATERIAL_POTTERYBIG = 51;
static const s32 COL_MATERIAL_RUBBER = 52;
static const s32 COL_MATERIAL_METALFENCE = 53;
static const s32 COL_MATERIAL_HIGHGRASS = 54;
static const s32 COL_MATERIAL_BRICK = 55;
static const s32 COL_MATERIAL_GENERICHARD = 56;
static const s32 COL_MATERIAL_GENERICSOFT = 57;
static const s32 COL_MATERIAL_JUNGLEGRASS = 58;
static const s32 COL_MATERIAL_ASH = 59;
static const s32 COL_MATERIAL_ROOFINGTILE = 60;
static const s32 COL_MATERIAL_SPECIALUSAGE1 = 61;
static const s32 COL_MATERIAL_SPECIALUSAGE2 = 62;
static const s32 COL_MATERIAL_SPECIALUSAGE3 = 63;
static const s32 COL_MATERIAL_SPECIALUSAGE4 = 64;
static const s32 COL_MATERIAL_REALOIL = 65;
static const s32 COL_MATERIAL_ROPE = 66;
static const s32 COL_MATERIAL_MAGICCIRCLEICE = 67;
static const s32 COL_MATERIAL_MOMIJI = 68;
static const s32 COL_MATERIAL_VINYL = 69;
static const s32 COL_MATERIAL_LEAFFALLEN = 70;
static const s32 COL_MATERIAL_REPLICATE = 71;
static const s32 COL_MATERIAL_BAMBOO = 72;
static const s32 COL_MATERIAL_STRAW = 73;
static const s32 COL_MATERIAL_ROOFINGTILEWOOD = 74;
static const s32 COL_MATERIAL_METALCAN = 75;
static const s32 COL_MATERIAL_METALCANSMALL = 76;
static const s32 COL_MATERIAL_CLOTHEXTRATHICK = 77;
static const s32 COL_MATERIAL_WETLAND = 78;
static const s32 COL_MATERIAL_WATERRUNNING = 79;
static const s32 COL_MATERIAL_HIGHGRASS2 = 80;
static const s32 COL_MATERIAL_MARIOOBJECT = 81;
static const s32 COL_MATERIAL_GLASSBROKEN = 82;
static const s32 COL_MATERIAL_ICENOSLIP = 83;
static const s32 COL_MATERIAL_STONEPLATE = 84;
static const s32 COL_MATERIAL_METALHOLLOW = 85;
static const s32 COL_MATERIAL_METALHOLLOWBIG = 86;
static const s32 COL_MATERIAL_METALHOLLOWSMALL = 87;
static const s32 COL_MATERIAL_METALPIPE = 88;
static const s32 COL_MATERIAL_METALPIPEBIG = 89;
static const s32 COL_MATERIAL_METALPIPESMALL = 90;
static const s32 COL_MATERIAL_WOODRATTLE = 91;
static const s32 COL_MATERIAL_STONERATTLE = 92;
static const s32 COL_MATERIAL_CLOTHTHICKHARD = 93;
static const s32 COL_MATERIAL_LEAFFALLENWATER = 94;
static const s32 COL_MATERIAL_CLOTHEXTRATHICKHARD = 95;
static const s32 COL_MATERIAL_POTTERYRATTLE = 96;
static const s32 COL_MATERIAL_PLANT = 97;
static const s32 COL_MATERIAL_BRICKRATTLE = 98;
static const s32 COL_MATERIAL_WATERDEEP = 99;
static const s32 COL_MATERIAL_SOILSOFT = 100;
static const s32 COL_MATERIAL_METALPLATETHIN = 101;
static const s32 COL_MATERIAL_WATERSOAP = 102;
static const s32 COL_MATERIAL_FLOWERCARPET = 103;
static const s32 COL_MATERIAL_ASPARAGUS = 104;
static const s32 COL_MATERIAL_VINEWONDER = 105;
static const s32 COL_MATERIAL_HOLOGRAM = 106;
static const s32 COL_MATERIAL_MELON = 107;
static const s32 COL_MATERIAL_CONCRETEPLATE = 108;
static const s32 COL_MATERIAL_SOILLITTLESOFT = 109;
static const s32 COL_MATERIAL_TILE = 110;
static const s32 COL_MATERIAL_CONCRETE = 111;
static const s32 COL_MATERIAL_GOLDCOIN = 112;
static const s32 COL_MATERIAL_LIQUIDSTICKY = 113;
static const s32 COL_MATERIAL_ANOTHERDIMENSION = 114;

/** The reaction flag of the hit place `hit_place`. */
static u32 ConvertReactionFlg(s32 hit_place) {
    as::Context::current()->done();
    return 1 << hit_place;
}

/** Whether the hammer hit the mesh `mesh_name`. */
static bool IsHammerHitNode(as::string& mesh_name) {
    return std::strcmp(GetMario()->m_Hammer->m_HitNode.c_str(), mesh_name.c_str()) == 0;
}

/** Whether the hammer hit something. */
static bool IsHammerHitAny() {
    return (GetMario()->m_Hammer->m_HitFlags & wld::fld::player::HAMMER_HIT) != 0;
}

/** Whether the hammer is being swung. */
static bool IsHammerSwingAny() {
    return GetMario()->m_Hammer->m_SwingTime > 0.0f;
}

/** The name of the mesh the hammer hit. */
static as::string GetHammerHitNode() {
    as::string name;  // constructed and destroyed unused, as in the original
    return as::string(GetMario()->m_Hammer->m_HitNode.c_str());
}

/** Where the hammer hit. */
static math::Vec3 GetHammerHitPos() {
    return GetMario()->m_Hammer->m_HitPos;
}

/** The direction of the face the hammer hit. */
static math::Vec3 GetHammerHitNormal() {
    return GetMario()->m_Hammer->m_HitNormal;
}

/** The material of the ground under a character. */
static u32 GetFootMaterial(wld::chr::ChrHandle handle) {
    as::Context::current()->done();
    return handle.operator->()->getFootMaterial();
}

using collision::hit::GetRelayTable;
using collision::hit::HitInfo;
using collision::hit::RelayPoint;
using collision::hit::RelayTable;

/** The first point of group `group` the player is still in (RelayTable::find without a path). */
static inline RelayPoint* FindStayPoint(RelayTable& table, u32 group) {
    RelayPoint* found = nullptr;
    for (RelayPoint* point = table.m_Lists[group]; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Place == group) {
            found = point;
            if ((point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
                break;
            }
        }
    }
    return found;
}

/** The same as FindStayPoint, for IsGroupHit. */
// FAKE: a memory barrier on the stay break: main reloads the found point's m_Info at the loop top
// instead of load-PREing it from this loop's load (the latch's next->m_Info still is PRE'd into the
// back edge).
static inline RelayPoint* FindStayPointReload(RelayTable& table, u32 group) {
    RelayPoint* found = nullptr;
    for (RelayPoint* point = table.m_Lists[group]; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Place == group) {
            found = point;
            if ((point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
                // FAKE: an empty asm that counts as a write to memory, so that values are read again after it.
                FAKE_CLOBBER();
                break;
            }
        }
    }
    return found;
}

/** The point after `point` when it is of the same group, else null. */
static inline RelayPoint* NextInGroup(const RelayPoint* point) {
    RelayPoint* next = point->m_Next;
    if (next == nullptr || point->m_Info->m_Place != next->m_Info->m_Place) {
        return nullptr;
    }
    return next;
}

/** Whether a point of group `group` is a contact that has not ended and is not a mesh's side. */
static inline bool IsGroupHit(RelayTable& table, u32 group) {
    for (RelayPoint* point = FindStayPointReload(table, group); point != nullptr; point = NextInGroup(point)) {
        if (point->m_Info->m_State != collision::hit::HIT_STATE_LEAVE &&
            point->getObjType() != collision::hit::HITOBJTYPE_AREA) {
            return true;
        }
    }
    return false;
}

/** The name a point is known by: its own name when it has a shape, else the hit record's. */
static inline const std::string& GetPointName(const RelayPoint* point) {
    return point->m_Chr != nullptr ? point->m_Name : point->m_Info->getName();
}

/** The same as characters: each kind's own c_str(). */
static inline const char* GetPointNameText(const RelayPoint* point) {
    if (point->m_Chr != nullptr) {
        return point->m_Name.c_str();
    }
    return point->m_Info->getName().c_str();
}

/** Whether the player's head touches something. */
static bool IsPlayerHeadHitAny() {
    RelayTable& table = GetRelayTable();
    if (IsGroupHit(table, HIT_PLACE_HEAD)) {
        return true;
    }
    return IsGroupHit(table, HIT_PLACE_KNOCKUP);
}

/** Whether the player's feet touch something. */
static bool IsPlayerFootHitAny() {
    return IsGroupHit(GetRelayTable(), HIT_PLACE_FOOT);
}

/**
 * Whether the player touches the character `col_name` ("name/shape") of kind `targetHitObjType` with
 * `hitplace`; `begin_match` compares only the start of the name.
 */
static bool IsHitChr(s32 hitplace, as::string col_name, s32 targetHitObjType, bool begin_match) {
    RelayTable& table = GetRelayTable();
    RelayPoint* point = FindStayPoint(table, hitplace);
    as::string name("");
    as::string owner;
    size_t slash = col_name.find(as::string("/"), 0);
    if (slash != as::string::npos) {
        owner = col_name.substr(0, slash);
        col_name = col_name.substr(slash + 1, -1);
        // "map" stands for the field's map model.
        if (owner.size() == 3 && owner == "map") {
            wld::fld::gmap::Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
            if (gmap != nullptr) {
                owner = gmap->m_Name;
            }
        }
    }
    bool hit = false;
    for (; point != nullptr; point = NextInGroup(point)) {
        if (point->getObjType() != targetHitObjType) {
            continue;
        }
        if (owner.size() != 0 && point->m_Info->getMeshName().c_str() != std::string("")) {
            name = point->m_Info->getMeshName().c_str();
        } else {
            name = GetPointNameText(point);
        }
        if (!owner.empty()) {
            const char* pointName = GetPointNameText(point);
            if (owner != pointName) {
                continue;
            }
        }
        if (begin_match) {
            hit = std::strncmp(name.c_str(), col_name.c_str(), std::strlen(col_name.c_str())) == 0 || hit;
        } else {
            hit = col_name == name || hit;
        }
    }
    return hit;
}

/** The same for any kind of character. */
static bool IsHitChr(s32 hitplace, as::string col_name, bool begin_match) {
    // Any of the kinds from HITOBJTYPE_MOBJ to HITOBJTYPE_AREA.
    if (IsHitChr(hitplace, col_name, HITOBJTYPE_MOBJ, begin_match)) {
        return true;
    }
    if (IsHitChr(hitplace, col_name, HITOBJTYPE_NPC, begin_match)) {
        return true;
    }
    if (IsHitChr(hitplace, col_name, HITOBJTYPE_ENEMY, begin_match)) {
        return true;
    }
    if (IsHitChr(hitplace, col_name, HITOBJTYPE_ITEM, begin_match)) {
        return true;
    }
    if (IsHitChr(hitplace, col_name, HITOBJTYPE_PARTY, begin_match)) {
        return true;
    }
    if (IsHitChr(hitplace, col_name, HITOBJTYPE_MAP, begin_match)) {
        return true;
    }
    return IsHitChr(hitplace, col_name, HITOBJTYPE_AREA, begin_match);
}

/** The same for any place of the player. */
static bool IsHitChr(as::string col_name, bool begin_match) {
    // The places from HIT_PLACE_FOOT to 5, all of them tested.
    bool foot = IsHitChr(HIT_PLACE_FOOT, col_name, begin_match);
    bool head = IsHitChr(HIT_PLACE_HEAD, col_name, begin_match);
    bool front = IsHitChr(HIT_PLACE_FRONT, col_name, begin_match);
    bool back = IsHitChr(HIT_PLACE_BACK, col_name, begin_match);
    bool place4 = IsHitChr(4, col_name, begin_match);
    bool place5 = IsHitChr(5, col_name, begin_match);
    return place5 || place4 || back || front || head || foot;
}

// FAKE: the four tests go through a helper taking them as values. Its `&&` chain becomes a chain of i1 selects
// that Reassociate leaves alone (an `and` chain gets each pair put lowest rank first), so the `and`s keep main's
// operand order: state & self, then other, then the group.
static inline bool AllOf(bool a, bool b, bool c, bool d) { return a && b && c && d; }

/** Whether a contact of the chr's shapes with Mario's, in place `hitplace`, has not ended. */
static bool IsHitChrHandle(s32 hitplace, wld::chr::ChrHandle handle) {
    wld::chr::Chr* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    collision::object::ObjRoot* obj = GetHitRoot(handle->m_HitShape);
    collision::object::ObjRoot* marioObj = GetHitRoot(mario->m_HitShape);
    std::vector<collision::hit::HitInfoUnit*>& units = obj->m_HitInfos.m_Units;
    for (std::vector<collision::hit::HitInfoUnit*>::iterator it = units.begin(); it != units.end(); ++it) {
        const HitInfo* info = *it;
        collision::object::ObjRoot* self = info->m_Self != nullptr ? info->m_Self->m_Owner : nullptr;
        collision::object::ObjRoot* other = info->m_Other != nullptr ? info->m_Other->m_Owner : nullptr;
        bool marioHit = other == marioObj;
        bool inPlace = info->m_Place == static_cast<u32>(hitplace);
        bool live = info->m_State != collision::hit::HIT_STATE_LEAVE;
        bool ownHit = self == obj;
        bool hit = AllOf(live, ownHit, marioHit, inPlace);
        if (hit) {
            return hit;
        }
    }
    return false;
}

/**
 * Whether a contact of the chr's shapes with Mario's, in any of the places from HIT_PLACE_FOOT to 5, has not
 * ended.
 */
static bool IsHitChrHandle(wld::chr::ChrHandle handle) {
    wld::chr::Chr* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    collision::object::ObjRoot* obj = GetHitRoot(handle->m_HitShape);
    collision::object::ObjRoot* marioObj = GetHitRoot(mario->m_HitShape);
    std::vector<collision::hit::HitInfoUnit*>& units = obj->m_HitInfos.m_Units;
    for (std::vector<collision::hit::HitInfoUnit*>::iterator it = units.begin(); it != units.end(); ++it) {
        const HitInfo* info = *it;
        collision::object::ObjRoot* self = info->m_Self != nullptr ? info->m_Self->m_Owner : nullptr;
        collision::object::ObjRoot* other = info->m_Other != nullptr ? info->m_Other->m_Owner : nullptr;
        bool ownHit = self == obj;
        bool marioHit = other == marioObj;
        bool inPlace = info->m_Place < 6;
        bool live = info->m_State != collision::hit::HIT_STATE_LEAVE;
        bool hit = AllOf(live, ownHit, marioHit, inPlace);
        if (hit) {
            return hit;
        }
    }
    return false;
}

/** Whether the map lies between two points; gives where, and the direction of the face. */
static bool CheckLineSegment(math::Vec3& out_normal, math::Vec3& out_hit_pos, const math::Vec3& start,
                             const math::Vec3& end, u64 ignore_flag) {
    as::Context::current()->done();
    CollisionSegment segment;
    segment.m_Start = start;
    segment.m_End = end;
    CollisionResult result;
    bool hit = g_CollisionScene->checkSegment(&result, segment, nullptr, ignore_flag);
    if (hit) {
        out_normal = result.m_Hit.m_Normal;
        out_hit_pos = result.m_Hit.m_Pos;
    }
    return hit;
}

/** The same for the parts of the map that move. */
static bool CheckDynamicCollisionLineSegment(math::Vec3& out_normal, math::Vec3& out_hit_pos, const math::Vec3& start,
                                             const math::Vec3& end, u64 ignore_flag) {
    as::Context::current()->done();
    CollisionSegment segment;
    segment.m_Start = start;
    segment.m_End = end;
    CollisionResult result;
    if (!g_CollisionScene->checkSegment(&result, segment, nullptr, ignore_flag)) {
        return false;
    }
    out_normal = result.m_Hit.m_Normal;
    out_hit_pos = result.m_Hit.m_Pos;
    // The static map has no mesh index; the dynamic collisions do.
    return static_cast<s16>(result.m_Hit.m_Mesh) >= 0;
}

/** CheckLineSegment that also gives the object, the mesh and the material hit. */
static bool CheckLineSegment(as::string& name, as::string& mesh_name, math::Vec3& out_normal, math::Vec3& hit_pos,
                             s32& material, const math::Vec3& start, const math::Vec3& end, u64 ignore_flag) {
    as::Context::current()->done();
    CollisionSegment segment;
    segment.m_Start = start;
    segment.m_End = end;
    CollisionResult result;
    bool hit = g_CollisionScene->checkSegment(&result, segment, nullptr, ignore_flag);
    if (hit) {
        out_normal = result.m_Hit.m_Normal;
        hit_pos = result.m_Hit.m_Pos;
        // Unknown: the real type of `m_Object`; the native reads it as the object's name.
        name = static_cast<const char*>(result.m_Object);
        mesh_name = result.m_Shape;
        material = static_cast<u8>(result.m_Hit.m_PartWord);
    }
    return hit;
}

/**
 * The distance to the nearest hit of `segment` on the map's own mesh (CollisionMap::m_Tree), 0 without one.
 */
inline f32 MapMeshHitLength(CollisionWorld* world, const CollisionSegment& segment) {
    CollisionResult result;
    const collision::hit::CheckCTree* tree = world->m_Scene->m_Tree.get();
    if (tree != nullptr) {
        const FaceHitList* filter = nullptr;
        tree->checkSegmentScene(segment, &result, &filter, nullptr, 0, 0);
        if (result.m_Object != nullptr) {
            return result.m_Distance;
        }
    }
    return 0.0f;
}

/** How far it is from `start` to the map, on the way to `end`. */
static f32 CheckLineSegmentLen(const math::Vec3& start, const math::Vec3& end) {
    as::Context::current()->done();
    CollisionSegment segment;
    segment.m_Start = start;
    segment.m_End = end;
    // Against the map's mesh only.
    return MapMeshHitLength(g_CollisionScene, segment);
}

/** The same, without the meshes of `ignore_flag`. */
static f32 CheckLineSegmentLen(const math::Vec3& start, const math::Vec3& end, u64 ignore_flag) {
    as::Context::current()->done();
    CollisionSegment segment;
    segment.m_Start = start;
    segment.m_End = end;
    CollisionResult result;
    bool hit = g_CollisionScene->checkSegment(&result, segment, nullptr, ignore_flag);
    return hit ? result.m_Distance : 0.0f;
}

/** Whether the player touches the mesh `mesh_name` of the object `mesh_owner` with `hitplace`. */
static bool IsHitCollision(const as::string& mesh_owner, const as::string& mesh_name, s32 hitplace) {
    RelayTable& table = GetRelayTable();
    if (hitplace == HIT_PLACE_NONE) {
        // Every group.
        for (s32 place = 0; place < static_cast<s32>(RelayTable::PLACE_MAX); place++) {
            if (IsHitCollision(mesh_owner, mesh_name, place)) {
                return true;
            }
        }
        return false;
    }
    for (RelayPoint* point = FindStayPoint(table, hitplace); point != nullptr; point = NextInGroup(point)) {
        // FAKE: m_Info read as its base class, the type NextInGroup's load of the next info has. GVN
        // then finds that load in the latch and carries the info to the next pass, as in main.
        const collision::hit::HitContact* contact =
            *reinterpret_cast<const collision::hit::HitContact* const*>(&point->m_Info);
        if (point->m_Chr != nullptr) {
            const wld::chr::Chr* owner = point->m_Chr;
            bool sameOwner = mesh_owner.compare(owner->m_Name) == 0;
            if (contact->m_State != collision::hit::HIT_STATE_LEAVE && sameOwner &&
                mesh_name.compare(static_cast<const collision::hit::HitInfo*>(contact)->getMeshName().c_str()) == 0) {
                return true;
            }
        }
    }
    return false;
}

/** The same with the object's handle. */
static bool IsHitCollision(wld::chr::ChrHandle mesh_owner, const as::string& mesh_name, s32 hitplace) {
    RelayTable& table = GetRelayTable();
    if (hitplace == HIT_PLACE_NONE) {
        for (s32 place = 0; place < static_cast<s32>(RelayTable::PLACE_MAX); place++) {
            if (IsHitCollision(mesh_owner, mesh_name, place)) {
                return true;
            }
        }
        return false;
    }
    // FAKE: FindStayPointReload: blocks reusing FindStayPoint's m_Info load across the stay break
    // so GVN Load-PRE hoists point->m_Info into the preheader after the LICM-hoisted globals,
    // matching main's preheader order and register allocation.
    RelayPoint* point = FindStayPointReload(table, hitplace);
    if (point == nullptr) {
        return false;
    }
    for (;;) {
        // m_Shape is read as the character that the shape belongs to.
        // FAKE: the state is read before the owner, and both tests are joined with `&`, so that the
        // compiler keeps the order in which the game reads them.
        bool notLeave = point->m_Info->m_State != collision::hit::HIT_STATE_LEAVE;
        wld::chr::Chr* owner = mesh_owner.get();
        if (notLeave & (point->m_Chr == owner) &&
            mesh_name.compare(point->m_Info->getMeshName().c_str()) == 0) {
            return true;
        }
        point = NextInGroup(point);
        if (point == nullptr) {
            return false;
        }
    }
}

/** The mesh of the object `mesh_owner` the player touches with `hitplace`, or "". */
static as::string GetHitMeshName(const as::string& mesh_owner, s32 hitplace) {
    RelayTable& table = GetRelayTable();
    if (hitplace == HIT_PLACE_NONE) {
        // The first place with a hit.
        for (s32 place = 0; place < static_cast<s32>(RelayTable::PLACE_MAX); place++) {
            as::string name = GetHitMeshName(mesh_owner, place);
            if (name.size() != 0) {
                return name;
            }
        }
        return as::string("");
    }
    RelayPoint* point = FindStayPoint(table, hitplace);
    if (point != nullptr) {
        const collision::hit::HitInfo* info = point->m_Info;
        for (;;) {
            if (point->m_Chr != nullptr) {
                const wld::chr::Chr* owner = point->m_Chr;
                bool sameOwner = mesh_owner.compare(owner->m_Name) == 0;
                if (info->m_State != collision::hit::HIT_STATE_LEAVE && sameOwner) {
                    return as::string(info->getMeshName().c_str());
                }
            }
            RelayPoint* next = point->m_Next;
            if (next == nullptr) {
                break;
            }
            const collision::hit::HitInfo* nextInfo = next->m_Info;
            if (info->m_Place != nextInfo->m_Place) {
                break;
            }
            point = next;
            info = next->m_Info;
        }
    }
    return as::string("");
}

/** The same with the object's handle. */
static as::string GetHitMeshName(wld::chr::ChrHandle mesh_owner, s32 hitplace) {
    RelayTable& table = GetRelayTable();
    if (hitplace == HIT_PLACE_NONE) {
        for (s32 place = 0; place < static_cast<s32>(RelayTable::PLACE_MAX); place++) {
            as::string name = GetHitMeshName(mesh_owner, place);
            if (name.size() != 0) {
                return name;
            }
        }
        return as::string("");
    }
    RelayPoint* point = FindStayPoint(table, hitplace);
    if (point != nullptr) {
        // FAKE: an assume that reads the owner's handle index before the info. Nothing of it is emitted,
        // but the link's lookup reuses that load, so the index is loaded first and its range outranks
        // the info's in register allocation: index in x9, info in x10 as in main.
        __builtin_assume(mesh_owner.m_Index != 0xFFFFFFFFu);
        const collision::hit::HitInfo* info = point->m_Info;
        for (;;) {
            // FAKE: the out-of-line GetHandleObject is inlined only at the link, so the lookup
            // stays in the loop ahead of the state test (inline get() is unswitched).
            bool sameOwner =
                point->m_Chr == util::GetHandleObject(mesh_owner);
            if (info->m_State != collision::hit::HIT_STATE_LEAVE && sameOwner) {
                return as::string(info->getMeshName().c_str());
            }
            RelayPoint* next = point->m_Next;
            if (next == nullptr) {
                break;
            }
            if (info->m_Place != next->m_Info->m_Place) {
                break;
            }
            point = next;
            info = next->m_Info;
        }
    }
    return as::string("");
}

/** Whether the character fell into water on its last move. */
static bool CheckHitWaterSurface(wld::chr::ChrHandle handle) {
    wld::chr::Chr* chr = handle.operator->();
    // From the position last set down to the current one, against the water surfaces only.
    CollisionSegment segment;
    segment.m_Start = chr->m_SetPos;
    segment.m_End = chr->m_Position;
    bool landed = false;
    if (segment.m_End.get_y() < segment.m_Start.get_y()) {
        CollisionResult result;
        bool hit = g_CollisionScene->checkSegment(&result, segment, nullptr, 0x1000000000002);
        // FAKE: __builtin_annotation keeps the null-object check separate so SimplifyCFG folds !hit ||
        // attr >= 0 into a select and routes null-object to the early return.
        if (__builtin_annotation(reinterpret_cast<uintptr_t>(result.m_Object), "fake") != 0) {
            if (__builtin_expect(!hit || static_cast<s32>(result.m_Hit.m_Attribute) >= 0, 0)) {
            } else {
                chr->m_Position = math::Vec3(result.m_Hit.m_Pos);
                landed = true;
            }
        }
    }
    return landed;
}

/** Looks for places around `base_pos` where Mario can stand. */
static bool SearchSafetyZone(const math::Vec3& base_pos, f32 length) {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario == nullptr) {
        return false;
    }
    math::Vec3 safetyPos;
    const wld::fld::player::PlayerStyle* style = mario->m_Style.get();
    math::Vec3 size = style->m_HitSize;
    f32 height = size.get_y() * 2.0f + style->m_HitOffsetY;
    u64 mask = mario->getCollisionMask();
    return g_CollisionScene->searchSafetyZone(safetyPos, base_pos, size.get_x(), height, length, mario->getDirVec(),
                                              mask, 0) != 0;
}

/** The first place SearchSafetyZone found. */
static math::Vec3 GetSafetyZone() {
    as::Context::current()->done();
    return g_CollisionScene->m_Scene->m_SafetyZones[0];
}

/** How many places SearchSafetyZone found. */
static s32 GetSafetyZoneNum() {
    as::Context::current()->done();
    return g_CollisionScene->m_Scene->m_SafetyZones.size();
}

/** Place `index` that SearchSafetyZone found. */
static math::Vec3 GetSafetyZone(s32 index) {
    as::Context::current()->done();
    return g_CollisionScene->m_Scene->m_SafetyZones[index];
}

static as::RegisterNamespace s_Namespace("hit");
static as::RegisterGlobalProperty s_HIT_PLACE_NONE("hit", "const as_s32 HIT_PLACE_NONE", &HIT_PLACE_NONE);
static as::RegisterGlobalProperty s_HIT_PLACE_FOOT("hit", "const as_s32 HIT_PLACE_FOOT", &HIT_PLACE_FOOT);
static as::RegisterGlobalProperty s_HIT_PLACE_HEAD("hit", "const as_s32 HIT_PLACE_HEAD", &HIT_PLACE_HEAD);
static as::RegisterGlobalProperty s_HIT_PLACE_FRONT("hit", "const as_s32 HIT_PLACE_FRONT", &HIT_PLACE_FRONT);
static as::RegisterGlobalProperty s_HIT_PLACE_BACK("hit", "const as_s32 HIT_PLACE_BACK", &HIT_PLACE_BACK);
static as::RegisterGlobalProperty s_HIT_PLACE_ONGROUND("hit", "const as_s32 HIT_PLACE_ONGROUND", &HIT_PLACE_ONGROUND);
static as::RegisterGlobalProperty s_HIT_PLACE_ONWALL("hit", "const as_s32 HIT_PLACE_ONWALL", &HIT_PLACE_ONWALL);
static as::RegisterGlobalProperty s_HIT_PLACE_ONCEIL("hit", "const as_s32 HIT_PLACE_ONCEIL", &HIT_PLACE_ONCEIL);
static as::RegisterGlobalProperty s_HIT_PLACE_STAMP("hit", "const as_s32 HIT_PLACE_STAMP", &HIT_PLACE_STAMP);
static as::RegisterGlobalProperty s_HIT_PLACE_KNOCKUP("hit", "const as_s32 HIT_PLACE_KNOCKUP", &HIT_PLACE_KNOCKUP);
static as::RegisterGlobalProperty s_HIT_PLACE_ACCESS_RANGE("hit", "const as_s32 HIT_PLACE_ACCESS_RANGE", &HIT_PLACE_ACCESS_RANGE);
static as::RegisterGlobalProperty s_HIT_PLACE_BUTTON("hit", "const as_s32 HIT_PLACE_BUTTON", &HIT_PLACE_BUTTON);
static as::RegisterGlobalProperty s_HIT_PLACE_BUTTON_FRONT("hit", "const as_s32 HIT_PLACE_BUTTON_FRONT", &HIT_PLACE_BUTTON_FRONT);
static as::RegisterGlobalProperty s_HIT_PLACE_HAMMER("hit", "const as_s32 HIT_PLACE_HAMMER", &HIT_PLACE_HAMMER);
static as::RegisterGlobalProperty s_HIT_PLACE_HAMMER_IMPACT_RANGE("hit", "const as_s32 HIT_PLACE_HAMMER_IMPACT_RANGE", &HIT_PLACE_HAMMER_IMPACT_RANGE);
static as::RegisterGlobalProperty s_HIT_PLACE_HAMMER_SHAKE_RANGE("hit", "const as_s32 HIT_PLACE_HAMMER_SHAKE_RANGE", &HIT_PLACE_HAMMER_SHAKE_RANGE);
static as::RegisterGlobalProperty s_HIT_PLACE_HAMMER_KAITEN("hit", "const as_s32 HIT_PLACE_HAMMER_KAITEN", &HIT_PLACE_HAMMER_KAITEN);
static as::RegisterGlobalProperty s_HIT_PLACE_PRESSED("hit", "const as_s32 HIT_PLACE_PRESSED", &HIT_PLACE_PRESSED);
static as::RegisterGlobalProperty s_HIT_PLACE_ALL_FOOT("hit", "const as_s32 HIT_PLACE_ALL_FOOT", &HIT_PLACE_ALL_FOOT);
static as::RegisterGlobalProperty s_HIT_PLACE_HIPATTACK("hit", "const as_s32 HIT_PLACE_HIPATTACK", &HIT_PLACE_HIPATTACK);
static as::RegisterGlobalProperty s_HIT_PLACE_HIPATTACK_IMPACT_RANGE("hit", "const as_s32 HIT_PLACE_HIPATTACK_IMPACT_RANGE", &HIT_PLACE_HIPATTACK_IMPACT_RANGE);
static as::RegisterGlobalProperty s_HIT_PLACE_HIPATTACK_SHAKE_RANGE("hit", "const as_s32 HIT_PLACE_HIPATTACK_SHAKE_RANGE", &HIT_PLACE_HIPATTACK_SHAKE_RANGE);
static as::RegisterGlobalProperty s_HIT_PLACE_JABARAJUMP_HEAD("hit", "const as_s32 HIT_PLACE_JABARAJUMP_HEAD", &HIT_PLACE_JABARAJUMP_HEAD);
static as::RegisterGlobalProperty s_HIT_PLACE_KOOPABREATH("hit", "const as_s32 HIT_PLACE_KOOPABREATH", &HIT_PLACE_KOOPABREATH);
static as::RegisterGlobalProperty s_HIT_PLACE_KOURAHIT("hit", "const as_s32 HIT_PLACE_KOURAHIT", &HIT_PLACE_KOURAHIT);
static as::RegisterGlobalProperty s_HIT_PLACE_NOKOTAROHIT("hit", "const as_s32 HIT_PLACE_NOKOTAROHIT", &HIT_PLACE_NOKOTAROHIT);
static as::RegisterGlobalProperty s_HIT_PLACE_WINDHIT("hit", "const as_s32 HIT_PLACE_WINDHIT", &HIT_PLACE_WINDHIT);
static as::RegisterGlobalProperty s_HIT_PLACE_BLASTHIT("hit", "const as_s32 HIT_PLACE_BLASTHIT", &HIT_PLACE_BLASTHIT);
static as::RegisterGlobalProperty s_HIT_PLACE_KOOPA2D_BODYHIT("hit", "const as_s32 HIT_PLACE_KOOPA2D_BODYHIT", &HIT_PLACE_KOOPA2D_BODYHIT);
static as::RegisterGlobalProperty s_HIT_PLACE_KOOPA2D_HEADHIT("hit", "const as_s32 HIT_PLACE_KOOPA2D_HEADHIT", &HIT_PLACE_KOOPA2D_HEADHIT);
static as::RegisterGlobalProperty s_HITOBJTYPE_NOOBJ("hit", "const as_s32 HITOBJTYPE_NOOBJ", &HITOBJTYPE_NOOBJ);
static as::RegisterGlobalProperty s_HITOBJTYPE_MOBJ("hit", "const as_s32 HITOBJTYPE_MOBJ", &HITOBJTYPE_MOBJ);
static as::RegisterGlobalProperty s_HITOBJTYPE_NPC("hit", "const as_s32 HITOBJTYPE_NPC", &HITOBJTYPE_NPC);
static as::RegisterGlobalProperty s_HITOBJTYPE_ENEMY("hit", "const as_s32 HITOBJTYPE_ENEMY", &HITOBJTYPE_ENEMY);
static as::RegisterGlobalProperty s_HITOBJTYPE_ITEM("hit", "const as_s32 HITOBJTYPE_ITEM", &HITOBJTYPE_ITEM);
static as::RegisterGlobalProperty s_HITOBJTYPE_PARTY("hit", "const as_s32 HITOBJTYPE_PARTY", &HITOBJTYPE_PARTY);
static as::RegisterGlobalProperty s_HITOBJTYPE_MAP("hit", "const as_s32 HITOBJTYPE_MAP", &HITOBJTYPE_MAP);
static as::RegisterGlobalProperty s_HITOBJTYPE_AREA("hit", "const as_s32 HITOBJTYPE_AREA", &HITOBJTYPE_AREA);
static as::RegisterGlobalProperty s_COL_FLAG_IGNORE_TOMEI("hit", "const as_u64 COL_FLAG_IGNORE_TOMEI", &COL_FLAG_IGNORE_TOMEI);
static as::RegisterGlobalProperty s_COL_FLAG_IGNORE_KAKURE("hit", "const as_u64 COL_FLAG_IGNORE_KAKURE", &COL_FLAG_IGNORE_KAKURE);
static as::RegisterGlobalProperty s_COL_FLAG_IGNORE_WATERSURFACE("hit", "const as_u64 COL_FLAG_IGNORE_WATERSURFACE", &COL_FLAG_IGNORE_WATERSURFACE);
static as::RegisterGlobalProperty s_COL_FLAG_IGNORE_OUTLINE("hit", "const as_u64 COL_FLAG_IGNORE_OUTLINE", &COL_FLAG_IGNORE_OUTLINE);
static as::RegisterGlobalProperty s_COL_FLAG_IGNORE_PLAYER_MASK("hit", "const as_u64 COL_FLAG_IGNORE_PLAYER_MASK", &COL_FLAG_IGNORE_PLAYER_MASK);
static as::RegisterGlobalProperty s_COL_FLAG_IGNORE_HAMMER_MASK("hit", "const as_u64 COL_FLAG_IGNORE_HAMMER_MASK", &COL_FLAG_IGNORE_HAMMER_MASK);
static as::RegisterGlobalProperty s_COL_FLAG_IGNORE_NPC_MASK("hit", "const as_u64 COL_FLAG_IGNORE_NPC_MASK", &COL_FLAG_IGNORE_NPC_MASK);
static as::RegisterGlobalProperty s_COL_FLAG_IGNORE_NPCWEAPON_MASK("hit", "const as_u64 COL_FLAG_IGNORE_NPCWEAPON_MASK", &COL_FLAG_IGNORE_NPCWEAPON_MASK);
static as::RegisterGlobalProperty s_COL_FLAG_IGNORE_PARTY_MASK("hit", "const as_u64 COL_FLAG_IGNORE_PARTY_MASK", &COL_FLAG_IGNORE_PARTY_MASK);
static as::RegisterGlobalProperty s_COL_FLAG_IGNORE_ITEM_MASK("hit", "const as_u64 COL_FLAG_IGNORE_ITEM_MASK", &COL_FLAG_IGNORE_ITEM_MASK);
static as::RegisterGlobalFunction s_ConvertReactionFlg("hit", asFUNCTION(ConvertReactionFlg), "u32 ConvertReactionFlg(int hit_place)");
static as::RegisterGlobalProperty s_COL_MATERIAL_PLAIN("hit", "const as_s32 COL_MATERIAL_PLAIN", &COL_MATERIAL_PLAIN);
static as::RegisterGlobalProperty s_COL_MATERIAL_TURF("hit", "const as_s32 COL_MATERIAL_TURF", &COL_MATERIAL_TURF);
static as::RegisterGlobalProperty s_COL_MATERIAL_GRASS("hit", "const as_s32 COL_MATERIAL_GRASS", &COL_MATERIAL_GRASS);
static as::RegisterGlobalProperty s_COL_MATERIAL_GRASS2("hit", "const as_s32 COL_MATERIAL_GRASS2", &COL_MATERIAL_GRASS2);
static as::RegisterGlobalProperty s_COL_MATERIAL_STONE("hit", "const as_s32 COL_MATERIAL_STONE", &COL_MATERIAL_STONE);
static as::RegisterGlobalProperty s_COL_MATERIAL_WOOD("hit", "const as_s32 COL_MATERIAL_WOOD", &COL_MATERIAL_WOOD);
static as::RegisterGlobalProperty s_COL_MATERIAL_WOODPLATE("hit", "const as_s32 COL_MATERIAL_WOODPLATE", &COL_MATERIAL_WOODPLATE);
static as::RegisterGlobalProperty s_COL_MATERIAL_METAL("hit", "const as_s32 COL_MATERIAL_METAL", &COL_MATERIAL_METAL);
static as::RegisterGlobalProperty s_COL_MATERIAL_METALPLATE("hit", "const as_s32 COL_MATERIAL_METALPLATE", &COL_MATERIAL_METALPLATE);
static as::RegisterGlobalProperty s_COL_MATERIAL_SAND("hit", "const as_s32 COL_MATERIAL_SAND", &COL_MATERIAL_SAND);
static as::RegisterGlobalProperty s_COL_MATERIAL_WATER("hit", "const as_s32 COL_MATERIAL_WATER", &COL_MATERIAL_WATER);
static as::RegisterGlobalProperty s_COL_MATERIAL_ICE("hit", "const as_s32 COL_MATERIAL_ICE", &COL_MATERIAL_ICE);
static as::RegisterGlobalProperty s_COL_MATERIAL_SNOW("hit", "const as_s32 COL_MATERIAL_SNOW", &COL_MATERIAL_SNOW);
static as::RegisterGlobalProperty s_COL_MATERIAL_CLOTHTHICK("hit", "const as_s32 COL_MATERIAL_CLOTHTHICK", &COL_MATERIAL_CLOTHTHICK);
static as::RegisterGlobalProperty s_COL_MATERIAL_GRAVEL("hit", "const as_s32 COL_MATERIAL_GRAVEL", &COL_MATERIAL_GRAVEL);
static as::RegisterGlobalProperty s_COL_MATERIAL_CONCRETETUBE("hit", "const as_s32 COL_MATERIAL_CONCRETETUBE", &COL_MATERIAL_CONCRETETUBE);
static as::RegisterGlobalProperty s_COL_MATERIAL_FLOWER("hit", "const as_s32 COL_MATERIAL_FLOWER", &COL_MATERIAL_FLOWER);
static as::RegisterGlobalProperty s_COL_MATERIAL_LEAF("hit", "const as_s32 COL_MATERIAL_LEAF", &COL_MATERIAL_LEAF);
static as::RegisterGlobalProperty s_COL_MATERIAL_SOIL("hit", "const as_s32 COL_MATERIAL_SOIL", &COL_MATERIAL_SOIL);
static as::RegisterGlobalProperty s_COL_MATERIAL_GLASS("hit", "const as_s32 COL_MATERIAL_GLASS", &COL_MATERIAL_GLASS);
static as::RegisterGlobalProperty s_COL_MATERIAL_PAPERTAPE("hit", "const as_s32 COL_MATERIAL_PAPERTAPE", &COL_MATERIAL_PAPERTAPE);
static as::RegisterGlobalProperty s_COL_MATERIAL_HOLE("hit", "const as_s32 COL_MATERIAL_HOLE", &COL_MATERIAL_HOLE);
static as::RegisterGlobalProperty s_COL_MATERIAL_TATAMI("hit", "const as_s32 COL_MATERIAL_TATAMI", &COL_MATERIAL_TATAMI);
static as::RegisterGlobalProperty s_COL_MATERIAL_POTTERY("hit", "const as_s32 COL_MATERIAL_POTTERY", &COL_MATERIAL_POTTERY);
static as::RegisterGlobalProperty s_COL_MATERIAL_LAVA("hit", "const as_s32 COL_MATERIAL_LAVA", &COL_MATERIAL_LAVA);
static as::RegisterGlobalProperty s_COL_MATERIAL_REALSOIL("hit", "const as_s32 COL_MATERIAL_REALSOIL", &COL_MATERIAL_REALSOIL);
static as::RegisterGlobalProperty s_COL_MATERIAL_REALICE("hit", "const as_s32 COL_MATERIAL_REALICE", &COL_MATERIAL_REALICE);
static as::RegisterGlobalProperty s_COL_MATERIAL_REALWATER("hit", "const as_s32 COL_MATERIAL_REALWATER", &COL_MATERIAL_REALWATER);
static as::RegisterGlobalProperty s_COL_MATERIAL_OIL("hit", "const as_s32 COL_MATERIAL_OIL", &COL_MATERIAL_OIL);
static as::RegisterGlobalProperty s_COL_MATERIAL_WATERSHALLOW("hit", "const as_s32 COL_MATERIAL_WATERSHALLOW", &COL_MATERIAL_WATERSHALLOW);
static as::RegisterGlobalProperty s_COL_MATERIAL_TREE("hit", "const as_s32 COL_MATERIAL_TREE", &COL_MATERIAL_TREE);
static as::RegisterGlobalProperty s_COL_MATERIAL_TREESLIM("hit", "const as_s32 COL_MATERIAL_TREESLIM", &COL_MATERIAL_TREESLIM);
static as::RegisterGlobalProperty s_COL_MATERIAL_PAMPASGRASS("hit", "const as_s32 COL_MATERIAL_PAMPASGRASS", &COL_MATERIAL_PAMPASGRASS);
static as::RegisterGlobalProperty s_COL_MATERIAL_SQUIDINK("hit", "const as_s32 COL_MATERIAL_SQUIDINK", &COL_MATERIAL_SQUIDINK);
static as::RegisterGlobalProperty s_COL_MATERIAL_TREEBIG("hit", "const as_s32 COL_MATERIAL_TREEBIG", &COL_MATERIAL_TREEBIG);
static as::RegisterGlobalProperty s_COL_MATERIAL_BUSH("hit", "const as_s32 COL_MATERIAL_BUSH", &COL_MATERIAL_BUSH);
static as::RegisterGlobalProperty s_COL_MATERIAL_WIRE("hit", "const as_s32 COL_MATERIAL_WIRE", &COL_MATERIAL_WIRE);
static as::RegisterGlobalProperty s_COL_MATERIAL_STONEPROCESS("hit", "const as_s32 COL_MATERIAL_STONEPROCESS", &COL_MATERIAL_STONEPROCESS);
static as::RegisterGlobalProperty s_COL_MATERIAL_CLOTH("hit", "const as_s32 COL_MATERIAL_CLOTH", &COL_MATERIAL_CLOTH);
static as::RegisterGlobalProperty s_COL_MATERIAL_GOLD("hit", "const as_s32 COL_MATERIAL_GOLD", &COL_MATERIAL_GOLD);
static as::RegisterGlobalProperty s_COL_MATERIAL_MUD("hit", "const as_s32 COL_MATERIAL_MUD", &COL_MATERIAL_MUD);
static as::RegisterGlobalProperty s_COL_MATERIAL_THORN("hit", "const as_s32 COL_MATERIAL_THORN", &COL_MATERIAL_THORN);
static as::RegisterGlobalProperty s_COL_MATERIAL_MAGICCIRCLE("hit", "const as_s32 COL_MATERIAL_MAGICCIRCLE", &COL_MATERIAL_MAGICCIRCLE);
static as::RegisterGlobalProperty s_COL_MATERIAL_SOILHARD("hit", "const as_s32 COL_MATERIAL_SOILHARD", &COL_MATERIAL_SOILHARD);
static as::RegisterGlobalProperty s_COL_MATERIAL_PLASTIC("hit", "const as_s32 COL_MATERIAL_PLASTIC", &COL_MATERIAL_PLASTIC);
static as::RegisterGlobalProperty s_COL_MATERIAL_CARDBOARD("hit", "const as_s32 COL_MATERIAL_CARDBOARD", &COL_MATERIAL_CARDBOARD);
static as::RegisterGlobalProperty s_COL_MATERIAL_METALCHAIN("hit", "const as_s32 COL_MATERIAL_METALCHAIN", &COL_MATERIAL_METALCHAIN);
static as::RegisterGlobalProperty s_COL_MATERIAL_CLOTHHARD("hit", "const as_s32 COL_MATERIAL_CLOTHHARD", &COL_MATERIAL_CLOTHHARD);
static as::RegisterGlobalProperty s_COL_MATERIAL_CLOTHSOFT("hit", "const as_s32 COL_MATERIAL_CLOTHSOFT", &COL_MATERIAL_CLOTHSOFT);
static as::RegisterGlobalProperty s_COL_MATERIAL_PAPER("hit", "const as_s32 COL_MATERIAL_PAPER", &COL_MATERIAL_PAPER);
static as::RegisterGlobalProperty s_COL_MATERIAL_PAPERTHICK("hit", "const as_s32 COL_MATERIAL_PAPERTHICK", &COL_MATERIAL_PAPERTHICK);
static as::RegisterGlobalProperty s_COL_MATERIAL_POTTERYBIG("hit", "const as_s32 COL_MATERIAL_POTTERYBIG", &COL_MATERIAL_POTTERYBIG);
static as::RegisterGlobalProperty s_COL_MATERIAL_RUBBER("hit", "const as_s32 COL_MATERIAL_RUBBER", &COL_MATERIAL_RUBBER);
static as::RegisterGlobalProperty s_COL_MATERIAL_METALFENCE("hit", "const as_s32 COL_MATERIAL_METALFENCE", &COL_MATERIAL_METALFENCE);
static as::RegisterGlobalProperty s_COL_MATERIAL_HIGHGRASS("hit", "const as_s32 COL_MATERIAL_HIGHGRASS", &COL_MATERIAL_HIGHGRASS);
static as::RegisterGlobalProperty s_COL_MATERIAL_BRICK("hit", "const as_s32 COL_MATERIAL_BRICK", &COL_MATERIAL_BRICK);
static as::RegisterGlobalProperty s_COL_MATERIAL_GENERICHARD("hit", "const as_s32 COL_MATERIAL_GENERICHARD", &COL_MATERIAL_GENERICHARD);
static as::RegisterGlobalProperty s_COL_MATERIAL_GENERICSOFT("hit", "const as_s32 COL_MATERIAL_GENERICSOFT", &COL_MATERIAL_GENERICSOFT);
static as::RegisterGlobalProperty s_COL_MATERIAL_JUNGLEGRASS("hit", "const as_s32 COL_MATERIAL_JUNGLEGRASS", &COL_MATERIAL_JUNGLEGRASS);
static as::RegisterGlobalProperty s_COL_MATERIAL_ASH("hit", "const as_s32 COL_MATERIAL_ASH", &COL_MATERIAL_ASH);
static as::RegisterGlobalProperty s_COL_MATERIAL_ROOFINGTILE("hit", "const as_s32 COL_MATERIAL_ROOFINGTILE", &COL_MATERIAL_ROOFINGTILE);
static as::RegisterGlobalProperty s_COL_MATERIAL_SPECIALUSAGE1("hit", "const as_s32 COL_MATERIAL_SPECIALUSAGE1", &COL_MATERIAL_SPECIALUSAGE1);
static as::RegisterGlobalProperty s_COL_MATERIAL_SPECIALUSAGE2("hit", "const as_s32 COL_MATERIAL_SPECIALUSAGE2", &COL_MATERIAL_SPECIALUSAGE2);
static as::RegisterGlobalProperty s_COL_MATERIAL_SPECIALUSAGE3("hit", "const as_s32 COL_MATERIAL_SPECIALUSAGE3", &COL_MATERIAL_SPECIALUSAGE3);
static as::RegisterGlobalProperty s_COL_MATERIAL_SPECIALUSAGE4("hit", "const as_s32 COL_MATERIAL_SPECIALUSAGE4", &COL_MATERIAL_SPECIALUSAGE4);
static as::RegisterGlobalProperty s_COL_MATERIAL_REALOIL("hit", "const as_s32 COL_MATERIAL_REALOIL", &COL_MATERIAL_REALOIL);
static as::RegisterGlobalProperty s_COL_MATERIAL_ROPE("hit", "const as_s32 COL_MATERIAL_ROPE", &COL_MATERIAL_ROPE);
static as::RegisterGlobalProperty s_COL_MATERIAL_MAGICCIRCLEICE("hit", "const as_s32 COL_MATERIAL_MAGICCIRCLEICE", &COL_MATERIAL_MAGICCIRCLEICE);
static as::RegisterGlobalProperty s_COL_MATERIAL_MOMIJI("hit", "const as_s32 COL_MATERIAL_MOMIJI", &COL_MATERIAL_MOMIJI);
static as::RegisterGlobalProperty s_COL_MATERIAL_VINYL("hit", "const as_s32 COL_MATERIAL_VINYL", &COL_MATERIAL_VINYL);
static as::RegisterGlobalProperty s_COL_MATERIAL_LEAFFALLEN("hit", "const as_s32 COL_MATERIAL_LEAFFALLEN", &COL_MATERIAL_LEAFFALLEN);
static as::RegisterGlobalProperty s_COL_MATERIAL_REPLICATE("hit", "const as_s32 COL_MATERIAL_REPLICATE", &COL_MATERIAL_REPLICATE);
static as::RegisterGlobalProperty s_COL_MATERIAL_BAMBOO("hit", "const as_s32 COL_MATERIAL_BAMBOO", &COL_MATERIAL_BAMBOO);
static as::RegisterGlobalProperty s_COL_MATERIAL_STRAW("hit", "const as_s32 COL_MATERIAL_STRAW", &COL_MATERIAL_STRAW);
static as::RegisterGlobalProperty s_COL_MATERIAL_ROOFINGTILEWOOD("hit", "const as_s32 COL_MATERIAL_ROOFINGTILEWOOD", &COL_MATERIAL_ROOFINGTILEWOOD);
static as::RegisterGlobalProperty s_COL_MATERIAL_METALCAN("hit", "const as_s32 COL_MATERIAL_METALCAN", &COL_MATERIAL_METALCAN);
static as::RegisterGlobalProperty s_COL_MATERIAL_METALCANSMALL("hit", "const as_s32 COL_MATERIAL_METALCANSMALL", &COL_MATERIAL_METALCANSMALL);
static as::RegisterGlobalProperty s_COL_MATERIAL_CLOTHEXTRATHICK("hit", "const as_s32 COL_MATERIAL_CLOTHEXTRATHICK", &COL_MATERIAL_CLOTHEXTRATHICK);
static as::RegisterGlobalProperty s_COL_MATERIAL_WETLAND("hit", "const as_s32 COL_MATERIAL_WETLAND", &COL_MATERIAL_WETLAND);
static as::RegisterGlobalProperty s_COL_MATERIAL_WATERRUNNING("hit", "const as_s32 COL_MATERIAL_WATERRUNNING", &COL_MATERIAL_WATERRUNNING);
static as::RegisterGlobalProperty s_COL_MATERIAL_HIGHGRASS2("hit", "const as_s32 COL_MATERIAL_HIGHGRASS2", &COL_MATERIAL_HIGHGRASS2);
static as::RegisterGlobalProperty s_COL_MATERIAL_MARIOOBJECT("hit", "const as_s32 COL_MATERIAL_MARIOOBJECT", &COL_MATERIAL_MARIOOBJECT);
static as::RegisterGlobalProperty s_COL_MATERIAL_GLASSBROKEN("hit", "const as_s32 COL_MATERIAL_GLASSBROKEN", &COL_MATERIAL_GLASSBROKEN);
static as::RegisterGlobalProperty s_COL_MATERIAL_ICENOSLIP("hit", "const as_s32 COL_MATERIAL_ICENOSLIP", &COL_MATERIAL_ICENOSLIP);
static as::RegisterGlobalProperty s_COL_MATERIAL_STONEPLATE("hit", "const as_s32 COL_MATERIAL_STONEPLATE", &COL_MATERIAL_STONEPLATE);
static as::RegisterGlobalProperty s_COL_MATERIAL_METALHOLLOW("hit", "const as_s32 COL_MATERIAL_METALHOLLOW", &COL_MATERIAL_METALHOLLOW);
static as::RegisterGlobalProperty s_COL_MATERIAL_METALHOLLOWBIG("hit", "const as_s32 COL_MATERIAL_METALHOLLOWBIG", &COL_MATERIAL_METALHOLLOWBIG);
static as::RegisterGlobalProperty s_COL_MATERIAL_METALHOLLOWSMALL("hit", "const as_s32 COL_MATERIAL_METALHOLLOWSMALL", &COL_MATERIAL_METALHOLLOWSMALL);
static as::RegisterGlobalProperty s_COL_MATERIAL_METALPIPE("hit", "const as_s32 COL_MATERIAL_METALPIPE", &COL_MATERIAL_METALPIPE);
static as::RegisterGlobalProperty s_COL_MATERIAL_METALPIPEBIG("hit", "const as_s32 COL_MATERIAL_METALPIPEBIG", &COL_MATERIAL_METALPIPEBIG);
static as::RegisterGlobalProperty s_COL_MATERIAL_METALPIPESMALL("hit", "const as_s32 COL_MATERIAL_METALPIPESMALL", &COL_MATERIAL_METALPIPESMALL);
static as::RegisterGlobalProperty s_COL_MATERIAL_WOODRATTLE("hit", "const as_s32 COL_MATERIAL_WOODRATTLE", &COL_MATERIAL_WOODRATTLE);
static as::RegisterGlobalProperty s_COL_MATERIAL_STONERATTLE("hit", "const as_s32 COL_MATERIAL_STONERATTLE", &COL_MATERIAL_STONERATTLE);
static as::RegisterGlobalProperty s_COL_MATERIAL_CLOTHTHICKHARD("hit", "const as_s32 COL_MATERIAL_CLOTHTHICKHARD", &COL_MATERIAL_CLOTHTHICKHARD);
static as::RegisterGlobalProperty s_COL_MATERIAL_LEAFFALLENWATER("hit", "const as_s32 COL_MATERIAL_LEAFFALLENWATER", &COL_MATERIAL_LEAFFALLENWATER);
static as::RegisterGlobalProperty s_COL_MATERIAL_CLOTHEXTRATHICKHARD("hit", "const as_s32 COL_MATERIAL_CLOTHEXTRATHICKHARD", &COL_MATERIAL_CLOTHEXTRATHICKHARD);
static as::RegisterGlobalProperty s_COL_MATERIAL_POTTERYRATTLE("hit", "const as_s32 COL_MATERIAL_POTTERYRATTLE", &COL_MATERIAL_POTTERYRATTLE);
static as::RegisterGlobalProperty s_COL_MATERIAL_PLANT("hit", "const as_s32 COL_MATERIAL_PLANT", &COL_MATERIAL_PLANT);
static as::RegisterGlobalProperty s_COL_MATERIAL_BRICKRATTLE("hit", "const as_s32 COL_MATERIAL_BRICKRATTLE", &COL_MATERIAL_BRICKRATTLE);
static as::RegisterGlobalProperty s_COL_MATERIAL_WATERDEEP("hit", "const as_s32 COL_MATERIAL_WATERDEEP", &COL_MATERIAL_WATERDEEP);
static as::RegisterGlobalProperty s_COL_MATERIAL_SOILSOFT("hit", "const as_s32 COL_MATERIAL_SOILSOFT", &COL_MATERIAL_SOILSOFT);
static as::RegisterGlobalProperty s_COL_MATERIAL_METALPLATETHIN("hit", "const as_s32 COL_MATERIAL_METALPLATETHIN", &COL_MATERIAL_METALPLATETHIN);
static as::RegisterGlobalProperty s_COL_MATERIAL_WATERSOAP("hit", "const as_s32 COL_MATERIAL_WATERSOAP", &COL_MATERIAL_WATERSOAP);
static as::RegisterGlobalProperty s_COL_MATERIAL_FLOWERCARPET("hit", "const as_s32 COL_MATERIAL_FLOWERCARPET", &COL_MATERIAL_FLOWERCARPET);
static as::RegisterGlobalProperty s_COL_MATERIAL_ASPARAGUS("hit", "const as_s32 COL_MATERIAL_ASPARAGUS", &COL_MATERIAL_ASPARAGUS);
static as::RegisterGlobalProperty s_COL_MATERIAL_VINEWONDER("hit", "const as_s32 COL_MATERIAL_VINEWONDER", &COL_MATERIAL_VINEWONDER);
static as::RegisterGlobalProperty s_COL_MATERIAL_HOLOGRAM("hit", "const as_s32 COL_MATERIAL_HOLOGRAM", &COL_MATERIAL_HOLOGRAM);
static as::RegisterGlobalProperty s_COL_MATERIAL_MELON("hit", "const as_s32 COL_MATERIAL_MELON", &COL_MATERIAL_MELON);
static as::RegisterGlobalProperty s_COL_MATERIAL_CONCRETEPLATE("hit", "const as_s32 COL_MATERIAL_CONCRETEPLATE", &COL_MATERIAL_CONCRETEPLATE);
static as::RegisterGlobalProperty s_COL_MATERIAL_SOILLITTLESOFT("hit", "const as_s32 COL_MATERIAL_SOILLITTLESOFT", &COL_MATERIAL_SOILLITTLESOFT);
static as::RegisterGlobalProperty s_COL_MATERIAL_TILE("hit", "const as_s32 COL_MATERIAL_TILE", &COL_MATERIAL_TILE);
static as::RegisterGlobalProperty s_COL_MATERIAL_CONCRETE("hit", "const as_s32 COL_MATERIAL_CONCRETE", &COL_MATERIAL_CONCRETE);
static as::RegisterGlobalProperty s_COL_MATERIAL_GOLDCOIN("hit", "const as_s32 COL_MATERIAL_GOLDCOIN", &COL_MATERIAL_GOLDCOIN);
static as::RegisterGlobalProperty s_COL_MATERIAL_LIQUIDSTICKY("hit", "const as_s32 COL_MATERIAL_LIQUIDSTICKY", &COL_MATERIAL_LIQUIDSTICKY);
static as::RegisterGlobalProperty s_COL_MATERIAL_ANOTHERDIMENSION("hit", "const as_s32 COL_MATERIAL_ANOTHERDIMENSION", &COL_MATERIAL_ANOTHERDIMENSION);
static as::RegisterGlobalFunction s_IsHammerHitNode("hit", asFUNCTION(IsHammerHitNode), "bool IsHammerHitNode(string& mesh_name)");
static as::RegisterGlobalFunction s_IsHammerHitAny("hit", asFUNCTION(IsHammerHitAny), "bool IsHammerHitAny()");
static as::RegisterGlobalFunction s_IsHammerSwingAny("hit", asFUNCTION(IsHammerSwingAny), "bool IsHammerSwingAny()");
static as::RegisterGlobalFunction s_IsPlayerHeadHitAny("hit", asFUNCTION(IsPlayerHeadHitAny), "bool IsPlayerHeadHitAny()");
static as::RegisterGlobalFunction s_IsPlayerFootHitAny("hit", asFUNCTION(IsPlayerFootHitAny), "bool IsPlayerFootHitAny()");
static as::RegisterGlobalFunction s_GetHammerHitNode("hit", asFUNCTION(GetHammerHitNode), "string GetHammerHitNode()");
static as::RegisterGlobalFunction s_GetHammerHitPos("hit", asFUNCTION(GetHammerHitPos), "math::Vec3 GetHammerHitPos()");
static as::RegisterGlobalFunction s_GetHammerHitNormal("hit", asFUNCTION(GetHammerHitNormal), "math::Vec3 GetHammerHitNormal()");
static as::RegisterGlobalFunction s_GetFootMaterial("hit", asFUNCTION(GetFootMaterial), "u32 GetFootMaterial(chr::Handle handle)");
static as::RegisterGlobalFunction s_IsHitChr("hit", asFUNCTIONPR(IsHitChr, (s32, as::string, s32, bool), bool), "bool IsHitChr( int hitplace, string col_name,  int targetHitObjType, bool begin_match = false )");
static as::RegisterGlobalFunction s_IsHitChr2("hit", asFUNCTIONPR(IsHitChr, (s32, as::string, bool), bool), "bool IsHitChr( int hitplace, string col_name, bool begin_match = false )");
static as::RegisterGlobalFunction s_IsHitChr3("hit", asFUNCTIONPR(IsHitChr, (as::string, bool), bool), "bool IsHitChr( string col_name, bool begin_match = false )");
static as::RegisterGlobalFunction s_IsHitChrHandle("hit", asFUNCTIONPR(IsHitChrHandle, (s32, wld::chr::ChrHandle), bool), "bool IsHitChrHandle(int hitplace, chr::Handle handle)");
static as::RegisterGlobalFunction s_IsHitChrHandle2("hit", asFUNCTIONPR(IsHitChrHandle, (wld::chr::ChrHandle), bool), "bool IsHitChrHandle(chr::Handle handle)");
static as::RegisterGlobalFunction s_CheckLineSegment("hit", asFUNCTIONPR(CheckLineSegment, (math::Vec3&, math::Vec3&, const math::Vec3&, const math::Vec3&, u64), bool), "bool CheckLineSegment(math::Vec3& out_normal, math::Vec3& out_hit_pos, const math::Vec3& start, const math::Vec3& end, as_u64 ignore_flag = 0)");
static as::RegisterGlobalFunction s_CheckDynamicCollisionLineSegment("hit", asFUNCTION(CheckDynamicCollisionLineSegment), "bool CheckDynamicCollisionLineSegment(math::Vec3& out_normal, math::Vec3& out_hit_pos, const math::Vec3& start, const math::Vec3& end, as_u64 ignore_flag = 0)");
static as::RegisterGlobalFunction s_CheckLineSegment2("hit", asFUNCTIONPR(CheckLineSegment, (as::string&, as::string&, math::Vec3&, math::Vec3&, s32&, const math::Vec3&, const math::Vec3&, u64), bool), "bool CheckLineSegment(string& name, string& mesh_name, math::Vec3& out_normal, math::Vec3& hit_pos, as_s32& material, const math::Vec3& start, const math::Vec3& end, as_u64 ignore_flag = 0)");
static as::RegisterGlobalFunction s_CheckLineSegmentLen("hit", asFUNCTIONPR(CheckLineSegmentLen, (const math::Vec3&, const math::Vec3&), f32), "f32 CheckLineSegmentLen(const math::Vec3& start, const math::Vec3& end)");
static as::RegisterGlobalFunction s_CheckLineSegmentLen2("hit", asFUNCTIONPR(CheckLineSegmentLen, (const math::Vec3&, const math::Vec3&, u64), f32), "f32 CheckLineSegmentLen(const math::Vec3& start, const math::Vec3& end, as_u64 ignore_flag)");
static as::RegisterGlobalFunction s_IsHitCollision("hit", asFUNCTIONPR(IsHitCollision, (const as::string&, const as::string&, s32), bool), "bool IsHitCollision(const string& mesh_owner, const string& mesh_name, int hitplace)");
static as::RegisterGlobalFunction s_IsHitCollision2("hit", asFUNCTIONPR(IsHitCollision, (wld::chr::ChrHandle, const as::string&, s32), bool), "bool IsHitCollision(chr::Handle mesh_owner, const string& mesh_name, int hitplace)");
static as::RegisterGlobalFunction s_GetHitMeshName("hit", asFUNCTIONPR(GetHitMeshName, (const as::string&, s32), as::string), "string GetHitMeshName(const string& mesh_owner, int hitplace)");
static as::RegisterGlobalFunction s_GetHitMeshName2("hit", asFUNCTIONPR(GetHitMeshName, (wld::chr::ChrHandle, s32), as::string), "string GetHitMeshName(chr::Handle mesh_owner, int hitplace)");
static as::RegisterGlobalFunction s_CheckHitWaterSurface("hit", asFUNCTION(CheckHitWaterSurface), "bool CheckHitWaterSurface(chr::Handle handle)");
static as::RegisterGlobalFunction s_SearchSafetyZone("hit", asFUNCTION(SearchSafetyZone), "bool SearchSafetyZone(const math::Vec3& base_pos, float length)");
static as::RegisterGlobalFunction s_GetSafetyZone("hit", asFUNCTIONPR(GetSafetyZone, (), math::Vec3), "math::Vec3 GetSafetyZone()");
static as::RegisterGlobalFunction s_GetSafetyZoneNum("hit", asFUNCTION(GetSafetyZoneNum), "int GetSafetyZoneNum()");
static as::RegisterGlobalFunction s_GetSafetyZone2("hit", asFUNCTIONPR(GetSafetyZone, (s32), math::Vec3), "math::Vec3 GetSafetyZone(int i)");
