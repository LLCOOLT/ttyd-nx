// The paper plane (wld::fld::player::state::PlaneMode).

#include <cmath>
#include <memory>

#include "global/c_collision_scene.h"
#include "script/game.h"
#include "snd/data/data.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "wld/cam/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/manager.h"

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
    hit->m_Airborne = false;
}

// 0x71008dc58c
PlaneMode::~PlaneMode() {}

// 0x71008dc6b0
void PlaneMode::enter(Player* player) {
    s32 side = m_Side;
    if (side == 0) {
        // A look for the ground under the player; what it finds is not used.
        math::Vec3 pos = player->m_Position;
        math::Vec3 from(pos.get_x() + 0.0f, pos.get_y() + 0.1f, pos.get_z() + 0.0f);
        math::Vec3 to(pos.get_x() + 0.0f, pos.get_y() - 8.0f, pos.get_z() + 0.0f);
        CollisionResult result;
        CollisionSegment segment(from, to);
        g_CollisionScene->checkSegment(&result, segment, nullptr, PLANE_GROUND_COLLISION_MASK);
    }
    m_FrontStart = side == PLANE_SIDE_FRONT;
    m_Work = std::make_unique<Glide>();
    m_SubWork = std::make_unique<Roll>();
    m_Unused88 = 0;
    m_Unused90 = 0;
    m_Step = 1;
    m_SkipChecks = false;
    if (!player->m_LectureMode && !player->m_DisablePaperModeBgmControl) {
        f32 lowpass = snd::data::GetDefineData("SND_PAPERMODE_LOWPASS")->value.f;
        snd::slot::SetLPF("BGM", lowpass, snd::data::GetDefineData("SND_FADE_PAPERMODE_START")->value.f);
        snd::slot::SetVolume("AMB_Master", 0.7f, snd::data::GetDefineData("SND_FADE_PAPERMODE_START")->value.f);
    }
    player->changeAnime("ジャンプ", 0.0f, 0, false, false);
    player->playSE("V_MAR_Jump_PaperPlane", 1.0f, 0.0f);
    const chr::JumpData* jump = player->m_JumpData;
    player->m_Culled = false;
    player->m_JumpStarted = false;
    for (s32 i = 0; i < 4; i++) {
        player->m_JumpParams[i] = jump->params[i];
    }
    player->m_JumpFrame = 0;
    ResetHitObj(player->m_HitObj);
    player->m_StatusFlags = (player->m_StatusFlags & 0xfffffe78) | chr::STATUS_JUMP;

    // The plane's hit is half the size of the style's.
    PlayerStyle* style = player->m_Style;
    f32 width = style->m_HitSize.get_x() + style->m_HitSize.get_x();
    f32 height = (style->m_HitOffsetY + style->m_HitSize.get_y() + style->m_HitSize.get_y()) * 0.5f;
    player->setHitSize(math::Vec3(width, height * 2.0f, width));
    chr::HitObj* hit = player->m_HitObj;
    hit->offsetY = player->m_Style->m_HitOffsetY;
    math::Vec3 size(width * 0.5f, height * 0.5f, width * 0.5f);
    hit->baseSize = size;
    hit->size = size;
    f32 x = size.get_x();
    f32 z = size.get_z();
    hit->maxRadius = x < z ? z : x;
    hit->minRadius = z < x ? z : x;
    player->m_StateManager->updateHeight();

    s_Touched.clear();
    player->m_Direction.m_CorrectAngle = 0.0f;
    s_TouchedPrev.clear();
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    blend->m_Target = s_Params.m_CameraBlend;
    blend->m_Step = s_Params.m_CameraBlend * s_Params.m_CameraBlendRate;
    player->startPartyBye();
    if (m_FrontStart) {
        // The model turned to face the other way.
        player->m_Scale = math::Vec3(1.0f, 1.0f, -1.0f);
    }
    m_KeepSpeed = false;
    m_FixedRotate = 0.0f;
    // TODO: when the player's handle is still valid, notifyEvent runs a lambda on its models
    // (its __func vtable is 0x7100ef1488; its body is not traced).
}

// 0x71008dcaf0
void PlaneMode::update(Player* player) {
    // TODO: 9452 bytes, not drafted. What is known from the draft: m_Work (the glide) and
    // m_SubWork (the roll) are advanced by the frame time; while m_KeepPos is clear the player
    // moves along the plane's direction, the ground ahead found with checkSegment at a tenth of
    // the move (PLANE_GROUND_COLLISION_MASK); "Lct_Center" places the plane's effects; the walls
    // play "SE_MAR_PaperPlane_HitWall" and the ground "SE_MAR_PaperPlane_HitGround"; the loop
    // sound "SE_MAR_PaperPlane_lp" goes in m_Se; the last steps set the music back
    // (SND_FADE_PANEL_OUT on "BGM" and "AMB_Master") and change to the fall.
    (void)player;
}

// 0x71008defdc
void PlaneMode::postCollision(Player* player) {
    if (m_Step != PLANE_STEP_SHORTCUT) {
        return;
    }
    if (!player->m_LectureMode) {
        StopWait* stop = player->m_StopWait;
        if (stop->isStop() || stop->request) {
            return;
        }
    }
    if (m_KeepPos) {
        return;
    }
    if (player->m_DrawFlags & 0x200) {
        // A wall.
        m_EndReason = 5;
        m_Step = PLANE_STEP_SHORTCUT + 1;
    } else if (player->m_DrawFlags & 0x80) {
        // The ground.
        m_EndReason = 3;
        m_Step = PLANE_STEP_SHORTCUT + 1;
    }
    chr::HitShape* shape = player->m_HitShape;
    for (chr::HitShape::Contact* contact : shape->contacts) {
        // The plane ends against a part that faces it more than the wall angle allows, or
        // against a "Bero" (house door) part.
        f32 limit = std::cos(s_Params.m_WallAngle * (static_cast<f32>(M_PI) / 180.0f));
        bool facing = false;
        bool door = false;
        if (contact->place == 8) {
            // TODO: the normal is the vector at 0x30 of the contact's shape (its word at 0x18) cast
            // (slot 2) to the shape type at 0x7100f0bf78; the classes are not mapped.
            math::Vec3 normal(0.0f, 0.0f, 0.0f);
            math::Vec3 dir = player->getDirVec();
            facing = normal.Dot(dir) < limit;
            // TODO: a cast to the type at 0x7100f0bf68 whose first word is 3: door is then
            // whether the hit's name (collision::hit::HitInfo::getName) starts with "Bero".
        }
        if (facing || door) {
            m_EndReason = 4;
            m_Step = PLANE_STEP_SHORTCUT + 1;
            return;
        }
    }
}

// 0x71008df35c
void PlaneMode::exit(Player* player) {
    if (m_Se.isValid()) {
        m_Se.Get<snd::Voice>()->Stop(snd::Fade(0), false);
    }
    m_KeepPos = false;
    PlayerStyle* style = player->m_Style;
    f32 width = style->m_HitSize.get_x() + style->m_HitSize.get_x();
    player->setHitSize(math::Vec3(width, style->m_HitOffsetY + style->m_HitSize.get_y() + style->m_HitSize.get_y(),
                                  width));
    chr::HitObj* hit = player->m_HitObj;
    hit->offsetY = player->m_Style->m_HitOffsetY;
    math::Vec3 size = player->m_Style->m_HitSize;
    f32 x = size.get_x();
    f32 z = size.get_z();
    hit->maxRadius = x < z ? z : x;
    hit->baseSize = size;
    hit->size = size;
    hit->minRadius = z < x ? z : x;
    player->m_SystemCtrl->shipModeEnded = true;
    player->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
