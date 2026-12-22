// wld::fld::player::state::Damage, Fall and Hammer with Player's hammer members (updateHammerDir,
// updateHammerHit, endHammer, getMoveStickAngle) and HitShape::addCylinder: one unit in main
// (0x7100518400-0x710051c500, ended by its basic_string throw stub). Split from player.cpp.

#include "wld/chr/kind_cast.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/fld/player/gold_texture.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string_view>
#include "collision/dynamic_tuple.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/relay_point.h"
#include "collision/hit/result_area_hit.h"
#include "gfx/combine_albedo_scene.h"
#include "gfx/model_reflection_component.h"
#include "gfx/model_translucent_renderer.h"
#include "gfx/models/pera_chara.h"
#include "gfx/script_targets.h"
#include "wld/chr/color.h"
#include "wld/chr/pera_model.h"
#include "wld/chr/slit_model_ctrl.h"
#include "math/math.h"
#include "math/matrix.h"
#include "nn/util/util_MathEst.h"
#include "fade/fade.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/sound_signal.h"
#include "snd/effect_signal.h"
#include "sys/time/manager.h"
#include "wld/gfx_obj.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "wld/manager.h"
#include "wld/res/res_script.h"
#include "ui/hud/hud.h"
#include "wld/fld/player/handle.h"
#include "pouch/switch.h"
#include "wld/fld/data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/manager.h"
#include "collision/dbg/debug_flag.h"
#include "snd/data/data.h"
#include "snd/gogo_s.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/col/manager.h"
#include <random>
#include <vector>
#include "math/random.h"
#include "snd/actor.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "wld/chr/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "collision/hit/shape_obj.h"
#include "collision/hit/shape_obj_manager.h"
#include "collision/object/obj_root.h"
#include "collision/shape/shape.h"
#include "collision/special_functions.h"
#include "wld/fld/player/activate_shape.h"
#include "gfx/anim/anim_set.h"
#include "gfx/cam/viewproj.h"
#include "gfx/camera.h"
#include "gfx/grass_draw_obj.h"
#include "gfx/manager.h"
#include "gfx/models/batch_obj.h"
#include "math/angle.h"
#include "math/interp.h"
#include "snd/gobj.h"
#include "sys/system.h"
#include "wld/col/hammer_hit.h"
#include "eft/manager.h"
#include "msg/manager.h"
#include "msg/message.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "snd/voice.h"
#include "player_local.h"
#include "global/c_collision_scene.h"
#include "dbg/draw_manager.h"
#include "gfx/cam/viewproj.h"
#include "gfx/grass_draw_obj.h"
#include "nn/util/util_Color.h"
#include "wld/base/model.h"
#include "gfx/lct/locator.h"
#include "wld/fld/col/manager.h"
#include "math/angle.h"
#include "wld/res/manager.h"
#include "wld/cam/manager.h"
#include "collision/hit/relay_point.h"
#include "math/interp.h"
#include "collision/hit/check_c_tree.h"
#include "collision/mesh/mesh_data.h"
#include "wld/fld/player/hammer.h"
#include <limits>
#include "player_local.h"

namespace wld {
namespace fld {
namespace player {

namespace {

// One pair of shapes that met this frame, as HitShape lists them at 0x60.
struct HitContact {
    // What owns the other shape.
    struct Owner {
        std::string name;  // 0x0
        u8 pad_18[0x100 - 0x18];
        u16 flags;         // 0x100
    };
    // The other shape.
    struct Other {
        u8 pad_0[0x18];
        Owner* owner;  // 0x18
        u8 pad_20[0x80 - 0x20];
        s32 kind;      // 0x80: 0 for the meshes of the map
    };

    chr::HitShape::Part* part;                      // 0x0: the shape of this set
    Other* other;                                   // 0x8
    s32 type;                                       // 0x10
    ::util::DynamicTuple::DynamicTupleBase* results;  // 0x18
};

// HitShape as the hammer reads it.
struct HitShapeContacts {
    u8 pad_0[0x60];
    std::vector<HitContact*> contacts;  // 0x60
};

// HitShape::Part as the hammer reads it.
struct HammerPart {
    u8 pad_0[0x58];
    bool swingPassed;  // 0x58
};

const u16 HIT_OWNER_OBJECT_FLAGS = 0xc002;
const s32 HIT_CONTACT_TYPE_END = 3;

collision::result::ResultMeshHit* GetMeshHit(::util::DynamicTuple::DynamicTupleBase* results) {
    if (results == nullptr) {
        return nullptr;
    }
    return static_cast<::collision::result::ResultMeshHit*>(results->Get(typeid(::collision::result::ResultMeshHit)));
}

// Reads an unmapped f32 field from `g_CollisionParam` at byte `offset`.
static inline f32 ReadCollisionParamF32(size_t offset) {
    return *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(&g_CollisionParam) + offset);
}

// Reads an unmapped s32 field from `g_CollisionParam` at byte `offset`.
static inline s32 ReadCollisionParamS32(size_t offset) {
    return *reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(&g_CollisionParam) + offset);
}

static inline f32 ReadActionParamF32(size_t offset) {
    return *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(&g_ActionParam) + offset);
}


// The batch drawing the objects of `entry`.
static inline const gfx::models::BatchObj* GetGobjBatch(const gfx::GobjManager::ModelEntry& entry) {
    return reinterpret_cast<const gfx::models::BatchObj*>(entry.m_Model);
}

// Whether instance `idx` of `entry` is visible and not marked uncrushable (+0xc48 bit 0).
static inline bool CanCrushGobjInstance(const gfx::GobjManager::ModelEntry& entry, s32 idx) {
    if (GetGobjBatch(entry)->isHidden()) {
        return false;
    }
    gfx::ModelObj* source = GetGobjBatch(entry)->m_Source;
    if (source == nullptr || source->isHidden()) {
        return false;
    }
    if (!source->isShapeVisible(
            GetGobjBatch(entry)->m_Groups[GetGobjBatch(entry)->m_Instances[idx].m_Group].m_Shape)) {
        return false;
    }
    if (GetGobjBatch(entry)->m_Groups[GetGobjBatch(entry)->m_Instances[idx].m_Group].m_Flag) {
        return false;
    }
    const gfx::GobjGroup* groupData = entry.m_Owner->m_Groups[entry.m_GroupIndex].m_Data.get();
    if (groupData == nullptr) {
        return false;
    }
    return (*reinterpret_cast<const u8*>(reinterpret_cast<const u8*>(groupData) + 0xc48) & 1) == 0;
}

// Computes the world-space position of instance `idx` using its source model's shape matrix when present.
static inline math::Vec3 GetBatchInstanceWorldPos(const gfx::GobjManager::ModelEntry& entry, s32 idx) {
    const gfx::models::BatchObj* batch = GetGobjBatch(entry);
    const gfx::models::BatchObj::Instance& inst = batch->m_Instances[idx];
    float32x4x4_t bone = batch->m_Source != nullptr
                             ? batch->m_Source->getShapeMatrix(batch->m_Groups[inst.m_Group].m_Shape)._m
                             : nn::util::MatrixRowMajor4x3f::ConstantIdentity._m;
    return math::Vec3(nn::util::neon::VectorTransform(inst.m_Matrix._m.val[3], bone));
}

}  // namespace

// The hit shape's part `name`. FIXME: chr::HitShape is the collision::object::ObjRoot it wraps.
static inline chr::HitShape::Part* FindPart(chr::HitShape* shape, std::string_view name) {
    return reinterpret_cast<chr::HitShape::Part*>(
        reinterpret_cast<collision::object::ObjRoot*>(shape)->FindShape(name));
}

// FAKE: pouch::PouchData::getHammerLv's out-of-line copy (0x71002a7fa8). The header's definition is always_inline, but
// updateHammerHit calls it in three of its four branches; the \001 gives the declaration an IR name of its own, so the
// call is not inlined, for the same symbol (docs/FAKES.md).
s32 GetHammerLvOutOfLine(pouch::PouchData* pouch) __asm__("\001_ZN5pouch9PouchData11getHammerLvEv");

// FAKE: math::Quat::SetRotationArc under an IR name of its own, for the same reason: updateHammerHit calls it, ours
// inlines it (docs/FAKES.md).
math::Quat SetRotationArcOutOfLine(const math::Vec3& from, const math::Vec3& to)
    __asm__("\001_ZN4math4Quat14SetRotationArcERKNS_4Vec3ES3_");

// Four lanes picked by byte index (0-15 from `a`, 16-31 from `b`), two lanes per half (gfx's Lookup).
static inline float32x4_t LookupLanes(float32x4_t a, float32x4_t b, uint8x8_t low, uint8x8_t high) {
    uint8x16x2_t table = {{vreinterpretq_u8_f32(a), vreinterpretq_u8_f32(b)}};
    return vcombine_f32(vreinterpret_f32_u8(vqtbl2_u8(table, low)), vreinterpret_f32_u8(vqtbl2_u8(table, high)));
}

// The rotation matrix of a unit quaternion (the SDK's vectorised MatrixFromQuaternion, inlined here with the
// diagonal before the products, the statement order of ExponentialFog::calc's; math::Mtx43::MakeRotation's other
// order gives other registers).
static inline math::Mtx43 RotationFrom(const math::Quat& rot) {
    using namespace nn::util::neon;
    const uint32x4_t xyzMask = {0xffffffffu, 0xffffffffu, 0xffffffffu, 0u};
    const uint8x8_t swizzleYX = {4, 5, 6, 7, 0, 1, 2, 3};
    const uint8x8_t swizzleZZ = {8, 9, 10, 11, 8, 9, 10, 11};
    const float32x4_t ones = {1.0f, 1.0f, 1.0f, 0.0f};
    float32x4_t q = rot._v;
    float32x4_t xyz = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(q), xyzMask));
    float32x2_t yxxHigh = VectorSwizzle2(xyz, detail::SwizzleXW);
    float32x2_t yxxLow = VectorSwizzle2(xyz, swizzleYX);
    float32x4_t yxx = vcombine_f32(yxxLow, yxxHigh);
    float32x4_t zzy = VectorSwizzle(xyz, swizzleZZ, detail::SwizzleYW);
    float32x4_t squaresA = vmulq_f32(yxx, yxx);
    float32x4_t squaresB = vmulq_f32(zzy, zzy);
    squaresA = vaddq_f32(squaresA, squaresA);
    squaresB = vaddq_f32(squaresB, squaresB);
    float32x4_t diagonal = vsubq_f32(ones, vaddq_f32(squaresB, squaresA));
    float32x4_t yzx = VectorSwizzle(xyz, detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t zxy = VectorSwizzle(xyz, detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t products = vmulq_f32(yzx, xyz);
    float32x4_t withW = vmulq_laneq_f32(zxy, q, 3);
    products = vaddq_f32(products, products);
    withW = vaddq_f32(withW, withW);
    float32x4_t sums = vaddq_f32(products, withW);
    float32x4_t differences = vsubq_f32(products, withW);
    const uint8x8_t lastLow = {8, 9, 10, 11, 20, 21, 22, 23};
    const uint8x8_t lastHigh = {28, 29, 30, 31, 28, 29, 30, 31};
    const uint8x8_t mixedLow = {0, 1, 2, 3, 24, 25, 26, 27};
    const uint8x8_t mixedHigh = {16, 17, 18, 19, 4, 5, 6, 7};
    float32x4_t last = LookupLanes(sums, differences, lastLow, lastHigh);
    float32x4_t mixed = LookupLanes(sums, differences, mixedLow, mixedHigh);
    const uint8x8_t row0Low = {0, 1, 2, 3, 16, 17, 18, 19};
    const uint8x8_t row0High = {20, 21, 22, 23, 12, 13, 14, 15};
    const uint8x8_t row1Low = {24, 25, 26, 27, 4, 5, 6, 7};
    const uint8x8_t row1High = {28, 29, 30, 31, 12, 13, 14, 15};
    const uint8x8_t row2Low = {16, 17, 18, 19, 20, 21, 22, 23};
    const uint8x8_t row2High = {8, 9, 10, 11, 12, 13, 14, 15};
    float32x4x4_t m;
    m.val[0] = LookupLanes(diagonal, mixed, row0Low, row0High);
    m.val[1] = LookupLanes(diagonal, mixed, row1Low, row1High);
    m.val[2] = LookupLanes(diagonal, last, row2Low, row2High);
    m.val[3] = VectorZero();
    return math::Mtx43(m);
}

static void EmitGobjItem(const math::Vec3& pos);

namespace state {

struct HammerSwingAnime {
    const char* name;
    s32 frame;
};

static const HammerSwingAnime s_HammerSwingAnimes[3] = {
    {"ハンマーLv1", 15},
    {"ハンマーLv2", 15},
    {"ハンマーLv3", 15},
};

// The swing's shape on the player's hit shape.
static void AddSwingShape(Player* player, f32 hammerDir, f32 scale) {
    collision::object::ObjRoot* root = reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape);
    std::string name("hammer");
    // The swing is built with its angle and scale and copied in as SetShape's ReplaceShape would
    // place a default one (main stores both among the shape's other members), before the owner
    // takes it.
    collision::hit::ShapeObj* obj = new collision::hit::ShapeObj;
    user::HammerShape swing;
    swing.m_Yaw = hammerDir;
    swing.m_Scale = scale;
    obj->MarkChanged();
    obj->ClearShape();
    new (obj->m_Shape) user::HammerShape(swing);
    obj->m_ShapeKind = collision::hit::ShapeKindOf<user::HammerShape>::value;
    obj->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<user::HammerShape>::s_Instance;
    obj->MarkChanged();
    std::unique_ptr<collision::hit::ShapeObj> shape(obj);
    collision::hit::ShapeObj* added = root->m_Shapes.AddShape(std::move(shape));
    root->m_Changed = true;
    added->m_Name.assign(name.c_str(), name.size());
    added->m_Owner = root;
    root->m_Dirty = true;
    added->SetGroup(0x20);
    added->m_CollideMask = 0x4455a;
}

}  // namespace state

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {
namespace state {

// 0x7100518548
void Fall::enter(Player* player) {
    player->getStateManager()->updateJumpData();
    g_MoveWork.jumpPowerNow = g_MoveWork.jumpPower;
    // The base's getter: his own position (Player's is the follow position).
    g_MoveWork.waterBaseY = player->chr::Chr::getPosY();
    if (player->m_StatusFlags & chr::STATUS_GROUND) {
        static const math::Vec3 s_Zero(nn::util::Vector3f::ConstantZero);
        player->m_SystemCtrl->moveVec = s_Zero;
    }
    const chr::JumpData* data = player->m_Jump.data;
    std::memcpy(player->m_Jump.params, data->fallParams, sizeof(player->m_Jump.params));
    player->m_Jump.falling = true;
    player->m_Jump.step = 0.0f;
    player->m_StatusFlags = (player->m_StatusFlags & ~0x7u) | chr::STATUS_FALL;
    State* prev = player->m_StateManager->m_Prev;
    bool fromWalk = false;
    if (prev != nullptr && (prev->m_Id == STATE_WALK || prev->m_Id == STATE_RUN)) {
        player->m_FallFromWalk = true;
        if (player->m_HitObj != nullptr) {
            player->m_HitObj->fallFromWalk = true;
        }
        fromWalk = true;
        // Main passes a copy of the position (ldp/stp to the stack before the call).
        if (!col::FindHitShape("BB_HIT_FALL", math::Vec3(player->m_Position), 0.0f).empty()) {
            collision::hit::RelayTable& table = collision::hit::GetRelayTable();
            collision::hit::RelayPoint* found = nullptr;
            for (collision::hit::RelayPoint* point = table.m_Lists[1]; point != nullptr;
                 point = point->m_Next) {
                // The last point of the group, or the first one that stays (as in AirUp).
                if (point->m_Info->m_Group == 1) {
                    found = point;
                    if ((point->m_Flags & collision::hit::RELAY_FLAG_STAY) != 0) {
                        break;
                    }
                }
            }
            if (found != nullptr && player->isCountedFall()) {
                fromWalk = false;
            }
        }
    }
    if (!fromWalk) {
        player->m_FallFromWalk = false;
        if (player->m_HitObj != nullptr) {
            player->m_HitObj->fallFromWalk = false;
        }
    }
    if (IsKoopaSwimming(player)) {
        player->m_StateManager->change(STATE_WATER_DOWN);
    } else {
        player->m_StateManager->change(STATE_AIR_DOWN);
    }
}

// 0x7100518960
void Hammer::enter(Player* player) {
    // FAKE: the unused offset vector is declared first, without a constructor (no early zero
    // store), so its stack slot sits above the stick result's as in main.
    nn::util::Vector3f offset;
    player->m_Flags->action |= 0x2;
    wld::fld::player::Hammer* hammer = player->m_Hammer.get();
    hammer->reset();
    // The words the header does not name are written through their offsets (as in reset).
    u8* raw = reinterpret_cast<u8*>(hammer);
    *reinterpret_cast<u64*>(raw + 0x98) = 0;
    hammer->m_State = HAMMER_STATE_SWING;
    hammer->m_Frame = 0.0f;
    hammer->m_PrevFrame = 0.0f;
    hammer->m_EndFrame = 6.0f;
    hammer->m_SwingCount = 0;
    hammer->m_HitFrame = -1.0f;
    *reinterpret_cast<s32*>(raw + 0xa0) = 0;
    hammer->m_HitStep = 0;
    hammer->m_SwingTime = 0.0f;
    *reinterpret_cast<u64*>(raw + 0xd8) = 0;
    player->m_MoveSpeed = 0.0f;
    if (!g_Manager->m_DebugInfo.m_HammerTurn) {
        player->setDirFromCamera(true);
    }
    struct HammerDir {
        f32 angle;
        bool changed;
        f32 stickPower;
        f32 stickAngle;
        f32 pad[2];  // FAKE: 24 bytes, main's slot for the result (sp+8, below the offset's)
    } dir;
    player->updateHammerDir(reinterpret_cast<f32*>(&dir), true);
    player->m_SystemCtrl->stopTime = dir.stickPower;
    player->m_SystemCtrl->stickAngle = dir.stickAngle;
    player->m_Direction.setPeraType(10);
    player->m_SystemCtrl->hammerDir = dir.angle;
    player->m_Dir = dir.angle;
    s32 level = g_MoveWork.hammerLevel;
    if (level == 0) {
        level = pouch::g_PouchData->getHammerLv();
    }
    player->changeAnime(s_HammerSwingAnimes[level - 1].name, 0, 0.0f, false, false);

    // The swing's shape, in place of an old one.
    collision::object::ObjRoot* old = reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape);
    if (old->m_Shapes.RemoveShape("hammer")) {
        old->m_Changed = true;
    }
    f32 scale = player->m_Scale.get_x();
    f32 hammerDir = player->m_SystemCtrl->hammerDir;
    // FIXME: main moves a vector and does not use it.
    offset = math::Vec3(0.0f, 0.0f, 0.0f);
    math::MoveDir(static_cast<math::Vec3&>(offset), 2.5f, hammerDir);
    AddSwingShape(player, hammerDir, scale);
    m_Locked = true;
    m_EntersMapHit = false;
}

}  // namespace state

// 0x7100518cc0
void Hammer::reset() {
    // The words the header does not name are written through their offsets.
    u8* raw = reinterpret_cast<u8*>(this);
    m_State = HAMMER_STATE_NONE;
    m_Frame = 0.0f;
    m_PrevFrame = 0.0f;
    m_EndFrame = 0.0f;
    *reinterpret_cast<s32*>(raw + 0x10) = 0;
    m_Swinging = true;
    m_SwingCount = 0;
    m_HitFrame = 0.0f;
    *reinterpret_cast<f32*>(raw + 0x20) = -1.0f;
    m_HitKind = -1;
    m_HitOwner.assign("");
    *reinterpret_cast<u64*>(raw + 0x40) = 0;
    *reinterpret_cast<u16*>(raw + 0x48) = 0;
    m_HitNormal = math::Vec3::Zero();
    m_HitPos = math::Vec3::Zero();
    m_HitFrom = math::Vec3::Zero();
    m_HitTo = math::Vec3::Zero();
    *reinterpret_cast<s32*>(raw + 0x90) = 0;
    *reinterpret_cast<u64*>(raw + 0x98) = 0;
    *reinterpret_cast<s32*>(raw + 0xa0) = 0;
    *reinterpret_cast<s32*>(raw + 0xa4) = -1;
    *reinterpret_cast<u16*>(raw + 0x94) = 0;
    raw[0xa8] = 0;
    *reinterpret_cast<math::Vec3*>(raw + 0xb0) = math::Vec3::Zero();
    *reinterpret_cast<math::Vec3*>(raw + 0xc0) = math::Vec3::Zero();
    m_HitStep = 0;
    m_SwingTime = 0.0f;
    *reinterpret_cast<u64*>(raw + 0xd8) = 0;
    m_DamageTime = 0.0f;
    m_HitThrough = false;
    m_HitThroughDone = false;
    m_Kept = false;
    *reinterpret_cast<s32*>(raw + 0x100) = 0;
}

// 0x7100518f80
void Player::updateHammerDir(f32* angle, bool start) {
    struct HammerDir {
        f32 angle;
        bool changed;
        f32 stickPower;
        f32 stickAngle;
    };
    HammerDir* out = reinterpret_cast<HammerDir*>(angle);
    Manager* mgr = g_Manager;
    bool usePrevStick = m_SystemCtrl->hammerPrevStick || mgr->m_DebugInfo.m_HammerPrevStick;
    bool hammerTurn = mgr->m_DebugInfo.m_HammerTurn;
    bool hammerSide = mgr->m_DebugInfo.m_HammerSide;
    bool front = m_Direction.isFrontFace();
    f32 stopTime = m_SystemCtrl->stopTime;
    f32 stickAngle = m_SystemCtrl->stickAngle;
    f32 camAngle = m_ModelLoads.m_Model->getCamAngle();
    f32 dirAngle = m_Direction.m_TargetAngle;
    if (dirAngle >= 360.0f) {
        dirAngle = 720.0f - dirAngle;
    }
    f32 faceAngle = WrapAngle(camAngle + dirAngle);
    f32 relAngle = 0.0f;
    bool stickOn = (getKey().keys.hold & KEY_WALK) != 0;
    if (usePrevStick) {
        stickOn = m_SystemCtrl->stickOnPrev;
    }
    bool hasStopTime = stopTime > 0.0f;
    bool raw = !stickOn && hasStopTime;
    s32 input = hasStopTime || stickOn;
    FAKE_VALUE(input);  // FAKE: main keeps the word and tests it with cbnz
    f32 movePower = raw ? 0.0f : stopTime;
    f32 moveAngle = getMoveStickAngle(raw);
    f32 finalAngle;

    if (moveAngle < 0.0f && !m_LockHammerDir) {
        out->changed = false;
        goto face;
    }
    if (m_LockHammerDir) {
        raw = true;
        movePower = 0.0f;
    } else {
        out->changed = false;
        // FAKE: an even weight, not the compiler's 3/8 for a test against zero; main's registers need it.
        if (__builtin_expect_with_probability(input == 0, 1, 0.5)) {
            goto face;
        }
    }
    out->changed = true;

    {
        if (m_LockHammerDir) {
            stickAngle = m_HammerDir;
            FAKE_VALUE_FP(stickAngle);  // FAKE: a branch in main, not a select
        } else {
            stickAngle = moveAngle;
        }
        f32 cam2 = m_ModelLoads.m_Model->getCamAngle();
        f32 srcAngle = (!raw && usePrevStick) ? m_SystemCtrl->stickAnglePrev : stickAngle;
        relAngle = WrapAngle(srcAngle - cam2) + 0.0f;
        if (start) {
            FAKE_BARRIER();  // FAKE: keeps the two tests apart, for main's block order
            if (!m_LockHammerDir) {
                if (front) {
                    relAngle = std::fmin(std::fmax(relAngle, 90.0f), 270.0f);
                } else if (relAngle <= 180.0f) {
                    relAngle = std::min(relAngle, 90.0f);
                } else {
                    relAngle = std::max(relAngle, 270.0f);
                }
            }
        }

        f32 cosRel = nn::util::CosEst(nn::util::DegreeToRadian(relAngle));
        f32 cosMargin = nn::util::CosEst(nn::util::DegreeToRadian(mgr->m_DebugInfo.m_HammerPeraMargin));
        s32 side = (cosRel < -cosMargin) - (cosRel > cosMargin);
        f32 snapAngle;
        bool isFrontOrBack;
        s32 clampFlag;
        f32 base = cam2;
        if (side >= 0) {
            if (side == 0) {
                snapAngle = WrapAngle(cam2 + (relAngle < 180.0f ? 90.0f : 270.0f));
                isFrontOrBack = false;
                clampFlag = mgr->m_DebugInfo.m_HammerSideClamp;
                goto snapped;
            }
            base = cam2 + 180.0f;
        }
        snapAngle = WrapAngle(base);
        isFrontOrBack = true;
        clampFlag = mgr->m_DebugInfo.m_HammerFrontClamp;
    snapped:
        s32 noTurn = !hammerSide || isFrontOrBack;
        FAKE_VALUE2(noTurn, clampFlag);  // FAKE: main compares the word with 1, before the flag's load
        if (noTurn == 1 && !clampFlag) {
            finalAngle = 0.0f;
        } else {
            f32 limit = mgr->m_DebugInfo.m_HammerTurnLimit;
            f32 snapRel = WrapAngle((snapAngle + 0.0f) - cam2) + 0.0f;
            if (!clampFlag) {
                if (relAngle > 180.0f) {
                    relAngle = std::max(snapRel - limit, relAngle);
                } else {
                    relAngle = std::min(limit + snapRel, relAngle);
                }
            }
            (void)WrapAngle(relAngle - snapRel);
            finalAngle = WrapAngle(cam2 + relAngle) + 0.0f;
        }
    }
    goto done;

face:
    finalAngle = faceAngle + relAngle;
    if (hammerTurn && start && !front) {
        f32 step = mgr->m_DebugInfo.m_HammerTurnStep;
        f32 cam = m_ModelLoads.m_Model->getCamAngle();
        f32 diff = WrapAngle(finalAngle - cam) + 0.0f;
        finalAngle += (diff < 180.0f) ? -step : step;
    }
done:
    out->angle = finalAngle;
    out->stickPower = movePower;
    out->stickAngle = stickAngle;
}

namespace state {

// 0x710051964c
void Hammer::update(Player* player) {
    f32 delta = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    wld::fld::player::Hammer* hammer = player->m_Hammer.get();
    hammer->m_Swinging = false;
    f32 prev = hammer->m_Frame;
    hammer->m_Frame = prev + delta;
    hammer->m_PrevFrame = prev;
    {
        math::Vec3 headPos;
        player->getHammerHeadPos((hammer->m_HitFlags & HAMMER_HIT) ? hammer->m_HitFrame : hammer->m_Frame, &headPos);
        player->m_SystemCtrl->hammerHeadPos.set_x(headPos.get_x());
        player->m_SystemCtrl->hammerHeadPos.set_y(headPos.get_y());
        player->m_SystemCtrl->hammerHeadPos.set_z(headPos.get_z());
    }

    if (!player->m_SystemCtrl->hammerPrevStick && !g_Manager->m_DebugInfo.m_HammerPrevStick) {
        bool hit = (hammer->m_HitFlags & HAMMER_HIT) != 0;
        bool turn = hammer->m_Frame < g_Manager->m_DebugInfo.m_HammerTurnFrame && !hit;
        if (turn) {
            struct HammerDir {
                f32 angle;
                bool changed;
                f32 stickPower;
                f32 stickAngle;
                f32 pad[2];  // FAKE: 24 bytes, main's slot for the result (as in Hammer::init)
            } dir;
            player->updateHammerDir(reinterpret_cast<f32*>(&dir), false);
            player->m_SystemCtrl->stopTime = dir.stickPower;
            player->m_SystemCtrl->stickAngle = dir.stickAngle;
            if (dir.changed) {
                player->m_SystemCtrl->stickOnPrev = player->m_SystemCtrl->stickOn;
                player->m_SystemCtrl->stickAnglePrev = player->m_SystemCtrl->stickAngle;
                f32 stick = player->getMoveStickAngle(false);
                if (stick >= 0.0f) {
                    player->m_SystemCtrl->stickAngle = stick;
                }
                math::Vec3 stickVec = player->m_SystemCtrl->stick;
                PlayerKey& key = player->getKey();
                bool active = (key.keys.hold & KEY_WALK) != 0 && (key.disabled & KEY_WALK) == 0;
                f32 sx = active ? stickVec.get_x() : 0.0f;
                f32 sy = active ? stickVec.get_y() : 0.0f;
                f32 len = (sx != 0.0f || sy != 0.0f) ? std::sqrt(sx * sx + sy * sy) : 0.0f;
                const StickParam* param = player->m_StickParam.get();
                bool on = len >= param->runLevel || len >= param->walkLevel;
                if (on) {
                    player->m_SystemCtrl->lastStick._v[0] = sx;
                    player->m_SystemCtrl->lastStick._v[1] = sy;
                    player->m_SystemCtrl->stopTime = g_ActionParam.stopTime;
                } else if (player->m_SystemCtrl->stopTime > 0.0f) {
                    player->m_SystemCtrl->stopTime -= sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
                    player->m_SystemCtrl->stopTime = std::fmax(player->m_SystemCtrl->stopTime, 0.0f);
                }
                player->m_SystemCtrl->stickOn = on;
                player->m_SystemCtrl->hammerDir = dir.angle;
                player->m_Dir = dir.angle;
                player->m_Hammer->m_Swinging = true;
                if (!hammer->m_AnimeStarted) {
                    s32 level = g_MoveWork.hammerLevel;
                    if (level == 0) {
                        level = pouch::g_PouchData->getHammerLv();
                    }
                    player->changeAnime(s_HammerSwingAnimes[level - 1].name, 0, 0.0f, true, true);
                }
            }
        }
    }

    hammer->m_SwingCount++;
    math::Vec3 headPos2;
    wld::fld::player::Hammer* h2 = player->m_Hammer.get();
    player->getHammerHeadPos((h2->m_HitFlags & HAMMER_HIT) ? h2->m_HitFrame : h2->m_Frame, &headPos2);
    player->m_SystemCtrl->hammerHeadPos.set_x(headPos2.get_x());
    player->m_SystemCtrl->hammerHeadPos.set_y(headPos2.get_y());
    player->m_SystemCtrl->hammerHeadPos.set_z(headPos2.get_z());

    wld::fld::player::Hammer* h3 = player->m_Hammer.get();
    if ((h3->m_State < HAMMER_STATE_STOP || (h3->m_HitFlags & HAMMER_HIT)) && h3->m_HitFrame >= 0.0f &&
        h3->m_Frame >= h3->m_HitFrame) {
        if (h3->m_State <= HAMMER_STATE_HIT) {
            player->m_ModelLoads.m_Model->setAnimeFrame(h3->m_HitFrame, 0);
        }
        player->m_ModelLoads.m_Model->setAnimeFrame(h3->m_HitFrame, 1);
    }

    f32 endFrame = hammer->m_HitFrame + static_cast<f32>(g_ActionParam.hammerEndFrames) * 2.0f;
    if (hammer->m_State == HAMMER_STATE_END && hammer->m_Frame >= endFrame &&
        !(player->m_StopWait->keepFlags & STOP_KEEP_HAMMER)) {
        if (!hammer->m_Kept) {
            hammer->m_State = HAMMER_STATE_NONE;
        }
    }
    bool hitStop = (hammer->m_HitFlags & HAMMER_HIT) &&
                   (hammer->m_HitKind == 1 || hammer->m_HitKind == 2 || hammer->m_HitKind == 4);
    bool blocked = (player->m_StopWait->keepFlags & STOP_KEEP_HAMMER) || hammer->m_Kept ||
                   player->m_Hammer->m_State != HAMMER_STATE_NONE;
    bool onGround = player->isOnGround();
    if (!hitStop && !onGround) {
        m_Locked = false;
        if ((player->m_StopWait->keepFlags & STOP_KEEP_HAMMER) || hammer->m_Kept) {
            player->m_StopWait->keepFlags &= ~STOP_KEEP_HAMMER;
            hammer->m_Kept = false;
        }
        player->m_StateManager->change(STATE_FALL);
    } else if (!blocked) {
        m_Locked = false;
        player->m_StateManager->change(STATE_STAY);
    }

    collision::hit::ShapeObj* shape =
        reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape)->FindShape("hammer");
    shape->MarkChanged();
    user::HammerShape& hammerShape = shape->GetShape<user::HammerShape>();
    hammerShape.m_EndFrame = hammer->m_Frame;
    if (hammerShape.pad_28 != 0) {
        hammerShape.pad_28 = 0;
    } else {
        hammerShape.m_StartFrame = hammer->m_PrevFrame;
    }
    hammerShape.m_Yaw = player->m_SystemCtrl->hammerDir;
    hammerShape.m_Scale = player->m_Scale.get_x();
    hammerShape.m_PassThrough = hammer->m_HitThroughDone;
    if (player->m_Hammer->m_Swinging) {
        hammerShape.m_ReachedFrame = 0.0f;
    }
    player->m_MoveSpeed = 0.0f;
    player->getStateManager()->updateGroundMove();
    hammer->m_DamageTime -= delta;
    if (hammer->m_DamageTime <= 0.0f) {
        reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape)->FindShape("hammer_damage")->m_Enabled =
            false;
    }
}

}  // namespace state

// 0x7100519ed0
void Player::updateHammerHit() {
    Hammer* hammer = m_Hammer.get();
    if (hammer->m_Silent && !hammer->m_SilentStarted) {
        hammer->m_SilentStarted = true;
    }
    chr::HitShape::Part* hammerPart = FindPart(m_HitShape, "hammer");
    HitShapeContacts* shape = reinterpret_cast<HitShapeContacts*>(m_HitShape);
    u32 hit = 0;  // a word, 0 or 1: main keeps it as one through the loop
    bool passed = false;
    u8 attribute = 0;
    for (std::vector<HitContact*>::iterator it = shape->contacts.begin(); it != shape->contacts.end(); ++it) {
        HitContact* contact = *it;
        if (contact->part != hammerPart || contact->type == HIT_CONTACT_TYPE_END || contact->results == nullptr) {
            continue;
        }
        ::wld::col::hammerHitResult* result =
            static_cast<::wld::col::hammerHitResult*>(contact->results->Get(typeid(::wld::col::hammerHitResult)));
        ::collision::result::ResultMeshHit* mesh = GetMeshHit(contact->results);
        if (result == nullptr) {
            continue;
        }
        hammerPart->getRadius();
        hammer->m_HitPos.set_x(result->pos.get_x());
        hammer->m_HitPos.set_y(result->pos.get_y());
        hammer->m_HitPos.set_z(result->pos.get_z());
        hammer->m_HitNormal.set_x(result->normal.get_x());
        hammer->m_HitNormal.set_y(result->normal.get_y());
        hammer->m_HitNormal.set_z(result->normal.get_z());
        hammer->m_HitFrom.set_x(result->from.get_x());
        hammer->m_HitFrom.set_y(result->from.get_y());
        hammer->m_HitFrom.set_z(result->from.get_z());
        hammer->m_HitTo.set_x(result->to.get_x());
        hammer->m_HitTo.set_y(result->to.get_y());
        hammer->m_HitTo.set_z(result->to.get_z());
        hammer->m_HitFrame = result->frame;
        if (mesh != nullptr) {
            hammer->m_HitNode = mesh->node;
        }
        if (contact->other->owner != nullptr && (contact->other->owner->flags & HIT_OWNER_OBJECT_FLAGS)) {
            hammer->m_HitKind = HAMMER_HIT_KIND_OBJECT;
            hammer->m_HitOwner = (*it)->other->owner->name;
        }
        if (contact->other->kind == 0) {
            hammer->m_HitKind = HAMMER_HIT_KIND_MESH;
            ::collision::result::ResultMeshHit* meshHit = GetMeshHit(contact->results);
            attribute = meshHit != nullptr ? *reinterpret_cast<const u8*>(&meshHit->attribute) : 0;
        }
        u32 reached = 0;
        FAKE_VALUE(reached);  // FAKE: keeps the zero before the tests (docs/FAKES.md).
        if (!(hit & 1) && hammer->m_SwingTime != 0.0f) {
            reached = (hammer->m_HitFrame - ReadCollisionParamF32(0x100)) <= hammer->m_SwingTime;
        }
        if (!result->passes || reached) {
            hammer->m_HitFlags |= HAMMER_HIT;
            hammer->m_HitStep = 2;
            FindPart(m_HitShape, "hammer")->enabled = false;
        } else {
            reinterpret_cast<HammerPart*>(hammerPart)->swingPassed = true;
            hammer->m_SwingTime = hammer->m_SwingTime < result->frame ? result->frame : hammer->m_SwingTime;
            ::collision::result::ResultMeshHit* meshHit = GetMeshHit(contact->results);
            u64 flags = meshHit != nullptr ? meshHit->flags : 0;
            hammer->m_HitThrough = (flags >> 31) & 1;
            passed = true;
        }
        hit = 1;
    }
    // FAKE: the odds keep the hit's block first (docs/FAKES.md).
    if (__builtin_expect_with_probability(hit & 1, 1, 0.51)) {
        m_SystemCtrl->hammerHitAttribute = attribute;
        snd::Handle& signal = m_ModelLoads.m_Model.get()->m_SoundSignal;
        if (signal.isValid()) {
            snd::SoundSignal::Stop(signal.Get<snd::SoundSignal>(), 0.0f);
        }
    } else {
        chr::HitShape::Part* shake = FindPart(m_HitShape, "hammer_shake");
        if (shake->reactionActive) {
            shake->enabled = false;
        }
        chr::HitShape::Part* impact = FindPart(m_HitShape, "hammer_impact");
        if (impact->reactionActive) {
            impact->enabled = false;
        }
    }
    if (hammer->m_State == HAMMER_STATE_NONE) {
        return;
    }
    {
        math::Vec3 headPos;
        getHammerHeadPos((m_Hammer->m_HitFlags & HAMMER_HIT) ? m_Hammer->m_HitFrame : m_Hammer->m_Frame, &headPos);
        m_SystemCtrl->hammerHeadPos.set_x(headPos.get_x());
        m_SystemCtrl->hammerHeadPos.set_y(headPos.get_y());
        m_SystemCtrl->hammerHeadPos.set_z(headPos.get_z());
    }

    Hammer* swing = m_Hammer.get();
    f32 toFrame = swing->m_Frame;
    if (swing->m_HitFrame >= 0.0f) {
        toFrame = std::min(toFrame, swing->m_HitFrame);
    }
    s32 startStep = std::max(0, static_cast<s32>(std::ceil(swing->m_PrevFrame * 4.0f)));
    s32 endStep = std::max(0, static_cast<s32>(std::ceil(toFrame * 4.0f)));
    for (s32 step = startStep; step <= endStep && step < 25; step++) {
        f32 angle = -nn::util::DegreeToRadian(m_Dir - 90.0f);
        math::Mtx43 rotation = math::Mtx43::Identity();
        rotation.SetRotate(math::Vec3(0.0f, angle, 0.0f));
    }

    u32 stopped = 0;
    FAKE_VALUE(stopped);  // FAKE: one zero before the tests, not one per branch (docs/FAKES.md).
    f32 endFrame = hammer->m_EndFrame;
    f32 frame = hammer->m_Frame;
    u32 hitFlags = hammer->m_HitFlags;
    if ((hitFlags & HAMMER_HIT) && (hammer->m_HitKind == 1 || hammer->m_HitKind == 2 || hammer->m_HitKind == 4)) {
        if (hammer->m_State < HAMMER_STATE_STOP) {
            hammer->m_State = HAMMER_STATE_STOP;
        }
        if (frame < hammer->m_HitFrame) {
            Hammer* current = m_Hammer.get();
            if ((current->m_State < HAMMER_STATE_STOP || (current->m_HitFlags & HAMMER_HIT)) &&
                current->m_HitFrame >= 0.0f && current->m_Frame >= current->m_HitFrame) {
                if (current->m_State < HAMMER_STATE_STOP) {
                    setAnimeFrame(current->m_HitFrame, 0);
                }
                m_ModelLoads.m_Model->setAnimeFrame(current->m_HitFrame, 1);
            }
        }
        stopped = 1;
    }
    if ((hit & 1) || passed) {
        setSlideVec(math::Vec3Static::Zero());
        setSlideVec(math::Vec3Static::Zero());
    }
    // FAKE: one 0.5 for the swing, the slope and the damage radius (docs/FAKES.md).
    s32 state = hammer->m_State;
    // FAKE: one 0.5 for the swing, the slope and the damage radius (docs/FAKES.md).
    FAKE_USE_FP_VOLATILE(0.5f);
    FAKE_VALUE(hitFlags);  // FAKE: the flag is masked again below (docs/FAKES.md).
    bool triggerHit = stopped != 0;
    switch (state) {
    case HAMMER_STATE_SWING:
        if (hammer->m_HitThrough) {
            hammer->m_HitThrough = false;
            hammer->m_HitThroughDone = true;
            triggerHit = true;
            break;
        }
        if (passed) {
            triggerHit = true;
            break;
        }
        if (!(hitFlags & HAMMER_HIT)) {
            if (!(frame >= endFrame)) {
                break;
            }
            hammer->m_HitFrame = endFrame * 0.5f;
        }
        hammer->m_State = HAMMER_STATE_HIT;
        // fallthrough
    case HAMMER_STATE_HIT:
        if (hammer->m_Frame >= hammer->m_HitFrame) {
            u32 landed = hitFlags & HAMMER_HIT;
            s32 next = HAMMER_STATE_STOP;
            FAKE_VALUE2(landed, next);  // FAKE: main's mask, constant, `orr`, store order (docs/FAKES.md).
            hammer->m_State = next;
            triggerHit = ((stopped | landed >> 2) & 1) != 0;
        }
        break;
    case HAMMER_STATE_STOP:
        hammer->m_State = HAMMER_STATE_END;
        triggerHit = (stopped & 1) != 0;
        break;
    default:
        break;
    }

    if (triggerHit) {
        if (!hammer->m_Silent) {
            f32 hitFrame = hammer->m_HitFrame;
            std::string stopAnime("");
            f32 threshMin;
            f32 threshMid;
            f32 threshMax;
            chr::PeraCalculator* pera = m_Direction.m_Pera.get();
            if (pera != nullptr && (pera->getSide() == 4 || pera->getSide() == 5)) {
                threshMin = 3.0f;
                threshMid = 3.8f;
                threshMax = 4.8f;
            } else {
                threshMin = 2.5f;
                threshMid = 3.1f;
                threshMax = 5.0f;
            }
            static const std::string_view s_StopAnims4[3] = {
                "ハンマーLv1停止4",
                "ハンマーLv2停止4",
                "ハンマーLv3停止4",
            };
            static const std::string_view s_StopAnims3[3] = {
                "ハンマーLv1停止3",
                "ハンマーLv2停止3",
                "ハンマーLv3停止3",
            };
            static const std::string_view s_StopAnims25[3] = {
                "ハンマーLv1停止25",
                "ハンマーLv2停止25",
                "ハンマーLv3停止25",
            };
            static const std::string_view s_StopAnims2[3] = {
                "ハンマーLv1停止2",
                "ハンマーLv2停止2",
                "ハンマーLv3停止2",
            };
            MoveWork* moveWork = &g_MoveWork;
            if (hitFrame >= threshMax) {
                s32 lv = moveWork->hammerLevel;
                if (lv == 0) {
                    lv = pouch::g_PouchData->getHammerLv();
                }
                stopAnime.assign(s_StopAnims4[lv - 1].data(), s_StopAnims4[lv - 1].size());
            } else if (hitFrame >= threshMid) {
                s32 lv = moveWork->hammerLevel;
                if (lv == 0) {
                    lv = GetHammerLvOutOfLine(pouch::g_PouchData);
                }
                stopAnime.assign(s_StopAnims3[lv - 1].data(), s_StopAnims3[lv - 1].size());
            } else if (hitFrame >= threshMin &&
                       *reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(moveWork) + 0x90)) {
                s32 lv = moveWork->hammerLevel;
                if (lv == 0) {
                    lv = GetHammerLvOutOfLine(pouch::g_PouchData);
                }
                stopAnime.assign(s_StopAnims25[lv - 1].data(), s_StopAnims25[lv - 1].size());
            } else {
                s32 lv = moveWork->hammerLevel;
                if (lv == 0) {
                    lv = GetHammerLvOutOfLine(pouch::g_PouchData);
                }
                stopAnime.assign(s_StopAnims2[lv - 1].data(), s_StopAnims2[lv - 1].size());
            }
            changeAnime(stopAnime.c_str(), 0, 0.0f, false, false);
            if (m_ModelLoads.hasAnime("ハンマー停止回転", m_ModelLoads.m_ModelStyle, true)) {
                changeAnime("ハンマー停止回転", 1, 0.0f, false, false);
                if (m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[1] != nullptr) {
                    m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[1]->m_Speed = 0.0f;
                }
                if (m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0] != nullptr) {
                    m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Alphas[0] = 1.0f;
                }
                if (m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[1] != nullptr) {
                    m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Alphas[1] = 1.0f;
                }
                {
                    auto& handle = m_ModelLoads.m_Model;
                    u32 index = handle.m_Index;
                    ::util::HandleSlot* slots = ::util::g_HandleSlots[handle.m_Type];
                    ::util::HandleSlot& slot = slots[index];
                    u64 slotSerial = slot.serial;
                    u64 serial = handle.m_Serial;
                    FAKE_BARRIER_VOLATILE();  // FAKE: main reads the object again here (docs/FAKES.md).
                    base::Model* object = reinterpret_cast<base::Model*>(slot.object);
                    base::Model* model = slotSerial == serial ? object : nullptr;
                    model->setAnimeFrame(0.0f, 0);
                }
                m_ModelLoads.m_Model->setAnimeFrame(hammer->m_HitFrame, 1);
            }
        }
        if (!hammer->m_SilentStarted) {
            if (!(stopped & 1) && getStateManager()->canHammerHitEffect()) {
                gfx::cam::Shake* shake = g_Wld->m_GfxObj->getCamera3d()->m_Shake;
                shake->m_Channels[0].m_Type = gfx::cam::Shake::TYPE_DEFAULT;
                shake->m_Channels[0].m_Width = 0.1f;
                shake->m_Channels[0].m_Height = 0.1f;
                shake->m_Channels[0].m_Count = 6.0f;
                shake->m_Channels[0].m_Frames = 6.0f;
            } else {
                m_SystemCtrl->hammerHitModel = hammer->m_HitOwner;
            }
            f32 horiz = std::sqrt(hammer->m_HitNormal.get_x() * hammer->m_HitNormal.get_x() +
                                  hammer->m_HitNormal.get_z() * hammer->m_HitNormal.get_z());
            f32 slope = StickAngle(horiz, -hammer->m_HitNormal.get_y());
            bool onSlope = slope >= g_CollisionParam.m_SlopeAngleMin && slope <= g_CollisionParam.m_SlopeAngleMax;
            if (!onSlope && (m_SystemCtrl->hammerHitAttribute == 10 || m_SystemCtrl->hammerHitAttribute == 102 ||
                             m_SystemCtrl->hammerHitAttribute == 99)) {
                math::Quat rot = math::Quat::MakeVectorRotation(math::Vec3(0.0f, 0.0f, 1.0f), getDirVec());
                math::Mtx43 mtx = RotationFrom(rot);
                math::Vec3 offset = mtx.Transform(math::Vec3(0.0f, 0.0f, 2.5f));
                math::Vec3 pos = offset + m_Position;
                pos.set_y(hammer->m_HitPos.get_y());
                mtx = math::Mtx43::Identity();
                f32 scale = m_HammerEffectScale;
                __builtin_assume(scale == scale);  // FAKE: keeps the plain float load (docs/FAKES.md).
                mtx *= scale;
                mtx.set_axis_w(pos);
                playHammerHitEffect(mtx, false);
            } else {
                math::Quat rot = math::Quat::Zero();
                if (onSlope) {
                    rot = math::Quat::MakeVectorRotation(math::Vec3(0.0f, 1.0f, 0.0f), -hammer->m_HitTo);
                } else {
                    math::Vec3 dirVec = getDirVec();
                    if (dirVec.get_z() > -0.99f) {
                        rot = SetRotationArcOutOfLine(math::Vec3(0.0f, 0.0f, 1.0f), dirVec);
                    }
                }
                math::Mtx43 mtx = math::Mtx43::MakeRotation(rot);
                f32 scale = m_HammerEffectScale;
                __builtin_assume(scale == scale);  // FAKE: as above
                mtx *= scale;
                mtx.set_axis_w(hammer->m_HitFrom);
                playHammerHitEffect(mtx, onSlope);
            }
            hammer->m_SilentStarted = true;
        }
        if ((hitFlags & HAMMER_HIT) && !hammer->m_Silent) {
            m_Hammer->m_State = HAMMER_STATE_END;

            {
                collision::shape::AACylinder shake;
                shake.center = hammer->m_HitFrom - m_Position;
                shake.radius = ReadActionParamF32(0x10);
                shake.height = ReadActionParamF32(0x08);
                ActivateHammerShape(this, "hammer_shake", shake, collision::hit::SHAPE_KIND_AACYLINDER, 0x1000);
            }
            {
                collision::shape::AACylinder impact;
                math::Vec3 playerPos = m_Position;
                impact.center = hammer->m_HitFrom - playerPos;
                impact.radius = ReadActionParamF32(0x0c);
                impact.height = ReadActionParamF32(0x04);
                ActivateHammerShape(this, "hammer_impact", impact, collision::hit::SHAPE_KIND_AACYLINDER, 0x1000);
            }
            {
                collision::shape::Sphere damage;
                damage.center = (hammer->m_HitFrom - m_Position) - (hammer->m_HitTo * 2.0f) / 2.0f;
                damage.radius = ReadCollisionParamF32(0xf8) * 0.5f;
                ActivateHammerShape(this, "hammer_damage", damage, collision::hit::SHAPE_KIND_SPHERE, 0x2000);
            }

            hammer->m_DamageTime = static_cast<f32>(ReadCollisionParamS32(0xf4));

            gfx::GobjManager* gobjManager = gfx::g_Manager->m_GobjManager;
            f32 grassRadius = ReadCollisionParamF32(0xec);
            gfx::GrassDrawObj* grass =
                gobjManager->m_Manager->m_Renderer->find<gfx::GrassDrawObj>("Grass");
            if (grass != nullptr) {
                FAKE_USE_VOLATILE(gobjManager);  // FAKE: live on this path too (docs/FAKES.md).
                grass->addInfluencer(reinterpret_cast<const nn::util::Float3&>(hammer->m_HitFrom), grassRadius, 4);
            }

            for (gfx::GobjManager::ModelEntry& entry : gfx::g_Manager->m_GobjManager->m_Models) {
                gfx::GobjGroup* group = entry.m_Owner->m_Groups[entry.m_GroupIndex].m_Data.get();
                if (group == nullptr) {
                    continue;
                }
                if (group->m_HasBoundingBox) {
                    // GobjGroup's two names look swapped: the extent is the +0xb10 vector minus the +0xb00 one.
                    math::Vec3 boxMin = group->m_BoundingMax;
                    math::Vec3 boxMax = group->m_BoundingMin;
                    math::Vec3 extent = (boxMax - boxMin) / 2.0f;
                    math::Vec3 center = (boxMin + boxMax) / 2.0f;
                    for (s32 i = 0; i < static_cast<s32>(GetGobjBatch(entry)->m_Instances.size()); i++) {
                        if (!CanCrushGobjInstance(entry, i)) {
                            continue;
                        }
                        math::Vec3 hitFrom = hammer->m_HitFrom;
                        f32 radius = ReadCollisionParamF32(0xe8);
                        math::Vec3 instPos = GetBatchInstanceWorldPos(entry, i);
                        if (collision::shape::HitSphereAABB(hitFrom, radius, center + instPos, extent)) {
                            if (entry.m_StateSlots[i] < 0) {
                                EmitGobjItem(math::Vec3(instPos));
                                snd::g_GogoS->m_Gobj->Crush(&entry, i);
                            }
                            entry.crushInstance(i);
                        }
                    }
                } else {
                    f32 shapeRadius = group->m_Shape->m_Radius;
                    for (s32 i = 0; i < static_cast<s32>(GetGobjBatch(entry)->m_Instances.size()); i++) {
                        if (!CanCrushGobjInstance(entry, i)) {
                            continue;
                        }
                        math::Vec3 hitFrom = hammer->m_HitFrom;
                        f32 extraRadius = ReadCollisionParamF32(0xe8);
                        FAKE_VALUE_FP(extraRadius);  // FAKE: lengthens the ranges here (docs/FAKES.md).
                        math::Vec3 instPos = GetBatchInstanceWorldPos(entry, i);
                        if ((instPos - hitFrom).LengthSquared() <
                            (shapeRadius + extraRadius) * (shapeRadius + extraRadius)) {
                            if (entry.m_StateSlots[i] < 0) {
                                EmitGobjItem(math::Vec3(instPos));
                                snd::g_GogoS->m_Gobj->Crush(&entry, i);
                            }
                            entry.crushInstance(i);
                        }
                    }
                }
            }

            hammer->m_Silent = true;
        }
    }

    Hammer* current = m_Hammer.get();
    if ((current->m_State < HAMMER_STATE_STOP || (current->m_HitFlags & HAMMER_HIT) || (hit & 1)) &&
        current->m_HitFrame >= 0.0f && current->m_Frame >= current->m_HitFrame) {
        if (current->m_State < HAMMER_STATE_STOP) {
            m_ModelLoads.m_Model->setAnimeFrame(current->m_HitFrame, 0);
        }
        m_ModelLoads.m_Model->setAnimeFrame(current->m_HitFrame, 1);
    }
}

}  // namespace player
}  // namespace fld

namespace chr {

// 0x710051b720
HitShape::Part* HitShape::addCylinder(std::string_view name, const collision::shape::AACylinder& cylinder,
                                      u32 group, u32 mask) {
    std::string partName(name);
    std::string_view sv(partName);
    collision::hit::ShapeObj* raw = new collision::hit::ShapeObj();
    new (&raw->GetShape<collision::shape::AACylinder>()) collision::shape::AACylinder(cylinder);
    raw->m_ShapeKind = collision::hit::SHAPE_KIND_AACYLINDER;
    raw->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<collision::shape::AACylinder>::s_Instance;
    std::unique_ptr<collision::hit::ShapeObj> shape(raw);
    collision::object::ObjRoot* root = reinterpret_cast<collision::object::ObjRoot*>(this);
    collision::hit::ShapeObj* part = root->m_Shapes.AddShape(std::move(shape));
    root->m_Changed = true;
    part->m_Name.assign(sv.data(), sv.size());
    part->m_Owner = root;
    root->m_Dirty = true;
    part->SetGroup(group);
    part->m_CollideMask = mask;
    return reinterpret_cast<Part*>(part);
}

}  // namespace chr

namespace fld {
namespace player {

// FAKE: wld::fld::item::SetupParam with the position's address taken ahead of SetupZeroPos's
// guard, which main's EmitGobjItem computes before the guard and keeps in a register (as
// script/item.cpp's RecycleSetupParam; docs/FAKES.md). Same layout; handed to the manager as a
// SetupParam.
static inline const math::Vec3& GobjSetupEarlyPos(math::Vec3* pos) {
    FAKE_USE_VOLATILE(pos);
    return item::SetupZeroPos();
}
struct GobjSetupParam {
    u8 pad_0[0x8 - 0x0] = {};
    void* mobj = nullptr;
    const char* name = nullptr;
    const char* itemId = nullptr;
    math::Vec3 pos = GobjSetupEarlyPos(&pos);
    f32 dir = 0.0f;
    union {
        f32 moveSpeed = 0.0f;
        f32 unk34;
    };
    f32 speed = 1.0f;
    u8 pad_3c[0x40 - 0x3c];
    const char* getFlag = nullptr;
    s32 noEntry = 0;
    s32 entryKind = 0;
    s32 vanishState = 0;
    s32 dropKind = 0;
    u8 pad_58[0x59 - 0x58] = {};
    bool noTypeSetup = false;
    u8 pad_5a = 0;
    bool noHitBox = false;
    u8 pad_5c[0x60 - 0x5c];
    void* dispos = nullptr;
    f32 unk_68 = 0.0f;
    bool outSideControl = false;
    bool gallery = false;
    u8 pad_6e[0x70 - 0x6e];
    s32 entryCount = 1;
};
static_assert(sizeof(GobjSetupParam) == sizeof(item::SetupParam), "layout");
static_assert(offsetof(GobjSetupParam, pos) == offsetof(item::SetupParam, pos), "layout");
static_assert(offsetof(GobjSetupParam, entryCount) == offsetof(item::SetupParam, entryCount), "layout");

// 0x710051b960
// Rolls a hidden item out of the object hit at `pos`: the chance is the current gobj item's
// (100 once its "GF_GOBJ_ITEM_EMISSION_<n>" flag is clear), the item a "gobjitem" thrown from
// `pos`, and the flag set after.
// Emits an item from a crushed Gobj if allowed by `g_Manager->m_GobjItemParam`.
static void EmitGobjItem(const math::Vec3& pos) {
    data::GobjItemParam* param = fld::g_Manager->m_GobjItemParam;
    if (param == nullptr) {
        return;
    }
    const u8* rawParam = reinterpret_cast<const u8*>(param);
    std::string flagName("GF_GOBJ_ITEM_EMISSION_");
    flagName.append(pouch::g_PouchData->mapName.c_str());
    s32 rate = *reinterpret_cast<const s32*>(rawParam + 0x10);
    if (*reinterpret_cast<const bool*>(rawParam + 0x14)) {
        if (!pouch::g_Switch->getGswf(flagName.c_str())) {
            rate = 100;
        }
    }
    if (param->group == nullptr) {
        return;
    }
    s32 limit = *reinterpret_cast<const s32*>(param->group);
    if (pouch::g_PouchData->gobjItemCount >= limit) {
        return;
    }
    if (std::uniform_int_distribution<s32>(0, 99)(math::g_RandomEngine) >= rate) {
        return;
    }
    GobjSetupParam setup;
    setup.itemId = *reinterpret_cast<const char* const*>(rawParam + 0x08);
    setup.name = "gobjitem";
    setup.pos = pos;
    setup.dir = std::uniform_real_distribution<f32>(0.0f, 360.0f)(math::g_RandomEngine);
    setup.moveSpeed = 0.2f;
    setup.entryKind = 0;
    setup.vanishState = 1;
    setup.dropKind = 1;
    fld::g_Manager->m_ItemManager->entry(reinterpret_cast<item::SetupParam*>(&setup));
    pouch::g_PouchData->gobjItemCount++;
    pouch::g_Switch->setGswf(flagName.c_str(), true);
}

// 0x710051bcc0
void Player::endHammer() {
    FindPart(m_HitShape, "hammer")->enabled = false;
    FindPart(m_HitShape, "hammer_shake")->enabled = false;
    FindPart(m_HitShape, "hammer_impact")->enabled = false;
    FindPart(m_HitShape, "hammer_damage")->enabled = false;
    bool isLeft = m_Direction.isFrontFace();
    bool isTurnStyle = false;
    if (chr::PeraCalculator* pera = m_Direction.m_Pera.get()) {
        isTurnStyle = pera->getSide() == 4 || pera->getSide() == 5;
    }
    m_Hammer->m_State = HAMMER_STATE_NONE;
    m_Hammer->m_HitFlags = 0;
    m_Flags->action &= ~0x2u;
    m_SystemCtrl->stickSide = 0;
    Player* self = reinterpret_cast<Player*>(__builtin_annotation(reinterpret_cast<uintptr_t>(this), "fake"));
    if (m_ModelLoads.m_ModelKind == 1 && m_ModelLoads.hasBackModel()) {
        self->m_Direction.setPeraType(2);
    } else {
        self->m_Direction.setPeraType(1);
    }
    m_Direction.m_CheckFront = m_ModelLoads.hasBackModel();
    m_Direction.m_FrontOnly = m_ModelLoads.hasNoBackModel();
    if (isTurnStyle) {
        m_Direction.m_Angle = isLeft ? 180.0f : 540.0f;
    }
    if (m_Hammer->m_ShakeHeight > 0.0f) {
        m_SystemCtrl->dispOffsetMove = math::Vec3::Zero();
        m_SystemCtrl->dispOffsetTime = 0.0f;
        m_SystemCtrl->dispOffsetPos = math::Vec3::Zero();
    }
    if (!m_ModelLoads.m_AnimeNames[1].empty()) {
        m_ModelLoads.m_AnimeNames[1] = "";
        m_ModelLoads.m_Model.get()->destroyAnime(1);
    }
}

// FAKE: the inverse of Player::isPlainStage as a unit-local helper, so the `||` is formed inside the inlined
// body; with `!isPlainStage()` in the caller InstCombine swaps the select instead and the fcsel polarity
// flips (as state_manager.cpp; docs/FAKES.md).
static inline bool IsFlatStage(const Player& player) {
    s32 type = player.m_Pera->m_Type;
    bool koopa = player.m_Koopa2D;
    return type == chr::PERA_BACKGROUND || koopa;
}

// 0x710051c040
f32 Player::getMoveStickAngle(bool raw) {
    bool releasing = false;
    f32 dx;
    f32 dy;
    if (!raw) {
        f32 x = m_HitOffsetY;
        f32 y = m_HitOffsetZ;
        if (x != 0.0f || y != 0.0f) {
            f32 length = std::sqrt(x * x + y * y);
            f32 prev = math::Vec2(m_SystemCtrl->stick.get_x(), m_SystemCtrl->stick.get_y()).Length();
            if (prev > 0.0f && length < prev * 0.9f) {
                x = isDisableMoveStickX() ? 0.0f : (length / prev) * m_SystemCtrl->stick.get_x();
                y = isDisableMoveStickY() ? 0.0f : (length / prev) * m_SystemCtrl->stick.get_y();
                releasing = true;
            }
        }
        f32 ax = std::fabs(x);
        if ((x == 0.0f || y == 0.0f) && x != y && std::fabs(y) + ax < 100.0f) {
            if (m_SystemCtrl->stick.get_x() == 0.0f && m_SystemCtrl->stick.get_y() == 0.0f) {
                m_SystemCtrl->stick.set_x(x);
                m_SystemCtrl->stick.set_y(y);
            } else {
                m_SystemCtrl->stick.set_x(m_SystemCtrl->rawStick.get_x());
                m_SystemCtrl->stick.set_y(m_SystemCtrl->rawStick.get_y());
            }
        } else {
            m_SystemCtrl->stick.set_x(x);
            m_SystemCtrl->stick.set_y(y);
        }
        m_SystemCtrl->rawStick.set_x(x);
        m_SystemCtrl->rawStick.set_y(y);
        dx = isDisableMoveStickX() ? 0.0f : m_SystemCtrl->stick.get_x();
        dy = isDisableMoveStickY() ? 0.0f : m_SystemCtrl->stick.get_y();
    } else {
        dx = isDisableMoveStickX() ? 0.0f : m_SystemCtrl->lastStick.get_x();
        dy = isDisableMoveStickY() ? 0.0f : m_SystemCtrl->lastStick.get_y();
    }
    // FAKE: the two tests held as negated bools ("skip" sense), so SimplifyCFG folds the chain as an `||` to the skip
    // block with no `not` of `releasing` (main tests it with tbnz), and the merge block is too costly for
    // JumpThreading to thread the raw path past the test (docs/FAKES.md).
    bool steep = !(std::fabs(dx) > std::fabs(dy));
    bool far = !(std::fabs(dy) < 0.375f);
    if (!releasing && !steep && !far) {
        if (std::fabs(dy) < 0.1875f) {
            dy = 0.0f;
        } else {
            dy *= 0.5f;
        }
    }
    if (IsFlatStage(*this)) {
        dy = 0.0f;
    }
    f32 len = (dx == 0.0f && dy == 0.0f) ? 0.0f : math::Vec2(dx, dy).Length();
    if (len >= m_StickParam->runLevel || len >= m_StickParam->walkLevel) {
        f32 angle = StickAngle(dx, -dy);
        return WrapAngle(WrapAngle(angle + m_ModelLoads.m_Model->getCamAngle()));
    }
    return -1.0f;
}

namespace state {

Damage::Damage(const char* name, s32 id) : State(name, id) {}

Fall::Fall(const char* name, s32 id) : State(name, id) {}

Hammer::Hammer(const char* name, s32 id) : State(name, id) {}

void Damage::enter(Player* player) {
    player->changeAnime("ダメージ", 0, 0.0f, false, false);
    chr::Bound& bound = player->getBound();
    bound.damping = 0.7f;
    bound.start(player->m_Dir, 4.0f / bound.chr->m_Weight);
}

void Damage::update(Player* player) {
    chr::Bound& bound = player->getBound();
    bound.update();
    if (!(bound.chr->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) && !(bound.speed > 0.0f)) {
        player->m_StateManager->change(STATE_STAY);
    }
}

void Fall::update(Player* player) {}

void Fall::postCollision(Player* player) {}

void Fall::exit(Player* player) {}

void Hammer::postCollision(Player* player) {
    player->updateHammerHit();
}

void Hammer::exit(Player* player) {
    if (player->m_StopWait->keepFlags & STOP_KEEP_HAMMER) {
        player->m_Hammer->m_Kept = true;
    } else {
        player->endHammer();
    }
}

void Damage::postCollision(Player* player) {}

void Damage::exit(Player* player) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
