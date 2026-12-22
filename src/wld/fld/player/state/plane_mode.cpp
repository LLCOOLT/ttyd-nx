// The paper plane (wld::fld::player::state::PlaneMode).

#include <cmath>
#include <memory>

#include "collision/hit/hit_info.h"
#include "collision/hit/result_area_hit.h"
#include "fake.h"
#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "global/c_collision_scene.h"
#include "math/angle.h"
#include "math/interp.h"
#include "nn/util/util_MathEst.h"
#include "script/game.h"
#include "snd/data/data.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "wld/fld/player/gold_texture.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/manager.h"
#include "wld/system.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

// The collide mask of the plane's ground tests (the player's own; script/player.cpp).
static const u64 PLANE_GROUND_COLLISION_MASK = 0x0210b6e080110b1d;

// The collision object starts again: no push, nothing resolved (as the jump states do).
static void ResetHitObj(chr::HitObj* hit) {
    hit->m_Rising = true;
    hit->isResolved = false;
    for (math::Vec3& push : hit->pushes) {
        push = math::Vec3(0.0f, 0.0f, 0.0f);
    }
    hit->pushCount = 0;
}

static inline std::vector<math::Vec3>& TouchedVec() {
    return reinterpret_cast<std::vector<math::Vec3>&>(PlaneMode::s_Touched);
}

static inline std::vector<math::Vec3>& TouchedPrevVec() {
    return reinterpret_cast<std::vector<math::Vec3>&>(PlaneMode::s_TouchedPrev);
}

PlaneMode::PlaneMode(const char* name, s32 id) : State(name, id) {}

// 0x71008dc58c
PlaneMode::~PlaneMode() {}

// 0x71008dc6b0
void PlaneMode::enter(Player* player) {
    s32 side = m_Side;
    if (!(side != 0)) {
        // A look for the ground under the player; what it finds is not used.
        math::Vec3 from = player->m_Position + math::Vec3(0.0f, 0.1f, 0.0f);
        math::Vec3 to = player->m_Position + math::Vec3(0.0f, -8.0f, 0.0f);
        CollisionSegment segment;
        segment.m_Start = from;
        segment.m_End = to;
        CollisionResult result;
        g_CollisionScene->checkSegment(&result, segment, nullptr, PLANE_GROUND_COLLISION_MASK);
        m_FrontStart = false;
    } else {
        m_FrontStart = side == PLANE_SIDE_FRONT;
    }
    // The work is copied from a default-constructed local (main stores it as four 8-byte words).
    Glide glide;
    m_Work = std::make_unique<Glide>(glide);
    m_SubWork = std::make_unique<Roll>();
    m_SeStep = 0.0f;
    m_StepTime = 0.0f;
    m_Step = 1;
    m_SkipChecks = false;
    if (!player->m_LectureMode && !player->m_DisablePaperModeBgmControl) {
        f32 lowpass = snd::data::GetDefineData("SND_PAPERMODE_LOWPASS")->value.f;
        snd::slot::SetLPF("BGM", lowpass, snd::data::GetDefineData("SND_FADE_PAPERMODE_START")->value.f);
        snd::slot::SetVolume("AMB_Master", 0.7f, snd::data::GetDefineData("SND_FADE_PAPERMODE_START")->value.f);
    }
    player->changeAnime("ジャンプ", 0, 0.0f, false, false);
    player->playSE("V_MAR_Jump_PaperPlane", 1.0f, 0.0f);
    const chr::JumpData* jump = player->m_Jump.data;
    std::copy(jump->params, jump->params + 4, player->m_Jump.params);
    player->m_Jump.falling = false;
    player->m_Jump.started = false;
    player->m_Jump.step = 0;
    ResetHitObj(player->m_HitObj);
    player->m_HitObj->m_Airborne = false;
    player->m_StatusFlags = (player->m_StatusFlags & 0xfffffe78) | chr::STATUS_JUMP;

    // The plane's hit is half the size of the style's.
    PlayerStyle* style = player->m_Style.get();
    f32 width = style->m_HitSize.get_x() * 2.0f;
    f32 height = (style->m_HitOffsetY + style->m_HitSize.get_y() * 2.0f) * 0.5f;
    math::Vec3 hitSize(width, height, width);
    math::Vec3 size = hitSize / 2.0f;
    player->setHitSize(hitSize);
    // The hit object's field is addressed before the style is read again (main loads m_HitObj
    // first), as in SetStyleSize.
    f32& offsetY = player->m_HitObj->offsetY;
    offsetY = player->m_Style->m_HitOffsetY;
    chr::HitObj* hit = player->m_HitObj;
    hit->baseSize = size;
    hit->size = size;
    f32 x = size.get_x();
    f32 z = size.get_z();
    hit->maxRadius = x < z ? z : x;
    hit->minRadius = z < x ? z : x;
    player->getStateManager()->updateHeight();

    TouchedVec().clear();
    player->m_Direction.m_CorrectAngle = 0.0f;
    TouchedPrevVec().clear();
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    auto target = s_Params.m_CameraBlend;
    auto step = s_Params.m_CameraBlend * s_Params.m_CameraBlendRate;
    blend->m_Target = target;
    blend->m_Step = step;
    player->startPartyBye();
    if (m_FrontStart) {
        // The model turned to face the other way.
        player->m_Scale.set_z(-1.0f);
    }
    m_KeepSpeed = false;
    m_FixedRotate = 0.0f;
    SetGoldTextureInline(player);
}

namespace {

const f32 s_PlaneAtanFactor[91] = {
    1.0f,       1.273187f,  1.27303f,   1.272768f,  1.272402f,  1.271932f,  1.271358f,  1.270681f,
    1.269902f,  1.269021f,  1.268038f,  1.266956f,  1.265774f,  1.2644939f, 1.263116f,  1.2616431f,
    1.260075f,  1.258413f,  1.256659f,  1.254815f,  1.2528811f, 1.250859f,  1.248752f,  1.24656f,
    1.244285f,  1.2419291f, 1.239494f,  1.236981f,  1.234393f,  1.2317311f, 1.228997f,  1.226192f,
    1.22332f,   1.220382f,  1.217379f,  1.2143151f, 1.211189f,  1.208006f,  1.204766f,  1.201471f,
    1.1981241f, 1.1947269f, 1.191281f,  1.1877871f, 1.18425f,   1.180669f,  1.177047f,  1.173386f,
    1.169687f,  1.165952f,  1.162184f,  1.158384f,  1.1545531f, 1.1506931f, 1.146806f,  1.142893f,
    1.138957f,  1.134998f,  1.131018f,  1.127019f,  1.1230021f, 1.118969f,  1.11492f,   1.110858f,
    1.106783f,  1.102697f,  1.098601f,  1.094496f,  1.090384f,  1.086266f,  1.082142f,  1.078014f,
    1.0738831f, 1.06975f,   1.065616f,  1.061482f,  1.057348f,  1.053216f,  1.049087f,  1.04496f,
    1.040838f,  1.036721f,  1.0326101f, 1.028504f,  1.024406f,  1.020316f,  1.016234f,  1.0121599f,
    1.0080971f, 1.004043f,  1.0f,
};

inline s32 RoundPlaneHalf(f32 x) {
    return x >= 0.0f ? static_cast<s32>(x + 0.5f) : -static_cast<s32>(0.5f - x);
}

inline f32 PlaneStickAngle(f32 x, f32 z) {
    f32 xabs = std::fabs(x);
    f32 zabs = std::fabs(z);
    if (xabs > zabs) {
        f32 approx = (zabs / xabs) * 45.0f;
        f32 corrected = approx * s_PlaneAtanFactor[RoundPlaneHalf(approx + approx)];
        if (x >= 0.0f) {
            if (z >= 0.0f) {
                return corrected + 90.0f;
            }
            return 90.0f - corrected;
        }
        if (z >= 0.0f) {
            return 270.0f - corrected;
        }
        return corrected + 270.0f;
    }
    if (z == 0.0f) {
        return 0.0f;
    }
    f32 approx = (xabs / zabs) * 45.0f;
    f32 corrected = approx * s_PlaneAtanFactor[RoundPlaneHalf(approx + approx)];
    if (z >= 0.0f) {
        if (x >= 0.0f) {
            return 180.0f - corrected;
        }
        return corrected + 180.0f;
    }
    if (x >= 0.0f) {
        return corrected;
    }
    return 360.0f - corrected;
}

inline bool IsPlaneAnimeAtEnd(Player* player) {
    gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    if (anim == nullptr || anim->m_FrameCtrl == nullptr) {
        return true;
    }
    return anim->m_FrameCtrl->m_EndFrame == anim->m_FrameCtrl->m_Frame;
}

inline f32 EvalRange(const f32& x, f32 x0, f32 y0, f32 x1, f32 y1) {
    if (x0 > x1) {
        f32 tx = x0;
        x0 = x1;
        x1 = tx;
        f32 ty = y0;
        y0 = y1;
        y1 = ty;
    }
    if (x0 >= x) {
        return y0;
    }
    if (x1 <= x) {
        return y1;
    }
    return intplGetValue(0, y0, y1, x - x0, x1 - x0);
}

inline f32 WrapPlaneDeg(f32 angle) {
    return 0.0f + std::fmod(std::fmod(angle, 360.0f) + 360.0f, 360.0f);
}

}  // namespace

// 0x71008dcaf0
void PlaneMode::update(Player* player) {
    switch (m_Step) {
    case 1:
        player->getStateManager()->updateHeight();
        if (player->m_Jump.falling) {
            m_Step = 2;
        }
        return;
    case 2: {
        player->changeAnime("紙変身", 0, 0.0f, false, false);
        f32 dir;
        if (m_FrontStart) {
            player->selectNoBackModel();
            dir = 90.0f;
        } else {
            player->selectBackModel();
            dir = 270.0f;
        }
        player->m_Dir = dir;
        player->m_ModelDir = dir;
        m_Step = 3;
        return;
    }
    case 3:
        if (!IsPlaneAnimeAtEnd(player)) {
            return;
        }
        m_Step = 4;
        return;
    case 4: {
        player->changeAnime("ヒコーキ変身", 0, 0.0f, false, false);
        gfx::lct::Locator* center = FindLocator(player, "Lct_Center");
        if (center != nullptr) {
            center->m_IsEnabled = true;
            center->m_Rotate->setZ(0.0f);
            center->m_Translate->set(math::Vec3(0.0f, 0.0f, 0.0f));
        }
        m_Step = 5;
        return;
    }
    case 5:
        if (!IsPlaneAnimeAtEnd(player)) {
            return;
        }
        m_Step = 6;
        return;
    case 6: {
        cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
        blend->m_Target = 0.0f;
        blend->m_Step = -s_Params.m_CameraBlend * s_Params.m_CameraBlendEndRate;
        player->changeAnime("ヒコーキ静止", 0, 0.0f, false, false);
        if (!player->m_LectureMode) {
            m_Se = player->playSE("SE_MAR_PaperPlane_lp", 1.0f, 0.0f);
        }
        m_SeStep = 0.0f;
        m_SePitch = 0.0f;
        gfx::lct::Locator* center = FindLocator(player, "Lct_Center");
        if (center != nullptr) {
            center->m_IsEnabled = true;
            f32 halfHeight = (player->m_Style->m_HitOffsetY + player->m_Style->m_HitSize.get_y() * 2.0f) * 0.5f;
            math::Vec3 offset(0.0f, halfHeight, 0.0f);
            center->m_Translate->set(math::Vec3(0.0f, 0.0f, 0.0f) - offset);
            player->m_Position = player->m_Position + offset;
        }
        player->m_HitObj->m_Rising = false;
        chr::HitObj* hit = player->m_HitObj;
        hit->isResolved = false;
        hit->m_Airborne = true;
        for (math::Vec3& push : hit->pushes) {
            push = math::Vec3();
        }
        hit->pushCount = 0;
        player->m_StatusFlags = (player->m_StatusFlags & ~0x6u) | chr::STATUS_FALL;
        TouchedVec().push_back(math::Vec3(player->m_Position));
        TouchedPrevVec().push_back(math::Vec3(player->m_Position));
        m_Step = 7;
        return;
    }
    case 7: {
        if (!player->m_LectureMode && (player->m_StopWait->isStop() || player->m_StopWait->request)) {
            return;
        }
        bool disX = player->m_DisableMoveStickX;
        bool disXSys = player->m_DisableMoveStickXSys;
        bool moveX = disX == 0 && disXSys == 0;
        f32 stickX = moveX ? player->m_HitOffsetY : 0.0f;
        bool disY = player->m_DisableMoveStickY;
        bool disYSys = player->m_DisableMoveStickYSys;
        bool moveY = disY == 0 && disYSys == 0;
        f32 stickY = moveY ? player->m_HitOffsetZ : 0.0f;
        math::Vec3 pos = player->m_Position;
        f32 stickLen = std::sqrt(stickX * stickX + stickY * stickY);
        bool noStick = stickLen < s_Params.m_StickDeadZone;
        if (s_Params.m_UseStickLevel) {
            noStick = player->getStateManager()->getStickLevel(stickX, stickY) == 0;
        }
        if (noStick) {
            stickX = 0.0f;
            stickY = 0.0f;
        }
        f32 stick = stickX;
        if (s_Params.m_UseStickAngle) {
            f32 inputX = m_FrontStart ? stickX : -stickX;
            if (s_Params.m_InvertStickX) {
                inputX = -inputX;
            }
            f32 angle = PlaneStickAngle(inputX, stickY);
            f32 len = std::sqrt(stickX * stickX + stickY * stickY);
            if (angle >= 0.0f && angle <= 90.0f) {
                stick = len;
            } else if (angle >= 180.0f && angle <= 270.0f) {
                stick = -len;
            } else if (angle >= 90.0f && angle <= 180.0f) {
                f32 t = std::fmin(std::fmax((((angle - 90.0f) / 90.0f) * 2.0f - 1.0f) * 2.0f, -1.0f), 1.0f);
                stick = len * -t;
            } else if (angle >= 270.0f && angle <= 360.0f) {
                f32 t = std::fmin(std::fmax((((angle - 270.0f) / 90.0f) * 2.0f - 1.0f) * 2.0f, -1.0f), 1.0f);
                stick = len * t;
            }
        } else {
            stick = m_FrontStart ? stickX : -stickX;
        }
        math::Vec3 pos10 = player->m_Position * 10.0f;
        Roll* roll = m_SubWork.get();
        f32 halfFrames = player->m_Owner->m_Clock->m_Frames * 0.5f;
        bool ground = false;
        {
            CollisionSegment segment;
            CollisionResult result;
            segment.m_Start = pos10 / 10.0f + math::Vec3(0.0f, 0.1f, 0.0f);
            segment.m_End = pos10 / 10.0f + math::Vec3(0.0f, -8.0f, 0.0f);
            if (g_CollisionScene->checkSegment(&result, segment, nullptr, PLANE_GROUND_COLLISION_MASK) &&
                result.m_Hit.m_Attribute == 0x2000000000000000ull) {
                FAKE_BARRIER(); // FAKE: keep ground as a 3-way branch instead of cset
                ground = true;
            }
        }
        f32 stepFrames = halfFrames + halfFrames;
        math::Vec3 stepVec(0.0f, 0.0f, 0.0f);
        f32 centerRotZ;
        bool idleGround = stick == 0.0f && ground;
        if (stepFrames > 0.0f) {
            f32 absStick = std::fabs(stick);
            bool fullStick = (absStick >= 1.0f) || (stick == 0.0f);
            bool midStick = (absStick >= 0.2f) || (stick == 0.0f);
            bool activeStick = stick != 0.0f;
            for (s32 stepIdx = 0; stepFrames > static_cast<f32>(stepIdx); stepIdx++) {
                f32 targetSpeed;
                if (stick < 0.0f || roll->rotate > 0.0f) {
                    targetSpeed = s_Params.m_SpeedPullUp;
                } else if (roll->rotate < s_Params.m_DiveAngle + s_Params.m_IdleDownReturn) {
                    targetSpeed = s_Params.m_SpeedDeepDive;
                } else {
                    targetSpeed = s_Params.m_SpeedNormal;
                }
                if (roll->maxScale < targetSpeed) {
                    roll->maxScale = targetSpeed;
                } else if (roll->maxScale > targetSpeed) {
                    roll->maxScale = std::fmax(targetSpeed, roll->maxScale - s_Params.m_SpeedReturnRate);
                }

                f32 idleTarget;
                if (ground) {
                    idleTarget = -0.001f;
                } else if (roll->rotate > 0.0f) {
                    idleTarget = s_Params.m_IdleUpReturn;
                } else if (roll->rotate > s_Params.m_DiveAngle) {
                    idleTarget = s_Params.m_IdleDownReturn;
                } else if (roll->rotate < s_Params.m_DiveAngle + s_Params.m_IdleDownReturn) {
                    idleTarget = -s_Params.m_IdleDownReturn;
                } else {
                    idleTarget = 0.0f;
                }

                f32 delta = idleTarget;
                if (stick < 0.0f) {
                    f32 goal = absStick * s_Params.m_StickUpSpeed;
                    if (stick == 0.0f) {
                        delta = idleTarget;
                    } else if (midStick) {
                        delta = goal;
                    } else {
                        delta = intplGetValue(0, idleTarget, goal, absStick, 0.2f);
                    }
                    if (s_Params.m_UseLift) {
                        roll->scale += roll->lift * s_Params.m_Unused84;
                        roll->lift += s_Params.m_Unused88;
                    }
                }
                if (stick > 0.0f) {
                    f32 goal = absStick * s_Params.m_StickDownSpeed;
                    if (stick == 0.0f) {
                        delta = idleTarget;
                    } else if (fullStick) {
                        delta = goal;
                    } else {
                        delta = intplGetValue(0, idleTarget, goal, absStick, 1.0f);
                    }
                }

                if (m_KeepSpeed) {
                    f32 clamped = std::fmin(
                        std::fmax(m_FixedRotate - roll->rotate, s_Params.m_StickDownSpeed * s_Params.m_FixedRotateRate),
                        s_Params.m_StickUpSpeed * s_Params.m_FixedRotateRate);
                    activeStick = std::fabs(delta - clamped) > 0.01f;
                    delta = clamped;
                }

                roll->rotate += delta;
                if (idleGround) {
                    roll->scale += 0.5f;
                    if (roll->scale > 2.0f) {
                        roll->scale = 2.0f;
                    }
                }
                roll->rotate = std::fmin(std::fmax(roll->rotate, s_Params.m_MinRotate), s_Params.m_MaxRotate);
                roll->scale += roll->scale * s_Params.m_RollDamping;

                if (!(roll->rotate >= 0.0f)) {
                    f32 angleMid = s_Params.m_DiveRecoverAngleMid;
                    f32 rateMid = s_Params.m_DiveRecoverMid;
                    f32 angleMax = s_Params.m_DiveRecoverAngleMax;
                    f32 rateMax = s_Params.m_DiveRecoverMax;
                    f32 rate1 = EvalRange(roll->rotate, 0.0f, 0.0f, angleMid, rateMid);
                    f32 rate2 = EvalRange(roll->rotate, angleMid, rateMid, angleMax, rateMax);
                    if (roll->rotate > angleMid) {
                        roll->scale += rate1;
                    } else {
                        roll->scale += rate2;
                    }
                    s_Params.m_Monitor[7] = rate1;
                    s_Params.m_Monitor[8] = rate2;
                    roll->speed += roll->speed * (-0.1f);
                } else {
                    f32 damp = roll->rotate <= 0.0f
                                   ? 0.0f
                                   : (roll->rotate >= 25.0f
                                          ? s_Params.m_PullUpDamping
                                          : intplGetValue(0, 0.0f, s_Params.m_PullUpDamping, roll->rotate, 25.0f));
                    roll->scale += roll->scale * damp;
                    if (activeStick) {
                        if (roll->rotate >= s_Params.m_MaxRotate) {
                            roll->scale -= 0.03f;
                        }
                        roll->scale = std::fmin(std::fmax(roll->scale, 0.0f), roll->maxScale);
                        f32 fallDelta = roll->scale <= 0.0f
                                            ? -0.026f
                                            : (roll->scale >= 5.0f ? 0.0f : intplGetValue(0, -0.026f, 0.0f, roll->scale, 5.0f));
                        roll->speed += fallDelta;
                    } else {
                        roll->scale = std::fmin(std::fmax(roll->scale, 0.0f), roll->maxScale);
                        roll->speed += roll->speed * (-0.1f);
                    }
                }
                roll->speed = std::fmin(std::fmax(roll->speed, -5.0f), 0.0f);
                roll->minRotate = ground ? -22.0f : s_Params.m_MinRotate;
                roll->rotate = std::fmin(std::fmax(roll->rotate, roll->minRotate), s_Params.m_MaxRotate);
                roll->scale = std::fmin(std::fmax(roll->scale, 0.0f), roll->maxScale);
                s_Params.m_Monitor[0] = roll->rotate;
                s_Params.m_Monitor[1] = roll->speed;
                s_Params.m_Monitor[2] = roll->scale;
                s_Params.m_Monitor[3] = roll->maxScale;
                s_Params.m_Monitor[4] = roll->lift;

                f32 rotRad = nn::util::DegreeToRadian(roll->rotate);
                f32 sinRot = nn::util::SinEst(rotRad);
                f32 cosRot = nn::util::CosEst(rotRad);
                f32 vertAccel;
                if (sinRot >= 0.0f) {
                    vertAccel = sinRot * roll->scale * s_Params.m_GlideUpScale;
                } else {
                    vertAccel = sinRot * roll->scale * s_Params.m_GlideDownScale;
                }
                if (s_Params.m_UseLift) {
                    f32 maxFall = roll->scale * nn::util::SinEst(nn::util::DegreeToRadian(s_Params.m_LiftBaseAngle)) *
                                  s_Params.m_GlideDownScale;
                    f32 netRise = maxFall - vertAccel;
                    f32 posRise = std::fmax(netRise, 0.0f);
                    s_Params.m_Monitor[5] = posRise;
                    s_Params.m_Monitor[6] = netRise;
                    f32 cap = s_Params.m_LiftCapScale *
                              EvalRange(roll->rotate, s_Params.m_LiftBaseAngle, 0.0f, s_Params.m_MinRotate, 1.0f);
                    if (roll->lift < cap) {
                        roll->lift = std::fmin(std::fmax(roll->lift + posRise, 0.0f), cap);
                    }
                    s_Params.m_Monitor[9] = cap;
                    s_Params.m_Monitor[10] = roll->lift;
                } else {
                    roll->lift = 0.0f;
                }
                f32 dy = vertAccel + (roll->speed - 0.2f);
                f32 dx = cosRot * roll->scale;
                centerRotZ = -WrapPlaneDeg(-roll->rotate);
                stepVec += math::Vec3(dx, dy, 0.0f) / 10.0f;
            }
        }
        math::Vec3 flipped = stepVec;
        flipped.set_x(-flipped.get_x());
        math::Vec3 delta = m_FrontStart ? stepVec : flipped;
        TouchedPrevVec().push_back(delta + TouchedPrevVec().back());

        f32 glideBase = stick * 127.0f;
        f32 glideStick = m_FrontStart ? glideBase : -glideBase;
        math::Vec3 posNew = pos * 10.0f;
        f32 glideRotZ;
        m_StepTime += stepFrames;
        if (m_StepTime > 0.5f) {
            f32 absGlide = std::fabs(glideBase);
            f32 glideRate4 = absGlide * 0.4f;
            f32 glideRate1 = absGlide * 0.1f;
            bool stepGround = false;
            do {
                Glide* glide = m_Work.get();
                {
                    CollisionSegment stepSeg;
                    CollisionResult stepResult;
                    stepSeg.m_Start = posNew / 10.0f + math::Vec3(0.0f, 0.1f, 0.0f);
                    stepSeg.m_End = posNew / 10.0f + math::Vec3(0.0f, -8.0f, 0.0f);
                    stepGround =
                        g_CollisionScene->checkSegment(&stepResult, stepSeg, nullptr, PLANE_GROUND_COLLISION_MASK) &&
                        stepResult.m_Hit.m_Attribute == 0x2000000000000000ull;
                }

                if (glideStick != 0.0f) {
                    if (m_FrontStart) {
                        if (glideStick < 0.0f) {
                            f32 diff = !(glide->time >= 25.0f) ? glideRate4 : (25.0f - glide->time);
                            glide->time += diff * 0.1f;
                        }
                        if (glideStick > 0.0f) {
                            if (glide->time > -45.0f) {
                                glide->time -= glideRate1;
                            } else {
                                glide->time = -45.0f;
                            }
                        }
                    } else {
                        if (glideStick > 0.0f) {
                            f32 diff = !(glide->time >= 25.0f) ? glideRate4 : (25.0f - glide->time);
                            glide->time += diff * 0.1f;
                        }
                        if (glideStick < 0.0f) {
                            if (!(glide->time <= -45.0f)) {
                                glide->time -= glideRate1;
                            } else {
                                glide->time = -45.0f;
                            }
                        }
                    }
                } else {
                    if (glide->time <= 0.0f || glide->rate <= 0.0f) {
                        if (glide->rate > 0.0f && glide->rate < 1.0f) {
                            glide->time += 0.0f;
                        }
                        f32 angleScale = 5.0f - glide->to;
                        if (angleScale <= 0.0f) {
                            angleScale = 0.0f;
                        }
                        f32 s = std::sin(angleScale * 18.0f * math::PI / 180.0f);
                        if (!stepGround) {
                            glide->pull = std::max(s * -4.0f, -2.0f);
                            glide->time += glide->pull;
                        } else {
                            glide->time += -0.001f;
                            glide->to += 0.5f;
                            if (glide->to > 2.0f) {
                                glide->to = 2.0f;
                            }
                        }
                    }
                    if (glide->time <= -45.0f) {
                        glide->time = -45.0f;
                    } else if (glide->time >= 6.0f) {
                        glide->rate = 0.0f;
                    }
                }

                glide->to += glide->to * (-0.02f);
                if (glide->time >= 0.0f) {
                    f32 fall;
                    f32 drag = std::sin(glide->time * 0.1f * math::PI / 180.0f) * 0.1f;
                    glide->to -= drag * glide->to;
                    if (glideStick != 0.0f) {
                        f32 to = glide->to;
                        if (glide->time >= 25.0f) {
                            to -= 0.03f;
                            glide->to = to;
                        }
                        if (to <= 0.0f) {
                            to = 0.0f;
                            glide->to = to;
                        }
                        fall = std::sin((5.0f - to) * math::PI / 180.0f) * (-0.3f);
                        glide->value += fall;
                        if (glide->value <= -5.0f) {
                            FAKE_BARRIER(); // FAKE: keep branch + store instead of fmax
                            glide->value = -5.0f;
                        }
                    } else {
                        if (glide->to <= 0.0f) {
                            glide->to = 0.0f;
                        }
                        // The slow fall: always possible with speed, and without it once the rise is over.
                        bool sink = true;
                        if (glide->to < 3.9f) {
                            glide->rate += (5.0f - glide->to) * (std::sin(glide->time * math::PI / 180.0f) * (-0.112f));
                            glide->time += glide->rate;
                            sink = glide->rate <= 0.0f;
                        } else {
                            glide->rate = 0.118f;
                            glide->time += glide->rate;
                        }
                        if (sink && glide->to <= 2.5f) {
                            __builtin_assume(glide->to == glide->to); // FAKE: keeps the two tests as two branches
                            if (!stepGround) {
                                f32 angleScale = glide->to * -0.4f + 5.0f;
                                if (angleScale <= 0.0f) {
                                    angleScale = 0.0f;
                                }
                                f32 pull = std::sin(angleScale * 18.0f * math::PI / 180.0f) * (-8.0f);
                                if (pull <= -2.0f) {
                                    pull = -4.0f;
                                }
                                glide->pull = pull;
                            }
                        }
                        glide->time += glide->pull;
                        glide->value += (0.0f - glide->value) * 0.1f;
                        fall = glide->value;
                    }
                    glide->time += fall;
                } else if (glide->time >= -80.0f) {
                    glide->duration = std::sin(std::fabs(glide->time) * 1.5f * math::PI / 180.0f) * 0.2f;
                    glide->to += glide->duration;
                    f32 lean = std::sin(glide->to * 0.05f * math::PI / 180.0f);
                    f32 accelArg = std::fabs(glide->time) * 3.4f * math::PI / 180.0f;
                    if (glide->time > 0.0f) {
                        accelArg = 0.0f;
                    }
                    glide->rate += lean * std::sin(accelArg);
                    if (glideStick != 0.0f) {
                        if ((m_FrontStart ? (glideStick > 0.0f) : (glideStick < 0.0f)) && glide->rate >= 1.0f) {
                            glide->rate = 1.0f;
                        }
                    }
                    if (stepGround) {
                        glide->from = -22.0f;
                    } else {
                        if (glideStick != 0.0f) {
                            glide->pull += (1.0f - glide->pull) * 0.1f;
                            if (glide->pull >= 0.0f) {
                                glide->pull = 0.0f;
                            }
                        }
                        glide->from += (-45.0f - glide->from) * 0.1f;
                    }
                    f32 nextTime = glide->time + glide->rate;
                    glide->time = nextTime <= glide->from ? glide->from : nextTime;
                    glide->value += (0.0f - glide->value) * 0.1f;
                }
                if (glide->to >= 5.0f) {
                    glide->to = 5.0f;
                }

                posNew.set_y(posNew.get_y() + glide->value - 0.2f);
                f32 wrapped = WrapPlaneDeg(-glide->time);
                glideRotZ = m_FrontStart ? -wrapped : wrapped;
                f32 sinPitch, cosPitch;
                f32 sinDir, cosDir;
                wld::SinCosf(m_FrontStart ? 90.0f : 270.0f, &sinDir, &cosDir);
                posNew.set_z(posNew.get_z() + glide->to * cosDir);
                wld::SinCosf(glide->time + 90.0f, &sinPitch, &cosPitch);
                f32 rise = glide->to * cosPitch;
                posNew.set_y(posNew.get_y() + rise * (cosPitch >= 0.0f ? 1.2f : 1.0f));
                posNew.set_x(posNew.get_x() + (glide->to * sinDir) * sinPitch);
                m_StepTime -= 1.0f;
            } while (m_StepTime > 0.5f);
        }

        bool front = m_FrontStart;
        math::Vec3 worldNew = posNew / 10.0f;
        worldNew.set_z(worldNew.get_z());
        TouchedVec().push_back(TouchedVec().back() + (worldNew - pos));

        math::Vec3 nextPos;
        if (s_Params.m_UseSubWork) {
            nextPos = pos + delta;
            gfx::lct::Locator* center = FindLocator(player, "Lct_Center");
            if (center != nullptr) {
                center->m_IsEnabled = true;
                center->m_Rotate->setZ(-centerRotZ);
            }
        } else {
            nextPos = worldNew;
            gfx::lct::Locator* center = FindLocator(player, "Lct_Center");
            if (center != nullptr) {
                center->m_IsEnabled = true;
                center->m_Rotate->setZ(front ? -glideRotZ : glideRotZ);
            }
        }
        if (!m_KeepPos) {
            player->m_Position = nextPos;
        }
        if (m_Se.isValid()) {
            math::Vec3 diff = pos - nextPos;
            f32 moveX = std::fabs(diff.get_x());
            f32 accum = moveX + m_SeStep;
            s32 steps = static_cast<s32>(std::floor(accum));
            m_SeStep = accum - static_cast<f32>(static_cast<s32>(std::floor(accum)));
            f32 pitch = m_SePitch;
            if (diff.get_y() > 0.0f) {
                for (s32 i = 0; i < steps; i++) {
                    pitch = std::fmin(std::fmax(pitch + s_Params.m_SePitchUpStep, s_Params.m_SePitchMin),
                                      s_Params.m_SePitchMax);
                }
            } else if (diff.get_y() < 0.0f) {
                for (s32 i = 0; i < steps; i++) {
                    pitch = std::fmin(std::fmax(pitch + s_Params.m_SePitchDownStep, s_Params.m_SePitchMin),
                                      s_Params.m_SePitchMax);
                }
            }
            m_Se.Get<snd::Voice>()->SetPitch(pitch, snd::Fade(0.0f));
            m_SePitch = pitch;
            f32 vol = intplGetValue(0, s_Params.m_SeVolumeMin, s_Params.m_SeVolumeMax, moveX, 5.0f);
            m_Se.Get<snd::Voice>()->SetVolume(vol, snd::Fade(0.0f));
        }
        if (m_SkipChecks) {
            m_EndReason = 1;
            m_Step = 8;
            return;
        }
        u32 mask = player->m_ModeMask | player->m_LectureMask;
        if ((!player->m_MinigameMode || !(player->m_Position.get_x() < 5.0f)) &&
            (mask & 0x80000) == 0 &&
            (hid::g_Manager->m_PadTrigger & (hid::PAD_B | hid::PAD_Y)) != 0) {
            m_EndReason = 1;
            m_Step = 8;
        }
        return;
    }
    case 8:
        if (m_Se.isValid()) {
            m_Se.Get<snd::Voice>()->Stop(snd::Fade(0), false);
        }
        m_StepTime = 0.0f;
        if (m_EndReason == 4) {
            player->playSE("SE_MAR_PaperPlane_HitWall", 1.0f, 0.0f);
        } else if (m_EndReason == 3) {
            player->playSE("SE_MAR_PaperPlane_HitGround", 1.0f, 0.0f);
        }
        m_Step = 9;
        // fallthrough: the wait starts this frame
    case 9: {
        f32 halfFrames = player->m_Owner->m_Clock->m_Frames * 0.5f;
        m_StepTime += halfFrames + halfFrames;
        if (m_StepTime * (1000.0f / 60.0f) > (static_cast<u32>(m_EndReason - 3) < 3 ? 520.0f : 100.0f)) {
            m_Step = 10;
        }
        return;
    }
    case 10: {
        if (!player->m_LectureMode && !player->m_DisablePaperModeBgmControl) {
            snd::slot::SetVolume("BGM", 1.0f, snd::data::GetDefineData("SND_FADE_PANEL_OUT")->value.f);
            snd::slot::SetLPF("BGM", 0.0f, snd::data::GetDefineData("SND_FADE_PANEL_OUT")->value.f);
            snd::slot::SetVolume("AMB_Master", 1.0f, snd::data::GetDefineData("SND_FADE_PANEL_OUT")->value.f);
        }
        gfx::lct::Locator* center = FindLocator(player, "Lct_Center");
        if (center != nullptr) {
            center->m_IsEnabled = true;
            f32 halfHeight = (player->m_Style->m_HitOffsetY + player->m_Style->m_HitSize.get_y() * 2.0f) * 0.5f;
            player->m_Position = player->m_Position - math::Vec3(0.0f, halfHeight, 0.0f);
            center->m_Rotate->setZ(0.0f);
            center->m_Translate->set(math::Vec3(0.0f, 0.0f, 0.0f));
            center->m_IsEnabled = false;
        }
        if (m_Se.isValid()) {
            m_Se.Get<snd::Voice>()->Stop(snd::Fade(0), false);
        }
        if (!s_Params.m_PlayEndAnime) {
            m_Step = 12;
            return;
        }
        player->changeAnime("ヒコーキ解除", 0, 0.0f, false, false);
        m_Step = 11;
        return;
    }
    case 11:
        if (!IsPlaneAnimeAtEnd(player)) {
            return;
        }
        m_Step = 12;
        return;
    case 12:
        if (!s_Params.m_SkipCancelAnime) {
            m_Step = 14;
            return;
        }
        player->changeAnime("紙解除", 0, 0.0f, false, false);
        m_Step = 13;
        return;
    case 13:
        if (!IsPlaneAnimeAtEnd(player)) {
            return;
        }
        m_Step = 14;
        return;
    case 14:
        // Into the jump (2-4, when set) or the fall; the other reasons fall without the cancel.
        // The two forced falls are separate (cold) calls of change(Id, bool), out of line in main
        // and tail-merged there; one shared call would be inlined.
        switch (m_EndReason) {
        case 2:
        case 3:
        case 4:
            if (s_Params.m_EndToJump) {
                player->m_StateManager->change(STATE_JUMP);
            } else {
                player->m_StateManager->change(STATE_FALL, false);
            }
            break;
        case 5:
        case 1:
            player->m_StateManager->change(STATE_FALL);
            break;
        default:
            player->m_StateManager->change(STATE_FALL, false);
            break;
        }
        if (!s_Params.m_SkipCancelAnime) {
            player->changeAnime("紙解除", 0, 0.0f, false, false);
        }
        return;
    default:
        return;
    }
}

// 0x71008defdc
void PlaneMode::postCollision(Player* player) {
    if (m_Step != PLANE_STEP_SHORTCUT) {
        return;
    }
    u32 drawFlags = player->m_DrawFlags;
    if (!player->m_LectureMode) {
        StopWait* stop = player->m_StopWait.get();
        if (stop->isStop() || stop->request) {
            return;
        }
    }
    if (m_KeepPos) {
        return;
    }
    if (drawFlags & 0x200) {
        // A wall.
        m_EndReason = 5;
        m_Step = PLANE_STEP_SHORTCUT + 1;
    } else if (drawFlags & 0x80) {
        // The ground.
        m_EndReason = 3;
        m_Step = PLANE_STEP_SHORTCUT + 1;
    }
    chr::HitShape* shape = player->m_HitShape;
    for (const collision::hit::HitInfo* info : shape->hitInfos().m_Units) {
        // The plane ends against a part that faces it more than the wall angle allows, or
        // against a "Bero" (house door) part.
        f32 limit = nn::util::CosEst(s_Params.m_WallAngle * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180));
        bool facing = false;
        if (info->m_Group == 8) {
            const collision::result::ResultMeshHit* mesh = info->GetResult<collision::result::ResultMeshHit>();
            math::Vec3 normal = mesh != nullptr ? mesh->normal : math::Vec3(0.0f, 0.0f, 0.0f);
            math::Vec3 dir = player->getDirVec();
            facing = normal.Dot(dir) < limit;
        }
        bool door = false;
        if (info->getType() == 3) {
            door = info->getName().find("Bero") == 0;
        }
        if (facing || door) {
            m_EndReason = 4;
            m_Step = PLANE_STEP_SHORTCUT + 1;
            return;
        }
    }
}

// 0x71008df35c
void PlaneMode::exit
(Player* player) {
    if (m_Se.isValid()) {
        m_Se.Get<snd::Voice>()->Stop(snd::Fade(0), false);
    }
    m_KeepPos = false;
    PlayerStyle* style = player->m_Style.get();
    f32 width = style->m_HitSize.get_x() * 2.0f;
    player->setHitSize(math::Vec3(width, style->m_HitOffsetY + style->m_HitSize.get_y() * 2.0f, width));
    chr::HitObj* hitFirst = player->m_HitObj;
    hitFirst->offsetY = player->m_Style->m_HitOffsetY;
    math::Vec3 size = player->m_Style->m_HitSize;
    chr::HitObj* hit = player->m_HitObj;
    hit->baseSize = size;
    hit->size = size;
    f32 x = size.get_x();
    f32 z = size.get_z();
    hit->maxRadius = x < z ? z : x;
    hit->minRadius = z < x ? z : x;
    player->m_SystemCtrl->shipModeEnded = true;
    player->m_Scale.set_z(1.0f);
}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
