// The swing of the spin hammer (wld::fld::player::state::HammerKaitenSwing) and its hit test
// against the map and the other shapes (0x71009076d8-0x710090c990).

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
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
#include "math/interp.h"
#include "math/quat.h"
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
        bool inRange = angle >= collision::dbg::g_DebugFlag.m_1d4 &&
                       angle <= collision::dbg::g_DebugFlag.m_1d0;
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

__attribute__((always_inline)) static inline math::Mtx43 CalcKaitenTurnMtx(const user::HammerKaitenShape& shape) {
    math::Vec3 s = shape.m_Left != 0 ? math::Vec3(1.0f, 1.0f, 1.0f) : math::Vec3(-1.0f, 1.0f, 1.0f);
    // FAKE: FAKE_VALUE_FP (docs/FAKES.md): keeps s opaque so SetScale stays before find("mario") with its 3 masked rows as in main.
    FAKE_VALUE_FP(s._v);
    math::Mtx43 scale = math::Mtx43::MakeScale(s);
    fld::player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
    f32 yawDeg = mario->m_ModelLoads.m_Model->getCamAngle();
    f32 yawRad = yawDeg * (-nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    return (scale * math::Mtx43::MakeRotation(math::Vec3(0.0f, yawRad, 0.0f))) *
           math::Mtx43::MakeTranslation(mario->m_Position - shape.m_Pos);
}

static inline void SampleKaitenFrames(std::vector<HammerSweepFrame>& samples, f32 cur, f32 end) {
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

// 0x7100909bb0
void HitHammerKaitenMesh(user::HammerKaitenShape& shape, ShapeObj* self, const std::vector<ShapeObj*>& others,
                         std::vector<ResultPair>& results) {
    if (others.empty()) {
        return;
    }

    HammerKaitenHitCheck check;
    check.m_Shape = &shape;
    check.m_Self = self;
    check.m_Others = &others;
    check.m_Results = &results;

    if (g_HammerKaitenSweep.m_Frames.empty()) {
        std::vector<math::Mtx43> poses;
        math::Vec3 axis(0.0f, 0.0f, 1.0f);
        axis.Normalize();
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
            p1.set_z(c1 * zeroZ + s1 * radius);

            math::Vec3 dir = p1 - p0;
            dir.Normalize();

            math::Quat q(nn::util::neon::QuaternionMakeVectorRotation(axis._v, dir._v));
            math::Mtx43 m;
            m._m.val[3] = nn::util::neon::VectorZero();
            m.SetRotate(q);

            f32 rotRad = nn::util::DegreeToRadian(-90.0f);
            f32 rs = sinf(rotRad);
            f32 rc = cosf(rotRad);
            f32 t = 1.0f - rc;
            f32 ux = axis.get_x();
            f32 uy = axis.get_y();
            f32 uz = axis.get_z();
            f32 xx = ux * ux;
            f32 yy = uy * uy;
            f32 zz = uz * uz;
            f32 m00 = rc + t * xx;
            f32 m10 = t * ux * uy - rs * uz;
            f32 m20 = t * ux * uz + rs * uy;
            f32 m01 = t * ux * uy + rs * uz;
            f32 m11 = rc + t * yy;
            f32 m21 = t * uy * uz - rs * ux;
            f32 m02 = t * ux * uz - rs * uy;
            f32 m12 = t * uy * uz + rs * ux;
            f32 m22 = rc + t * zz;
            math::Mtx43 rot(m00, m01, m02, m10, m11, m12, m20, m21, m22, 0.0f, 0.0f, 0.0f);
            math::Mtx43 pose = rot * m;
            pose.set_axis_w(p0);
            poses.push_back(pose);
        }
        g_HammerKaitenSweep.init(poses);
    }

    {
        u32 maxFaces = collision::dbg::g_DebugFlag.m_HammerFaceMax * 2;
        std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
        FaceHitList* faces =
            tree->collectFaces(shape.m_Pos + g_HammerKaitenSweep.m_Center, g_HammerKaitenSweep.m_Extent,
                               0x0011b6f080118b1bULL, maxFaces)
                .release();
        check.m_Faces.reset(faces);
    }

    if (shape.m_ChecksIgnoreBlock) {
        shape.m_ChecksIgnoreBlock = false;
        if (fld::col::FindHitShape("BB_IgnoreBlockLv", shape.m_Pos, 0.0f).empty()) {
            math::Mtx43 turn = CalcKaitenTurnMtx(shape);
            std::vector<HammerSweepFrame> samples;
            f32 end = 8.0f;
            // FAKE: FAKE_VALUE_FP (docs/FAKES.md): keeps the 0..8 sampling loop rolled as in main.
            FAKE_VALUE_FP(end);
            SampleKaitenFrames(samples, 0.0f, end);
            s64 count = static_cast<s32>(samples.size()) - 1;
            s64 s = 0;
            for (; s < count; s++) {
                if (check.sweepStep(turn, samples[s], samples[s + 1], true, true)) {
                    break;
                }
            }
            shape.m_IgnoresBlock = s < count;
        } else {
            shape.m_IgnoresBlock = false;
        }
    }
    if (shape.m_FromAngle == shape.m_ToAngle) {
        return;
    }

    math::Mtx43 turn = CalcKaitenTurnMtx(shape);

    std::vector<HammerSweepFrame> samples;
    SampleKaitenFrames(samples, shape.m_FromAngle, shape.m_ToAngle);
    if (static_cast<s32>(samples.size()) < 2) {
        return;
    }

    if (shape.m_IgnoresBlock) {
        s64 count = static_cast<s32>(samples.size()) - 1;
        for (s64 s = 0; s < count; s++) {
            if (check.sweepStep(turn, samples[s], samples[s + 1], true, false)) {
                break;
            }
        }
        return;
    }

    for (s32 s = 0; s < static_cast<s32>(samples.size()) - 1; s++) {
        if (check.sweepStep(turn, samples[s], samples[s + 1], false, false)) {
            break;
        }
        const HammerSweepFrame& f0 = samples[s];
        const HammerSweepFrame& f1 = samples[s + 1];
        math::Vec3 p0 = turn.Transform(f0.m_Work[1]);
        math::Vec3 p1 = turn.Transform(f1.m_Work[1]);
        math::Vec3 fallbackDir = -turn.TransformNormal(f0.m_Work[0]);
        f32 rest0 = f0.m_RestA;
        f32 restDelta = f1.m_RestA - rest0;
        f32 xzLen = p0.XZ_Length();
        f32 scales[2] = {1.0f, 3.0f / xzLen};
        std::vector<HammerKaitenShapeHit> hits;
        bool keepGoing = true;
        for (s32 pass = 0; pass < 2; pass++) {
            f32 scale = scales[pass];
            math::Vec3 base = p0 * scale;
            math::Vec3 step = (p1 * scale - base) * 0.25f;
            for (s32 sub = 0; sub < 4 && keepGoing; sub++) {
                math::Vec3 segStart = (base + step * static_cast<f32>(sub)) + shape.m_Pos;
                math::Vec3 segEnd = (base + step * static_cast<f32>(sub + 1)) + shape.m_Pos;
                segStart.set_y((p0 + shape.m_Pos).get_y());
                segEnd.set_y((p1 + shape.m_Pos).get_y());
                collision::shape::Segment segInit;
                segInit.start._v = segStart._v;
                segInit.end._v = segEnd._v;
                ShapeObj probe;
                probe.SetShape(segInit);
                probe.m_Group = 0x20;
                probe.m_CollideMask = 0x4455a;

                f32 frame = rest0 + restDelta * static_cast<f32>(sub) * 0.25f;
                math::Vec3 dir = segStart - segEnd;
                for (std::vector<ShapeObj*>::const_iterator it = others.begin(); it != others.end(); ++it) {
                    ShapeObj* other = *it;
                    if (other == self) {
                        continue;
                    }
                    collision::object::ObjRoot* mine = self->m_Owner;
                    collision::object::ObjRoot* theirs = other->m_Owner;
                    if (mine == theirs) {
                        continue;
                    }
                    u32 meets = theirs->m_Group & mine->m_CollideMask;
                    if (meets == 0 && (mine->m_Group & theirs->m_CollideMask) == 0) {
                        continue;
                    }
                    if (!mine->m_Enabled || !mine->m_Active || !theirs->m_Enabled || !theirs->m_Active) {
                        continue;
                    }
                    if (mine->m_Shapes.empty() || theirs->m_Shapes.empty()) {
                        continue;
                    }
                    math::Vec3 apart = theirs->m_PrevBoundsCenter - mine->m_PrevBoundsCenter;
                    f32 reach = mine->m_PrevBoundsRadius + theirs->m_PrevBoundsRadius + 1.0f;
                    if (!(apart.LengthSquared() < reach * reach) || meets == 0) {
                        continue;
                    }
                    if (!collision::hit::HitShapeObj(probe, *other, math::Mtx43::Identity(), theirs->m_Matrix,
                                                     nullptr)) {
                        continue;
                    }
                    if ((other->m_Group & static_cast<u32>(self->m_HitIndices[2])) != 0 &&
                        (self->m_Group & static_cast<u32>(other->m_HitIndices[3])) != 0) {
                        if (!dir.Normalize()) {
                            dir = fallbackDir;
                        }
                        hammerHitResult hitResult = {};
                        hitResult.pos = segStart;
                        hitResult.normal = dir;
                        hitResult.from = segStart;
                        hitResult.to = dir;
                        hitResult.frame = frame;
                        hitResult.isDamage = true;
                        hitResult.isShake = shape.m_Level != 3;
                        hitResult.passes = false;
                        ResultPair pair;
                        pair.m_Self = self;
                        pair.m_Other = other;
                        pair.m_Pos.m_Word10 = 0;
                        pair.m_Pos.m_Word18 = 0;
                        pair.m_Result.reset(new util::DynamicTuple::DynamicTupleCore<hammerHitResult>(hitResult));
                        results.emplace_back(pair);
                        keepGoing = false;
                        break;
                    }
                    HammerKaitenShapeHit hit;
                    hit.m_Other = other;
                    hit.m_Distance = frame;
                    hits.push_back(hit);
                }
            }
            if (!keepGoing) {
                break;
            }
        }
        if (!keepGoing) {
            return;
        }
        if (!hits.empty()) {
            std::sort(hits.begin(), hits.end(), NearerShapeHit());
            for (std::vector<HammerKaitenShapeHit>::iterator it = hits.begin(); it != hits.end(); ++it) {
                u32 grp = it->m_Other->m_Group;
                if (grp == 0x40 || grp == 0x40000 || grp == 0x400) {
                    continue;
                }
                ResultPair pair;
                pair.m_Self = self;
                pair.m_Other = it->m_Other;
                pair.m_Pos.m_Word10 = 0;
                pair.m_Pos.m_Word18 = 0;
                results.push_back(pair);
                return;
            }
        }
    }
}

// 0x710090a894
bool HammerKaitenHitCheck::sweepStep(const math::Mtx43& turn, const HammerSweepFrame& from,
                                     const HammerSweepFrame& to, bool sceneOnly, bool wide) {
    u64 faceMask = wide ? 0x0011b6f080118b1bULL : 0xc011b6f080118b1bULL;
    u64 excludeMask = wide ? 0xc000000000000000ULL : 0ULL;

    math::Vec3 fromHead = turn.Transform(from.m_Work[1]);
    f32 len = fromHead.Length();
    s32 steps = static_cast<s32>(len * 2.0f);
    if (steps < 1) {
        return false;
    }

    f32 fromRest = from.m_RestA;
    f32 toRest = to.m_RestA;
    math::Vec3 toHead = turn.Transform(to.m_Work[1]);
    math::Vec3 startBase = m_Shape->m_Pos + fromHead;
    math::Vec3 endBase = m_Shape->m_Pos + toHead;
    f32 fSteps = static_cast<f32>(steps);

    // Each test takes its own reference to the map's octree.
    auto checkSegment = [&](const CollisionSegment& segment, CollisionResult* result) {
        std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
        CollisionWorld* world = reinterpret_cast<CollisionWorld*>(tree.get());
        return world->checkSegmentScene(segment, result, reinterpret_cast<const u64*>(&m_Faces), nullptr, faceMask,
                                        excludeMask);
    };

    // The nearest hit: what it met (its name), the face and where.
    f32 nearest = -1.0f;
    f32 bestRatio = 0.0f;
    const void* bestObject = nullptr;
    const char* bestShape = nullptr;
    u64 bestAttribute;
    u32 bestWord28;
    math::Vec3 bestPos(0.0f, 0.0f, 0.0f);
    math::Vec3 bestNormal(0.0f, 0.0f, 0.0f);
    math::Vec3 bestFrom = startBase;
    math::Vec3 bestTo = endBase;

    // Segments from the head's path through the character's height, three heights each.
    for (s32 k = 0; k < 3; k++) {
        f32 yOffset = static_cast<f32>(k - 1) * 0.6f;
        for (s32 t = 1; t <= steps; t++) {
            f32 frac = static_cast<f32>(t) / fSteps;
            if (frac <= 0.5f && k != 1) {
                continue;
            }
            math::Vec3 p0 = m_Shape->m_Pos + fromHead * frac;
            math::Vec3 p1 = m_Shape->m_Pos + toHead * frac;
            p0.set_y(m_Shape->m_Pos.get_y() + fromHead.get_y() + yOffset);
            p1.set_y(m_Shape->m_Pos.get_y() + toHead.get_y() + yOffset);
            CollisionSegment segment(p0, p1);
            CollisionResult result;
            checkSegment(segment, &result);
            if (result.m_Object == nullptr) {
                continue;
            }
            f32 ratio = (result.m_Hit.m_Pos - p0).Length() / (p1 - p0).Length();
            if (nearest < 0.0f || nearest > ratio) {
                nearest = ratio;
                bestRatio = ratio;
                bestObject = result.m_Object;
                bestShape = result.m_Shape;
                bestAttribute = result.m_Hit.m_Attribute;
                bestWord28 = result.m_Hit.m_Word28;
                bestPos = result.m_Hit.m_Pos;
                bestNormal = result.m_Hit.m_Normal;
                bestFrom = p0;
                bestTo = p1;
            }
        }
    }
    if (bestObject == nullptr) {
        return false;
    }

    // Narrows the hit down: the point of the head's path that lies in the direction of the hit
    // from the character, and the segment across the head there at the height of the hit.
    f32 adjust = 0.01f;
    math::Vec3 diff = fromHead - toHead;
    for (s32 i = 0; i < 16; i++) {
        math::Vec3 start = m_Shape->m_Pos;
        start.set_y(bestPos.get_y());
        CollisionResult result;
        bool hitAhead = checkSegment(CollisionSegment(start, bestPos), &result);
        math::Vec3 aheadPos = result.m_Hit.m_Pos;

        static const math::Vec3 s_Zero(nn::util::Vector3f::ConstantZero);
        math::Vec3 dir = bestPos - start;
        dir.Normalize();
        math::Vec3 point = dir * len;
        math::Vec3 across = point - s_Zero;
        math::Vec3 headPoint = fromHead;
        f32 cross = diff.get_x() * across.get_z() - diff.get_z() * across.get_x();
        if (cross != 0.0f) {
            f32 u = (across.get_z() * (point.get_x() - toHead.get_x()) +
                     (point.get_z() - toHead.get_z()) * (s_Zero.get_x() - point.get_x())) /
                    cross;
            headPoint = fromHead * u + toHead * (1.0f - u);
        }

        math::Vec3 behind = headPoint + m_Shape->m_Pos;
        behind.set_y(bestPos.get_y());
        bool hitBehind = checkSegment(CollisionSegment(behind, bestPos), &result);
        math::Vec3 a = hitAhead ? aheadPos : bestPos;
        math::Vec3 b = hitBehind ? result.m_Hit.m_Pos : bestPos;

        math::Vec3 da = a - m_Shape->m_Pos;
        math::Vec3 db = b - m_Shape->m_Pos;
        f32 lenA = math::Vec3(da.get_x(), 0.0f, da.get_z()).Length();
        f32 lenB = math::Vec3(db.get_x(), 0.0f, db.get_z()).Length();
        f32 lenHead = math::Vec3(headPoint.get_x(), 0.0f, headPoint.get_z()).Length();
        f32 share = 0.5f * (lenA / lenHead + lenB / lenHead);
        math::Vec3 p0 = m_Shape->m_Pos + fromHead * share;
        math::Vec3 p1 = m_Shape->m_Pos + toHead * share;
        p0.set_y(a.get_y());
        p1.set_y(a.get_y());
        CollisionResult narrow;
        checkSegment(CollisionSegment(p0, p1), &narrow);
        if (narrow.m_Object == nullptr) {
            adjust = i == 0 ? 0.2f : 0.05f;
            break;
        }
        f32 ratio = (narrow.m_Hit.m_Pos - p0).Length() / (p1 - p0).Length();
        if (bestRatio <= ratio) {
            break;
        }
        bestRatio = ratio;
        bestObject = narrow.m_Object;
        bestShape = narrow.m_Shape;
        bestAttribute = narrow.m_Hit.m_Attribute;
        bestWord28 = narrow.m_Hit.m_Word28;
        bestPos = narrow.m_Hit.m_Pos;
        bestNormal = narrow.m_Hit.m_Normal;
        bestFrom = p0;
        bestTo = p1;
    }

    if (sceneOnly) {
        return true;
    }

    // The mesh of the map that was hit: its object's name is the first part of what was met.
    std::string name(static_cast<const char*>(bestObject));
    std::vector<ShapeObj*>::const_iterator it = m_Others->begin();
    for (; it != m_Others->end(); ++it) {
        ShapeObj* shape = *it;
        if (shape->m_Name == std::string("mesh") && shape->m_Owner->m_Name == name) {
            break;
        }
    }
    if (it == m_Others->end()) {
        for (it = m_Others->begin(); it != m_Others->end(); ++it) {
            ShapeObj* shape = *it;
            if (shape->m_ShapeKind == collision::hit::SHAPE_KIND_POINT) {
                shape->MarkChanged();
                if (shape->m_Shape[0x24] != 0) {
                    break;
                }
            }
        }
    }
    if (it == m_Others->end()) {
        return true;
    }
    ShapeObj* mesh = *it;

    hammerHitResult hitResult = {};
    hitResult.pos.Set(bestPos.get_x(), bestPos.get_y(), bestPos.get_z());
    hitResult.normal.Set(bestNormal.get_x(), bestNormal.get_y(), bestNormal.get_z());
    hitResult.from = hitResult.pos;
    hitResult.to = hitResult.normal;
    f32 ratio = (bestPos - bestFrom).Length() / (bestTo - bestFrom).Length();
    hitResult.frame = std::max(fromRest + (toRest - fromRest) * ratio - adjust, 0.0f);
    hitResult.isDamage = true;
    hitResult.isShake = m_Shape->m_Level != 3;
    hitResult.passes = (bestAttribute & 0x80001000) != 0;

    collision::result::ResultMeshHit meshHit = {};
    meshHit.node.assign(bestShape);
    meshHit.pos = bestPos;
    meshHit.normal = bestNormal;
    meshHit.face = 0;
    meshHit.flags = bestAttribute;
    meshHit.attribute = bestWord28;

    ResultPair pair;
    pair.m_Self = m_Self;
    pair.m_Other = mesh;
    pair.m_Pos.m_Word10 = 0;
    pair.m_Pos.m_Word18 = 0;
    pair.m_Result.reset(
        new util::DynamicTuple::DynamicTupleCore<hammerHitResult, collision::result::ResultMeshHit>(
            hitResult, meshHit));
    m_Results->push_back(pair);
    return true;
}

}  // namespace col
}  // namespace wld

