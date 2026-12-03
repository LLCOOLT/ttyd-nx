// The Zubastar (Supernova) special move (unit ui/hud_3): the GameCube release's sac_zubastar.c.
// The star stone rises, then Mario cuts the screen into pieces with timed presses; the bomb
// throws the pieces off.

#include <math.h>
#include <random>
#include <string.h>

#include "gfx/manager.h"
#include "gfx/models/prim_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/script_targets.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_zubastar.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIZubastar* Manager::getUI<UIZubastar>() {
    return DynamicCast<UIZubastar>(m_UIs[UI_INDEX_ZUBASTAR].get());
}

}  // namespace ui

namespace sac {

// 0x71004d8700
s32 MainStarZubaStar() {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    switch (ac->m_ZubaStarStarStoneStep) {
    case 1: {
        // The star stone appears over Mario's head and rises.
        ac->m_ZubaStarStarStoneStep = 2;
        ac->m_ZubaStarStarFrame = 0.0f;
        ac->m_ZubaStarStar = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, 6, false);
        f32 x = mario->m_Position.get_x();
        f32 y = mario->m_Position.get_y() + mario->m_StatusMg * mario->m_Height + 37.0f;
        f32 z = mario->m_Position.get_z();
        ac->m_ZubaStarStarPos = math::Vec4(x, y, z, 0.0f);
        ac->m_ZubaStarStarScale = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        ac->m_ZubaStarStarRot = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        f32 scale = ui::g_DispScale;
        ac->m_ZubaStarStarEnd = math::Vec4(x + 0.0f, y + 50.0f, z - 1.0f, 0.0f);
        ac->m_ZubaStarStarStart = math::Vec4(x, y, z, 0.0f);
        ac->m_ZubaStarStarSe = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Zubato_Star_Up", x * scale, y * scale, z * scale,
                                                snd::Fade(0.0f), 0.0f, 1.0f);
    }
        // fall through
    case 2: {
        f32 frame = pouch::g_PouchData->fieldTimeStep + ac->m_ZubaStarStarFrame;
        if (frame > 120.0f) {
            frame = 120.0f;
        }
        ac->m_ZubaStarStarFrame = frame;
        s32 time = static_cast<s32>(frame);
        if (time <= 100) {
            ac->m_ZubaStarStarPos.set_x(IntplValue(ac->m_ZubaStarStarStart.get_x(), ac->m_ZubaStarStarEnd.get_x(), 0, time, 100, false));
            ac->m_ZubaStarStarPos.set_y(IntplValue(ac->m_ZubaStarStarStart.get_y(), ac->m_ZubaStarStarEnd.get_y(), 0,
                                                   static_cast<s32>(ac->m_ZubaStarStarFrame), 100, false));
            ac->m_ZubaStarStarPos.set_z(IntplValue(ac->m_ZubaStarStarStart.get_z(), ac->m_ZubaStarStarEnd.get_z(), 0,
                                                   static_cast<s32>(ac->m_ZubaStarStarFrame), 100, false));
            f32 scale = IntplValue(0.0f, 2.0f, 0, static_cast<s32>(ac->m_ZubaStarStarFrame), 100, false);
            ac->m_ZubaStarStarScale = math::Vec4(scale, scale, scale, 0.0f);
            time = static_cast<s32>(ac->m_ZubaStarStarFrame);
        } else {
            ac->m_ZubaStarStarPos = ac->m_ZubaStarStarEnd;
            ac->m_ZubaStarStarScale = math::Vec4(2.0f, 2.0f, 2.0f, 0.0f);
        }
        ac->m_ZubaStarStarRot.set_y(IntplValue(0.0f, 2160.0f, 4, time, 120, false));
        if (static_cast<s32>(ac->m_ZubaStarStarFrame) >= 120) {
            // It rises out of sight.
            ac->m_ZubaStarStarStoneStep = 3;
            ac->m_ZubaStarStarFrame = 0.0f;
            ac->m_ZubaStarStarStart = ac->m_ZubaStarStarPos;
            ac->m_ZubaStarStarStart.set_w(0.0f);
            ac->m_ZubaStarStarEnd.set_y(300.0f);
        }
        break;
    }
    case 3: {
        f32 frame = pouch::g_PouchData->fieldTimeStep + ac->m_ZubaStarStarFrame;
        if (frame > 60.0f) {
            frame = 60.0f;
        }
        ac->m_ZubaStarStarFrame = frame;
        ac->m_ZubaStarStarPos.set_y(
            IntplValue(ac->m_ZubaStarStarStart.get_y(), ac->m_ZubaStarStarEnd.get_y(), 1, static_cast<s32>(frame), 60, false));
        if (static_cast<s32>(ac->m_ZubaStarStarFrame) >= 60) {
            snd::se::Stop(ac->m_ZubaStarStarSe, snd::Fade(0.0f));
            ac->m_ZubaStarStarStoneStep = 4;
            ac->m_ZubaStarStarFrame = 0.0f;
        }
        break;
    }
    }

    // The star model follows the star.
    unit::Model* star = ac->m_ZubaStarStar.get();
    if (star != nullptr) {
        f32 scale = ui::g_DispScale;
        star->m_Position = math::Vec3(ac->m_ZubaStarStarPos.get_x() * scale, ac->m_ZubaStarStarPos.get_y() * scale,
                                      ac->m_ZubaStarStarPos.get_z() * scale);
        star->m_2ndRot =
            math::Vec3(ac->m_ZubaStarStarRot.get_x(), ac->m_ZubaStarStarRot.get_y(), ac->m_ZubaStarStarRot.get_z());
        f32 size = ac->m_ZubaStarStarScale.get_x() * 1.5f;
        star->m_Scale = math::Vec3(size, size, size);
    }
    if (ac->m_ZubaStarStarSe.isValid()) {
        f32 scale = ui::g_DispScale;
        snd::se::SetPos(ac->m_ZubaStarStarSe, ac->m_ZubaStarStarPos.get_x() * scale, ac->m_ZubaStarStarPos.get_y() * scale,
                        scale * ac->m_ZubaStarStarPos.get_z());
    }
    return 0;
}

// 0x71004d8c20
s32 ZubaStarMain(bool first) {
    ACWork* ac = g_BattleWork->m_AC;
    if (first) {
        // The whole screen is the first piece.
        SacZubaStarPiece* piece = static_cast<SacZubaStarPiece*>(g_BattleAllocator.Allocate(sizeof(SacZubaStarPiece), 0x20));
        ac->m_ZubaStarPieces[ac->m_ZubaStarPieceCount] = piece;
        piece = ac->m_ZubaStarPieces[ac->m_ZubaStarPieceCount];
        math::Vec4* points = static_cast<math::Vec4*>(g_BattleAllocator.Allocate(4 * sizeof(math::Vec4), 0x20));
        piece->m_Pos = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        piece->m_Frame = 0.0f;
        piece->m_State = SAC_ZUBASTAR_PIECE_WAIT;
        piece->m_PointCount = 4;
        piece->m_Points = points;
        piece->m_Duration = 1;
        piece->m_PrevFrame = 0.0f - pouch::g_PouchData->fieldTimeStep;
        piece->m_Points[0] = math::Vec4(-96.0f, 240.0f, 0.0f, 0.0f);
        piece->m_Points[1] = math::Vec4(304.0f, 240.0f, 0.0f, 0.0f);
        piece->m_Points[2] = math::Vec4(304.0f, -240.0f, 0.0f, 0.0f);
        piece->m_Points[3] = math::Vec4(-96.0f, -240.0f, 0.0f, 0.0f);
        ac->m_ResultAC = 0;
        ac->m_ZubaStarPieceCount++;
        ac->m_ZubaStarCursor = math::Vec4(0.0f, -1000.0f, 0.0f, 0.0f);
    }
    switch (ac->m_ZubaStarMainStep) {
    case 0:
        ac->m_ZubaStarMainStep = 1;
        // TODO: the rest of step 0 (0x71004d9168).
        break;
    case 1:
        ac->m_ZubaStarMainStep = 2;
        ac->m_ZubaStarFrame = 0.0f;
        if (ac->m_ZubaStarCutStep == 0) {
            ac->m_ZubaStarCutStep = 1;
        } else if (ac->m_ZubaStarCutStep == 4) {
            ac->m_ZubaStarCutStep = 5;
        }
        // fall through
    case 2:
        if (ac->m_ZubaStarStep == 3 && ac->m_ZubaStarCutStep == 3) {
            ac->m_ZubaStarMainStep = 3;
        }
        break;
    case 3:
        ac->m_ZubaStarMainStep = 4;
        // TODO: the play time (SAC_ZUBASTAR_PLAY_TIME) and steps 4 to 16 (0x71004d8d58 onward:
        // the "nice_event" script "sac_nice_event_zubastar", the button rush and its gauge
        // (SAC_ZUBASTAR_GAUGE_UP_VALUE), the gauge's "AC_Layout_Gauge_Out"); step 16 returns 2.
        break;
    default:
        break;
    }
    // TODO: the drawing's steps (m_ZubaStarStep 1 to 11, 0x71004d97e4 onward): the cut through the
    // pieces (each cut splits them into a std::vector of 0x20-byte edges, the source of the
    // throws at 0x71004db020, 0x71004db030) and its sound by m_ZubaStarACCount
    // ("SE_BTL_CMN_Sp_Zubato_Slash_Lv1" to "_Lv5").
    return 0;
}

// 0x71004da880
s32 ZubaStarBomb(bool first) {
    ACWork* ac = g_BattleWork->m_AC;
    if (first) {
        // The screen is captured for the pieces to show.
        gfx::CaptureImage* capture = gfx::g_Manager->m_Renderer->find<gfx::CaptureImage>("CaptureImage");
        if (capture != nullptr) {
            capture->m_StackIndex = 0;
            capture->m_CaptureIndex = 0;
            capture->m_IsCleared = true;
            capture->requestCapture(2);
        }
        ac->m_ZubaStarMainStep = 0;
        return 0;
    }
    if (ac->m_ZubaStarMainStep == 0) {
        // Done once every piece is gone.
        s32 count = ac->m_ZubaStarPieceCount;
        s32 i = 0;
        for (; i < count; i++) {
            if (ac->m_ZubaStarPieces[i]->m_State != SAC_ZUBASTAR_PIECE_END) {
                break;
            }
        }
        if (i == count) {
            return 2;
        }
    }
    for (s32 i = 0; i < ac->m_ZubaStarPieceCount; i++) {
        SacZubaStarPiece* piece = ac->m_ZubaStarPieces[i];
        switch (piece->m_State) {
        case SAC_ZUBASTAR_PIECE_WAIT: {
            // The piece flies from where it is towards the side its middle is on, for 30 to 59
            // frames, spinning at -35 to 35.
            s32 frames = math::Randi(0, 29);
            s32 n = piece->m_PointCount;
            piece->m_Duration = frames + 30;
            piece->m_Start = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            piece->m_End = math::Vec4(0.0f, -1000.0f, 200.0f, 0.0f);
            f32 x = 0.0f;
            f32 y = 0.0f;
            f32 z = 0.0f;
            for (s32 k = 0; k < n; k++) {
                x += piece->m_Points[k].get_x();
                y += piece->m_Points[k].get_y();
                z += piece->m_Points[k].get_z();
            }
            piece->m_Rot = 0.0f;
            piece->m_Center = math::Vec4(x / n, y / n, z / n, 0.0f);
            piece->m_End = math::Vec4(((x / n - 104.0f) * 600.0f) / 200.0f + 0.0f, -1000.0f, 200.0f, 0.0f);
            s32 spin = math::Randi(0, 0x7fff);
            piece->m_Frame = 0.0f;
            f32 length = static_cast<f32>(frames + 30);
            piece->m_RotSpeed = (spin * 70.0f) / 32767.0f - 35.0f;
            piece->m_RiseSpeed = (length * 1.25f * length + ((piece->m_End.get_y() - piece->m_Start.get_y()) +
                                                            (piece->m_End.get_y() - piece->m_Start.get_y()))) /
                                 (length + length);
            piece->m_PrevFrame = 0.0f - pouch::g_PouchData->fieldTimeStep;
            piece->m_State = SAC_ZUBASTAR_PIECE_FLY;
            break;
        }
        case SAC_ZUBASTAR_PIECE_FLY: {
            piece->m_Pos.set_x(IntplValue(piece->m_Start.get_x(), piece->m_End.get_x(), 0, static_cast<s32>(piece->m_Frame),
                                          piece->m_Duration, false));
            f32 z = IntplValue(piece->m_Start.get_z(), piece->m_End.get_z(), 0, static_cast<s32>(piece->m_Frame),
                               piece->m_Duration, false);
            f32 y = piece->m_Pos.get_y();
            f32 frame = piece->m_Frame;
            piece->m_Pos.set_z(z);
            piece->m_Pos.set_w(0.0f);
            // The rise falls by 1.25 a frame, in steps of at most a frame.
            f32 left = frame - piece->m_PrevFrame;
            if (left > 0.0f) {
                f32 rise = piece->m_RiseSpeed;
                f32 rot = piece->m_Rot;
                do {
                    f32 step = fminf(left, 1.0f);
                    left -= step;
                    y += rise * step;
                    rot += piece->m_RotSpeed * step;
                    rise += step * -1.25f;
                } while (left > 0.0f);
                piece->m_RiseSpeed = rise;
                piece->m_Rot = rot;
                piece->m_Pos.set_y(y);
            }
            piece->m_PrevFrame = frame;
            frame = pouch::g_PouchData->fieldTimeStep + frame;
            piece->m_Frame = frame;
            if (static_cast<s32>(frame) > piece->m_Duration) {
                piece->m_State = SAC_ZUBASTAR_PIECE_END;
            }
            break;
        }
        }
    }
    return 0;
}

// 0x71004dad00
void ZubaStarInit() {
    ACWork* ac = g_BattleWork->m_AC;
    ac->m_ZubaStarStep = 0;
    memset(&ac->m_ZubaStarCursor, 0, offsetof(ACWork, m_ZubaStarPieces) - offsetof(ACWork, m_ZubaStarCursor));
    ac->m_ZubaStarStarPos = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_ZubaStarStarStart = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_ZubaStarStarEnd = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_ZubaStarStarScale = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_ZubaStarStarRot = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_ZubaStarACCount = 0;
    ac->m_ZubaStarPieceCount = 0;
    ac->m_ZubaStarFrame = 0.0f;
    ac->m_ZubaStarMainStep = 0;
    memset(ac->m_ZubaStarPieces, 0, offsetof(ACWork, m_ZubaStarStarPos) - offsetof(ACWork, m_ZubaStarPieces) - 8);
    ac->m_ZubaStarStar.reset();
    ac->m_ZubaStarStarSe = snd::VoiceHandle();
    ac->m_ZubaStarLine = nullptr;
    ac->m_ZubaStarQuad = nullptr;

    // The cut's line and the pieces, drawn in the 2D scene.
    gfx::models::PrimObj::CreateArg arg;
    arg.m_Name = "zubastar_lineobj";
    arg.m_VertexCount = 0x20;
    arg.m_LineWidth = 8.0f;
    arg.m_IsRainbow = false;
    arg.m_UsesTexture = false;
    arg.m_UseSrgb = false;
    arg.m_HasMask = false;
    arg.m_PrimitiveTopology = 1;
    gfx::SceneObj* scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
    gfx::models::PrimObj* line = new gfx::models::PrimObj(*scene->m_Manager, scene, arg);
    scene->addModel(line);
    ac->m_ZubaStarLine = line;
    arg.m_Name = "zubastar_quadobj";
    arg.m_VertexCount = 0x18;
    arg.m_UsesTexture = true;
    arg.m_UseSrgb = true;
    arg.m_PrimitiveTopology = 3;
    scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
    gfx::models::PrimObj* quad = new gfx::models::PrimObj(*scene->m_Manager, scene, arg);
    scene->addModel(quad);
    ac->m_ZubaStarQuad = quad;
}

// 0x71004daf10
void ZubaStarEnd() {
    ACWork* ac = g_BattleWork->m_AC;
    DeleteModel(ac->m_ZubaStarStar);
    for (s32 i = 0; i < SAC_ZUBASTAR_PIECE_MAX; i++) {
        SacZubaStarPiece* piece = ac->m_ZubaStarPieces[i];
        if (piece != nullptr) {
            if (piece->m_Points != nullptr) {
                g_BattleAllocator.Free(piece->m_Points);
                ac->m_ZubaStarPieces[i]->m_Points = nullptr;
                piece = ac->m_ZubaStarPieces[i];
            }
            if (piece != nullptr) {
                g_BattleAllocator.Free(piece);
            }
            ac->m_ZubaStarPieces[i] = nullptr;
        }
    }
    ac->m_ZubaStarLine->destroy();
    ac->m_ZubaStarQuad->destroy();
}

}  // namespace sac

}  // namespace btl
}  // namespace wld
