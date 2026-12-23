// The script namespace `chr`: a character's collision (hit size and offset, hit checks, the map
// under and beside it, water surfaces).

#include <algorithm>
#include <vector>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/relay_point.h"
#include "collision/object/obj_root.h"
#include "collision/hit/shape_obj_ctrl.h"
#include "collision/hit/shape_obj_manager.h"
#include "global/c_collision_scene.h"
#include "math/vector.h"
#include "script/game.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/chr/hit_part.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/manager.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

/** The width of the character's hit shape. */
static f32 GetHitWidth(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitWidth;
}

/** The height of the character's hit shape. */
static f32 GetHitHeight(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitHeight;
}

/** The depth of the character's hit shape. */
static f32 GetHitDepth(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitDepth;
}

/** Sets the size of the character's hit shape. */
static void SetHitSize(ChrHandle handle, math::Vec3 v) {
    handle.unchecked()->setHitSize(v);
    as::Context::current()->done();
}

/** Sets how the character is pushed out of what it hits. */
static void SetHitCorrect(ChrHandle handle, s32 correct) {
    handle->m_HitCorrect = correct;
    as::Context::current()->done();
}

/** How the character is pushed out of what it hits. */
static s32 GetHitCorrect(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitCorrect;
}

/** Turns on the hit tests `flg`. */
static void HitcheckFlgOn(ChrHandle handle, u32 flg) {
    handle->m_HitCheckFlags |= flg;
    as::Context::current()->done();
}

/** Turns off the hit tests `flg`. */
static void HitcheckFlgOff(ChrHandle handle, u32 flg) {
    handle->m_HitCheckFlags &= ~flg;
    as::Context::current()->done();
}

/** Whether any of the hit tests `flg` is on. */
static bool HitcheckFlgCheck(ChrHandle handle, u32 flg) {
    as::Context::current()->done();
    return (handle->m_HitCheckFlags & flg) != 0;
}

/** Whether the last move had one of the results `flag`. */
static bool CheckHits(ChrHandle handle, s32 flag) {
    as::Context::current()->done();
    return (handle->m_HitResultFlags & flag) != 0;
}

/** The direction of the wall the character touched last. */
static const math::Vec3& GetHitMapSideNormal(ChrHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_HitMapSideNormal;
}

/** Where the character touched a wall last. */
static const math::Vec3& GetHitMapSidePos(ChrHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_HitMapSidePos;
}

/** The material of the wall the character touched last. */
static u32 GetHitMapSideMaterial(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_HitMapSideMaterial;
}

/** The flags of the map mesh the character touched. */
static u64 GetHitMapFlag(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_HitMapFlag;
}

/** The flags of the ground under the character. */
static u64 GetHitFootFlag(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_HitFootFlag;
}

/** Where the hit shape is, from the character. */
static math::Vec3 GetHitOffsetPos(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitOffsetPos;
}

/** The x of GetHitOffsetPos. */
static f32 GetHitOffsetPosX(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitOffsetPos.get_x();
}

/** The y of GetHitOffsetPos. */
static f32 GetHitOffsetPosY(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitOffsetPos.get_y();
}

/** The z of GetHitOffsetPos. */
static f32 GetHitOffsetPosZ(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_HitOffsetPos.get_z();
}

/** Sets how the character reacts when it is moved into something. */
static void SetHitMoveReaction(ChrHandle handle, s32 flag) {
    handle->m_HitMoveReaction = flag;
    as::Context::current()->done();
}

/** Turns the character's hits with others and with the map on. */
static void EnableHit(ChrHandle handle) {
    Chr* chr = handle.operator->();
    chr->m_HitShape->enabled = true;
    chr->setCheckToHitMap(true);
    as::Context::current()->done();
}

/** Turns the character's hits with others and with the map off. */
static void DisableHit(ChrHandle handle) {
    Chr* chr = handle.operator->();
    chr->m_HitShape->enabled = false;
    chr->setCheckToHitMap(false);
    as::Context::current()->done();
}

/** Marks the character's material as set by the script. */
static void OverrideMaterialSet(ChrHandle handle) {
    handle->m_OverrideMaterialSet = true;
    as::Context::current()->done();
}

/** Sets whether the character looks for a water surface. */
static void SetCheckMapWaterSurface(ChrHandle handle, bool enable) {
    handle->setCheckMapWaterSurface(enable);
    as::Context::current()->done();
}

/** Sets whether the character sticks to the ground. */
static void SetCheckMapAdhere(ChrHandle handle, bool enable) {
    handle->setCheckMapAdhere(enable);
    as::Context::current()->done();
}

/** The height of the water surface at the character. */
static f32 GetSurfaceHeight(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_SurfaceHeight;
}

/** Whether the surface at the character is water. */
static bool IsInWaterSurface_Water(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_SurfaceMaterial == wld::chr::SURFACE_WATER;
}

/** Whether the surface at the character is the second kind of water. */
static bool IsInWaterSurface_WaterSorp(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_SurfaceMaterial == wld::chr::SURFACE_WATER_SORP;
}

/** The material of the ground under the character. */
static u32 GetFootCollisionMaterial(ChrHandle handle) {
    as::Context::current()->done();
    return handle.operator->()->getFootMaterial();
}

/** Whether the character is at a water surface of either kind. */
static bool IsInWaterSurface(ChrHandle handle) {
    as::Context::current()->done();
    Chr* chr = handle.operator->();
    if (!chr->m_SurfaceFound) {
        return false;
    }
    s32 material = chr->m_SurfaceMaterial;
    return material == wld::chr::SURFACE_WATER || material == wld::chr::SURFACE_WATER_SORP;
}

/** The size of the character's hit shape. */
static math::Vec3 GetHitSize(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return math::Vec3(chr->m_HitWidth, chr->m_HitHeight, chr->m_HitDepth);
}

/** Lets the player hit the character's own shape. */
static void EnableHitShapeForPlayer(ChrHandle handle) {
    wld::chr::FindPart(handle.unchecked()->m_HitShape, ".")->setPlayerHit(true);
    as::Context::current()->done();
}

/** Keeps the player from hitting the character's own shape. */
static void DisableHitShapeForPlayer(ChrHandle handle) {
    wld::chr::FindPart(handle.unchecked()->m_HitShape, ".")->setPlayerHit(false);
    as::Context::current()->done();
}

/** Lets the character stop Mario's hammer. */
static void EnableStopHammer(ChrHandle handle) {
    Chr* chr = handle.unchecked();
    if (chr->isSeparateHammerHit()) {
        wld::chr::FindPart(chr->m_HitShape, "hammerhit")->reaction |= wld::chr::PART_REACTION_STOP_HAMMER;
    } else {
        wld::chr::FindPart(chr->m_HitShape, ".")->reaction |= wld::chr::PART_REACTION_STOP_HAMMER;
    }
    as::Context::current()->done();
}

/** Lets Mario's hammer go through the character. */
static void DisableStopHammer(ChrHandle handle) {
    Chr* chr = handle.unchecked();
    if (chr->isSeparateHammerHit()) {
        wld::chr::FindPart(chr->m_HitShape, "hammerhit")->reaction &= ~wld::chr::PART_REACTION_STOP_HAMMER;
    } else {
        wld::chr::FindPart(chr->m_HitShape, ".")->reaction &= ~wld::chr::PART_REACTION_STOP_HAMMER;
    }
    as::Context::current()->done();
}

/** Keeps the character from pushing others away. */
static void DisableChrPush(ChrHandle handle) {
    as::Context::current()->done();
    wld::chr::HitShape::Part* part = wld::chr::FindPart(handle.unchecked()->m_HitShape, ".");
    if (part->reactionActive) {
        part->reaction = 0;
    }
}

/** Whether the character does not push others away. */
static bool IsDisableChrPush(ChrHandle handle) {
    as::Context::current()->done();
    wld::chr::HitShape::Part* part = wld::chr::FindPart(handle.unchecked()->m_HitShape, ".");
    return part->isPushDisabled();
}

/** Whether the character's hit shape is on. */
static bool IsEnabledHit(ChrHandle handle) {
    as::Context::current()->done();
    wld::chr::HitShape* shape = handle->m_HitShape;
    return shape->isEnabled();
}

/** Looks for the ground under the character at once. */
static void ForceHitMapFoot(ChrHandle handle) {
    handle.unchecked()->forceHitMapFoot(false);
    as::Context::current()->done();
}

/** Whether `contact` is a touch of `target` at `place` that still lasts. */
static bool IsTouchingContact(wld::chr::HitShape::Contact* contact, s32 place, Chr* target) {
    if (contact->place != place || contact->state == wld::chr::HitShape::Contact::STATE_END ||
        contact->other == nullptr) {
        return false;
    }
    wld::chr::HitShape::Part::Shape* other = contact->other->shape;
    return other != nullptr && other->owner == target;
}

/** Whether a part of `shape` touches a part of `target` at hit place `place` this frame. */
static bool IsTouching(wld::chr::HitShape* shape, s32 place, Chr* target) {
    auto it = shape->contacts.begin();
    auto end = shape->contacts.end();
    if (it == end) {
        // FAKE: self-assignment: main compares two merged values at the end, with the begin
        // standing in for the end on the empty path.
        end = it;
    } else {
        do {
            if (IsTouchingContact(*it, place, target)) {
                break;
            }
            ++it;
        } while (it != end);
    }
    return it != end;
}

// Hit places 0x1a to 0x1f are where the player touches the character; 0x1a to 0x1d are tested
// against the partner that follows the player.
const s32 HIT_PLACE_PARTY_FIRST = 0x1a;
const s32 HIT_PLACE_PLAYER_FIRST = 0x1e;

/** Whether the character was hit at place `place` this frame (by the player, the partner or the map). */
static bool CheckHitPlaceFlgs(ChrHandle handle, s32 place) {
    Chr* toucher = wld::fld::g_Manager->m_PlayerManager->find("mario");
    Chr* chr = handle.get();
    as::Context::current()->done();
    if ((place & ~1) != HIT_PLACE_PLAYER_FIRST) {
        if (static_cast<u32>(place - HIT_PLACE_PARTY_FIRST) < 4) {
            toucher = wld::fld::g_Manager->m_PartyManager->m_Following;
        }
        if (toucher != chr) {
            return IsTouching(chr->m_HitShape, place, toucher);
        }
    }
    return (chr->m_DrawFlags >> (place & 0x1f)) & 1;
}

/** Whether `b` touches `a` at hit place `place` this frame. */
static bool CheckHitPlaceFlgsAtoB(ChrHandle a, ChrHandle b, s32 place) {
    Chr* chrA = a.get();
    Chr* chrB = b.get();
    as::Context::current()->done();
    return IsTouching(chrB->m_HitShape, place, chrA);
}

/** Gives the character the shape controller of kind `kind` (-1: none) and builds its hit shape again. */
static void SetHitShape(ChrHandle handle, s32 kind) {
    if (Chr* chr = handle.get()) {
        chr->m_HitShapeKind = kind;
        collision::hit::ShapeObjManager* shapes = g_Wld->m_ShapeObjManager;
        collision::hit::ShapeObjCtrl* ctrl =
            kind != -1 ? shapes->m_Ctrls[static_cast<u32>(kind)] : shapes->m_NoShapeCtrl;
        // wld::chr::HitObject describes the same object as collision::hit::ShapeObjCtrl.
        chr->m_HitObject = reinterpret_cast<wld::chr::HitObject*>(ctrl);
        chr->m_HitObject->setupShape(chr->m_HitShape, chr);
        chr->refreshHitShape();
    }
    as::Context::current()->done();
}

/**
 * The height of the floor under (x, z), searched from one unit above `y` down for `length` units; `y` when
 * there is none. The collision of the map's own mesh only (CollisionMap::m_Tree).
 */
inline f32 MapMeshHitY(CollisionWorld* world, const CollisionSegment& segment, f32 fallbackY) {
    struct RawResult {
        const void* m_Object;
        f32 m_Distance;
        u8 pad_c[0x10 - 0xc];
        const char* m_Shape;
        alignas(16) struct {
            u64 m_Attribute;
            u32 m_PartWord;
            u32 m_Face;
            u16 m_Mesh;
            u8 pad_12[0x18 - 0x12];
            f32 m_HitDistance;
            float32x4_t m_Normal;
            float32x4_t m_Pos;
            float32x4_t m_Contact;
        } m_Hit;
    } result;
    result.m_Object = nullptr;
    result.m_Distance = __FLT_MAX__;
    result.m_Shape = nullptr;
    result.m_Hit.m_Normal = vdupq_n_f32(0.0f);
    result.m_Hit.m_Pos = vdupq_n_f32(0.0f);
    result.m_Hit.m_Mesh = 0xfffe;
    CollisionMap* map = world->m_Scene;
    // FAKE: FAKE_VALUE: keeps `world->m_Scene` loaded before `m_Contact` zeroing (`stp [sp, #0xa0]`).
    FAKE_VALUE(map);
    result.m_Hit.m_Contact = vdupq_n_f32(0.0f);
    const collision::hit::CheckCTree* tree = map->m_Tree.get();
    if (tree != nullptr) {
        const FaceHitList* filter = nullptr;
        tree->checkSegmentScene(segment, reinterpret_cast<CollisionResult*>(&result), &filter, nullptr, 0, 0);
        if (result.m_Object != nullptr) {
            return vgetq_lane_f32(result.m_Hit.m_Pos, 1);
        }
    }
    return fallbackY;
}

/** The height of the ground under a point, looked for `length` far down. */
static f32 GetFloorHeight(f32 x, f32 y, f32 z, f32 length) {
    float32x4_t startV = vdupq_n_f32(0.0f);
    startV = vsetq_lane_f32(x, startV, 0);
    startV = vsetq_lane_f32(y + 1.0f, startV, 1);
    // FAKE: FAKE_VALUE_FP: keeps (x, y + 1.0f, 0, 0) built before `as::Context::current()`'s `cbz`.
    FAKE_VALUE_FP(startV);
    as::Context* context = as::Context::current();
    startV = vsetq_lane_f32(z, startV, 2);
    math::Vec3 start(startV);
    context->done();
    struct RawSegment {
        float32x4_t m_Start;
        float32x4_t m_End;
    } segment;
    segment.m_Start = start._v;
    segment.m_End = (start + math::Vec3Static::UnitY() * -length)._v;
    return MapMeshHitY(g_CollisionScene, *reinterpret_cast<const CollisionSegment*>(&segment), y);
}

/**
 * The placement of a character's collision object: wld::chr::HitShape is the unmapped view of a
 * collision::object::ObjRoot.
 */
static const math::Mtx43& ShapeMatrix(wld::chr::HitShape* shape) {
    return GetHitRoot(shape)->m_Matrix;
}

/** Whether the main parts of the two characters overlap. */
static bool HitCheck(ChrHandle a, ChrHandle b) {
    as::Context::current()->done();
    wld::chr::HitShape* shapeA = a->m_HitShape;
    wld::chr::HitShape* shapeB = b->m_HitShape;
    wld::chr::HitShape::Part* partA = wld::chr::FindPart(shapeA, ".");
    wld::chr::HitShape::Part* partB = wld::chr::FindPart(shapeB, ".");
    return partA->isHitting(partB, ShapeMatrix(shapeA), ShapeMatrix(shapeB));
}

/** Moves the hit shape against the character. */
static void SetHitOffsetPos(ChrHandle handle, math::Vec3 pos) {
    Chr* chr = handle.unchecked();
    chr->setHammerHitOffsetPos(pos);
    chr->m_HitOffsetPos.set_x(pos.get_x());
    chr->m_HitOffsetPos.set_y(pos.get_y());
    chr->m_HitOffsetPos.set_z(pos.get_z());
    as::Context::current()->done();
}

/** Lets the character be pushed again (partners keep their own push). */
static void EnableChrPush(ChrHandle handle) {
    as::Context::current()->done();
    // The slot's object; the serial number is not compared.
    u32 index = handle.m_Index;
    util::HandleSlot* slots = util::g_HandleSlots[handle.m_Type];
    Chr* chr = static_cast<Chr*>(slots[index].object);
    const wld::chr::ChrType* type = static_cast<const wld::chr::ChrType*>(chr->getDefaultParam());
    if (!type->isKindOf(wld::fld::party::Party::GetStaticType())) {
        wld::chr::HitShape::Part* part = wld::chr::FindPart(chr->m_HitShape, ".");
        if (part->reactionActive) {
            part->reaction = 0xffffffff;
        }
    }
}

/** Whether the character stands in the node `node` of the relay branch `branch`. */
static bool IsInBranch(ChrHandle handle, as::string& branch, as::string& node) {
    Chr* chr = handle.get();
    bool in = collision::hit::CheckBranch(chr, branch.c_str(), node.c_str());
    as::Context::current()->done();
    return in;
}

/** Whether the character hit last is a player. */
static bool IsHitChrPlayer(ChrHandle handle) {
    Chr* chr = handle.get();
    if (Chr* hit = chr->m_HitChr.get()) {
        if (wld::chr::DynamicCast<wld::fld::player::Player>(hit) != nullptr) {
            return true;
        }
    }
    as::Context::current()->done();
    return false;
}

/** The character hit last, or an empty handle. */
static ChrHandle GetHitChr(ChrHandle handle) {
    Chr* chr = handle.get();
    if (Chr* hit = chr->m_HitChr.get()) {
        return ChrHandle(hit);
    }
    as::Context::current()->done();
    return ChrHandle();
}

static as::RegisterGlobalFunction s_CheckHitPlaceFlgs("chr", asFUNCTION(CheckHitPlaceFlgs), "bool CheckHitPlaceFlgs(Handle handle, int hit_place)");
static as::RegisterGlobalFunction s_CheckHitPlaceFlgsAtoB("chr", asFUNCTION(CheckHitPlaceFlgsAtoB), "bool CheckHitPlaceFlgsAtoB(Handle handleA, Handle handleB, int hit_place)");
static as::RegisterGlobalFunction s_GetHitWidth("chr", asFUNCTION(GetHitWidth), "as_f32 GetHitWidth(Handle handle)");
static as::RegisterGlobalFunction s_GetHitHeight("chr", asFUNCTION(GetHitHeight), "as_f32 GetHitHeight(Handle handle)");
static as::RegisterGlobalFunction s_GetHitDepth("chr", asFUNCTION(GetHitDepth), "as_f32 GetHitDepth(Handle handle)");
static as::RegisterGlobalFunction s_GetHitSize("chr", asFUNCTION(GetHitSize), "math::Vec3 GetHitSize(Handle handle)");
static as::RegisterGlobalFunction s_SetHitSize("chr", asFUNCTION(SetHitSize), "void SetHitSize(Handle handle, math::Vec3 v)");
static as::RegisterGlobalFunction s_SetHitShape("chr", asFUNCTION(SetHitShape), "void SetHitShape(Handle handle, int shape)");
static as::RegisterGlobalFunction s_SetHitCorrect("chr", asFUNCTION(SetHitCorrect), "void SetHitCorrect(Handle handle, int correct)");
static as::RegisterGlobalFunction s_GetHitCorrect("chr", asFUNCTION(GetHitCorrect), "int GetHitCorrect(Handle handle)");
static as::RegisterGlobalFunction s_GetFloorHeight("chr", asFUNCTION(GetFloorHeight), "f32 GetFloorHeight(f32 x, f32 y, f32 z, f32 dist)");
static as::RegisterGlobalFunction s_HitcheckFlgOn("chr", asFUNCTION(HitcheckFlgOn), "void HitcheckFlgOn(Handle handle, u32 flg)");
static as::RegisterGlobalFunction s_HitcheckFlgOff("chr", asFUNCTION(HitcheckFlgOff), "void HitcheckFlgOff(Handle handle, u32 flg)");
static as::RegisterGlobalFunction s_HitcheckFlgCheck("chr", asFUNCTION(HitcheckFlgCheck), "bool HitcheckFlgCheck(Handle handle, u32 flg)");
static as::RegisterGlobalFunction s_HitCheck("chr", asFUNCTION(HitCheck), "bool HitCheck(Handle handle1, Handle handle2 )");
static as::RegisterGlobalFunction s_CheckHits("chr", asFUNCTION(CheckHits), "bool CheckHits(Handle handle, int flag)");
static as::RegisterGlobalFunction s_GetHitMapSideNormal("chr", asFUNCTION(GetHitMapSideNormal), "const math::Vec3& GetHitMapSideNormal(Handle handle)");
static as::RegisterGlobalFunction s_GetHitMapSidePos("chr", asFUNCTION(GetHitMapSidePos), "const math::Vec3& GetHitMapSidePos(Handle handle)");
static as::RegisterGlobalFunction s_GetHitMapSideMaterial("chr", asFUNCTION(GetHitMapSideMaterial), "as_u32 GetHitMapSideMaterial(Handle handle)");
static as::RegisterGlobalFunction s_GetHitMapFlag("chr", asFUNCTION(GetHitMapFlag), "u64 GetHitMapFlag(Handle handle)");
static as::RegisterGlobalFunction s_GetHitFootFlag("chr", asFUNCTION(GetHitFootFlag), "u64 GetHitFootFlag(Handle handle)");
static as::RegisterGlobalFunction s_GetFootCollisionMaterial("chr", asFUNCTION(GetFootCollisionMaterial), "as_u32 GetFootCollisionMaterial(Handle handle)");
static as::RegisterGlobalFunction s_GetHitOffsetPos("chr", asFUNCTION(GetHitOffsetPos), "math::Vec3 GetHitOffsetPos(Handle handle)");
static as::RegisterGlobalFunction s_GetHitOffsetPosX("chr", asFUNCTION(GetHitOffsetPosX), "as_f32 GetHitOffsetPosX(Handle handle)");
static as::RegisterGlobalFunction s_GetHitOffsetPosY("chr", asFUNCTION(GetHitOffsetPosY), "as_f32 GetHitOffsetPosY(Handle handle)");
static as::RegisterGlobalFunction s_GetHitOffsetPosZ("chr", asFUNCTION(GetHitOffsetPosZ), "as_f32 GetHitOffsetPosZ(Handle handle)");
static as::RegisterGlobalFunction s_SetHitOffsetPos("chr", asFUNCTION(SetHitOffsetPos), "void SetHitOffsetPos(Handle handle, math::Vec3 v)");
static as::RegisterGlobalFunction s_SetHitMoveReaction("chr", asFUNCTION(SetHitMoveReaction), "void SetHitMoveReaction(Handle handle, int flag)");
static as::RegisterGlobalFunction s_EnableHitShapeForPlayer("chr", asFUNCTION(EnableHitShapeForPlayer), "void EnableHitShapeForPlayer( Handle handle )");
static as::RegisterGlobalFunction s_DisableHitShapeForPlayer("chr", asFUNCTION(DisableHitShapeForPlayer), "void DisableHitShapeForPlayer( Handle handle )");
static as::RegisterGlobalFunction s_EnableStopHammer("chr", asFUNCTION(EnableStopHammer), "void EnableStopHammer( Handle handle )");
static as::RegisterGlobalFunction s_DisableStopHammer("chr", asFUNCTION(DisableStopHammer), "void DisableStopHammer( Handle handle )");
static as::RegisterGlobalFunction s_DisableChrPush("chr", asFUNCTION(DisableChrPush), "void DisableChrPush( Handle handle )");
static as::RegisterGlobalFunction s_EnableChrPush("chr", asFUNCTION(EnableChrPush), "void EnableChrPush( Handle handle )");
static as::RegisterGlobalFunction s_IsDisableChrPush("chr", asFUNCTION(IsDisableChrPush), "bool IsDisableChrPush( Handle handle )");
static as::RegisterGlobalFunction s_IsEnabledHit("chr", asFUNCTION(IsEnabledHit), "bool IsEnabledHit(Handle handle)");
static as::RegisterGlobalFunction s_EnableHit("chr", asFUNCTION(EnableHit), "void EnableHit(Handle handle)");
static as::RegisterGlobalFunction s_DisableHit("chr", asFUNCTION(DisableHit), "void DisableHit(Handle handle)");
static as::RegisterGlobalFunction s_IsInBranch("chr", asFUNCTION(IsInBranch), "bool IsInBranch(Handle handle, string& branch_node, string& check_node)");
static as::RegisterGlobalFunction s_OverrideMaterialSet("chr", asFUNCTION(OverrideMaterialSet), "void OverrideMaterialSet(Handle handle)");
static as::RegisterGlobalFunction s_SetCheckMapWaterSurface("chr", asFUNCTION(SetCheckMapWaterSurface), "void SetCheckMapWaterSurface(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetCheckMapAdhere("chr", asFUNCTION(SetCheckMapAdhere), "void SetCheckMapAdhere(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_IsInWaterSurface("chr", asFUNCTION(IsInWaterSurface), "bool IsInWaterSurface(Handle handle)");
static as::RegisterGlobalFunction s_GetSurfaceHeight("chr", asFUNCTION(GetSurfaceHeight), "float GetSurfaceHeight(Handle handle)");
static as::RegisterGlobalFunction s_IsInWaterSurface_Water("chr", asFUNCTION(IsInWaterSurface_Water), "bool IsInWaterSurface_Water(Handle handle)");
static as::RegisterGlobalFunction s_IsInWaterSurface_WaterSorp("chr", asFUNCTION(IsInWaterSurface_WaterSorp), "bool IsInWaterSurface_WaterSorp(Handle handle)");
static as::RegisterGlobalFunction s_IsHitChrPlayer("chr", asFUNCTION(IsHitChrPlayer), "bool IsHitChrPlayer(Handle handle)");
static as::RegisterGlobalFunction s_GetHitChr("chr", asFUNCTION(GetHitChr), "Handle GetHitChr(Handle handle)");
static as::RegisterGlobalFunction s_ForceHitMapFoot("chr", asFUNCTION(ForceHitMapFoot), "void ForceHitMapFoot(Handle handle)");
