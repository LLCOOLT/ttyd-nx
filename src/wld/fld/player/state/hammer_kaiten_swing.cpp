// The swing of the spin hammer (wld::fld::player::state::HammerKaitenSwing) and its hit test
// against the map and the other shapes (0x71009076d8-0x710090c990).

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "collision/dbg/debug_flag.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "eft/manager.h"
#include "math/interp.h"
#include "nn/os/os_Tick.h"
#include "pouch/pouch.h"
#include "sys/time/manager.h"
#include "wld/chr/chr.h"
#include "wld/col/hammer_hit.h"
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
    if (root->RemoveShape(sKaitenShapeName)) {
        root->m_Changed = true;
    }
    // FIXME: main reads the direction and does not use it.
    player->m_Direction.isLeft();
    std::string name(sKaitenShapeName);
    std::unique_ptr<collision::hit::ShapeObj> shape(new collision::hit::ShapeObj);
    user::HammerKaitenShape& kaiten = shape->SetShape<user::HammerKaitenShape>();
    kaiten.m_Pos[0] = player->m_Position.get_x();
    kaiten.m_Pos[1] = player->m_Position.get_y();
    kaiten.m_Pos[2] = player->m_Position.get_z();
    kaiten.m_Level = m_Level;
    collision::hit::ShapeObj* added = root->AddShape(std::move(shape));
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
    // TODO: main walks the contacts of the "hammer_kaiten" shape (m_HitPos from the hit, m_HitPos2
    // from its normal), the map faces under the head while the step is 1 or 5 (m_Height,
    // m_Low/m_LowSet, m_Once and the ground hit of step 2), and the "Grass" models along the head's
    // path (dynamic_cast of the field's models, 0x710037a13c), as in the draft at 0x7100908670.
    if (m_Step == 2 && m_Effect.isValid()) {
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
// Draft of the structure; the sweep's details follow HitHammerMesh.
void HitHammerKaitenMesh(user::HammerKaitenShape& shape, ShapeObj* self, const std::vector<ShapeObj*>& others,
                         std::vector<ResultPair>& results) {
    static bool sReady = BuildHammerKaitenSweep();
    (void)sReady;
    // FIXME: main looks the player up and does not use it.
    fld::g_Manager->m_PlayerManager->find("mario");

    // Once per swing: whether the player stands in a "BB_IgnoreBlockLv" shape.
    if (shape.m_ChecksIgnoreBlock) {
        shape.m_ChecksIgnoreBlock = false;
        // TODO: main asks the field's collision manager for the shape at the player's position
        // (Manager::findHitShape) and keeps whether it found one.
        shape.m_IgnoresBlock = false;
    }
    if (shape.m_FromAngle == shape.m_ToAngle) {
        return;
    }
    // TODO: the turn of the head from m_FromAngle to m_ToAngle (a rotation about y by the
    // character's side), the faces collected around g_HammerKaitenSweep's box, the sweep of each
    // step between interpolated frames (HammerSweep::getFrame, HammerKaitenHitCheck::sweepStep)
    // and the shape tests (collision::hit::HitShapeObj against the identity placement), which
    // collect HammerKaitenShapeHit entries.
    std::vector<HammerKaitenShapeHit> hits;
    std::sort(hits.begin(), hits.end(), NearerShapeHit());
    for (std::vector<HammerKaitenShapeHit>::iterator it = hits.begin(); it != hits.end(); ++it) {
        ResultPair pair;
        pair.m_Self = self;
        pair.m_Other = it->m_Other;
        pair.m_Word10 = 0;
        pair.m_Word18 = 0;
        results.push_back(std::move(pair));
    }
    (void)others;
}

// 0x710090a894
// TODO: draft of the structure only. Main sweeps the head's points from `from` to `to` (both
// turned by `turn` and placed at the character), in sub-steps of 0.6 along y, testing each
// segment against the map (CollisionWorld::checkSegmentScene, with the face mask 0x0211b6f000118b1b
// or 0xc011b6f080118b1b for `wide`), and enters the meshes it meets as hammerHitResult tuples.
bool HammerKaitenHitCheck::sweepStep(const math::Mtx43& turn, const HammerSweepFrame& from,
                                     const HammerSweepFrame& to, bool sceneOnly, bool wide) {
    (void)turn;
    (void)from;
    (void)to;
    (void)sceneOnly;
    (void)wide;
    return false;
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
