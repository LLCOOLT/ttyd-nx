// The swing of the spin hammer (wld::fld::player::state::HammerKaitenSwing) and its hit test
// against the map and the other shapes (0x71009076d8-0x710090c990).

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "collision/dbg/debug_flag.h"
#include "collision/dynamic_tuple.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "eft/manager.h"
#include "fake.h"
#include "gfx/grass_draw_obj.h"
#include "gfx/manager.h"
#include "global/c_collision_scene.h"
#include "global/c_model_wii_u.h"
#include "math/axis_rotation.h"
#include "math/interp.h"
#include "math/quat.h"
#include "mem/manager.h"
#include "nn/os/os_Tick.h"
#include "pouch/pouch.h"
#include "snd/sound_signal.h"
#include "sys/time/manager.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "wld/chr/chr.h"
#include "wld/col/hammer_hit.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace player {

// FIXME: two words of the system's key lock (0x7102520818, 0x710252081c; player.cpp).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) extern u32 g_KeyLockRelease;
__attribute__((visibility("hidden"))) extern u32 g_KeyLock;

namespace state {

// The animations of the swing by the hammer's level (16-byte entries: the name and its length),
// levels 1 to 3, indexed by level - 1: the swing of a charge of one, two and three turns
// (0x7100eed818, 0x7100eed848, 0x7100eed878), then the stop and the hit.
struct SwingAnime {
    const char* name;
    u64 length;
};
#define SWING_ANIME(name) {name, sizeof(name) - 1}
static const SwingAnime s_KaitenSwing1Anime[3] = {
    SWING_ANIME("かいてんハンマーLv1タメ1回転"),
    SWING_ANIME("かいてんハンマーLv2タメ1回転"),
    SWING_ANIME("かいてんハンマーLv3タメ1回転"),
};
static const SwingAnime s_KaitenSwing2Anime[3] = {
    SWING_ANIME("かいてんハンマーLv1タメ2回転"),
    SWING_ANIME("かいてんハンマーLv2タメ2回転"),
    SWING_ANIME("かいてんハンマーLv3タメ2回転"),
};
static const SwingAnime s_KaitenSwing3Anime[3] = {
    SWING_ANIME("かいてんハンマーLv1タメ3回転"),
    SWING_ANIME("かいてんハンマーLv2タメ3回転"),
    SWING_ANIME("かいてんハンマーLv3タメ3回転"),
};
#undef SWING_ANIME
// The swing's stop when the charge ends, levels 1 to 3 (0x7100eed8a8).
static const SwingAnime s_KaitenSwingStartAnime[3] = {
    {"かいてんハンマーLv1振り停止", sizeof("かいてんハンマーLv1振り停止") - 1},
    {"かいてんハンマーLv2振り停止", sizeof("かいてんハンマーLv2振り停止") - 1},
    {"かいてんハンマーLv3振り停止", sizeof("かいてんハンマーLv3振り停止") - 1},
};
// The hit, levels 1 to 3 (0x7100eed8d8).
static const SwingAnime s_KaitenSwingStopAnime[3] = {
    {"かいてんハンマーLv1ヒット", sizeof("かいてんハンマーLv1ヒット") - 1},
    {"かいてんハンマーLv2ヒット", sizeof("かいてんハンマーLv2ヒット") - 1},
    {"かいてんハンマーLv3ヒット", sizeof("かいてんハンマーLv3ヒット") - 1},
};

// The name of the swing's shape in the player's set.
static const char sKaitenShapeName[] = "hammer_kaiten";
// The size the collision object takes during the swing (radius 3.5).
static const f32 KAITEN_HIT_RADIUS = 3.5f;

// The hammer's level: the move work's override, or the pouch's.
static s32 GetHammerLevel() {
    s32 level = g_MoveWork.hammerLevel;
    if (level == 0) {
        level = pouch::g_PouchData->getHammerLv();
    }
    return level;
}

// The milliseconds the last frame took.
static f32 GetFrameMilliSeconds() {
    return static_cast<f32>(
        nn::os::ConvertToTimeSpan(sys::time::g_TimeManager->m_Timers[1].m_DeltaTicks).GetMilliSeconds());
}

// The player's shape set. FIXME: chr::HitShape is the collision::object::ObjRoot it wraps.
static collision::object::ObjRoot* GetShapeRoot(Player* player) {
    return reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape);
}

// The swing's shape, when it is one (the empty entry otherwise).
static user::HammerKaitenShape* FindKaitenShape(Player* player) {
    collision::hit::ShapeObj* shape = GetShapeRoot(player)->FindShape(sKaitenShapeName);
    if (!shape->m_Active || shape->m_ShapeKind != collision::hit::SHAPE_KIND_HAMMER_KAITEN) {
        return nullptr;
    }
    if (shape->m_Owner != nullptr) {
        shape->m_Owner->m_Changed = true;
    }
    return &shape->GetShape<user::HammerKaitenShape>();
}

// The collision object takes the size `size` (its radii from x and z) and the character the box
// around it.
static void SetKaitenHitSize(Player* player, const math::Vec3& size) {
    f32 x = size.get_x();
    f32 z = size.get_z();
    math::Vec3 clamped(x, size.get_y(), z);
    chr::HitObj* hit = player->m_HitObj;
    hit->maxRadius = x < z ? z : x;
    hit->baseSize = clamped;
    hit->size = clamped;
    hit->minRadius = z < x ? z : x;
    const math::Vec3& now = player->m_Style->m_HitSize;
    f32 width = now.get_x() * 2.0f;
    f32 height = player->m_Style->m_HitOffsetY + now.get_y() * 2.0f;
    player->setHitSize(math::Vec3(width, height, width));
}

// 0x710090778c
void HammerKaitenSwing::enter(Player* player) {
    player->m_Flags->action |= 0x2;
    if (m_Level == 1) {
        s32 level = GetHammerLevel();
        player->changeAnime(s_KaitenSwing1Anime[level - 1].name, 0, 0.0f, false, false);
        m_Effect = player->entryEffect("Eff_MAR_FLD_Hummer_Ultra_Left_Lv1", math::Vec3::Zero());
    } else if (m_Level == 2) {
        s32 level = GetHammerLevel();
        player->changeAnime(s_KaitenSwing2Anime[level - 1].name, 0, 0.0f, false, false);
        m_Effect = player->entryEffect("Eff_MAR_FLD_Hummer_Ultra_Left_Lv2", math::Vec3::Zero());
    } else if (m_Level == 3) {
        s32 level = GetHammerLevel();
        player->changeAnime(s_KaitenSwing3Anime[level - 1].name, 0, 0.0f, false, false);
        m_Effect = player->entryEffect("Eff_MAR_FLD_Hummer_Ultra_Left_Lv3", math::Vec3::Zero());
    } else {
        player->changeAnime("かいてんハンマータメ1回転", 0, 0.0f, false, false);
    }
    player->m_StatusFlags = (player->m_StatusFlags & 0xffffff78) | chr::STATUS_GROUND;
    if (g_MoveWork.kaitenResizesHit) {
        math::Vec3 size = player->m_Style->m_HitSize;
        size.set_x(KAITEN_HIT_RADIUS);
        size.set_z(KAITEN_HIT_RADIUS);
        chr::HitObj* hit = player->m_HitObj;
        hit->baseSize = size;
        hit->size = size;
        hit->maxRadius = KAITEN_HIT_RADIUS;
        hit->minRadius = KAITEN_HIT_RADIUS;
        f32 height = player->m_Style->m_HitOffsetY + size.get_y() * 2.0f;
        player->setHitSize(math::Vec3(KAITEN_HIT_RADIUS * 2.0f, height, KAITEN_HIT_RADIUS * 2.0f));
    }
    m_LowSet = false;
    m_Once = false;
    m_Step = 0;
    m_Time = 0.0f;
    m_Hits.clear();

    // The swing's shape, in place of an old one, built with the player's position, facing and the
    // charge level and copied in (main reads all three before the ShapeObj is allocated).
    {
        collision::object::ObjRoot* old = GetShapeRoot(player);
        if (old->m_Shapes.RemoveShape(sKaitenShapeName)) {
            old->m_Changed = true;
        }
        bool left = player->m_Direction.isLeft();
        user::HammerKaitenShape kaiten;
        kaiten.m_Pos = player->m_Position;
        kaiten.m_Left = left;
        kaiten.m_Level = m_Level;
        collision::object::ObjRoot* root = GetShapeRoot(player);
        std::string name(sKaitenShapeName);
        collision::hit::ShapeObj* obj = new collision::hit::ShapeObj;
        obj->SetShape(kaiten);
        std::unique_ptr<collision::hit::ShapeObj> shape(obj);
        collision::hit::ShapeObj* added = root->m_Shapes.AddShape(std::move(shape));
        root->m_Changed = true;
        added->m_Name.assign(name.data(), name.size());
        added->m_Owner = root;
        root->m_Dirty = true;
        added->SetGroup(0x20);
        added->m_CollideMask = 0x4455a;
    }
    m_Locked = true;
}

// 0x7100907d80
// Steps: 0 waits for the swing's animation to pass half way, 1 swings (5 once the level 3
// swing turned its last turn), 4 ends the swing, 2 hits the ground at level 3, 3 and 6 wait,
// 7 goes back to standing.
void HammerKaitenSwing::update(Player* player) {
    bool swings = m_Step == 5 || m_Step == 1;
    if (!swings) {
        if (m_Step == 0) {
            f32 frame = player->getAnimeFrame(0);
            f32 end = player->getAnimeEndFrame(0);
            if (frame >= end * 0.5f) {
                player->changeAnime(s_KaitenSwingStartAnime[GetHammerLevel() - 1].name, 0, 0.0f, false, false);
                m_Step = 1;
                m_Restarted = true;
                swings = true;
            }
        }
        if (!swings) {
            user::HammerKaitenShape* kaiten = FindKaitenShape(player);
            if (kaiten != nullptr) {
                kaiten->m_AngleOffset = 0.0f;
                kaiten->m_FromAngle = kaiten->m_ToAngle;
            }
        }
    }
    if (swings) {
        f32 length;
        f32 turns;
        if (m_Level == 1) {
            length = g_MoveWork.kaitenSwingTime[0];
            turns = g_MoveWork.kaitenSwingTurns[0];
        } else if (m_Level == 2) {
            length = g_MoveWork.kaitenSwingTime[1];
            turns = g_MoveWork.kaitenSwingTurns[1];
        } else {
            length = m_Level == 3 ? g_MoveWork.kaitenSwingTime[2] : 0.0f;
            turns = m_Level == 3 ? g_MoveWork.kaitenSwingTurns[2] : 0.0f;
        }
        m_PrevTime = m_Time;
        m_Time += GetFrameMilliSeconds();
        user::HammerKaitenShape* kaiten = FindKaitenShape(player);
        if (kaiten != nullptr) {
            f32 angle = (turns + 0.25f) * 8.0f;
            kaiten->m_FromAngle = math::intplGetValue(4, 2.0f, angle, m_PrevTime, length);
            kaiten->m_ToAngle = math::intplGetValue(4, 2.0f, angle, m_Time, length);
            kaiten->m_AngleOffset = 0.0f;
            if (m_Restarted || m_PrevTime == 0.0f) {
                kaiten->m_FromAngle = 0.0f;
                m_Restarted = false;
            }
        }
        if (m_Level == 3 && m_Step == 1 && m_Time >= length * ((turns - 1.0f) / turns)) {
            GetShapeRoot(player)->FindShape(sKaitenShapeName)->m_Enabled = false;
            player->changeAnime("静止", 0, 0.0f, false, false);
            m_Step = 5;
        }
        if (m_Time >= length) {
            player->m_2ndRot.set_y(0.0f);
            m_Step = 4;
            m_Time = 0.0f;
        }
    }
    if (m_Step == 4) {
        player->m_2ndRot.set_y(0.0f);
        GetShapeRoot(player)->FindShape(sKaitenShapeName)->m_Enabled = false;
        if (m_Level == 3) {
            m_Step = 7;
        } else {
            m_Step = 6;
        }
    }
    if (m_Step == 6) {
        m_Time += GetFrameMilliSeconds();
        if (m_Time >= g_MoveWork.kaitenEndWait) {
            m_Step = 7;
        }
    }
    if (m_Step == 2) {
        gfx::cam::Shake::Channel& shake = ::g_Wld->m_GfxObj->getCamera3d()->m_Shake->m_Channels[0];
        shake.m_Width = 0.1f;
        shake.m_Height = 0.1f;
        shake.m_Count = 6.0f;
        shake.m_Frames = 6.0f;
        shake.m_Type = gfx::cam::Shake::TYPE_DEFAULT;

        math::Mtx43 frame = math::Mtx43::MakeRotation(
            math::Quat::MakeVectorRotation(math::Vec3(0.0f, 1.0f, 0.0f), m_HitPos));
        frame *= player->m_HammerEffectScale;
        frame.set_axis_w(m_HitPos2);

        f32 xz = std::sqrt(m_HitPos.GetX() * m_HitPos.GetX() + m_HitPos.GetZ() * m_HitPos.GetZ());
        f32 angle = angleABf(0.0f, 0.0f, xz, -m_HitPos.GetY());
        bool inRange = angle >= collision::dbg::g_DebugFlag.m_SlopeAngleMin &&
                       angle <= collision::dbg::g_DebugFlag.m_SlopeAngleMax;
        player->playHammerHitEffect(frame, inRange);
        player->changeAnime(s_KaitenSwingStopAnime[GetHammerLevel() - 1].name, 0, 0.0f, false, false);
        m_Step = 3;
        m_Time = 0.0f;
    }
    if (m_Step == 3) {
        m_Time += GetFrameMilliSeconds();
        if (m_Time >= g_MoveWork.kaitenLv3EndWait) {
            m_Step = 7;
        }
    }
    if (m_Step != 7) {
        return;
    }
    m_Locked = false;
    player->m_StateManager->change(STATE_STAY);
}

// The SDK's MatrixSetRotateXyz (angles in radians about x, then y, then z) as the grass pass below has it
// inlined: the whole sine is worked out before the cosine, and the (cy, 0) pair is multiplied by (1, 0) as well.
inline float32x4x4_t RotateXyz(float32x4_t radian) {
    using namespace ::nn::util::detail;
    float32x4_t turnsFloat = vmulq_n_f32(radian, Float1Divided2Pi);
    uint32x4_t isNonNeg = vcgeq_f32(turnsFloat, vdupq_n_f32(0.0f));
    float32x4_t rounding = vbslq_f32(isNonNeg, vdupq_n_f32(0.5f), vdupq_n_f32(-0.5f));
    int32x4_t turns = vcvtq_s32_f32(vaddq_f32(turnsFloat, rounding));
    float32x4_t x = vfmsq_f32(radian, vcvtq_f32_s32(turns), vdupq_n_f32(Float2Pi));
    uint32x4_t gtPi2 = vcgtq_f32(x, vdupq_n_f32(FloatPiDivided2));
    x = vbslq_f32(gtPi2, vsubq_f32(vdupq_n_f32(FloatPi), x), x);
    uint32x4_t ltNegPi2 = vcgtq_f32(vdupq_n_f32(-FloatPiDivided2), x);
    x = vbslq_f32(ltNegPi2, vsubq_f32(vdupq_n_f32(-FloatPi), x), x);
    uint32x4_t notReflected = vbicq_u32(vmvnq_u32(ltNegPi2), gtPi2);
    float32x4_t x2 = vmulq_f32(x, x);
    float32x4_t s = vdupq_n_f32(-SinCoefficients[0]);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[1]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[2]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[3]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[4]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(1.0f), s, x2);
    s = vmulq_f32(x, s);
    float32x4_t c = vdupq_n_f32(-CosCoefficients[0]);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[1]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[2]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[3]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[4]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(1.0f), c, x2);
    c = vbslq_f32(notReflected, c, vnegq_f32(c));
    float32x4x4_t m;
    float32x2_t cy = vdup_n_f32(vgetq_lane_f32(c, 1));
    float32x2_t cy_cy = vset_lane_f32(vgetq_lane_f32(c, 1), cy, 1);
    float32x2_t c_hi = vget_high_f32(c);
    float32x2_t czsz = vget_low_f32(vzip2q_f32(c, s));
    float32x2_t s_hi = vget_high_f32(s);
    float32x2_t row0_lo = vmul_f32(czsz, cy_cy);
    float32x2_t sy = vdup_n_f32(vgetq_lane_f32(s, 1));
    float32x2_t sy_0 = vset_lane_f32(0.0f, sy, 1);
    float32x2_t cy_0 = vset_lane_f32(0.0f, cy, 1);
    float32x2_t sy_sy = vset_lane_f32(vgetq_lane_f32(s, 1), sy, 1);
    float32x2_t row0_hi = vmul_f32(sy_0, float32x2_t{-1.0f, 0.0f});
    float32x2_t q_lo = vmul_f32(sy_sy, czsz);
    float32x2_t q_hi = vmul_f32(cy_0, float32x2_t{1.0f, 0.0f});
    m.val[0] = vcombine_f32(row0_lo, row0_hi);
    float32x2_t szcz2 = vzip1_f32(s_hi, c_hi);
    float32x4_t q = vcombine_f32(q_lo, q_hi);
    float32x4_t szcz = vcombine_f32(szcz2, vdup_n_f32(0.0f));
    float32x4_t q_sx = vmulq_laneq_f32(q, s, 0);
    float32x4_t szcz_cx = vmulq_laneq_f32(szcz, c, 0);
    float32x4_t szcz_cx_n = vmulq_f32(szcz_cx, float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f});
    m.val[1] = vaddq_f32(szcz_cx_n, q_sx);
    float32x4_t szcz_sx = vmulq_laneq_f32(szcz, s, 0);
    float32x4_t szcz_sx_n = vmulq_f32(szcz_sx, float32x4_t{1.0f, -1.0f, 0.0f, 0.0f});
    float32x4_t q_cx = vmulq_laneq_f32(q, c, 0);
    m.val[2] = vaddq_f32(szcz_sx_n, q_cx);
    m.val[3] = vdupq_n_f32(0.0f);
    return m;
}

// Mtx43::MakeRotation with no translation.
static math::Mtx43 MakeTurn(const math::Vec3& v) {
    math::Mtx43 m;
    m._m = RotateXyz(v._v);
    return m;
}

// Cuts the grass along the swing's head from the shape's first angle to its last, a half step at a time.
// `headPos` is the caller's: main has one stack slot for both sides.
template <bool IsLeft>
// FAKE: always_inline; main has the loop of each side inline in postCollision.
__attribute__((always_inline)) static void CutGrass(Player* player, const user::HammerKaitenShape& kshape, math::Vec3& headPos) {
    f32 zOff = IsLeft ? -4.0f : 4.0f;
    for (f32 f = kshape.m_FromAngle; f < kshape.m_ToAngle; f += 0.5f) {
        f32 angleDeg = f * 360.0f * 0.125f - 90.0f;
        f32 rad = nn::util::DegreeToRadian(IsLeft ? -angleDeg : angleDeg);
        math::Mtx43 turn = MakeTurn(math::Vec3(0.0f, rad, 0.0f));
        headPos._v = (player->m_Position + turn.Transform(math::Vec3(zOff, 1.0f, 0.0f)))._v;
        gfx::Renderer* renderer = gfx::g_Manager->m_GobjManager->m_Manager->m_Renderer;
        if (gfx::GrassDrawObj* grass = renderer->find<gfx::GrassDrawObj>("Grass")) {
            grass->addInfluencer(reinterpret_cast<const nn::util::Float3&>(headPos), 2.0f, 4);
        }
    }
}

// 0x7100908670
// Reads what the swing's shape met this frame: the hammer's hit position and normal, the ground
// under the head at level 3 (which moves the swing to its stop), and cuts the grass the head
// passes over.
void HammerKaitenSwing::postCollision(Player* player) {
    m_Locked = false;
    player->getStateManager()->checkGroundChange();
    m_Locked = true;
    if ((player->m_DrawFlags & 0x84) == 0 && ((g_KeyLock & ~g_KeyLockRelease) & 2) == 0) {
        m_Locked = false;
        player->m_StateManager->change(STATE_FALL);
    }
    if (player->m_StateManager->m_Current == nullptr ||
        player->m_StateManager->m_Current->m_Id != 0x20) {
        return;
    }

    collision::hit::ShapeObj* shape = GetShapeRoot(player)->FindShape(sKaitenShapeName);
    collision::object::ObjRoot* root = GetShapeRoot(player);
    bool found = false;
    bool passes = false;
    f32 hitFrame = 0.0f;

    for (auto it = root->m_HitInfos.m_Units.begin(); it != root->m_HitInfos.m_Units.end(); ++it) {
        collision::hit::HitInfoUnit* info = *it;
        if (info->m_Self != shape || info->m_State == collision::hit::HIT_STATE_LEAVE) {
            continue;
        }
        if (const ::wld::col::hammerHitResult* hit = info->GetResult<::wld::col::hammerHitResult>()) {
            found = true;
            hitFrame = hit->frame;
            passes = hit->passes;
            m_HitPos2 = hit->from;
            m_HitPos = hit->to;
        }
    }

    if (found) {
        snd::Handle& signal = player->m_ModelLoads.m_Model.get()->m_SoundSignal;
        if (signal.isValid()) {
            snd::SoundSignal::Stop(signal.Get<snd::SoundSignal>(), 0.0f);
        }
    }

    if (m_Step == 1 || m_Step == 5) {
        bool isLeft = player->m_Direction.isLeft();
        f32 turn = 0.0f;
        if (found) {
            f32 angle = hitFrame * 360.0f * 0.125f - 90.0f;
            turn = isLeft ? -angle : angle;
            m_Height = turn;
            if (passes) {
                if (!m_Once) {
                    m_Once = true;
                }
                if (m_LowSet && !(m_Low + 0.5f < hitFrame)) {
                    m_Step = 2;
                } else {
                    m_Low = hitFrame;
                    m_LowSet = true;
                    m_Time = m_PrevTime;
                }
            } else {
                m_Step = 2;
            }
            gfx::cam::Shake* shake = g_Wld->m_GfxObj->getCamera3d()->m_Shake;
            shake->m_Channels[0].m_Type = gfx::cam::Shake::TYPE_DEFAULT;
            shake->m_Channels[0].m_Width = 0.1f;
            shake->m_Channels[0].m_Height = 0.1f;
            shake->m_Channels[0].m_Count = 6.0f;
            shake->m_Channels[0].m_Frames = 6.0f;
        } else {
            if (m_Once) {
                m_Once = false;
                PlayAttackFxSE(player, m_HitPos2);
            }
            collision::hit::ShapeObj* kaiten = GetShapeRoot(player)->FindShape(sKaitenShapeName);
            if (kaiten->m_Active && kaiten->m_ShapeKind == collision::hit::ShapeKindOf<user::HammerKaitenShape>::value) {
                kaiten->MarkChanged();
                const user::HammerKaitenShape& kshape = kaiten->GetShape<user::HammerKaitenShape>();
                f32 angle = kshape.m_ToAngle * 360.0f * 0.125f - 90.0f;
                turn = isLeft ? -angle : angle;
                if (kshape.m_FromAngle < kshape.m_ToAngle) {
                    math::Vec3 headPos;
                    if (isLeft) {
                        CutGrass<true>(player, kshape, headPos);
                    } else {
                        CutGrass<false>(player, kshape, headPos);
                    }
                }
            }
        }
        player->m_2ndRot.set_y(turn);
    }

    if (m_Step == 2 && found && m_Effect.isValid()) {
        eft::g_Manager->killEffect(m_Effect.m_Effect);
        m_Effect.m_Effect = nullptr;
        m_Effect.m_Id = 0;
    }
}

// 0x71009090b0
void HammerKaitenSwing::exit(Player* player) {
    player->m_Flags->action &= ~0x2u;
    if (g_MoveWork.kaitenResizesHit) {
        SetKaitenHitSize(player, player->m_Style->m_HitSize);
    }
    GetShapeRoot(player)->FindShape(sKaitenShapeName)->m_Enabled = false;
    player->m_2ndRot.set_y(0.0f);
    if (m_Effect.isValid()) {
        eft::g_Manager->killEffect(m_Effect.m_Effect);
        m_Effect.m_Effect = nullptr;
        m_Effect.m_Id = 0;
    }
}

HammerKaitenSwing::HammerKaitenSwing(const char* name, s32 id) : State(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld

namespace col {

using collision::hit::ShapeObj;
using collision::result::ResultPair;

// FAKE: the five tables are `__attribute__((used))`; nothing reads them (the sweep is never built from them), main
// still stores them in the static initialiser.
// The head's path of the spin in the hammer's space: the head's position and direction at each
// sample, then the edge's every half sample with its side.
// 0x7102602ed0
__attribute__((used)) static math::Vec3 s_KaitenHeadPos[13] = {
    math::Vec3(-2.9114127f, 2.630854f, -0.2f),
    math::Vec3(-2.6412816f, 3.362545f, -0.2f),
    math::Vec3(-2.1953244f, 4.0118995f, -0.2f),
    math::Vec3(-0.6248166f, 4.8304477f, -0.2f),
    math::Vec3(1.1744603f, 4.12921f, -0.2f),
    math::Vec3(2.081867f, 3.4792879f, -0.2f),
    math::Vec3(2.7548246f, 2.5990214f, -0.2f),
    math::Vec3(2.91914f, 1.3203874f, -0.2f),
    math::Vec3(2.4433851f, 0.003063662f, -0.2f),
    math::Vec3(2.1604376f, -0.506808f, -0.2f),
    math::Vec3(1.7830324f, -0.93946713f, -0.2f),
    math::Vec3(1.5245513f, -1.0525122f, -0.2f),
    math::Vec3(1.2393693f, -1.1217959f, -0.2f),
};
// 0x7102602fa0
__attribute__((used)) static math::Vec3 s_KaitenHeadDir[13] = {
    math::Vec3(-0.46895975f, 0.88321954f, 0.0f),
    math::Vec3(-0.2371f, 0.97148526f, 0.0f),
    math::Vec3(0.009353183f, 0.99995625f, 0.0f),
    math::Vec3(0.62514704f, 0.78050697f, 0.0f),
    math::Vec3(0.9999994f, 0.0010672308f, 0.0f),
    math::Vec3(0.94452393f, -0.3284426f, 0.0f),
    math::Vec3(0.7835883f, -0.62128043f, 0.0f),
    math::Vec3(0.43563527f, -0.9001233f, 0.0f),
    math::Vec3(0.0010672308f, -0.9999994f, 0.0f),
    math::Vec3(-0.2024746f, -0.9792875f, 0.0f),
    math::Vec3(-0.3975412f, -0.9175843f, 0.0f),
    math::Vec3(-0.5154694f, -0.856908f, 0.0f),
    math::Vec3(-0.62433106f, -0.7811598f, 0.0f),
};
// 0x7102603070
__attribute__((used)) static math::Vec3 s_KaitenEdgePos[25] = {
    math::Vec3(-1.9783101f, 0.8734867f, -0.2f),
    math::Vec3(-2.0916207f, 1.144673f, -0.2f),
    math::Vec3(-2.169517f, 1.4295532f, -0.2f),
    math::Vec3(-2.2105737f, 1.7236283f, -0.2f),
    math::Vec3(-2.2139347f, 2.0222578f, -0.2f),
    math::Vec3(-2.1687295f, 2.6945133f, -0.2f),
    math::Vec3(-1.8686895f, 3.2774508f, -0.2f),
    math::Vec3(-1.3570075f, 3.69268f, -0.2f),
    math::Vec3(-0.8152671f, 4.127086f, -0.2f),
    math::Vec3(-0.3096977f, 4.168106f, -0.2f),
    math::Vec3(0.20252076f, 4.1327996f, -0.2f),
    math::Vec3(0.70854264f, 4.021128f, -0.2f),
    math::Vec3(1.1956965f, 3.8352008f, -0.2f),
    math::Vec3(1.6650715f, 3.5282552f, -0.2f),
    math::Vec3(2.052344f, 3.1113882f, -0.2f),
    math::Vec3(2.3350742f, 2.6056716f, -0.2f),
    math::Vec3(2.4412618f, 1.992791f, -0.2f),
    math::Vec3(2.5161073f, 1.7192191f, -0.2f),
    math::Vec3(2.563307f, 1.4417083f, -0.2f),
    math::Vec3(2.5826037f, 1.1631074f, -0.2f),
    math::Vec3(2.5740316f, 0.88627654f, -0.2f),
    math::Vec3(2.567814f, 0.76804096f, -0.2f),
    math::Vec3(2.5501952f, 0.6525021f, -0.2f),
    math::Vec3(2.521379f, 0.5404102f, -0.2f),
    math::Vec3(2.4816186f, 0.43250015f, -0.2f),
};
// 0x7102603200
__attribute__((used)) static math::Vec3 s_KaitenEdgeDir[25] = {
    math::Vec3(-0.46895975f, 0.88321954f, 0.0f),
    math::Vec3(-0.35577774f, 0.9345706f, 0.0f),
    math::Vec3(-0.2371f, 0.97148526f, 0.0f),
    math::Vec3(-0.114759766f, 0.9933933f, 0.0f),
    math::Vec3(0.009353183f, 0.99995625f, 0.0f),
    math::Vec3(0.33568904f, 0.94197285f, 0.0f),
    math::Vec3(0.62514704f, 0.78050697f, 0.0f),
    math::Vec3(0.8459282f, 0.5332968f, 0.0f),
    math::Vec3(0.9999994f, 0.0010672308f, 0.0f),
    math::Vec3(0.9861222f, -0.16602121f, 0.0f),
    math::Vec3(0.94452393f, -0.3284426f, 0.0f),
    math::Vec3(0.87637407f, -0.4816311f, 0.0f),
    math::Vec3(0.7835883f, -0.62128043f, 0.0f),
    math::Vec3(0.6253518f, -0.78034294f, 0.0f),
    math::Vec3(0.43563527f, -0.9001233f, 0.0f),
    math::Vec3(0.22398902f, -0.9745917f, 0.0f),
    math::Vec3(0.0010672308f, -0.9999994f, 0.0f),
    math::Vec3(-0.101234764f, -0.99486256f, 0.0f),
    math::Vec3(-0.2024746f, -0.9792875f, 0.0f),
    math::Vec3(-0.30159006f, -0.9534377f, 0.0f),
    math::Vec3(-0.3975412f, -0.9175843f, 0.0f),
    math::Vec3(-0.45751226f, -0.8892033f, 0.0f),
    math::Vec3(-0.5154694f, -0.856908f, 0.0f),
    math::Vec3(-0.57115734f, -0.8208406f, 0.0f),
    math::Vec3(-0.62433106f, -0.7811598f, 0.0f),
};
// 0x7102603390
__attribute__((used)) static math::Vec3 s_KaitenEdgeSide[25] = {
    math::Vec3(-0.88321954f, -0.46895975f, 0.0f),
    math::Vec3(-0.9345706f, -0.35577774f, 0.0f),
    math::Vec3(-0.97148526f, -0.2371f, 0.0f),
    math::Vec3(-0.9933933f, -0.114759766f, 0.0f),
    math::Vec3(-0.99995625f, 0.009353183f, 0.0f),
    math::Vec3(-0.94197285f, 0.33568904f, 0.0f),
    math::Vec3(-0.78050697f, 0.62514704f, 0.0f),
    math::Vec3(-0.5332968f, 0.8459282f, 0.0f),
    math::Vec3(-0.0010672308f, 0.9999994f, 0.0f),
    math::Vec3(0.16602121f, 0.9861222f, 0.0f),
    math::Vec3(0.3284426f, 0.94452393f, 0.0f),
    math::Vec3(0.4816311f, 0.87637407f, 0.0f),
    math::Vec3(0.62128043f, 0.7835883f, 0.0f),
    math::Vec3(0.78034294f, 0.6253518f, 0.0f),
    math::Vec3(0.9001233f, 0.43563527f, 0.0f),
    math::Vec3(0.9745917f, 0.22398902f, 0.0f),
    math::Vec3(0.9999994f, 0.0010672308f, 0.0f),
    math::Vec3(0.99486256f, -0.101234764f, 0.0f),
    math::Vec3(0.9792875f, -0.2024746f, 0.0f),
    math::Vec3(0.9534377f, -0.30159006f, 0.0f),
    math::Vec3(0.9175843f, -0.3975412f, 0.0f),
    math::Vec3(0.8892033f, -0.45751226f, 0.0f),
    math::Vec3(0.856908f, -0.5154694f, 0.0f),
    math::Vec3(0.8208406f, -0.57115734f, 0.0f),
    math::Vec3(0.7811598f, -0.62433106f, 0.0f),
};

// The static initialiser builds the tables above and the sweep (its destructor at exit).
// 0x710090c5b0
HammerSweep g_HammerKaitenSweep;

// The turn from the samples to the world: mirrored for a spin to the right, then by the camera's angle at "mario" (the
// player found, for the move that follows).
static inline math::Mtx43 CalcKaitenTurnMtx(const HammerKaitenHitCheck& check, fld::player::Player** outMario) {
    math::Mtx43 scale = check.m_Shape->m_Left != 0 ? math::Mtx43::MakeScale(math::Vec3(1.0f, 1.0f, 1.0f))
                                                   : math::Mtx43::MakeScale(math::Vec3(-1.0f, 1.0f, 1.0f));
    fld::player::Player* mario = fld::player::g_Manager->find("mario");
    f32 yawDeg = mario->m_ModelLoads.m_Model->getCamAngle();
    f32 yawRad = -nn::util::DegreeToRadian(yawDeg);
    math::Mtx43 rot = math::Mtx43::MakeRotation(math::Vec3(0.0f, yawRad, 0.0f));
    *outMario = mario;
    return scale * rot;
}

// The sweep's frames from `cur` to `end`, one at every whole frame and one at `end`.
static inline void SampleKaitenFrames(std::vector<HammerSweepFrame>& samples, f32 cur, f32 end) {
    // Kept (possibly original): the pragma: clang unrolls the constant 0..8 pass of HitKaitenIgnoreBlock, main keeps
    // the loop.
#pragma clang loop unroll(disable)
    while (cur < end) {
        f32 next = std::fmin(std::floor(cur + 1.0f), end);
        const HammerSweepFrame frame = g_HammerKaitenSweep.getFrame(cur);
        samples.push_back(frame);
        cur = next;
        if (next == end) {
            const HammerSweepFrame last = g_HammerKaitenSweep.getFrame(next);
            samples.push_back(last);
        }
    }
}

// Whether the objects of `a` and `b` can meet: two different enabled objects with shapes whose
// world spheres (one unit apart at most) overlap, `b`'s groups in `a`'s mask (CollisionStep's test).
static inline bool CanObjectsMeet(const ShapeObj* a, const ShapeObj* b) {
    const collision::object::ObjRoot* oa = a->m_Owner;
    const collision::object::ObjRoot* ob = b->m_Owner;
    if (oa == ob) {
        return false;
    }
    u32 hit = oa->m_CollideMask & ob->m_Group;
    if (hit == 0 && (ob->m_CollideMask & oa->m_Group) == 0) {
        return false;
    }
    if (!oa->m_Enabled || !oa->m_Active || !ob->m_Enabled || !ob->m_Active) {
        return false;
    }
    if (oa->m_Shapes.empty() || ob->m_Shapes.empty()) {
        return false;
    }
    math::Vec3 centerA = oa->m_PrevBoundsCenter;
    f32 radiusA = oa->m_PrevBoundsRadius;
    math::Vec3 centerB = ob->m_PrevBoundsCenter;
    f32 reach = radiusA + (ob->m_PrevBoundsRadius + 1.0f);
    math::Vec3 d = centerB - centerA;
    return d.LengthSquared() < reach * reach && hit != 0;
}

// Whether `a` stops at `b` (else it passes through).
// FIXME: main reads ShapeObj + 0xa0 and + 0xa4 (m_HitIndices[2] and [3]) as group masks here.
// Whether the group mask `mask` (kept as a hit index, see StopsAt) has `group`.
static inline bool HitsGroup(s32 mask, u32 group) {
    return (static_cast<u32>(mask) & group) != 0;
}

static inline bool StopsAt(const ShapeObj& a, const ShapeObj& b) {
    return HitsGroup(a.m_HitIndices[2], b.m_Group) && HitsGroup(b.m_HitIndices[3], a.m_Group);
}

// A shape met at `frame`, returned by value (main stores both words of the entry as integers).
static inline HammerKaitenShapeHit MakeShapeHit(ShapeObj* other, f32 frame) {
    HammerKaitenShapeHit hit;
    hit.m_Other = other;
    hit.m_Distance = frame;
    return hit;
}

// The head's way from the sample `f0` to `f1`, at its own distance and at 3 from the character, against the other
// shapes. True when the spin stops at one.
static inline bool HitKaitenShapes(const HammerKaitenHitCheck& check, math::Mtx43 turn,
                                   const HammerSweepFrame& f0, const HammerSweepFrame& f1) {
    math::Vec3 upDir = f0.m_Work[0];
    math::Vec3 p0 = turn.Transform(f0.m_Work[1]);
    f32 xzLen = p0.XZ_Length();
    f32 rest0 = f0.m_RestA;
    math::Vec3 p1 = turn.Transform(f1.m_Work[1]);
    f32 rest1 = f1.m_RestA;
    math::Vec3 up = turn.TransformNormal(upDir);
    f32 scales[2] = {1.0f, 3.0f / xzLen};
    std::vector<HammerKaitenShapeHit> hits;
    for (s32 pass = 0; pass < 2; pass++) {
        f32 scale = scales[pass];
        math::Vec3 step = (p1 * scale - p0 * scale) / 4.0f;
        math::Vec3 base = p0 * scale;
        for (s32 sub = 0;; sub++) {
            if (sub == 4) {
                break;
            }
            bool goes = true;
            {
                const math::Vec3& pos = check.m_Shape->m_Pos;
                math::Vec3 p0Pos = p0 + pos;
                math::Vec3 p1Pos = p1 + pos;
                math::Vec3 segStart = (base + step * static_cast<f32>(sub)) + pos;
                math::Vec3 segEnd = (base + step * static_cast<f32>(sub + 1)) + pos;
                segStart.set_y(p0Pos.get_y());
                segEnd.set_y(p1Pos.get_y());
                collision::shape::Segment segInit;
                segInit.start._v = segStart._v;
                segInit.end._v = segEnd._v;
                ShapeObj probe(0x20, 0x4455a);
                probe.SetShape(segInit);

                f32 frame = rest0 + (rest1 - rest0) * static_cast<f32>(sub) * 0.25f;
                math::Vec3 dir = segStart - segEnd;
                ShapeObj* self = check.m_Self;
                const std::vector<ShapeObj*>& others = *check.m_Others;
                std::vector<ShapeObj*>::const_iterator end = others.end();
                for (std::vector<ShapeObj*>::const_iterator it = others.begin(); it != end && goes; ++it) {
                    ShapeObj* other = *it;
                    if (self == other) {
                        continue;
                    }
                    // FAKE: the two weights give the loop the block frequencies main's spills need.
                    if (__builtin_expect_with_probability(!CanObjectsMeet(self, other), 0, 0.67)) {
                        continue;
                    }
                    collision::object::ObjRoot* theirs = other->m_Owner;
                    bool meets =
                        collision::hit::HitShapeObj(probe, *other, math::Mtx43::Identity(), theirs->m_Matrix, nullptr);
                    // FAKE: branch weight: it decides the order of the blocks.
                    if (__builtin_expect_with_probability(!meets, 1, 0.6696)) {
                        continue;
                    }
                    if (!StopsAt(*self, *other)) {
                        hits.push_back(MakeShapeHit(other, frame));
                        continue;
                    }
                    math::Vec3 way = dir;
                    if (!way.Normalize()) {
                        way = -up;
                    }
                    hammerHitResult hitResult = {};
                    hitResult.pos = segStart;
                    hitResult.normal = way;
                    hitResult.from = segStart;
                    hitResult.to = way;
                    hitResult.frame = frame;
                    hitResult.isDamage = true;
                    hitResult.isShake = check.m_Shape->m_Level != 3;
                    hitResult.passes = false;
                    // FAKE: the assume reads the heap manager before the shape: one instruction less between the
                    // shape's read and its last use, which settles a register tie.
                    __builtin_assume(mem::g_Manager != nullptr);
                    ResultPair pair = {};
                    pair.m_Self = check.m_Self;
                    pair.m_Other = other;
                    pair.m_Result.reset(new util::DynamicTuple::DynamicTupleCore<hammerHitResult>(hitResult));
                    check.m_Results->push_back(pair);
                    goes = false;
                }
                // FAKE: hides the flag's value, or clang ends the probe once per outcome.
                FAKE_VALUE(goes);
            }
            if (!goes) {
                return true;
            }
        }
    }
    if (hits.empty()) {
        return false;
    }
    std::sort(hits.begin(), hits.end(), NearerShapeHit());
    for (const HammerKaitenShapeHit& hit : hits) {
        ShapeObj* other = hit.m_Other;
        if (other->m_Group == 0x40 || other->m_Group == 0x40000 || other->m_Group == 0x400) {
            continue;
        }
        ResultPair pair;
        pair.m_Other = other;
        pair.m_Pos.m_Word18 = 0;
        pair.m_Self = check.m_Self;
        pair.m_Pos.m_Word10 = 0;
        std::vector<ResultPair>* results = check.m_Results;
        // FAKE: empty asm that reads `other` with the results' pointer: `other` lives longer than the
        // loop's iterator and takes x8 as in main.
        asm("" : "+r"(results) : "r"(other));
        results->push_back(pair);
        return true;
    }
    return false;
}

// The head's pose at every eighth of the spin's way round.
static inline std::vector<math::Mtx43> MakeKaitenPoses() {
    std::vector<math::Mtx43> poses;
    math::Vec3 axis(0.0f, 0.0f, 1.0f);
    f32 radius = -5.0f;
    f32 zeroZ = 0.0f;
    for (s32 i = 0; i < 42; i++) {
        f32 deg0 = static_cast<f32>(i) * 45.0f + (-90.0f);
        f32 deg1 = static_cast<f32>(i + 1) * 45.0f + (-90.0f);
        f32 rad0 = nn::util::DegreeToRadian(deg0);
        f32 s0 = sinf(rad0);
        f32 c0 = cosf(rad0);
        math::Vec3 p0(0.0f, 2.0f, 0.0f);
        p0.set_x(c0 * radius - s0 * zeroZ);
        p0.set_z(c0 * zeroZ + s0 * radius);

        f32 rad1 = nn::util::DegreeToRadian(deg1);
        f32 s1 = sinf(rad1);
        f32 c1 = cosf(rad1);
        math::Vec3 p1(0.0f, 2.0f, 0.0f);
        p1.set_x(c1 * radius - s1 * zeroZ);
        p1.set_z(s1 * radius + c1 * zeroZ);

        math::Vec3 dir = p1 - p0;
        dir.Normalize();

        math::Quat q = math::Quat::SetRotationArc(axis, dir);
        math::Mtx43 m = math::Mtx43::MakeRotation(q);

        math::Mtx43 rot;
        math::SetRotateAxisAngle(rot, axis, -90.0f);
        math::Mtx43 pose = rot * m;
        pose._m.val[3] = p0._v;
        poses.push_back(pose);
    }
    return poses;
}

// Whether the spin's first eight samples meet a face of the scene; false inside a "BB_IgnoreBlockLv" shape.
static inline bool HitKaitenIgnoreBlock(HammerKaitenHitCheck& check) {
    if (!fld::col::FindHitShape("BB_IgnoreBlockLv", check.m_Shape->m_Pos, 0.0f).empty()) {
        return false;
    }
    fld::player::Player* mario;
    math::Mtx43 turn = CalcKaitenTurnMtx(check, &mario);
    std::vector<HammerSweepFrame> samples;
    math::Vec3 offset = mario->m_Position;
    offset -= check.m_Shape->m_Pos;
    turn *= math::Mtx43::MakeTranslation(offset);
    SampleKaitenFrames(samples, 0.0f, 8.0f);
    for (s64 s = 0; s < static_cast<s32>(samples.size()) - 1; s++) {
        if (check.sweepStep(turn, samples[s], samples[s + 1], true, true)) {
            return true;
        }
    }
    return false;
}

// Sweeps the head from the frame `from` to `to` against the scene and the other shapes until something stops it.
static inline void SweepKaiten(HammerKaitenHitCheck& check, f32 from, f32 to, bool ignoresBlock) {
    fld::player::Player* mario;
    math::Mtx43 turn = CalcKaitenTurnMtx(check, &mario);
    std::vector<HammerSweepFrame> samples;
    math::Vec3 offset = mario->m_Position;
    offset -= check.m_Shape->m_Pos;
    turn *= math::Mtx43::MakeTranslation(offset);
    SampleKaitenFrames(samples, from, to);
    if (static_cast<s32>(samples.size()) < 2) {
        return;
    }

    if (ignoresBlock) {
        s64 count = static_cast<s32>(samples.size()) - 1;
        s64 s = 0;
        do {
            if (check.sweepStep(turn, samples[s], samples[s + 1], true, false)) {
                break;
            }
            s++;
        } while (s < count);
        return;
    }

    s64 s = 0;
    do {
        if (check.sweepStep(turn, samples[s], samples[s + 1], false, false)) {
            return;
        }
        if (HitKaitenShapes(check, turn, samples[s], samples[s + 1])) {
            return;
        }
        s++;
    } while (s < static_cast<s32>(samples.size()) - 1);
}

// Keeps `faces` as the faces of the check, in place of the old ones.
static inline void SetKaitenFaces(HammerKaitenHitCheck& check, std::unique_ptr<FaceHitList, FaceHitListDeleter> faces) {
    check.m_Faces.reset(faces.get());
    faces.release();
}

// Collects the map's faces in the box around the whole spin.
static inline void CollectKaitenFaces(HammerKaitenHitCheck& check) {
    u32 maxFaces = collision::dbg::g_DebugFlag.m_HammerFaceMax * 2;
    std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
    SetKaitenFaces(check, tree->collectFaces(g_HammerKaitenSweep.m_Center + check.m_Shape->m_Pos,
                                             g_HammerKaitenSweep.m_Extent, 0x0011b6f080118b1bULL, maxFaces));
}

// 0x7100909bb0
void HitHammerKaitenMesh(user::HammerKaitenShape& shape, ShapeObj* self, const std::vector<ShapeObj*>& others,
                         std::vector<ResultPair>& results) {
    if (others.empty()) {
        return;
    }

    HammerKaitenHitCheck check = {&shape, self, &others, &results, nullptr};

    if (g_HammerKaitenSweep.m_Frames.empty()) {
        g_HammerKaitenSweep.init(MakeKaitenPoses());
    }

    CollectKaitenFaces(check);

    if (shape.m_ChecksIgnoreBlock) {
        shape.m_ChecksIgnoreBlock = false;
        shape.m_IgnoresBlock = HitKaitenIgnoreBlock(check);
    }
    if (shape.m_FromAngle == shape.m_ToAngle) {
        return;
    }
    SweepKaiten(check, shape.m_FromAngle, shape.m_ToAngle, shape.m_IgnoresBlock);
}

// Where the line from `a` to `b` meets the one from `c` to `d` seen from above, on the first; `a` when they are
// parallel.
static inline math::Vec3 CrossXZ(const math::Vec3& a, const math::Vec3& b, const math::Vec3& c, const math::Vec3& d) {
    f32 cross = (a.get_x() - b.get_x()) * (d.get_z() - c.get_z()) - (a.get_z() - b.get_z()) * (d.get_x() - c.get_x());
    if (cross != 0.0f) {
        f32 u = ((d.get_z() - c.get_z()) * (d.get_x() - b.get_x()) +
                 (c.get_x() - d.get_x()) * (d.get_z() - b.get_z())) /
                cross;
        return a * u + b * (1.0f - u);
    }
    return a;
}

// The mesh shape a map face of the object `object` belongs to: the shape "mesh" of that object, else the first mesh
// shape that is on (as in HammerHitCheck::entryMeshHit); null for none.
static inline ShapeObj* FindHitMesh(const HammerKaitenHitCheck& check, const char* object) {
    std::string name(object);
    const std::vector<ShapeObj*>& others = *check.m_Others;
    std::vector<ShapeObj*>::const_iterator it = std::find_if(others.begin(), others.end(), [&name](ShapeObj* shape) {
        if (std::string_view(shape->m_Name) != std::string_view("mesh")) {
            return false;
        }
        std::string_view object = name;
        return std::string_view(shape->m_Owner->m_Name) == object;
    });
    if (it != others.end()) {
        return *it;
    }
    it = std::find_if(others.begin(), others.end(), [](ShapeObj* shape) {
        if (shape->m_ShapeKind != collision::hit::SHAPE_KIND_SMESH) {
            return false;
        }
        shape->MarkChanged();
        // FIXME: main reads the byte at ShapeObj + 0x54 (in m_Shape) as "on".
        return shape->m_Shape[0x24] != 0;
    });
    return it == others.end() ? nullptr : *it;
}

// A cleared result of a face, which does damage.
static inline hammerHitResult MakeMeshResult() {
    hammerHitResult result = {};
    result.isDamage = true;
    result.pad_44 = 0;
    return result;
}

// The part for a face, not filled in yet.
static inline collision::result::ResultMeshHit MakeClearMesh() {
    collision::result::ResultMeshHit mesh;
    mesh.face = 0;
    mesh.flags = 0;
    mesh.attribute = 0;
    return mesh;
}

// Adds the hit of the head with the map's face at `pos` (of the shape `node`) at `frame` to the results, as a hit
// of `mesh`.
// Not static: main inlines it only at the link (its two vector parameters keep the best hit in memory until then).
void EntryKaitenMeshHit(const HammerKaitenHitCheck& check, ShapeObj* mesh, f32 frame, const math::Vec3& pos,
                        const math::Vec3& normal, const char* node, u64 attribute, u32 word28) {
    bool passes = (attribute & 0x80001000) != 0;
    HammerHit hit = {MakeMeshResult(), MakeClearMesh(), nullptr};
    hit.m_Result.pos = pos;
    hit.m_Result.normal = normal;
    hit.m_Result.frame = frame;
    hit.m_Result.isShake = check.m_Shape->m_Level != 3;
    hit.m_Result.passes = passes;
    hit.m_Result.from = pos;
    hit.m_Result.to = normal;
    hit.m_Other = mesh;
    hit.m_Mesh.node.assign(node);
    hit.m_Mesh.pos = pos;
    hit.m_Mesh.normal = normal;
    hit.m_Mesh.flags = attribute;
    hit.m_Mesh.attribute = word28;

    ResultPair pair;
    pair.m_Self = check.m_Self;
    pair.m_Other = hit.m_Other;
    pair.m_Pos.m_Word10 = 0;
    pair.m_Pos.m_Word18 = 0;
    pair.m_Result.reset(new util::DynamicTuple::DynamicTupleCore<hammerHitResult, collision::result::ResultMeshHit>(
        hit.m_Result, hit.m_Mesh));
    check.m_Results->push_back(pair);
}

// FAKE: a CollisionSegment whose end is worked out after its start is stored (its constructor takes
// both at once).
struct HeadLine {
    math::Vec3 start;
    math::Vec3 end;
};

// The height of `from` for `v`.
static inline void CopyHeight(math::Vec3& v, const math::Vec3& from) {
    v.set_y(from.get_y());
}

// 0x710090b284
bool HammerKaitenHitCheck::sweepStep(const math::Mtx43& turn, const HammerSweepFrame& from,
                                     const HammerSweepFrame& to, bool wide, bool sceneOnly) {
    f32 toRest = to.m_RestA;
    f32 fromRest = from.m_RestA;
    math::Vec3 center = m_Shape->m_Pos;
    math::Vec3 toHead = turn.Transform(to.m_Work[1]);
    math::Vec3 fromHead = turn.Transform(from.m_Work[1]);
    CollisionSegment bestSegment(center + fromHead, center + toHead);
    CollisionResult best;
    const char* bestShape = nullptr;
    u64 excludeMask = wide ? 0xc000000000000000ULL : 0ULL;
    u64 faceMask = wide ? 0x0011b6f080118b1bULL : 0xc011b6f080118b1bULL;
    // Each test takes its own reference to the map's octree.
    auto checkSegment = [&](const CollisionSegment& segment, CollisionResult* result) {
        std::shared_ptr<collision::hit::CheckCTree> tree = collision::hit::GetMapTree();
        return tree->checkSegmentScene(segment, result, reinterpret_cast<const u64*>(&m_Faces), nullptr, faceMask,
                                       excludeMask);
    };
    f32 len = fromHead.Length();
    s32 steps = static_cast<s32>(len * 2.0f);
    f32 fSteps = static_cast<f32>(steps);
    f32 bestRatio = 0.0f;
    f32 nearest = -1.0f;

    // Segments from the head's path through the character's height, three heights each.
    for (s32 k = 0; k < 3; k++) {
        f32 yOffset = static_cast<f32>(k - 1) * 0.6f;
        for (s32 t = 1; t <= steps; t++) {
            f32 frac = static_cast<f32>(t) / fSteps;
            if (frac <= 0.5f && k != 1) {
                continue;
            }
            HeadLine line = {fromHead * frac + m_Shape->m_Pos, toHead * frac + m_Shape->m_Pos};
            CollisionSegment& segment = reinterpret_cast<CollisionSegment&>(line);
            segment.m_Start.set_y(yOffset + (fromHead.get_y() + m_Shape->m_Pos.get_y()));
            segment.m_End.set_y(yOffset + (toHead.get_y() + m_Shape->m_Pos.get_y()));
            CollisionResult result;
            checkSegment(segment, &result);
            if (result.m_Object == nullptr) {
                continue;
            }
            math::Vec3 toHit = result.m_Hit.m_Pos - segment.m_Start;
            math::Vec3 way = segment.m_End - segment.m_Start;
            f32 ratio = toHit.Length() / way.Length();
            if (nearest < 0.0f || nearest > ratio) {
                nearest = ratio;
                bestRatio = ratio;
                bestSegment = segment;
                best.m_Object = result.m_Object;
                bestShape = result.m_Shape;
                best.m_Hit.m_Pos = result.m_Hit.m_Pos;
                best.m_Hit.m_Normal = result.m_Hit.m_Normal;
                best.m_Hit.m_Attribute = result.m_Hit.m_Attribute;
                best.m_Hit.m_Word28 = result.m_Hit.m_Word28;
            }
        }
    }
    if (best.m_Object == nullptr) {
        return false;
    }

    // Narrows the hit down: the point of the head's path that lies in the direction of the hit
    // from the character, and the segment across the head there at the height of the hit.
    f32 adjust = 0.01f;
    bool done = false;
    for (s32 i = 0; !done; i++) {
        if (i == 16) {
            break;
        }
        CollisionResult result;
        math::Vec3 start = m_Shape->m_Pos;
        start.set_y(best.m_Hit.m_Pos.get_y());
        bool hitAhead;
        {
            std::shared_ptr<collision::hit::CheckCTree> tree = collision::hit::GetMapTree();
            hitAhead = tree->checkSegmentScene(CollisionSegment(start, best.m_Hit.m_Pos), &result,
                                               reinterpret_cast<const u64*>(&m_Faces), nullptr, faceMask, excludeMask);
        }
        math::Vec3 a;
        if (hitAhead) {
            a = result.m_Hit.m_Pos;
        } else {
            a = best.m_Hit.m_Pos;
        }

        math::Vec3 dir = best.m_Hit.m_Pos - start;
        if (!dir.Normalize()) {
            dir = math::Vec3(0.0f, 0.0f, 0.0f);
        }
        math::Vec3 headPoint = CrossXZ(fromHead, toHead, math::Vec3::Zero(), dir * len);

        math::Vec3 behind;
        behind = headPoint + m_Shape->m_Pos;
        math::Vec3 target;
        target = best.m_Hit.m_Pos;
        CopyHeight(behind, target);
        bool hitBehind;
        {
            std::shared_ptr<collision::hit::CheckCTree> tree = collision::hit::GetMapTree();
            hitBehind = tree->checkSegmentScene(CollisionSegment(behind, target), &result,
                                                reinterpret_cast<const u64*>(&m_Faces), nullptr, faceMask, excludeMask);
        }
        math::Vec3 b;
        if (hitBehind) {
            b = result.m_Hit.m_Pos;
        } else {
            b = target;
        }

        f32 share = 0.5f * ((a - m_Shape->m_Pos).XZ_Length() / headPoint.XZ_Length() +
                            (b - m_Shape->m_Pos).XZ_Length() / headPoint.XZ_Length());
        HeadLine narrowLine = {fromHead * share + m_Shape->m_Pos, toHead * share + m_Shape->m_Pos};
        CollisionSegment& narrowSeg = reinterpret_cast<CollisionSegment&>(narrowLine);
        narrowSeg.m_Start.set_y(a.get_y());
        narrowSeg.m_End.set_y(a.get_y());
        CollisionResult narrow;
        checkSegment(narrowSeg, &narrow);
        // Done when the step met nothing or nothing nearer.
        if (narrow.m_Object == nullptr) {
            adjust = i == 0 ? 0.2f : 0.05f;
            done = true;
            continue;
        }
        math::Vec3 toHit = narrow.m_Hit.m_Pos - narrowSeg.m_Start;
        math::Vec3 way = narrowSeg.m_End - narrowSeg.m_Start;
        f32 ratio = toHit.Length() / way.Length();
        if (!(bestRatio > ratio)) {
            done = true;
            continue;
        }
        bestRatio = ratio;
        bestSegment = narrowSeg;
        best.m_Object = narrow.m_Object;
        bestShape = narrow.m_Shape;
        best.m_Hit.m_Pos = narrow.m_Hit.m_Pos;
        best.m_Hit.m_Normal = narrow.m_Hit.m_Normal;
        best.m_Hit.m_Attribute = narrow.m_Hit.m_Attribute;
        best.m_Hit.m_Word28 = narrow.m_Hit.m_Word28;
    }

    if (sceneOnly) {
        return true;
    }

    ShapeObj* mesh = FindHitMesh(*this, static_cast<const char*>(best.m_Object));
    if (mesh == nullptr) {
        return true;
    }

    f32 ratio = (best.m_Hit.m_Pos - bestSegment.m_Start).Length() /
                (bestSegment.m_End - bestSegment.m_Start).Length();
    EntryKaitenMeshHit(*this, mesh, std::max(fromRest + (toRest - fromRest) * ratio - adjust, 0.0f),
                       best.m_Hit.m_Pos, best.m_Hit.m_Normal, bestShape, best.m_Hit.m_Attribute,
                       best.m_Hit.m_Word28);
    return true;
}

}  // namespace col
}  // namespace wld
