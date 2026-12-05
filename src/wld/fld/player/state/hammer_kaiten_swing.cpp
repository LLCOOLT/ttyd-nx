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
#include "gfx/grass_draw_obj.h"
#include "gfx/manager.h"
#include "global/c_collision_scene.h"
#include "math/interp.h"
#include "nn/os/os_Tick.h"
#include "pouch/pouch.h"
#include "snd/sound_signal.h"
#include "sys/time/manager.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"
#include "wld/col/hammer_hit.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

// The animations of the swing by the hammer's level (16-byte entries, by level; the level 0 entry
// of each table is the last of the one before): the swing of a charge of one, two and three
// turns, then the stop after it (0x7100eed808, 0x7100eed838, 0x7100eed868, 0x7100eed898,
// 0x7100eed8c8). FIXME: the tables overlap, so they stay external.
struct SwingAnime {
    const char* name;
    u64 length;
};
extern const SwingAnime s_KaitenSwing1Anime[4];  // "かいてんハンマーLv1タメ1回転", ...
extern const SwingAnime s_KaitenSwing2Anime[4];  // "かいてんハンマーLv1タメ2回転", ...
extern const SwingAnime s_KaitenSwing3Anime[4];  // "かいてんハンマーLv1タメ3回転", ...
extern const SwingAnime s_KaitenSwingStartAnime[4];
extern const SwingAnime s_KaitenSwingStopAnime[4];  // "かいてんハンマーLv1振り停止", ...

// The name of the swing's shape in the player's set.
static const char sKaitenShapeName[] = "hammer_kaiten";
// The size the collision object takes during the swing (radius 3.5).
static const f32 KAITEN_HIT_RADIUS = 3.5f;

// The hammer's level: the move work's override, or the pouch's.
static u32 GetHammerLevel() {
    u32 level = g_MoveWork.hammerLevel;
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
    chr::HitObj* hit = player->m_HitObj;
    f32 x = size.get_x();
    f32 z = size.get_z();
    hit->maxRadius = x < z ? z : x;
    hit->minRadius = z < x ? z : x;
    hit->baseSize = size;
    hit->size = size;
    f32 width = size.get_x() * 2.0f;
    f32 height = player->m_Style->m_HitOffsetY + size.get_y() * 2.0f;
    player->setHitSize(math::Vec3(width, height, width));
}

// 0x710090778c
void HammerKaitenSwing::enter(Player* player) {
    player->m_Flags->action |= 0x2;
    u32 level = GetHammerLevel();
    static const math::Vec3 sEffectOffset = math::Vec3::Zero();
    switch (m_Level) {
    case 3:
        player->changeAnime(s_KaitenSwing3Anime[level].name, 0.0f, 0, false, false);
        m_Effect = player->entryEffect("Eff_MAR_FLD_Hummer_Ultra_Left_Lv3", sEffectOffset);
        break;
    case 2:
        player->changeAnime(s_KaitenSwing2Anime[level].name, 0.0f, 0, false, false);
        m_Effect = player->entryEffect("Eff_MAR_FLD_Hummer_Ultra_Left_Lv2", sEffectOffset);
        break;
    case 1:
        player->changeAnime(s_KaitenSwing1Anime[level].name, 0.0f, 0, false, false);
        m_Effect = player->entryEffect("Eff_MAR_FLD_Hummer_Ultra_Left_Lv1", sEffectOffset);
        break;
    default:
        player->changeAnime("かいてんハンマータメ1回転", 0.0f, 0, false, false);
        break;
    }
    player->m_StatusFlags = (player->m_StatusFlags & 0xffffff78) | chr::STATUS_GROUND;
    if (g_MoveWork.kaitenResizesHit) {
        player->m_HitObj->maxRadius = KAITEN_HIT_RADIUS;
        player->m_HitObj->minRadius = KAITEN_HIT_RADIUS;
        math::Vec3 size(KAITEN_HIT_RADIUS, player->m_Style->m_HitSize.get_y(), KAITEN_HIT_RADIUS);
        player->m_HitObj->baseSize = size;
        player->m_HitObj->size = size;
        f32 height = player->m_Style->m_HitOffsetY + player->m_Style->m_HitSize.get_y() * 2.0f;
        player->setHitSize(math::Vec3(KAITEN_HIT_RADIUS * 2.0f, height, KAITEN_HIT_RADIUS * 2.0f));
    }
    m_LowSet = false;
    m_Once = false;
    m_Step = 0;
    m_Time = 0.0f;
    m_Hits.clear();

    // The swing's shape, in place of an old one.
    collision::object::ObjRoot* root = GetShapeRoot(player);
    if (root->m_Shapes.RemoveShape(sKaitenShapeName)) {
        root->m_Changed = true;
    }
    // FIXME: main reads the direction and does not use it.
    player->m_Direction.isLeft();
    std::string name(sKaitenShapeName);
    std::unique_ptr<collision::hit::ShapeObj> shape(new collision::hit::ShapeObj);
    user::HammerKaitenShape& kaiten = shape->SetShape<user::HammerKaitenShape>();
    kaiten.m_Pos = player->m_Position;
    kaiten.m_Level = m_Level;
    collision::hit::ShapeObj* added = root->m_Shapes.AddShape(std::move(shape));
    root->m_Changed = true;
    added->m_Name = name;
    added->m_Owner = root;
    root->m_Dirty = true;
    added->SetGroup(0x20);
    added->m_CollideMask = 0x4455a;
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
            if (end * 0.5f <= frame) {
                player->changeAnime(s_KaitenSwingStartAnime[GetHammerLevel()].name, 0.0f, 0, false, false);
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
        if (m_Level == 2) {
            length = g_MoveWork.kaitenSwingTime[1];
            turns = g_MoveWork.kaitenSwingTurns[1];
        } else if (m_Level == 1) {
            length = g_MoveWork.kaitenSwingTime[0];
            turns = g_MoveWork.kaitenSwingTurns[0];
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
        if (m_Level == 3 && m_Step == 1 && length * ((turns - 1.0f) / turns) <= m_Time) {
            GetShapeRoot(player)->FindShape(sKaitenShapeName)->m_Enabled = false;
            player->changeAnime("静止", 0.0f, 0, false, false);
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
        // TODO: main shakes the camera (the camera manager's shake at 0x210: 6, 6, 0.1, 0.1),
        // turns the hit's normal (m_HitPos2) into a frame at m_HitPos and plays the hammer's hit
        // effect with it, the second effect when the normal's angle lies within the hammer
        // parameters' range (0x1d0, 0x1d4).
        math::Mtx43 frame = math::Mtx43::Identity();
        player->playHammerHitEffect(frame, false);
        player->changeAnime(s_KaitenSwingStopAnime[GetHammerLevel()].name, 0.0f, 0, false, false);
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

// 0x7100908670
// Reads what the swing's shape met this frame: the hammer's hit position and normal, the ground
// under the head at level 3 (which moves the swing to its stop), and cuts the grass the head
// passes over.
void HammerKaitenSwing::postCollision(Player* player) {
    player->m_StateManager->checkGroundChange();
    if (player->m_StateManager->m_Current == nullptr ||
        player->m_StateManager->m_Current->m_Id != 0x20) {
        return;
    }

    collision::object::ObjRoot* root = GetShapeRoot(player);
    collision::hit::ShapeObj* shape = root->FindShape(sKaitenShapeName);
    bool found = false;
    bool passes = false;
    f32 hitFrame = 0.0f;

    for (collision::hit::HitInfoUnit* info : root->m_HitInfos.m_Units) {
        if (info->m_Self != shape || info->m_State == collision::hit::HIT_STATE_LEAVE) {
            continue;
        }
        if (const ::wld::col::hammerHitResult* hit = info->GetResult<::wld::col::hammerHitResult>()) {
            found = true;
            hitFrame = hit->frame;
            passes = hit->passes;
            m_HitPos2 = math::Vec3(hit->from.get_x(), hit->from.get_y(), hit->from.get_z());
            m_HitPos = math::Vec3(hit->to.get_x(), hit->to.get_y(), hit->to.get_z());
        }
    }

    if (found) {
        if (base::Model* model = player->m_ModelLoads.m_Model.get()) {
            if (model->m_SoundSignal.isValid()) {
                if (snd::SoundSignal* signal = reinterpret_cast<snd::SoundSignal*>(model->m_SoundSignal.GetPtr())) {
                    snd::SoundSignal::Stop(signal, 0.0f);
                }
            }
        }
    }

    if (m_Step == 1 || m_Step == 5) {
        bool isLeft = player->m_Direction.isLeft();
        if (found) {
            f32 angle = hitFrame * 360.0f * 0.125f - 90.0f;
            m_Height = isLeft ? -angle : angle;
            if (passes) {
                m_Once = true;
                if (!m_LowSet || m_Low + 0.5f < hitFrame) {
                    m_Low = hitFrame;
                    m_LowSet = true;
                    m_Time = m_PrevTime;
                }
            }
        } else {
            if (m_Once) {
                m_Once = false;
                PlayAttackFxSE(player, m_HitPos2);
            }
            collision::hit::ShapeObj* kaiten = root->FindShape(sKaitenShapeName);
            if (kaiten->m_Active && kaiten->m_ShapeKind == collision::hit::ShapeKindOf<user::HammerKaitenShape>::value) {
                kaiten->MarkChanged();
                const user::HammerKaitenShape& kshape = kaiten->GetShape<user::HammerKaitenShape>();
                if (gfx::GrassDrawObj* grass = gfx::g_Manager->m_Renderer->find<gfx::GrassDrawObj>("Grass")) {
                    f32 dirSign = isLeft ? -1.0f : 1.0f;
                    f32 zOff = isLeft ? -4.0f : 4.0f;
                    for (f32 f = kshape.m_FromAngle; f < kshape.m_ToAngle; f += 0.5f) {
                        f32 angleDeg = -(f * 360.0f * 0.125f - 90.0f);
                        f32 rad = angleDeg * (nn::util::FloatPi / 180.0f);
                        f32 s = std::sinf(rad);
                        f32 c = std::cosf(rad);
                        math::Vec3 headPos = player->m_Position + math::Vec3(s * zOff * dirSign, 0.0f, c * zOff);
                        grass->addInfluencer(reinterpret_cast<const nn::util::Float3&>(headPos), 2.0f, 4);
                    }
                }
            }
        }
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
        math::Vec3 size = player->m_Style->m_HitSize;
        size._v = vsetq_lane_f32(0.0f, size._v, 3);
        SetKaitenHitSize(player, size);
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

// The head's path of the spin in the hammer's space: the head's position and direction at each
// sample, then the edge's every half sample with its side.
// 0x7102602ed0
static math::Vec3 s_KaitenHeadPos[13] = {
    math::Vec3(-2.911413f, 2.630854f, -0.2f),
    math::Vec3(-2.641282f, 3.362545f, -0.2f),
    math::Vec3(-2.195324f, 4.011899f, -0.2f),
    math::Vec3(-0.6248166f, 4.830448f, -0.2f),
    math::Vec3(1.17446f, 4.12921f, -0.2f),
    math::Vec3(2.081867f, 3.479288f, -0.2f),
    math::Vec3(2.754825f, 2.599021f, -0.2f),
    math::Vec3(2.91914f, 1.320387f, -0.2f),
    math::Vec3(2.443385f, 0.003063662f, -0.2f),
    math::Vec3(2.160438f, -0.506808f, -0.2f),
    math::Vec3(1.783032f, -0.9394671f, -0.2f),
    math::Vec3(1.524551f, -1.052512f, -0.2f),
    math::Vec3(1.239369f, -1.121796f, -0.2f),
};
// 0x7102602fa0
static math::Vec3 s_KaitenHeadDir[13] = {
    math::Vec3(-0.4689597f, 0.8832195f, 0.0f),
    math::Vec3(-0.2371f, 0.9714853f, 0.0f),
    math::Vec3(0.009353183f, 0.9999563f, 0.0f),
    math::Vec3(0.625147f, 0.780507f, 0.0f),
    math::Vec3(0.9999994f, 0.001067231f, 0.0f),
    math::Vec3(0.9445239f, -0.3284426f, 0.0f),
    math::Vec3(0.7835883f, -0.6212804f, 0.0f),
    math::Vec3(0.4356353f, -0.9001233f, 0.0f),
    math::Vec3(0.001067231f, -0.9999994f, 0.0f),
    math::Vec3(-0.2024746f, -0.9792875f, 0.0f),
    math::Vec3(-0.3975412f, -0.9175843f, 0.0f),
    math::Vec3(-0.5154694f, -0.856908f, 0.0f),
    math::Vec3(-0.6243311f, -0.7811598f, 0.0f),
};
// 0x7102603070
static math::Vec3 s_KaitenEdgePos[25] = {
    math::Vec3(-1.97831f, 0.8734867f, -0.2f),
    math::Vec3(-2.091621f, 1.144673f, -0.2f),
    math::Vec3(-2.169517f, 1.429553f, -0.2f),
    math::Vec3(-2.210574f, 1.723628f, -0.2f),
    math::Vec3(-2.213935f, 2.022258f, -0.2f),
    math::Vec3(-2.16873f, 2.694513f, -0.2f),
    math::Vec3(-1.86869f, 3.277451f, -0.2f),
    math::Vec3(-1.357008f, 3.69268f, -0.2f),
    math::Vec3(-0.8152671f, 4.127086f, -0.2f),
    math::Vec3(-0.3096977f, 4.168106f, -0.2f),
    math::Vec3(0.2025208f, 4.1328f, -0.2f),
    math::Vec3(0.7085426f, 4.021128f, -0.2f),
    math::Vec3(1.195696f, 3.835201f, -0.2f),
    math::Vec3(1.665071f, 3.528255f, -0.2f),
    math::Vec3(2.052344f, 3.111388f, -0.2f),
    math::Vec3(2.335074f, 2.605672f, -0.2f),
    math::Vec3(2.441262f, 1.992791f, -0.2f),
    math::Vec3(2.516107f, 1.719219f, -0.2f),
    math::Vec3(2.563307f, 1.441708f, -0.2f),
    math::Vec3(2.582604f, 1.163107f, -0.2f),
    math::Vec3(2.574032f, 0.8862765f, -0.2f),
    math::Vec3(2.567814f, 0.768041f, -0.2f),
    math::Vec3(2.550195f, 0.6525021f, -0.2f),
    math::Vec3(2.521379f, 0.5404102f, -0.2f),
    math::Vec3(2.481619f, 0.4325002f, -0.2f),
};
// 0x7102603200
static math::Vec3 s_KaitenEdgeDir[25] = {
    math::Vec3(-0.4689597f, 0.8832195f, 0.0f),
    math::Vec3(-0.3557777f, 0.9345706f, 0.0f),
    math::Vec3(-0.2371f, 0.9714853f, 0.0f),
    math::Vec3(-0.1147598f, 0.9933933f, 0.0f),
    math::Vec3(0.009353183f, 0.9999563f, 0.0f),
    math::Vec3(0.335689f, 0.9419729f, 0.0f),
    math::Vec3(0.625147f, 0.780507f, 0.0f),
    math::Vec3(0.8459282f, 0.5332968f, 0.0f),
    math::Vec3(0.9999994f, 0.001067231f, 0.0f),
    math::Vec3(0.9861222f, -0.1660212f, 0.0f),
    math::Vec3(0.9445239f, -0.3284426f, 0.0f),
    math::Vec3(0.8763741f, -0.4816311f, 0.0f),
    math::Vec3(0.7835883f, -0.6212804f, 0.0f),
    math::Vec3(0.6253518f, -0.7803429f, 0.0f),
    math::Vec3(0.4356353f, -0.9001233f, 0.0f),
    math::Vec3(0.223989f, -0.9745917f, 0.0f),
    math::Vec3(0.001067231f, -0.9999994f, 0.0f),
    math::Vec3(-0.1012348f, -0.9948626f, 0.0f),
    math::Vec3(-0.2024746f, -0.9792875f, 0.0f),
    math::Vec3(-0.3015901f, -0.9534377f, 0.0f),
    math::Vec3(-0.3975412f, -0.9175843f, 0.0f),
    math::Vec3(-0.4575123f, -0.8892033f, 0.0f),
    math::Vec3(-0.5154694f, -0.856908f, 0.0f),
    math::Vec3(-0.5711573f, -0.8208406f, 0.0f),
    math::Vec3(-0.6243311f, -0.7811598f, 0.0f),
};
// 0x7102603390
static math::Vec3 s_KaitenEdgeSide[25] = {
    math::Vec3(-0.8832195f, -0.4689597f, 0.0f),
    math::Vec3(-0.9345706f, -0.3557777f, 0.0f),
    math::Vec3(-0.9714853f, -0.2371f, 0.0f),
    math::Vec3(-0.9933933f, -0.1147598f, 0.0f),
    math::Vec3(-0.9999563f, 0.009353183f, 0.0f),
    math::Vec3(-0.9419729f, 0.335689f, 0.0f),
    math::Vec3(-0.780507f, 0.625147f, 0.0f),
    math::Vec3(-0.5332968f, 0.8459282f, 0.0f),
    math::Vec3(-0.001067231f, 0.9999994f, 0.0f),
    math::Vec3(0.1660212f, 0.9861222f, 0.0f),
    math::Vec3(0.3284426f, 0.9445239f, 0.0f),
    math::Vec3(0.4816311f, 0.8763741f, 0.0f),
    math::Vec3(0.6212804f, 0.7835883f, 0.0f),
    math::Vec3(0.7803429f, 0.6253518f, 0.0f),
    math::Vec3(0.9001233f, 0.4356353f, 0.0f),
    math::Vec3(0.9745917f, 0.223989f, 0.0f),
    math::Vec3(0.9999994f, 0.001067231f, 0.0f),
    math::Vec3(0.9948626f, -0.1012348f, 0.0f),
    math::Vec3(0.9792875f, -0.2024746f, 0.0f),
    math::Vec3(0.9534377f, -0.3015901f, 0.0f),
    math::Vec3(0.9175843f, -0.3975412f, 0.0f),
    math::Vec3(0.8892033f, -0.4575123f, 0.0f),
    math::Vec3(0.856908f, -0.5154694f, 0.0f),
    math::Vec3(0.8208406f, -0.5711573f, 0.0f),
    math::Vec3(0.7811598f, -0.6243311f, 0.0f),
};

// Builds the spin's head poses from the tables, as BuildHammerSweep does for the swing.
static bool BuildHammerKaitenSweep() {
    std::vector<math::Mtx43> poses;
    math::Vec3 axis(0.0f, 0.0f, -1.0f);
    axis.Normalize();
    for (s32 i = 0; i < HAMMER_SAMPLES; i++) {
        math::Vec3 dir = s_KaitenHeadDir[i];
        math::Vec3 side = axis.Cross(dir);
        side.Normalize();
        dir.Normalize();
        math::Vec3 pos(s_KaitenHeadPos[i].get_x(), s_KaitenHeadPos[i].get_y(), 0.0f);
        poses.push_back(math::Mtx43(axis, side, dir, pos));
    }
    g_HammerKaitenSweep.init(poses);
    return true;
}

// The static initialiser builds the tables above and the sweep (its destructor at exit).
// 0x710090c5b0
HammerSweep g_HammerKaitenSweep;

// 0x71009091c0
void HitHammerKaitenMesh(user::HammerKaitenShape& shape, ShapeObj* self, const std::vector<ShapeObj*>& others,
                         std::vector<ResultPair>& results) {
    static bool sReady = BuildHammerKaitenSweep();
    (void)sReady;
    if (others.empty()) {
        return;
    }

    HammerKaitenHitCheck check;
    check.m_Pos = &shape.m_Pos;
    check.m_Self = self;
    check.m_Others = &others;
    check.m_Results = &results;

    {
        std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
        CollisionWorld* world = reinterpret_cast<CollisionWorld*>(tree.get());
        u64 mask = shape.m_IgnoresBlock ? 0x0011b6f080118b1bULL : 0xc011b6f080118b1bULL;
        check.m_Faces = world->collectFaces(shape.m_Pos + g_HammerKaitenSweep.m_Center,
                                            g_HammerKaitenSweep.m_Extent, mask,
                                            collision::dbg::g_DebugFlag.m_HammerFaceMax * 2);
    }

    if (shape.m_ChecksIgnoreBlock) {
        shape.m_ChecksIgnoreBlock = false;
        shape.m_IgnoresBlock =
            fld::g_Manager->m_ColManager->findHitShape("BB_IgnoreBlockLv", shape.m_Pos, 0.0f).empty();
    }
    if (shape.m_FromAngle == shape.m_ToAngle) {
        return;
    }

    f32 side = shape.m_AngleOffset == 0.0f ? -1.0f : 1.0f;
    fld::player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
    f32 yawDeg = mario->m_Dir;
    f32 yawRad = -yawDeg * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    math::Mtx43 turn = math::Mtx43::MakeScale(math::Vec3(side, 1.0f, 1.0f)) *
                       math::Mtx43::MakeRotation(math::Vec3(0.0f, yawRad, 0.0f));
    turn.set_axis_w(turn.get_axis_w() + (mario->m_Position - shape.m_Pos));

    std::vector<HammerSweepFrame> samples;
    f32 cur = shape.m_FromAngle;
    f32 end = shape.m_ToAngle;
    while (cur < end) {
        f32 next = std::min(static_cast<f32>(static_cast<s32>(cur + 1.0f)), end);
        samples.push_back(g_HammerKaitenSweep.getFrame(cur));
        cur = next;
        if (next == end) {
            samples.push_back(g_HammerKaitenSweep.getFrame(next));
        }
    }
    if (samples.size() < 2) {
        return;
    }

    bool shapeHit = false;
    std::vector<HammerKaitenShapeHit> hits;
    for (size_t s = 0; s + 1 < samples.size(); s++) {
        if (!shape.m_IgnoresBlock) {
            const HammerSweepFrame& f0 = samples[s];
            const HammerSweepFrame& f1 = samples[s + 1];
            math::Vec3 base0 = turn.Transform(f0.m_Work[0]);
            math::Vec3 tip0 = turn.Transform(f0.m_Work[1]);
            math::Vec3 base1 = turn.Transform(f1.m_Work[0]);
            math::Vec3 tip1 = turn.Transform(f1.m_Work[1]);

            for (s32 sub = 0; sub < 4; sub++) {
                f32 t = static_cast<f32>(sub) * 0.25f;
                ShapeObj probe;
                collision::shape::Segment& seg = probe.SetShape<collision::shape::Segment>();
                seg.start = shape.m_Pos + base0 + (base1 - base0) * t;
                seg.end = shape.m_Pos + tip0 + (tip1 - tip0) * t;
                probe.m_Group = 0x20;
                probe.m_CollideMask = 0x4455a0;

                f32 frame = cur + (end - cur) * t * 0.25f;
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
                    static const math::Mtx43 s_Identity = math::Mtx43::Identity();
                    if (!collision::hit::HitShapeObj(probe, *other, s_Identity, theirs->m_Matrix, nullptr)) {
                        continue;
                    }
                    if ((other->m_Group & static_cast<u32>(self->m_HitIndices[2])) != 0 &&
                        (self->m_Group & static_cast<u32>(other->m_HitIndices[3])) != 0) {
                        math::Vec3 dir = seg.end - seg.start;
                        if (dir.LengthSquared() > 0.0f) {
                            dir.Normalize();
                        } else {
                            dir = math::Vec3(0.0f, 1.0f, 0.0f);
                        }
                        hammerHitResult hitResult = {};
                        hitResult.pos.Set(seg.start.get_x(), seg.start.get_y(), seg.start.get_z());
                        hitResult.normal.Set(dir.get_x(), dir.get_y(), dir.get_z());
                        hitResult.passes = shape.m_Level != 1;
                        hitResult.frame = frame;
                        hitResult.from.Set(seg.start.get_x(), seg.start.get_y(), seg.start.get_z());
                        hitResult.to.Set(dir.get_x(), dir.get_y(), dir.get_z());
                        ResultPair pair;
                        pair.m_Self = self;
                        pair.m_Other = other;
                        pair.m_Word10 = 0;
                        pair.m_Word18 = 0;
                        pair.m_Result.reset(new util::DynamicTuple::DynamicTupleCore<hammerHitResult>(hitResult));
                        results.push_back(std::move(pair));
                        return;
                    }
                    HammerKaitenShapeHit hit;
                    hit.m_Other = other;
                    hit.m_Distance = frame;
                    hits.push_back(hit);
                }
                if (!hits.empty()) {
                    shapeHit = true;
                    break;
                }
            }
        }
        if (shapeHit) {
            break;
        }
        if (check.sweepStep(turn, samples[s], samples[s + 1], false, shape.m_IgnoresBlock)) {
            break;
        }
    }

    if (shapeHit && !hits.empty()) {
        std::sort(hits.begin(), hits.end(), NearerShapeHit());
        for (std::vector<HammerKaitenShapeHit>::iterator it = hits.begin(); it != hits.end(); ++it) {
            u32 grp = it->m_Other->m_Group;
            if (grp == 0x40 || grp == 0x40000 || grp == 0x400) {
                continue;
            }
            ResultPair pair;
            pair.m_Self = self;
            pair.m_Other = it->m_Other;
            pair.m_Word10 = 0;
            pair.m_Word18 = 0;
            results.push_back(std::move(pair));
            break;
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

    math::Vec3 toHead = turn.Transform(to.m_Work[1]);
    math::Vec3 startBase = *m_Pos + fromHead;
    math::Vec3 endBase = *m_Pos + toHead;
    f32 fSteps = static_cast<f32>(steps);

    std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
    CollisionWorld* world = reinterpret_cast<CollisionWorld*>(tree.get());

    f32 minDist = -1.0f;
    CollisionResult bestResult;
    math::Vec3 bestFrom(0.0f, 0.0f, 0.0f);
    math::Vec3 bestTo(0.0f, 0.0f, 0.0f);
    f32 bestFrac = 0.0f;

    auto testHalf = [&](bool secondHalf) {
        #pragma clang loop unroll(full)
        for (s32 k = 0; k < 3; k++) {
            f32 yOffset = static_cast<f32>(k - 1) * 0.6f;
            for (s32 t = 1; t < steps; t++) {
                f32 frac = static_cast<f32>(t) / fSteps;
                if (!secondHalf ? (frac > 0.5f) : (frac <= 0.5f)) {
                    continue;
                }
                math::Vec3 p0 = *m_Pos + fromHead * frac;
                math::Vec3 p1 = *m_Pos + toHead * frac;
                p0.set_y(m_Pos->get_y() + fromHead.get_y() + yOffset);
                p1.set_y(m_Pos->get_y() + toHead.get_y() + yOffset);
                CollisionSegment segment(p0, p1);
                CollisionResult result;
                world->checkSegmentScene(segment, &result, reinterpret_cast<const u64*>(&m_Faces),
                                         nullptr, faceMask, excludeMask);
                if (result.m_Object != nullptr) {
                    f32 dist = (result.m_Pos - p0).Length();
                    if (minDist < 0.0f || dist < minDist) {
                        minDist = dist;
                        bestResult = result;
                        bestFrom = p0;
                        bestTo = p1;
                        bestFrac = frac;
                    }
                }
            }
        }
    };

    testHalf(false);
    if (minDist < 0.0f) {
        testHalf(true);
    }

    if (minDist < 0.0f) {
        // Test the full head-to-head segment and edge segment.
        CollisionSegment fullSeg(startBase, endBase);
        CollisionResult fullRes;
        world->checkSegmentScene(fullSeg, &fullRes, reinterpret_cast<const u64*>(&m_Faces),
                                 nullptr, faceMask, excludeMask);
        if (fullRes.m_Object != nullptr) {
            minDist = (fullRes.m_Pos - startBase).Length();
            bestResult = fullRes;
            bestFrom = startBase;
            bestTo = endBase;
            bestFrac = 1.0f;
        }
    }

    if (minDist < 0.0f) {
        return false;
    }

    if (sceneOnly) {
        return true;
    }

    std::string name(bestResult.m_Shape);
    std::vector<ShapeObj*>::const_iterator it = m_Others->begin();
    for (; it != m_Others->end(); ++it) {
        ShapeObj* shape = *it;
        if (shape->m_Name == "mesh" && shape->m_Owner->m_Name == name) {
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
    hitResult.pos.Set(bestResult.m_Pos.get_x(), bestResult.m_Pos.get_y(), bestResult.m_Pos.get_z());
    hitResult.normal.Set(bestResult.m_Normal.get_x(), bestResult.m_Normal.get_y(), bestResult.m_Normal.get_z());
    hitResult.passes = (bestResult.m_Attribute & 0x80001000) != 0;
    hitResult.frame = bestFrac;
    hitResult.from.Set(bestFrom.get_x(), bestFrom.get_y(), bestFrom.get_z());
    hitResult.to.Set(bestTo.get_x(), bestTo.get_y(), bestTo.get_z());

    collision::result::ResultMeshHit meshHit = {};
    meshHit.node.assign(bestResult.m_Shape);
    meshHit.pos = bestResult.m_Pos;
    meshHit.normal = bestResult.m_Normal;
    meshHit.face = 0;
    meshHit.flags = bestResult.m_Attribute;
    meshHit.attribute = static_cast<u8>(bestResult.m_Word28);

    ResultPair pair;
    pair.m_Self = m_Self;
    pair.m_Other = mesh;
    pair.m_Word10 = 0;
    pair.m_Word18 = 0;
    pair.m_Result.reset(
        new util::DynamicTuple::DynamicTupleCore<hammerHitResult, collision::result::ResultMeshHit>(
            hitResult, meshHit));
    m_Results->push_back(std::move(pair));
    return true;
}

// 0x710090d92c
HammerSweepFrame HammerSweep::getFrame(f32 frame) const {
    f32 last = static_cast<f32>(m_Frames.size() - 1);
    f32 clamped = std::min(frame <= 0.0f ? 0.0f : frame, last);
    f32 whole;
    f32 t = std::modf(clamped, &whole);
    s32 index = static_cast<s32>(whole);
    if (t == 0.0f && static_cast<u64>(index) < m_Frames.size()) {
        return m_Frames[index];
    }
    const HammerSweepFrame& a = m_Frames[index];
    const HammerSweepFrame& b = m_Frames[index + 1];
    HammerSweepFrame out;
    out.m_Pos = a.m_Pos + (b.m_Pos - a.m_Pos) * t;
    out.m_Dir = a.m_Dir + (b.m_Dir - a.m_Dir) * t;
    for (s32 k = 0; k < 2; k++) {
        out.m_Work[k] = a.m_Work[k] + (b.m_Work[k] - a.m_Work[k]) * t;
    }
    for (s32 k = 0; k < HAMMER_HEAD_POINTS; k++) {
        out.m_Head[k] = a.m_Head[k] + (b.m_Head[k] - a.m_Head[k]) * t;
    }
    for (s32 k = 0; k < HAMMER_EDGE_POINTS; k++) {
        out.m_Edge[k] = a.m_Edge[k] + (b.m_Edge[k] - a.m_Edge[k]) * t;
    }
    // FIXME: main lerps only the first word of m_Rest[0] and m_Rest[2] and clears m_Rest[1].
    out.m_Rest[0].set_x(a.m_Rest[0].get_x() + t * (b.m_Rest[0].get_x() - a.m_Rest[0].get_x()));
    out.m_Rest[1] = math::Vec3::Zero();
    out.m_Rest[2].set_x(a.m_Rest[2].get_x() + t * (b.m_Rest[2].get_x() - a.m_Rest[2].get_x()));
    return out;
}

}  // namespace col
}  // namespace wld
