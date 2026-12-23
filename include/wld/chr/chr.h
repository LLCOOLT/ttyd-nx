#pragma once

// A character: anything that stands and moves in the world (players, partners, NPCs, map
// objects, items; RTTI wld::chr::Chr). Its bases are wld::Object at 0, the node of its manager's
// list at 0x10 and its parameters (wld::chr::Param) at 0x20. The constructor is at 0x710040f238.
// Only the members the script natives use are mapped; offsets in comments are from the character.

#include <array>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <typeinfo>
#include <vector>

#include "as/context.h"
#include "eft/handle.h"
#include "global/c_collision_scene.h"
#include "math/matrix.h"
#include "math/quat.h"
#include "math/vector.h"
#include "nn/util/util_IntrusiveList.h"
#include "snd/handle_ptr.h"
#include "sys/system.h"
#include "types.h"
#include "wld/chr/chr_handle.h"
#include "wld/chr/model.h"
#include "wld/chr/pera_calculator.h"
#include "wld/chr/pr_base.h"
#include "wld/chr/script_func.h"
#include "wld/chr/style_mode.h"
#include "wld/chr/talk_anim.h"
#include "wld/chr/wind.h"

namespace wld {
namespace chr {
class SyncBones;
}  // namespace chr
}  // namespace wld
#include "wld/handle.h"
#include "wld/res/manager.h"
#include "wld/res/res.h"

// The map's octree (global/c_tree_wii_u.h); HitObj walks it.
class CTreeWiiU;

namespace as {
class Variable;
}

namespace gfx {
class SceneObj;
class SrtOrderVec3;
namespace models {
class DefaultObj;
}  // namespace models
}  // namespace gfx

namespace fs {
class ResFile;
}  // namespace fs

namespace collision {
namespace hit {
class HitInfoList;
}  // namespace hit
}  // namespace collision

namespace wld {
namespace res {
class ResLight;
class ResModel;
class ResTexture;
}  // namespace res
}  // namespace wld

namespace collision {
namespace mesh {
class MeshData;
}  // namespace mesh
namespace object {
class ObjRoot;
}  // namespace object
namespace shape {
struct Sphere;
struct AACylinder;
}  // namespace shape
}  // namespace collision

namespace wld {
namespace chr {

// The character as a camera target (include/wld/cam/target.h).
class Target;
class Chr;

// Which way a character faces (the object at 0x8a0, 0x88 bytes; the class name is not known).
class Direction {
public:
    bool isLeft() const;  // 0x710050cfe4
    // The same for the side being turned to (0x710050d4c4; Chr::getFaceAngle).
    bool isTargetLeft() const;
    // The target angle lies past a half turn: below 0, or between 360 and 720.
    bool isTargetTurned() const {
        f32 angle = m_TargetAngle;
        bool turned = angle < 0.0f;
        if (angle > 360.0f) {
            turned = angle < 720.0f;
        }
        return turned;
    }
    // The paper turn has ended: within 10 degrees of its target (0x710050cefc; chr::WaitPeraEnd).
    bool isPeraEnd() const;
    // The same, inline in the calc functions (declared inline, which raises the inlining
    // threshold enough for them to take it, as main's do).
    inline bool isTurnEnd() const {
        if (m_Pera != nullptr) {
            return m_Pera->m_End;
        }
        if (m_PeraType == 0) {
            return true;
        }
        f32 target = m_TargetAngle;
        f32 angle = m_Angle;
        f32 diff;
        if (static_cast<u32>(m_PeraType - 1) <= 1) {
            diff = target - angle;
        } else {
            target = WrapDeg(target);
            angle = WrapDeg(angle);
            if (std::fabs(angle - target) >= 180.0f) {
                if (angle < target) {
                    angle += 360.0f;
                } else {
                    angle -= 360.0f;
                }
            }
            diff = angle - target;
        }
        return std::fabs(diff) < 10.0f;
    }
    // How the paper character turns (chr::SetPeraType; btl::unit::SetPeraTypeNothing passes
    // PERA_TYPE_NOTHING; 0x710050bab0).
    void setPeraType(s32 type);
    f32 calcFlipTarget(f32 angle, const f32* sideAngles) const;
    // The front face shows: the calculator's side is 0, 1 or 4; a fixed front has the view in
    // front; otherwise the flip direction is positive.
    bool isFrontFace() const {
        if (PeraCalculator* pera = m_Pera.get()) {
            return pera->getSide() == 1 || pera->getSide() == 0 || pera->getSide() == 4;
        }
        if (m_PeraType == 4) {
            return (m_Flags & 0x100) != 0;
        }
        return m_FlipDir > 0.0f;
    }
    // Records the face the model turned to (DIRECTION_FACE_MASK).
    void setFaceSide(u32 face) { m_Flags = (m_Flags & ~0xcu) | face; }
    // The flip or the face changed this frame (DIRECTION_FLIP_MASK, DIRECTION_FACE_MASK).
    // FAKE: reads the low byte of m_Flags. main loads one byte here and loads the flags again
    // for the DIRECTION_FRONT test that follows; a test of the whole word is shared with it.
    bool isFlipChanged() const { return (*reinterpret_cast<const u8*>(&m_Flags) & 0xf) != 0; }
    void updateBackFlip();
    void stepTurn();
    // Ends the turn at the target angle.
    void finishTurn() {
        if (m_Pera != nullptr) {
            m_Pera->finish();
        }
        m_Angle = m_TargetAngle;
    }
    // Records the side the flip turned to (DIRECTION_FLIP_MASK).
    void setFlipSide(u32 side) { m_Flags = (m_Flags & ~0x3u) | side; }
    // Moves the angle by `angle` on a frame that steps.
    void turn(f32 angle) { m_Angle += m_FrameStep * angle; }
    // The side a model at `angle` from the camera shows (0x710050d130).
    u32 calcSide(f32 angle) const;
    // Sets the flip from the angle's and the target angle's sides (0x710050d310).
    void updateFlip();
    // One frame of the turn (0x710050caa0): runs the calculator or m_Calc for the frames that
    // passed. `chr` is the character turned.
    void update(Chr* chr, const math::Vec3& pos, f32 camDir, f32 dir, f32 viewAngle, const math::Vec3& view,
                bool fixPeraDir, bool paused);

    // One frame of the turn for the pera types without a PeraCalculator (Direction::m_Calc;
    // called with the camera's and the character's directions, the character's position and
    // the camera's view; 0x710050caa0 makes the call).
    using CalcFunc = void (Direction::*)(f32 camDir, f32 dir, f32 viewAngle, const math::Vec3& pos,
                                         const math::Vec3& view, bool fixPeraDir);
    void calcNothing(f32 camDir, f32 dir, f32 viewAngle, const math::Vec3& pos,
                     const math::Vec3& view, bool fixPeraDir);  // 0x710050be20: keeps dir
    void calcNormal(f32 camDir, f32 dir, f32 viewAngle, const math::Vec3& pos,
                    const math::Vec3& view, bool fixPeraDir);  // 0x710050b440
    void calcHaveBackModel(f32 camDir, f32 dir, f32 viewAngle, const math::Vec3& pos,
                           const math::Vec3& view, bool fixPeraDir);  // 0x710050be28
    void calcNoFlip(f32 camDir, f32 dir, f32 viewAngle, const math::Vec3& pos,
                    const math::Vec3& view, bool fixPeraDir);  // 0x710050c754
    void calcFixFront(f32 camDir, f32 dir, f32 viewAngle, const math::Vec3& pos,
                      const math::Vec3& view, bool fixPeraDir);  // 0x710050c7b0
    void calc3D(f32 camDir, f32 dir, f32 viewAngle, const math::Vec3& pos,
                const math::Vec3& view, bool fixPeraDir);  // 0x710050c868
    void setFixFront(f32 angle);

    s32 m_PeraType;   // 0x0 (PeraType_*; chr::GetPeraType)
    s32 m_PrevPeraType;  // 0x4: the type chr::FixFrontDir replaced (UnfixFrontDir restores it)
    // The side shown (0-5, as PeraCalculator's): from calcSide, or the calculator's.
    u32 m_Side;       // 0x8
    u32 m_Flags;      // 0xc (DIRECTION_*)
    f32 m_TargetAngle;  // 0x10: the angle the model turns to (chr::FinishPera copies it to m_Angle)
    f32 m_TargetOffset;  // 0x14: added to the target angle of a model with a back face
    u8 pad_18[0x30 - 0x18];
    f32 m_Angle;        // 0x30: the model's angle now
    // How far the target angle leans toward the camera (used with DIRECTION_CORRECT_ANGLE).
    f32 m_CorrectAngle;  // 0x34
    f32 m_BaseAngle;     // 0x38: passed to the calculator as its base angle

    // The flip now, from -1 to 1; its product with m_FlipDir gives the side shown (isLeft).
    f32 m_FlipScale;    // 0x3c
    // The side the paper model is flipped to: 1 left, -1 right (chr::FlipLeft, FlipRight).
    f32 m_FlipDir;    // 0x40
    f32 m_Dir;        // 0x44: the character's direction (calcNothing)
    bool m_CheckFront;  // 0x48: calcFixFront records which way the view lies (DIRECTION_FRONT)
    bool m_FrontOnly;   // 0x49: the model has only a front (party::Party::onAnimeEvent)
    bool m_StopTurn;    // 0x4a: the angle is not moved toward its target
    u8 pad_4b[0x4c - 0x4b];
    f32 m_FixFrontAngle;  // 0x4c: the view angle calcFixFront turns by
    f32 m_ViewSide;       // 0x50: 1 when the view lies in front of the model's direction, else -1
    f32 m_CorrectAngleMax;  // 0x54 (chr::SetCorrectAngleMax)
    CalcFunc m_Calc;  // 0x58: null for the types with a PeraCalculator
    // Set once the first frame of a turn ran; setPeraType clears it.
    bool m_Started;   // 0x68
    u8 pad_69[0x6c - 0x69];
    f32 m_FrameCount;  // 0x6c: frames waiting to be calculated (a step is two frames)
    f32 m_FrameStep;   // 0x70: 1 on a frame that moves the angle, else 0
    // m_FlipDir and m_FlipScale as setPeraType left them.
    f32 m_BaseFlipDir;    // 0x74
    f32 m_BaseFlipScale;  // 0x78
    bool m_SideChanged;   // 0x7c: the calculator's side changed this frame
    u8 pad_7d[0x80 - 0x7d];
    // How the paper model turns; made by setPeraType (null for PERA_TYPE_NOTHING).
    std::unique_ptr<PeraCalculator> m_Pera;  // 0x80
};
static_assert(sizeof(Direction) == 0x88, "Direction layout");
static_assert(offsetof(Direction, m_BaseAngle) == 0x38, "Direction layout");
static_assert(offsetof(Direction, m_CorrectAngleMax) == 0x54, "Direction layout");
static_assert(offsetof(Direction, m_Pera) == 0x80, "Direction layout");

// Bits of Direction::m_Flags.
// Cleared and set again by setPeraType (bits 5-8; the types that turn by flipping set them all).
const u32 DIRECTION_PERA_MASK = 0x1e0;
const u32 DIRECTION_PERA_DEFAULT = 0x180;
// Without a pera calculator, the model is flipping (chr::IsDoingPeraFlip).
const u32 DIRECTION_PERA_FLIP = 0x20;
const u32 DIRECTION_FIX_PERA_DIR = 0x400000;  // chr::IsFixPeraDir
// Bits 0-4 are cleared at the start of every update.
const u32 DIRECTION_FRAME_MASK = 0x1f;
const u32 DIRECTION_CHECK_VIEW_SIDE = 0x20;  // update records m_ViewSide
const u32 DIRECTION_KEEP_SIDE = 0x10000;     // passed to the calc functions with fixPeraDir
// The calculator jumps to its target side at the next update (cleared by it).
const u32 DIRECTION_RESET_PERA = 0x1000000;
// Bits 0-1: the side the flip last turned to (updateFlip: 1 or 2).
const u32 DIRECTION_FLIP_MASK = 0x3;
// Bits 2-3: the face a model with a back face last turned to (calcHaveBackModel).
const u32 DIRECTION_FACE_MASK = 0xc;
const u32 DIRECTION_FACE_FRONT = 0x4;
const u32 DIRECTION_FACE_BACK = 0x8;
// A model with a back face only shows its front sides (0 and 1), or only its back sides.
const u32 DIRECTION_FRONT_SIDES = 0x20000;
const u32 DIRECTION_BACK_SIDES = 0x40000;
const u32 DIRECTION_FRONT = 0x100;          // calcFixFront: the view lies in front
const u32 DIRECTION_NO_TURN = 0x80000;      // the angle is not moved toward its target
const u32 DIRECTION_FREE_TARGET = 0x100000; // the target angle follows the camera, not the side
const u32 DIRECTION_CORRECT_ANGLE = 0x800000;  // the target angle leans by m_CorrectAngle
// Without a pera calculator, the side shown follows m_Angle rather than the flip (isLeft).
const u32 DIRECTION_SIDE_FROM_ANGLE = 0x200000;
// Cleared whenever a direction is set (chr::SetDir, Look).
const u32 DIRECTION_DIR_OVERRIDE = 0x2000000;

// Direction::setPeraType: no paper turning.
const s32 PERA_TYPE_NOTHING = 0;

struct HitObj;
struct GroundInfo;

// What a character is and how it moves (RTTI wld::chr::Param; battle effects have one too). The
// offsets are the character's (Param starts at 0x20). Where it ends is not known: it reaches at
// least m_HitChrs (Param::addHitChr), so the members up to 0x290 are placed here; the battle
// effect's own members start at 0x6a8, so it may run that far.
class Param {
public:
    Param();   // 0x710040fb44
    ~Param();  // 0x7100410c94
    // Adds `chr` to the characters hit this frame, once (0x7100418edc; m_HitChrs).
    void addHitChr(class Chr* chr);

    // The unit vector of m_Dir (0x71005109f0; chr::GetDirVec).
    math::Vec3 getDirVec() const;

    math::Vec3 m_FirstPos;  // 0x20: where the character was placed
    math::Vec3 m_Position;  // 0x30
    math::Vec3 m_DispOffsetPos;  // 0x40: where the model is drawn, from the position
    math::Vec3 m_SubOffsetPos;   // 0x50: cleared in party::state::Command::postCollision
    math::Vec3 m_SetPos;       // 0x60: the position as last set from outside
    math::Vec3 m_SetPosPrev;   // 0x70
    math::Vec3 m_SetPosPrev2;  // 0x80
    math::Vec3 m_MoveVec;  // 0x90: the last frame's movement
    math::Vec3 m_HitOffsetPos;  // 0xa0
    // The model's own scale under m_Scale (sac::CreateStarModel sets 0.75).
    math::Vec3 m_ModelScale;  // 0xb0
    math::Vec3 m_Scale;  // 0xc0
    // The tilt of an NPC falling over (npc::state::Fall; provisional name).
    f32 m_FallAngle;  // 0xd0
    u8 pad_d4[0xe0 - 0xd4];
    math::Vec3 m_Rot;        // 0xe0
    math::Vec3 m_2ndRot;     // 0xf0
    math::Vec3 m_RotCenter;  // 0x100
    math::Quat m_FootNormalQuat;  // 0x110
    f32 m_AccessRangePlus;  // 0x120
    f32 m_HitHeight;  // 0x124
    f32 m_HitWidth;   // 0x128
    f32 m_HitDepth;   // 0x12c
    f32 m_Weight;      // 0x130: divides the bound's speeds (Bound::update)
    // 0x134: the direction the model shows (player::CheckLeftForEndRollMode compares it with
    // the camera's; provisional name).
    f32 m_ModelDir;
    f32 m_Dir;         // 0x138
    f32 m_FirstDir;    // 0x13c
    f32 m_MoveSpeed;   // 0x140
    f32 m_RunSpeed;    // 0x144
    f32 m_AccelSpeed;  // 0x148
    u8 pad_14c[0x150 - 0x14c];
    math::Vec3 m_Velocity;  // 0x150
    s32 m_RotOrder;  // 0x160 (chr::ROTATE_*)
    f32 m_RenderHeight;  // 0x164
    f32 m_RenderWidth;   // 0x168
    f32 m_RenderDepth;   // 0x16c
    bool m_ImageFlip;      // 0x170
    bool m_SetDirDisabled; // 0x171
    // The hammer hits with its own box (npc::SeparateHammerHit) rather than the hit box.
    bool m_SeparateHammerHit;  // 0x172
    u8 pad_173[0x180 - 0x173];
    math::Vec3 m_HammerHitSize;       // 0x180
    math::Vec3 m_HammerHitOffsetPos;  // 0x190
    // Where the player can access (talk to, open, ...) the character: a box around it.
    math::Vec3 m_AccessSize;       // 0x1a0
    math::Vec3 m_AccessOffsetPos;  // 0x1b0
    f32 m_AccessAngle;             // 0x1c0
    bool m_AccessExpanded;         // 0x1c4
    u8 pad_1c5[0x1d0 - 0x1c5];
    math::Vec3 m_AccessBaseSize;       // 0x1d0: the size as last set by the script
    math::Vec3 m_AccessBaseOffsetPos;  // 0x1e0
    math::Vec3 m_TalkableIconOffset;  // 0x1f0
    u32 m_PosChangeFrame;  // 0x200
    u32 m_PosChangeCount;  // 0x204
    u8 m_PosChangeHistory[3];  // 0x208
    u8 pad_20b;
    // The kind of the hit shape's controller (an index into the shape object manager's
    // controllers, -1 for none; chr::SetHitShape).
    s32 m_HitShapeKind;            // 0x20c
    s32 m_HitCorrect;              // 0x210 (chr::Correct*)
    u32 m_DrawFlags;               // 0x214: bit 7 is isDrawn
    u32 m_GroundFlags;             // 0x218: bit 7 counts as on the ground (Bound::update)
    u8 pad_21c[0x220 - 0x21c];
    u64 m_HitMapFlag;              // 0x220
    u32 m_HitMapSideMaterial;      // 0x228
    u8 pad_22c[0x230 - 0x22c];
    math::Vec3 m_HitMapSidePos;    // 0x230
    math::Vec3 m_HitMapSideNormal; // 0x240
    u8 pad_250[0x258 - 0x250];
    ChrHandle m_HitChr;  // 0x258: the character hit last (chr::GetHitChr, IsHitChrPlayer)
    // The characters hit this frame (addHitChr).
    std::vector<ChrHandle> m_HitChrs;  // 0x278

    // The map object the character stands on (set on Mario by Mobj::updateBefore).
    ChrHandle m_StandMobj;       // 0x290
    // The NPC Mario is talking to (set by the NPC's talking state).
    ChrHandle m_TalkNpc;         // 0x2b0
    u8 pad_2d0[0x2d8 - 0x2d0];
    u64 m_HitFootFlag;             // 0x2d8
    u32 m_HitFootMaterials[2];     // 0x2e0 (chr::GetFootCollisionMaterial)
    std::string m_ModelName;       // 0x2e8
    // The height the walks have carried the character up (the script walks that keep their
    // height add each upward step; what reads it is not traced).
    f32 m_RiseHeight;  // 0x300
    // The model leans to the floor's normal under its feet (chr::SetUseFootNormal; turning it off
    // clears m_2ndRot).
    bool m_UseFootNormal;          // 0x304
    u8 pad_305[0x310 - 0x305];
    math::Vec3 m_FootNormal;       // 0x310
    bool m_CheckMapWaterSurface;   // 0x320 (setCheckMapWaterSurface)
    bool m_SurfaceFound;           // 0x321 (chr::IsInWaterSurface)
    bool m_OnSurface;              // 0x322: also places effects at m_SurfaceHeight
    u8 pad_323;
    f32 m_SurfaceHeight;           // 0x324
    s32 m_SurfaceMaterial;         // 0x328 (SURFACE_*)
    u8 pad_32c[0x330 - 0x32c];
    math::Vec3 m_SurfaceMove;      // 0x330
    bool m_CheckMapAdhere;         // 0x340 (setCheckMapAdhere)
    u8 pad_341[0x344 - 0x341];
    s32 m_HitObjMode;              // 0x344: 1 once the partner's setup made its collision objects
    HitObj* m_HitObj;          // 0x348
    GroundInfo* m_GroundInfo;  // 0x350
    u8 pad_358[0x35c - 0x358];
    bool m_FixAnime;           // 0x35c (chr::FixAnime, IsFixAnime)
    u8 pad_35d[0x360 - 0x35d];
    f32 m_Unk360;              // 0x360
    // Sound and effect switches and labels (EnableSE, SetLandingSE, EnableEffect, ...).
    bool m_SE;                    // 0x364
    bool m_FootstepSE;            // 0x365
    bool m_FootstepSESub;         // 0x366: set and cleared with m_FootstepSE
    u8 pad_367;
    f32 m_FootstepSEVolume;       // 0x368
    f32 m_FootstepSELpf;          // 0x36c
    char m_LandingSELabel[0x40];  // 0x370
    bool m_LandingSE;             // 0x3b0
    char m_JumpSELabel[0x40];     // 0x3b1: played as a partner's jump starts (with m_JumpSE)
    bool m_JumpSE;                // 0x3f1
    char m_HammerSELabel[0x40];   // 0x3f2
    bool m_HammerSE;              // 0x432 (player::EnableHammerSE)
    // The hammer's hit effects (Player::playHammerHitEffect; the second for its other hit).
    char m_HammerHitEffectLabel[0x40];   // 0x433
    char m_HammerHitEffectLabel2[0x40];  // 0x473
    bool m_HammerEffect;          // 0x4b3 (player::EnableHammerEffect)
    f32 m_HammerEffectScale;      // 0x4b4
    bool m_Unk4b8;                // 0x4b8
    char m_HammerEffectLabel[0x40];  // 0x4b9 (party::ChangeEffectSESet)
    u8 pad_4f9[0x4fc - 0x4f9];
    f32 m_Unk4fc;                 // 0x4fc
    f32 m_Unk500;                 // 0x500
    u8 pad_504[0x510 - 0x504];
    math::Vec3 m_Unk510;          // 0x510 (Param + 0x4f0)
    char m_LandingEffectLabel[0x40];  // 0x520
    f32 m_Unk560;                 // 0x560
    bool m_FootstepEffect;        // 0x564
    bool m_Unk565;                // 0x565
    bool m_LandingEffect;         // 0x566
    bool m_JumpEffect;            // 0x567
    bool m_MainLoopEffect;        // 0x568
    bool m_InSE;                  // 0x569
    bool m_OutSE;                 // 0x56a
    bool m_LoopSE;                // 0x56b
    u8 pad_56c[0x570 - 0x56c];
    std::string m_InSELabel;      // 0x570
    std::string m_OutSELabel;     // 0x588
    std::string m_LoopSELabel;    // 0x5a0
    bool m_InEffect;              // 0x5b8
    bool m_OutEffect;             // 0x5b9
    bool m_LoopEffect;            // 0x5ba
    bool m_LoopEffectSub;         // 0x5bb: set and cleared with m_LoopEffect
    u8 pad_5bc[0x5c0 - 0x5bc];
    std::string m_InEffectLabel;        // 0x5c0
    std::string m_OutEffectLabel;       // 0x5d8
    std::string m_LoopEffectLabel;      // 0x5f0
    std::string m_LoopStopEffectLabel;  // 0x608
    s32 m_GroundHitIndex;   // 0x620
    s32 m_PaperEffectMode;  // 0x624
    f32 m_CameraFadeNear;  // 0x628
    u8 pad_62c[0x630 - 0x62c];
    s32 m_SystemFlag;  // 0x630 (chr::SetSystemFlag)
    f32 m_DistanceHideLength;  // 0x634
    f32 m_LOD1Dist;  // 0x638 (chr::SetLOD1)
    f32 m_LOD2Dist;  // 0x63c (chr::SetLOD2)
    s32 m_HouseDoorRefCnt;  // 0x640
    u8 pad_644[0x648 - 0x644];
    std::string m_HouseId;          // 0x648
    std::string m_HelpLabel;        // 0x660
    bool m_DisableUseDistErase;     // 0x678
    u8 pad_679[0x680 - 0x679];
    std::string m_DistEraseParent;  // 0x680
    bool m_CorrectOverlapPlayer;    // 0x698
    bool m_CorrectOverlapParty;     // 0x699
    u8 pad_69a[0x69c - 0x69a];
    s32 m_Unk69c;                   // 0x69c
    s32 m_SlitFrame;  // 0x6a0: cleared when the player's stop state starts
    u8 pad_6a4[0x6a8 - 0x6a4];
};
static_assert(offsetof(Param, m_RotOrder) + 0x20 == 0x160, "Param layout");
static_assert(offsetof(Param, m_HitShapeKind) + 0x20 == 0x20c, "Param layout");
static_assert(offsetof(Param, m_FixAnime) + 0x20 == 0x35c, "Param layout");
static_assert(offsetof(Param, m_OutSELabel) + 0x20 == 0x588, "Param layout");
static_assert(offsetof(Param, m_SlitFrame) + 0x20 == 0x6a0, "Param layout");

// What the collision object's ground and ceiling tests return (include/wld/chr/hit_obj_walk.h).
struct GroundHit;
struct HeadBumpHit;
struct FaceHit;

// A face the collision object's walk met (0x40 bytes; name invented).
// FAKE: the two vectors are copied in a loop: HitObj's copy constructor unrolls the copy of all 16
// walls only when the second vector's address is taken from the first's.
struct MapContact {
    MapContact() {
        for (s32 i = 0; i < 2; i++) {
            new (&vectors[i]) math::Vec3();
        }
        info.m_Mesh = -2;
    }
    MapContact(const MapContact& other) : info(other.info) {
        for (s32 i = 0; i < 2; i++) {
            new (&normal + i) math::Vec3((&other.normal)[i]);
        }
    }

    CFaceHitQuery::FaceInfo info;  // 0x00
    union {
        struct {
            math::Vec3 normal;  // 0x20
            math::Vec3 pos;     // 0x30: where it was met
        };
        math::Vec3 vectors[2];  // the two above
    };
};
static_assert(sizeof(MapContact) == 0x40, "MapContact layout");

// The buffer of a ContactList and its size (name invented).
template <typename T>
struct ContactBuffer {
    ContactBuffer() = default;
    ContactBuffer(T* data_, s32 capacity_) : data(data_), capacity(capacity_) {}

    T* data;       // 0x00
    s32 capacity;  // 0x08
};

// Up to `capacity` records in a buffer of the object (0x18 bytes; name invented).
template <typename T>
struct ContactList : ContactBuffer<T> {
    using ContactBuffer<T>::data;
    using ContactBuffer<T>::capacity;

    ContactList() : ContactBuffer<T>(nullptr, 0), count(0) {}
    // The buffer is cleared first, then assigned: main stores the zeros too.
    ContactList(const ContactList& other) : ContactBuffer<T>(nullptr, 0) {
        ContactBuffer<T>::operator=(other);
        count = other.count;
    }

    // Adds `record` unless the buffer is full.
    void add(const T& record) {
        if (count != static_cast<u64>(static_cast<s64>(capacity))) {
            data[count++] = record;
        }
    }

    // The first record, or null when the list is empty.
    T* begin() { return count == 0 ? nullptr : data; }

    u64 count;  // 0x10
};

// A pointer into one of HitObj's buffers and its size (16 bytes; name invented).
// FAKE: the copy constructor is written out: HitObj's copy constructor copies the two members and
// not the 4 bytes after them.
template <typename T>
struct HitObjSpan {
    HitObjSpan() : data(nullptr), size(0) {}
    HitObjSpan(const HitObjSpan& other) : data(other.data), size(other.size) {}

    T* data;   // 0x00
    u32 size;  // 0x08
};

// A record of HitObj's list that the walk only empties, copied one by one (name invented).
struct ExtraContact {
    ExtraContact() = default;
    ExtraContact(const ExtraContact& other) : value(other.value) {}
    ExtraContact& operator=(u64 v) {
        value = v;
        return *this;
    }

    u64 value;
};

// FAKE: an empty member with its own copy constructor: it keeps HitObj's copy constructor from
// copying the members before and after it as one run of bytes.
struct HitObjCopyFence {
    HitObjCopyFence() = default;
    HitObjCopyFence(const HitObjCopyFence&) {}
};

// The collision object that follows a character (the object at 0x348; the class is not mapped).
struct HitObj {
    // 0x71008fc8bc: the player's (0x17f70 bytes; Player::setupStyle).
    HitObj();

    // Where a probe starts, from the object's shape centre (the ground contact keeps the
    // centre itself here), and the way it looks: down for the ground probes, up for the
    // head probes. Its own class: main clears it apart from the rest of the contact (name
    // invented).
    struct ContactRay {
        math::Vec3 offset;  // 0x00
        math::Vec3 dir;     // 0x10
    };

    // A point where the object touched the map (0x70 bytes; the class is not mapped).
    struct Contact : ContactRay {
        // Forgets the contact: no hit, the normal straight up.
        void reset() {
            hit = false;
            pad_21 = false;
            normal = math::Vec3(0.0f, 1.0f, 0.0f);
            group = -2;
        }

        bool hit;     // 0x20: the probe stands on (or touches) a face
        bool pad_21;  // cleared with `hit`, except by HitObj's constructor
        math::Vec3 normal;  // 0x30
        math::Vec3 pos;  // 0x40: where the probe met the face
        // The face's CFaceHitQuery::FaceInfo: its attribute (the collision kinds), its word and,
        // in `group`, the model mesh it belongs to (-1 for the scene's mesh, -2 for none).
        union {
            CFaceHitQuery::FaceInfo info;  // 0x50
            struct {
                u64 attribute;  // 0x50
                u64 faceWord;   // 0x58
                s16 group;      // 0x60
            };
        };
    };

    // Places the probe contacts around the position from the shape (0x71008fd670).
    void updateProbes();
    // Puts the object at `pos` at once: no move, no pushes, every contact forgotten
    // (0x71008fd8e8; the falls back to the origin, the characters' entries; name invented).
    void setPos(const math::Vec3& pos);
    // The start of a frame's move toward `next` through `scene`, `step` frames long; with bit 0
    // of `flags` the object only takes the position (0x71008fd04c; CheckCTree::_checkMap; name
    // invented).
    void begin(const math::Vec3& next, const CCollisionSceneWiiU* scene, u32 flags, f32 step);
    // The frame's move through the map: the faces near the path, then the floor, wall and
    // ceiling passes (0x71008fb700; CheckCTree::_checkMap; name invented).
    void walk(const CTreeWiiU* tree, const CCollisionSceneWiiU* scene, u64 exclude);
    // The faces near the object from the scene's and the model's meshes (0x7100901870; name
    // invented).
    bool collectNearFaces(const CTreeWiiU* tree, const CCollisionSceneWiiU* scene, u64 exclude, u64 mask);
    // Whether a moving model mesh of `scene` passed through the object since the last frame; if
    // so the object is put where the mesh's face crossed it (0x71008fda20; name invented).
    // FIXME: main passes a pointer to the walk's stack first that the function does not read.
    static bool checkMeshPassThrough(const void* unused, HitObj* obj, const CCollisionSceneWiiU* scene,
                                     u64 exclude);
    // Looks for the ground under the probes after a vertical move of `dy`: a ray from each
    // ground probe, from where it was before the move down to the step height below the feet
    // (to the feet while airborne), against the floors of the face list that are not of
    // `exclude`; the highest floor met goes to `out` and the ground contact (0x7100903750;
    // name invented).
    bool resolveGround(f32 dy, const CTreeWiiU* tree, const CCollisionSceneWiiU* scene, const math::Vec3& moveDir,
                       const u64& exclude, GroundHit* out);
    // Whether a ceiling of the face list lies between the feet and the top of the head
    // (0x7100902fe0; name invented).
    bool checkHead(const CCollisionScene* scene, u64 exclude, FaceHit* out);
    // Whether one of the head probes, rising by `move`, meets a ceiling of the face list, not
    // below `floorY` (0x7100902ce0; name invented).
    bool checkHeadBump(f32 floorY, const CTreeWiiU* tree, const CCollisionSceneWiiU* scene, const math::Vec3& move,
                       const u64& exclude, HeadBumpHit* out);
    // Lifts the frame's centre by half the step height and grows the half height by 0.49 of it, the shape
    // checkHead and checkHeadBump test; `size` keeps the size (main has it inlined; name invented).
    void growForHead();
    // Keeps the object's position relative to the model mesh it stands on (0x7100903e20; name
    // invented).
    void updateRidePos(const CCollisionSceneWiiU* scene);

    // Forgets the push and the last frames' ones (main has it inlined; name invented).
    void clearPushes() {
        push = math::Vec3(0.0f, 0.0f, 0.0f);
        for (s32 i = 0; i < 4; i++) {
            pushHistory[i] = math::Vec3(0.0f, 0.0f, 0.0f);
        }
    }

    math::Vec3 pos;
    math::Vec3 nextPos;  // 0x10
    bool isResolved;
    u8 pad_21[0x24 - 0x21];
    // The model mesh the object stands on and its position there (updateRidePos; names
    // invented).
    s32 rideMesh;  // 0x24
    math::Vec3 ridePos;    // 0x30: in the mesh's space, through its normal matrix
    math::Vec3 rideWorld;  // 0x40: ridePos through the mesh's matrix
    math::Vec3 rideLocal;  // 0x50: from the mesh's origin
    // What the mesh under the object pushes it by in a frame, and the last frames' pushes it is
    // averaged from (pushCount of them; names invented).
    math::Vec3 push;            // 0x60
    math::Vec3 pushHistory[4];  // 0x70
    s32 pushCount;  // 0xb0
    f32 jumpParam;  // 0xb4: the character's jump data + 0x38
    math::Vec3 prevPos;
    // The walk keeps the object inside the box of this half size about boundsCenter when the
    // end-of-frame wall test meets nothing (names invented).
    math::Vec3 boundsHalf;  // 0xd0
    // collectNearFaces' last search box (half size, the object's axes, centre) and the move's
    // box, set each walk.
    math::Mtx43 boundsMtx;    // 0xe0
    math::Vec3 moveBoxHalf;   // 0x120
    math::Mtx43 moveBoxMtx;   // 0x130
    f32 offsetY;    // 0x170: 1.2 for characters, the style's for the player
    f32 maxRadius;  // 0x174: the larger of the size's x and z
    f32 minRadius;  // 0x178: the smaller
    // The radius of the ring of ground rays tried when no probe stands on a face (0 for none;
    // GroundRing; name invented).
    f32 groundRingRadius;  // 0x17c
    // Cleared as the roll mode ends under DebugFlag::m_ResetSlopeAfterRoll; the constructor
    // clears the flag (names provisional; their use is not traced).
    f32 slopeTime;  // 0x180
    bool slopeSet;  // 0x184
    math::Vec3 size;      // 0x190
    // The size the walls pass falls back to when the object is stuck (ResolveWalls).
    math::Vec3 stuckSize;  // 0x1a0
    math::Vec3 baseSize;  // 0x1b0
    // The object's frame: identity when set up; its y axis is up for the probes, and its
    // translation the shape's centre (updateProbes).
    math::Mtx43 matrix;  // 0x1c0
    math::Vec3 shapeCenter;  // 0x200: the same centre
    // The storage of the face list (collectNearFaces).
    CFaceHitQuery::Face faceStorage[0x300];  // 0x210
    CFaceList faceBuffer;  // 0x12210: faceStorage, 0x300
    // The faces near the move, gathered by collectNearFaces (a normal x of
    // 2 ends the list; names invented).
    CFaceList faces;  // 0x12220
    u32 faceCount;  // 0x12230
    // What collectNearFaces' first gathering found and left out, and its last one left out.
    u32 firstFaceFound;    // 0x12234
    u32 faceLeftOut;       // 0x12238
    u32 firstFaceLeftOut;  // 0x1223c
    // What the last walk did: 8 when the object was put on the ground, 4 when its head hit a
    // ceiling while it rose (HIT_OBJ_MOVE_*; name invented).
    u32 moveResult;  // 0x12240
    bool pad_12244;
    math::Mtx43 pad_12250;
    math::Mtx43 pad_12290;
    bool pad_122d0;
    math::Vec3 startPos;  // 0x122e0
    // The ground is looked for only under the ground contact, along its ray (resolveGround).
    bool groundContactOnly;  // 0x122f0
    u8 pad_122f1[0x122f4 - 0x122f1];
    f32 probeRate;      // 0x122f4: 0.11 over the radius for the player
    f32 probeRateWide;  // 0x122f8: 0.77 over the radius for the player
    Contact probes[16];  // 0x12300: the buffer `contacts` points into
    Contact* contacts;  // 0x12a00: the probes (in the object's own buffer)
    [[no_unique_address]] HitObjCopyFence contactFence;
    s32 contactCount;   // 0x12a08
    // Five upward probes: the corners of the size times probeRateWide and the centre
    // (checkHeadBump).
    Contact headProbes[5];  // 0x12a10
    Contact groundContact;  // 0x12c40
    // The ceiling the head last bumped into while rising (walk), and the one above the head
    // once the object stood on the ground (checkHead).
    CFaceHitQuery::FaceInfo bumpInfo;  // 0x12cb0
    CFaceHitQuery::FaceInfo headInfo;  // 0x12cc8
    // The object is rising (a jump; the ground only catches it once it is below the floor) and
    // in the air (no ground under it); both are cleared when the player's stop state starts.
    bool m_Rising;    // 0x12ce0
    bool m_Airborne;  // 0x12ce1: set when the walk finds no ground
    // Three more flags the constructor clears; their use is not traced.
    bool pad_12ce2;
    bool pad_12ce3;
    bool pad_12ce4;
    bool headBlocked;  // 0x12ce5: a ceiling lies within the head's height (headInfo)
    // The step pass of the walls (ResolveStep) is skipped (name invented; set outside the walk).
    bool noStepPass;   // 0x12ce6
    // The object stands on a sloped face of the kinds that only count as ground when flat
    // (bit 23) and keeps it (walk).
    bool onSlopeWall;          // 0x12ce7
    u64 slopeWallAttribute;    // 0x12ce8
    // One bit a frame, newest lowest: the object stood on the ground (reset while rising).
    u32 groundHistory;         // 0x12cf0
    f32 stayTime;  // 0x12cf4: frames the player has stood still, up to 1000 (the stop state)
    u32 prevMoveResult;  // 0x12cf8: moveResult as the faces were last gathered
    u8 pad_12cfc[0x12d00 - 0x12cfc];
    // The faces of the list whose triangle meets the move's box, for the debug display
    // (collectNearFaces).
    CFaceHitQuery::FaceInfo nearInfos[0x300];  // 0x12d00
    HitObjSpan<CFaceHitQuery::FaceInfo> nearInfoList;  // 0x17500: nearInfos (null for none), the count
    // The faces the probes stand on, copied at the end of each walk for the debug display.
    CFaceHitQuery::FaceInfo probeInfos[16];  // 0x17510
    bool wallTouched;  // 0x17690: a wall pass met a face this frame
    math::Vec3 wallPush;  // 0x176a0: the last push out of the walls (PushOutOfWalls)
    // The faces the walk met this frame, in the object's own buffers: the ceilings above the
    // head, the walls it was pushed from and the floors under it (the player's states read
    // them), and a list of 8-byte records the walk only empties.
    MapContact ceilingBuffer[8];   // 0x176b0
    MapContact wallBuffer[16];     // 0x178b0
    MapContact floorBuffer[8];     // 0x17cb0
    ContactList<MapContact> ceilings;  // 0x17eb0
    ContactList<MapContact> walls;     // 0x17ec8
    ContactList<MapContact> floors;    // 0x17ee0
    ExtraContact extraBuffer[8];       // 0x17ef8
    ContactList<ExtraContact> extras;  // 0x17f38
    // Which sides of the map the character collides with (Chr::setCheckToHitMapUpper, ...).
    bool checkUpper;  // 0x17f50
    bool checkSide;   // 0x17f51
    bool checkLower;  // 0x17f52
    // The ground ring was tried this frame, and found the ground (GroundRing::check).
    bool ringChecked;  // 0x17f53
    bool ringFound;    // 0x17f54
    // The walls pass (ResolveWalls, PushOutOfWalls, ResolveStep; names invented):
    bool stuckInWalls;   // 0x17f55: the walls were cut down to the water kinds and none pushed
    bool wallKind15;     // 0x17f56: a wall met was of the kinds of bit 15
    bool wallWater;      // 0x17f57: a wall met was of the water kinds (0x1000000440)
    bool stuckKind15;    // 0x17f58: after the cut, a wall left is of the kinds of bit 15
    bool stuckWater;     // 0x17f59: after the cut, a wall left is of the water kinds
    bool stuck;          // 0x17f5a: the body started inside the walls
    // When stuck, the object takes stuckSize instead of leaving out more kinds.
    bool shrinkWhenStuck;  // 0x17f5b
    // Frames left while the kinds of bit 14 are left out too (walk; counted down by
    // CheckCTree::_checkMap).
    f32 extraExcludeTime;  // 0x17f5c
    // The player's paper modes (Player::onAnimeEvent sets them with the style).
    bool slitMode;  // 0x17f60
    bool rollMode;  // 0x17f61
    bool shipMode;  // 0x17f62
    bool hipAttack;  // 0x17f63: set while the player's hip attack runs
    bool koopa2D;   // 0x17f64: Bowser's 2D stages (Player::setKoopa2DMode)
    bool noStepWalls;  // 0x17f65: PushOutOfWalls makes no step pass (name invented)
    bool fallFromWalk;  // 0x17f66: follows Player::m_FallFromWalk
};
static_assert(sizeof(HitObj::Contact) == 0x70, "HitObj::Contact layout");
static_assert(offsetof(HitObj, groundRingRadius) == 0x17c, "HitObj layout");
static_assert(offsetof(HitObj, moveBoxMtx) == 0x130, "HitObj layout");
static_assert(offsetof(HitObj, faceBuffer) == 0x12210, "HitObj layout");
static_assert(offsetof(HitObj, faces) == 0x12220, "HitObj layout");
static_assert(offsetof(HitObj, firstFaceLeftOut) == 0x1223c, "HitObj layout");
static_assert(offsetof(HitObj, nearInfos) == 0x12d00, "HitObj layout");
static_assert(offsetof(HitObj, nearInfoList) == 0x17500, "HitObj layout");
static_assert(offsetof(HitObj, startPos) == 0x122e0, "HitObj layout");
static_assert(offsetof(HitObj, wallTouched) == 0x17690, "HitObj layout");
static_assert(offsetof(HitObj, probeInfos) == 0x17510, "HitObj layout");
static_assert(offsetof(HitObj, shapeCenter) == 0x200, "HitObj layout");
static_assert(offsetof(HitObj, moveResult) == 0x12240, "HitObj layout");
static_assert(offsetof(HitObj, groundContactOnly) == 0x122f0, "HitObj layout");
static_assert(offsetof(HitObj, headProbes) == 0x12a10, "HitObj layout");
static_assert(offsetof(HitObj, groundContact) == 0x12c40, "HitObj layout");
static_assert(offsetof(HitObj, headInfo) == 0x12cc8, "HitObj layout");
static_assert(offsetof(HitObj, m_Rising) == 0x12ce0, "HitObj layout");
static_assert(offsetof(HitObj, groundHistory) == 0x12cf0, "HitObj layout");
static_assert(offsetof(HitObj, stayTime) == 0x12cf4, "HitObj layout");
static_assert(offsetof(HitObj, checkUpper) == 0x17f50, "HitObj layout");
static_assert(offsetof(HitObj, boundsMtx) == 0xe0, "HitObj layout");
static_assert(offsetof(HitObj, probeInfos) == 0x17510, "HitObj layout");
static_assert(offsetof(HitObj, wallPush) == 0x176a0, "HitObj layout");
static_assert(offsetof(HitObj, ceilings) == 0x17eb0, "HitObj layout");
static_assert(offsetof(HitObj, floors) == 0x17ee0, "HitObj layout");
static_assert(offsetof(HitObj, extras) == 0x17f38, "HitObj layout");
static_assert(offsetof(HitObj, shrinkWhenStuck) == 0x17f5b, "HitObj layout");
static_assert(offsetof(HitObj::ContactRay, dir) == 0x10, "HitObj::ContactRay layout");

// HitObj::moveResult.
const u32 HIT_OBJ_MOVE_HEAD_BUMP = 4;  // the head hit a ceiling while rising
const u32 HIT_OBJ_MOVE_ON_GROUND = 8;  // put on the ground

// HitShape::Part::group of the parts the player's hits do not push.
const u32 PART_GROUP_NO_PLAYER_HIT = 0x800;

// Bits of HitShape::Part::reaction.
const u32 PART_REACTION_PLAYER_PUSH = 0x1;  // npc::SetHitShapeNoPushForPlayer
const u32 PART_REACTION_STOP_HAMMER = 0x20;  // chr::EnableStopHammer

// The collision shape of a character (the object at 0xaf0; the class is not mapped).
struct HitShape {
    // One named shape of the set (the class is not mapped).
    struct Part {
        // The collision object the part was registered as (the class is not mapped).
        struct Shape {
            // Both flags set: the shape takes part in the collisions (player::IsKoopaBreath).
            bool isEnabled() const { return enabled && active; }

            u8 pad_0[0x18];
            Chr* owner;  // 0x18: the character the shape belongs to
            u8 pad_20[0x108 - 0x20];
            bool enabled;  // 0x108
            u8 pad_109[0x10a - 0x109];
            bool dirty;  // 0x10a: the part changed and is registered again
            bool sizeRead;  // 0x10b: set when the part's size is read (Part::getRadius)
            bool active;  // 0x10c
        };

        // The part's radius (party::GetCloudaWindDist).
        f32 getRadius() {
            if (shape != nullptr) {
                shape->sizeRead = true;
            }
            return radius;
        }

        // The part's own group and the groups it collides with; changing them marks the
        // registered shape.
        void setGroup(u32 group) {
            if (shape != nullptr) {
                shape->dirty = true;
            }
            this->group = group;
        }
        void setCollideMask(u32 mask) {
            if (shape != nullptr) {
                shape->dirty = true;
            }
            collideMask = mask;
        }

        u8 pad_0[0x18];
        Shape* shape;  // 0x18
        bool enabled;  // 0x20
        bool reactionActive;  // 0x21 (chr::DisableChrPush clears the reaction while it is set)
        u8 pad_22[0x30 - 0x22];
        f32 radius;  // 0x30
        u8 pad_34[0x80 - 0x34];
        s32 kind;  // 0x80: the shape's kind (5 for the wind's; isHitMap; name invented)
        u8 pad_84[0x90 - 0x84];
        u32 group;        // 0x90
        u32 collideMask;  // 0x94: the groups it collides with
        u8 pad_98[0xa4 - 0x98];
        // What the part reacts to: all bits clear or set (npc::SetSwingHammerHit), bit 0 the
        // player's push (npc::SetHitShapeNoPushForPlayer).
        u32 reaction;  // 0xa4

        // Lets the player's hits reach the part, or not (chr::EnableHitShapeForPlayer).
        void setPlayerHit(bool on) {
            setCollideMask(on ? (collideMask | 1) : (collideMask & ~1u));
            if (group != PART_GROUP_NO_PLAYER_HIT) {
                reaction = on ? (reaction | PART_REACTION_PLAYER_PUSH) : (reaction & ~PART_REACTION_PLAYER_PUSH);
            }
        }

        // The push reaction is switched off (chr::IsDisableChrPush).
        bool isPushDisabled() const { return reactionActive && reaction == 0; }

        // Whether the part overlaps `other` (0x71008c6f00; chr::HitCheck). The two objects'
        // matrices are passed (main's HitCheck sets x2/x3) but not read.
        bool isHitting(Part* other, const math::Mtx43& matrix, const math::Mtx43& otherMatrix);
        // Whether the part, its length scaled by `scale`, hits the map (0x71008fb55c; the
        // caller passes the part twice, party::Manager::startCloudWind).
        bool isHitMap(f32 scale, Part* part);
    };

    // A box: its half size and its placement (0x50 bytes; the class name is not known).
    struct Box {
        math::Vec3 halfSize;
        math::Vec3 rows[3];  // the box's axes and offset, row by row
        math::Vec3 offset;
    };
    // Adds the box part `name` in `group`, colliding with `collideMask` (0x7100425f60).
    Part* addBox(std::string_view name, const Box& box, u32 group, u32 collideMask);
    // Adds the sphere `sphere` called `name` with the group and mask given (0x71003dec88, beside
    // the field's bounding shapes; Player::updateHammerHit).
    Part* addSphere(std::string_view name, const collision::shape::Sphere& sphere, u32 group, u32 mask);
    // The same for the upright cylinder `cylinder` (0x710051b720; the hammer's "hammer_shake" and
    // "hammer_impact").
    Part* addCylinder(std::string_view name, const collision::shape::AACylinder& cylinder, u32 group,
                      u32 mask);
    // A part's shape as the map objects' setup describes it (0x40 bytes, copied whole into the
    // part's shape at 0x30; the class is not mapped): the shared shape data it refers to, then
    // its placement.
    struct PartDesc {
        PartDesc() : offset(0.0f, 0.0f, 0.0f), radius(std::numeric_limits<f32>::infinity()), enabled(true),
                     extra(0.0f, 0.0f, 0.0f) {}
        // An enabled part of `partData` without a bound (MapBase::load's collision mesh).
        template <class T>
        explicit PartDesc(const std::shared_ptr<T>& partData)
            : data(partData), radius(std::numeric_limits<f32>::infinity()), enabled(true) {}
        // A disabled sphere part of `partData` (Mobj::init's collision mesh).
        template <class T>
        PartDesc(const std::shared_ptr<T>& partData, const math::Vec3& center, f32 partRadius)
            : data(partData), offset(center), radius(partRadius), enabled(false), extra(center) {}
        std::weak_ptr<void> data;  // 0x00
        math::Vec3 offset;         // 0x10
        f32 radius;                // 0x20
        bool enabled;              // 0x24
        u8 pad_25[0x30 - 0x25];    // 0x25
        math::Vec3 extra;          // 0x30
    };
    // Adds the part `name` described by `desc` with the group and mask given (0x710043fb04, in
    // the map objects' code; Mobj::init, the player's setup).
    Part* addPart(std::string_view name, const PartDesc& desc, u32 group, u32 mask);

    // Sets the collision mask of every part and the mask new parts get (mobj::EnableShapeHitMaskParty).
    void setCollideMask(u32 mask) {
        for (std::vector<Part*>::iterator it = parts.begin(), end = parts.end(); it != end; ++it) {
            (*it)->setCollideMask(mask);
        }
        collideMask = mask;
    }

    // What a part touches this frame (the class is not mapped; chr::CheckHitPlaceFlgs).
    struct Contact {
        // State 3: the contact ended.
        static const s32 STATE_END = 3;

        u8 pad_0[0x8];
        Part* other;  // 0x8: the part touched
        s32 state;    // 0x10
        s32 place;    // 0x14: the hit place (the bit of Chr::m_DrawFlags it sets)
    };

    // FIXME: 0x38-0x78 is a collision::hit::HitInfoList (its pool, then `contacts` as its record
    // vector m_Units); hitInfos() gives it until the two are merged.
    collision::hit::HitInfoList& hitInfos() { return *reinterpret_cast<collision::hit::HitInfoList*>(pad_38); }

    std::string name;  // 0x00
    u8 pad_18[0x20 - 0x18];
    std::vector<Part*> parts;  // 0x20
    u8 pad_38[0x60 - 0x38];
    std::vector<Contact*> contacts;  // 0x60
    u8 pad_78[0x100 - 0x78];
    // The groups of the parts (bit 0: the character is pushed out of the shapes it meets,
    // collision::hit::CollisionStep::entryResults).
    u32 group;        // 0x100
    u32 collideMask;  // 0x104: the mask of the parts added later
    bool enabled;  // 0x108 (chr::EnableHit, DisableHit)
    u8 pad_109[0x10a - 0x109];
    bool dirty;     // 0x10a: a part changed (Part::Shape::dirty names it from the part)
    bool sizeRead;  // 0x10b: a part's shape was read (Part::Shape::sizeRead)
    bool active;   // 0x10c (chr::IsEnabledHit)

    // Both flags set (chr::IsEnabledHit).
    bool isEnabled() const { return enabled && active; }
};
static_assert(sizeof(HitShape) == 0x110, "HitShape layout");
static_assert(offsetof(HitShape, active) == 0x10c, "HitShape layout");
static_assert(sizeof(HitShape::Part) == 0xa8, "HitShape::Part layout");
static_assert(offsetof(HitShape::Part, reaction) == 0xa4, "HitShape::Part layout");
static_assert(offsetof(HitShape::Part::Shape, active) == 0x10c, "HitShape::Part::Shape layout");
static_assert(sizeof(HitShape::Box) == 0x50, "HitShape::Box layout");
static_assert(sizeof(HitShape::PartDesc) == 0x40, "HitShape::PartDesc layout");
static_assert(offsetof(HitShape::PartDesc, extra) == 0x30, "HitShape::PartDesc layout");
static_assert(sizeof(HitShape::Contact) == 0x18, "HitShape::Contact layout");
static_assert(offsetof(HitShape::Contact, place) == 0x14, "HitShape::Contact layout");

// What registers the parts of a character's HitShape (the object at 0xaf8; the class is not
// mapped).
class HitObject {
public:
    // Slots 0 to 3 (the destructors, then the two set-ups of a shape).
    virtual ~HitObject();
    // Slot 2: builds the parts of `shape` from the character's hit size and offset
    // (Chr::setHitSize, chr::SetHitShape).
    virtual void setupShape(HitShape* shape, Chr* chr);
    virtual void slot3();
    // Slot 4: sets the box of `part` (size, then offset from the character).
    virtual void resizePart(HitShape::Part* part, f32 sizeX, f32 sizeY, f32 sizeZ, f32 offsetX,
                            f32 offsetY, f32 offsetZ);
    virtual void slot5();
    // Slot 6: updates `shape` when the character follows its hit shape (Chr::updatePosition).
    virtual void updateShape(HitShape* shape, Chr* chr);
};

// The tail a character can trail (the object at 0xae8; the class is not mapped).
struct Tail {
    u8 pad_0[0x10];
    std::vector<math::Vec3> points;  // 0x10: cleared when the tail is turned on or off
    u8 pad_28[0x29 - 0x28];
    // The height the tail is kept at instead of following the character (btl::unit
    // SetVivianTailPosY; SetVivianTailAutoPosY clears it).
    bool hasPosY;  // 0x29
    // A fixed position for the tail (SetVivianTailFixPos; ResetVivianTailFixPos clears it).
    bool hasFixPos;  // 0x2a
    u8 pad_2b[0x2c - 0x2b];
    f32 posY;  // 0x2c
    math::Vec3 fixPos;  // 0x30
    bool enabled;  // 0x40
    u8 pad_41[0x60 - 0x41];
    // FIXME: a string the destructor frees (main's Chr constructor clears it); its use is not known.
    std::string label;  // 0x60
    u8 pad_78[0x80 - 0x78];

    // Once a frame: the tail's points follow the character's body locators
    // ("Lct_Body%d_Jnt") (0x7100943984; written in part).
    void update();
};
static_assert(sizeof(Tail) == 0x80, "Tail layout");

// FAKE: main's Chr::m_Tail is a std::unique_ptr<Tail>, freed with the members (after the one at
// 0xb18, before m_CamTarget). m_Tail stays a plain pointer here, because a member call on it lets
// SimplifyCFG drop the tail natives' null paths of the handle; this empty member, declared after
// it, frees it at that point instead.
struct TailOwner {
    inline ~TailOwner();
};

// The footprints a character leaves on some maps (bom, tik_22; the object at 0xc98).
// Sixteen prints alternate between the two feet; a step takes the oldest free one, and a shown
// print fades out and goes back to the free list.
class Footprints {
public:
    // One print (0x40 bytes).
    struct Print {
        bool m_IsLeft;  // 0x00: "Mt_Footprints_L" fades, else "Mt_Footprints_R"
        u8 pad_01[0x10 - 0x01];
        math::Vec3 m_Pos;  // 0x10
        f32 m_Angle;  // 0x20: 360 minus the character's direction
        f32 m_Time;   // 0x24: msec shown
        f32 m_Alpha;  // 0x28
        u8 pad_2c[0x30 - 0x2c];
        gfx::models::DefaultObj* m_Model;  // 0x30
        u8 pad_38[0x40 - 0x38];
    };

    // The look of a kind of footprints (s_FootprintsData, 0x28 bytes).
    struct Data {
        const char* m_FileR;   // 0x00: "contents:/mobj/bom/Mobj_Footprints..."
        const char* m_FileL;   // 0x08
        f32 m_Scale;           // 0x10
        f32 m_FootOffset;      // 0x14
        f32 m_FadeMsec;        // 0x18
        f32 m_StepMin;         // 0x1c: the step length at rest
        f32 m_StepMax;         // 0x20: the step length at full speed
        s32 m_StepMinMsec;     // 0x24: the least time between two steps
    };

    static const s32 PRINT_COUNT = 16;

    // Releases the prints' models and the two files (0x71009456c8).
    ~Footprints();
    // Loads the files of kind `type` and makes the prints' models, on the maps that have
    // footprints only (0x7100945924).
    void init(u32 type);
    // Puts a print down at `pos` when the character has gone a step from the last one
    // (0x7100945b14).
    void updateHit(const math::Vec3& pos, f32 dir, f32 speed);
    // Fades the shown prints and frees those faded out (0x710094615c).
    void update();

    u32 m_Type;  // 0x000
    u8 pad_004[0x010 - 0x004];
    fs::ResFile* m_Files[2];        // 0x010: right, left
    Print m_Prints[PRINT_COUNT];    // 0x020
    std::list<Print*> m_Free;       // 0x420
    std::list<Print*> m_Shown;      // 0x438: oldest first, new prints go at the back
    bool m_NextIsLeft;              // 0x450
    u8 pad_451[0x458 - 0x451];
    s64 m_LastStepTicks;            // 0x458: the field timer's total when the last print went down
    bool m_Initialized;             // 0x460
};
static_assert(sizeof(Footprints) == 0x470, "Footprints layout");
static_assert(offsetof(Footprints, m_Initialized) == 0x460, "Footprints layout");
static_assert(sizeof(Footprints::Print) == 0x40, "Footprints::Print layout");
static_assert(offsetof(Footprints::Print, m_Model) == 0x30, "Footprints::Print layout");
static_assert(sizeof(Footprints::Data) == 0x28, "Footprints::Data layout");
static_assert(offsetof(Footprints::Data, m_StepMinMsec) == 0x24, "Footprints::Data layout");

// The access balloon and state of a character (the object at 0xb08; the class is not mapped).
struct Access {
    // Made by Chr::createAccess (0x50 bytes).
    explicit Access(Chr* owner)
        : chr(owner), field_8(0), offered(false), offeredSeen(false), balloonType(0), balloonDir(0), balloonSubType(0),
          state(0), balloonOffsRate(0.5f) {
        // The zero vector is read before the limits are cleared, and `offset` (not cleared by
        // its own constructor: it is in an unnamed union) is copied last.
        const math::Vec3& zero = math::Vec3Static::Zero();
        new (&offset) math::Vec3(zero);
        limitMin = 0.0f;
        limitMax = 0.0f;
        field_48 = 0;
    }

    // Offers or withdraws the access as the character is drawn and as the balloon type's bit of
    // `state` allows (0x7100501720; Chr::updateHit and the NPC's normal and talking states).
    // field_8 is 0 while not offered, 1 while offered and 2 once the character was hidden.
    // `player` (Mario, as every caller passes) is not read.
    void update(Chr* player);

    Chr* chr;  // 0x0: the owner
    s32 field_8;   // 0x8: cleared by the constructor
    bool offered;      // 0xc: set while update offers the access
    bool offeredSeen;  // 0xd: `offered` as of the owner's last visibility step (updateVisibility)
    s32 balloonType;  // 0x10 (chr::SetAccessBalloonType)
    s32 balloonDir;  // 0x14 (chr::BalloonDir_*)
    // 0x18: the second argument of SetAccessBalloonType; 0 takes the type's entry of
    // wld::chr::s_actionballoonData.
    s32 balloonSubType;
    s32 state;       // 0x1c: 0 when enabled, -1 when disabled
    f32 balloonOffsRate;  // 0x20 (chr::SetAccessBalloonOffsRate): 0.5
    u8 pad_24[0x30 - 0x24];
    union {
        math::Vec3 offset;  // 0x30; its y word is the balloon height (SetAccessBalloonOffsHeight)
    };
    f32 limitMin;  // 0x40 (chr::SetAccessLimit)
    f32 limitMax;  // 0x44
    s32 field_48;  // 0x48: cleared by the constructor
    u8 pad_4c[0x50 - 0x4c];
};
static_assert(sizeof(Access) == 0x50, "Access layout");
static_assert(offsetof(Access, balloonSubType) == 0x18, "Access layout");
static_assert(offsetof(Access, field_48) == 0x48, "Access layout");

// An entry of the table the executable exports as "wld::chr::s_actionballoonData" (0x18 bytes).
struct ActionBalloonData {
    u32 flags;    // 0x00
    u8 pad_4[4];
    const char* label;  // 0x08
    s32 subType;  // 0x10: the default of Access::balloonSubType
    u8 pad_14[0x18 - 0x14];
};
static_assert(sizeof(ActionBalloonData) == 0x18, "ActionBalloonData layout");
static_assert(offsetof(ActionBalloonData, subType) == 0x10, "ActionBalloonData layout");

// The access shape a character asks for (Chr::setupAccessShape; built on the stack by updateHit).
struct AccessShape {
    s32 type;
    f32 size[3];    // 0x4: width, height, depth
    f32 offset[3];  // 0x10
};
static_assert(sizeof(AccessShape) == 0x1c, "AccessShape layout");
static_assert(offsetof(AccessShape, offset) == 0x10, "AccessShape layout");

// How Chr::setFollow attaches the character (the natives SetFollow build it on the stack).
struct FollowParam {
    const char* locator;  // the locator of the followed character's model, or null
    bool keepRelative;    // 0x8: keep the placement relative to the locator
    bool ignoreVisible;   // 0x9
    bool ignoreHit;       // 0xa
    // Follow the bone's matrix in the space of its parent bone (Ride::boneLocal).
    bool boneLocal;       // 0xb
};
static_assert(sizeof(FollowParam) == 0x10, "FollowParam layout");
static_assert(offsetof(FollowParam, boneLocal) == 0xb, "FollowParam layout");

// What Chr::setFollow hands Ride::attach: the follow parameters, the rider's position and the
// placement to keep (null for none).
struct RideRequest {
    FollowParam param;            // 0x0
    math::Vec3 pos;               // 0x10
    const math::Mtx43* relative;  // 0x20
};
static_assert(sizeof(RideRequest) == 0x30, "RideRequest layout");
static_assert(offsetof(RideRequest, relative) == 0x20, "RideRequest layout");

// How a character jumps: an entry of the table the executable exports as the symbol
// "wld::chr::s_jumpData" (0x48 bytes each, ended by a null name; the class name is not known).
struct JumpData {
    const char* name;  // "mario_jumpstand", ...
    // The words a jump starts from (the field items copy them into Chr::m_Jump.params).
    f32 params[4];  // 0x8
    u8 pad_18[0x1c - 0x18];
    // The words a field item's jump goes on from once it hits a ceiling or starts to fall.
    f32 fallParams[4];  // 0x1c
    u8 pad_2c[0x30 - 0x2c];
    // Added to the first word once a field item's bound has slowed to half (Bound::enter).
    f32 boundAdd;  // 0x30
    // How far a jump may rise per frame, by half the frame count (Jump::calcHeight).
    f32 riseLimit;  // 0x34
    // Copied into the player's HitObj (HitObj::jumpParam); Jump::calcHeight's fall limit.
    f32 hitObjParam;  // 0x38
    s32 groundFrames; // 0x3c
    bool slow;  // 0x40: the jump steps two frames for each one, at half the height
    u8 pad_41[0x48 - 0x41];
};
static_assert(sizeof(JumpData) == 0x48, "JumpData layout");
static_assert(offsetof(JumpData, slow) == 0x40, "JumpData layout");

// A resource handle of the model loads with the path it was asked for (0x40 bytes; the class
// name is invented: one template instantiation per resource class, all compiler-made).
template <class T>
struct ResSlot {
    ResSlot() = default;
    // Asks the resource manager for `path` (now: on this thread), or names nothing for null.
    ResSlot(const char* path, bool now);  // 0x71005092a8 for ResTexture
    // Names `path` without asking for it yet (the extra model).
    explicit ResSlot(const char* path) : name(path), loadNow(true) {}
    // Releases the resource (0x71005093c8, 0x7100509600, 0x71005094e4).
    ~ResSlot();
    ResSlot(ResSlot&& other);
    // The same, with the test for the slot itself made by the caller (Load's move).
    ResSlot(ResSlot&& other, bool isSelf);
    // Releases the resource, then takes `other`'s (0x710050989c for ResTexture).
    ResSlot& operator=(ResSlot&& other);
    // The resource is a T, and its file has been set up once loaded (0x7100509fa4 for ResModel,
    // 0x710050a0f8 for ResTexture, 0x710050a24c for ResLight).
    bool isReady();

    res::ResHandle handle;  // 0x0
    std::string name;       // 0x20
    bool loadNow = false;   // 0x38: asked for with loadNow
};

template <>
bool ResSlot<res::ResModel>::isReady();
template <>
bool ResSlot<res::ResTexture>::isReady();
template <>
bool ResSlot<res::ResLight>::isReady();

// The files of a character's model set (the object ModelCtrl::m_Set points at, 0x30 bytes; the
// class name is invented).
struct ModelSet {
    // The files of one render object (0x100 bytes).
    struct Load {
        Load(ResSlot<res::ResModel>&& model, ResSlot<res::ResTexture>&& texture,
             ResSlot<res::ResLight>&& light, ResSlot<res::ResModel>&& extra);  // 0x710050971c
        // Inline (vector's growth in ModelSet::load); isSelf: `other` is this entry.
        Load(Load&& other);
        Load(Load&& other, bool isSelf);

        ResSlot<res::ResModel> model;      // 0x0
        ResSlot<res::ResTexture> texture;  // 0x40
        ResSlot<res::ResLight> light;      // 0x80
        // A second model whose textures the map's Prepare state copies (copyExtraTextures).
        ResSlot<res::ResModel> extra;      // 0xc0
    };

    // Whether every file asked for has loaded (0x71005070d0; the battle states' Init updates).
    ~ModelSet() {
        for (Load& load : loads) {
            if (load.model.isReady()) {
                if (res::Res* res = load.model.handle.get()) {
                    res::g_ResManager->release(res::ResHandle(res));
                    load.model.handle = res::ResHandle();
                }
            }
            if (load.texture.isReady()) {
                if (res::Res* res = load.texture.handle.get()) {
                    res::g_ResManager->release(res::ResHandle(res));
                    load.texture.handle = res::ResHandle();
                }
            }
            if (load.light.isReady()) {
                if (res::Res* res = load.light.handle.get()) {
                    res::g_ResManager->release(res::ResHandle(res));
                    load.light.handle = res::ResHandle();
                }
            }
            if (load.extra.isReady()) {
                if (res::Res* res = load.extra.handle.get()) {
                    res::g_ResManager->release(res::ResHandle(res));
                    load.extra.handle = res::ResHandle();
                }
            }
        }
        for (std::map<s32, ResSlot<res::ResTexture>>::iterator it = textures.begin();
             it != textures.end(); ++it) {
            if (it->second.isReady()) {
                if (res::Res* res = it->second.handle.get()) {
                    res::g_ResManager->release(res::ResHandle(res));
                    it->second.handle = res::ResHandle();
                }
            }
        }
        loads.clear();
        textures.clear();
    }
    bool isDone() const;
    // Asks for the files of one render object (0x7100506808; empty paths for none).
    void load(const char* model, const char* texture, const char* light, const char* extra,
              bool now);
    // Copies the textures of the first load's extra model into `model` (0x7100507210;
    // gmap::state::Prepare).
    void copyExtraTextures(base::Model* model);
    // Asks for the texture `name` of render object `index` (0x7100507450; chr::SetBadgeColor).
    void requestTexture(u32 index, std::string_view name, bool now);
    // Puts the textures asked for on once they have loaded (0x71005076a8).
    void applyTextures(base::Model* model);
    // Adds the render objects of the loads that have loaded to `model` (0x710050a65c; the
    // characters' entries and set-ups).
    // `option` is passed on to base::Model::addObj (not read there).
    void build(base::Model* model, const char* name, s32 type, const s32& option = 1);

    std::vector<Load> loads;                           // 0x0
    std::map<s32, ResSlot<res::ResTexture>> textures;  // 0x18: by render object
};
static_assert(sizeof(ModelSet) == 0x30, "ModelSet layout");
static_assert(offsetof(ModelSet, textures) == 0x18, "ModelSet layout");
static_assert(sizeof(ModelSet::Load) == 0x100, "ModelSet::Load layout");
static_assert(offsetof(ModelSet::Load, extra) == 0xc0, "ModelSet::Load layout");

// The model data a character's models and motions come from (ModelCtrl::m_MotionSource; the
// class is not mapped).
struct ModelData {
    // One model: contents:/<dir>/<name>.bfres (ModelCtrl::setup).
    struct Model {
        const char* dir;      // 0x0
        const char* name;     // 0x8
        const char* texture;  // 0x10: the texture variant (<name>.<texture>.bntx) loaded when the
                              // caller names none or its own is missing; null for none
        u32 pad_18;
        s32 slitPart;         // 0x1c: 1=front, 2=back (SlitModelCtrl::initialize)
    };
    // One animation: the name a motion asks for and the model's animation it plays.
    struct Anime {
        const char* key;    // 0x0: null for an empty slot
        const char* anime;  // 0x8
    };
    // The animations of one model (by its index in `models`) for a style.
    struct ModelAnimes {
        s32 model;            // 0x0
        u8 pad_4[0x8 - 0x4];
        const Anime* animes;  // 0x8
        u32 animeCount;       // 0x10
        u8 pad_14[0x18 - 0x14];
    };
    // The animations of one model style of a motion.
    struct StyleAnimes {
        s16 style;                  // 0x0
        u8 pad_2[0x8 - 0x2];
        const ModelAnimes* models;  // 0x8
        u32 modelCount;             // 0x10
        u8 pad_14[0x18 - 0x14];
    };
    struct MotionData {
        const char* name;           // 0x0
        const StyleAnimes* styles;  // 0x8
        u32 styleCount;             // 0x10
        u8 pad_14[0x18 - 0x14];
    };

    u8 pad_0[0x78];
    const Model* models;         // 0x78
    s32 modelCount;              // 0x80
    u8 pad_84[0x88 - 0x84];
    const MotionData* motions;   // 0x88
    u32 motionCount;             // 0x90
};
static_assert(sizeof(ModelData) == 0x98, "ModelData layout");
static_assert(offsetof(ModelData, motionCount) == 0x90, "ModelData layout");
static_assert(sizeof(ModelData::Model) == 0x20, "ModelData::Model layout");
static_assert(offsetof(ModelData::Model, slitPart) == 0x1c, "ModelData::Model layout");
static_assert(sizeof(ModelData::Anime) == 0x10, "ModelData::Anime layout");
static_assert(offsetof(ModelData::Anime, anime) == 0x8, "ModelData::Anime layout");
static_assert(sizeof(ModelData::ModelAnimes) == 0x18, "ModelData::ModelAnimes layout");
static_assert(offsetof(ModelData::ModelAnimes, animeCount) == 0x10, "ModelData::ModelAnimes layout");
static_assert(sizeof(ModelData::StyleAnimes) == 0x18, "ModelData::StyleAnimes layout");
static_assert(offsetof(ModelData::StyleAnimes, modelCount) == 0x10, "ModelData::StyleAnimes layout");
static_assert(sizeof(ModelData::MotionData) == 0x18, "ModelData::MotionData layout");
static_assert(offsetof(ModelData::MotionData, styleCount) == 0x10, "ModelData::MotionData layout");

// Which of a character's models ModelCtrl::setup loads: those the function accepts, every one
// when it is empty (the entries pass an empty one).
typedef std::function<bool(const ModelData::Model&)> ModelFilter;

// The model loads of a character (Chr::m_ModelLoads, 0x740; SlitModelCtrl's models; 0x160
// bytes). The battle states' Init updates wait on its set (ModelSet::isDone) before they set
// the character up.
class ModelCtrl {
public:
    // The entry of an animation for a motion and model style (0x38 bytes).
    struct AnimeEntry {
        std::string key;   // 0x0: the name the motion's animation is asked for by
        std::string name;  // 0x18: the model's animation played
        s32 objIndex;      // 0x30: the render object that has it
        s32 style;         // 0x34: the model style it was entered for (the odd styles go on to it)
    };
    // A motion and its animations for each of the six model styles (0xa8 bytes).
    struct Motion {
        std::string name;                   // 0x0
        std::array<std::vector<AnimeEntry>, 6> styles;  // 0x18: by model style
    };
    struct Variant {
        u8 pad_0[0x8];
        s32 objBase;  // 0x8: the first render object of the variant
        u8 pad_c[0x10 - 0xc];
    };

    // The loads of a character with no model (0x7100505070; Chr's constructor); `scene` null for
    // the world's scene.
    explicit ModelCtrl(gfx::SceneObj* scene);
    ~ModelCtrl();  // 0x71005051d4
    // Loads the models of `data` and builds the motions (0x7100505a84; the characters' entries).
    void setup(const ModelData* data, bool now, const char* textureSuffix, bool noLight,
               const ModelFilter& filter);
    // Starts loading the model `model` from `dir` (0x7100506f0c; map::MapBase's loads call it).
    void request(const char* dir, const char* model, bool now, bool noTexture,
                 const char* textureSuffix, const char* extraSuffix);
    // Takes the texture of render object `index` off (0x7100507904; chr::SetBadgeColor).
    void resetTexture(u32 index);
    // Flips the paper model (0x7100507ad8; Chr::applyRideMtx).
    void setFlip(bool flip);
    // Takes the animations of the motion and model style again (0x7100507b4c; after either
    // changed).
    void reload(bool = false);
    // Makes `name` the motion, removing every channel's animation (0x7100507d68).
    bool setMotion(const char* name, bool check);
    // Sets the number of animation channels to `num` (0x7100507e78; chr::ResizeCh).
    void resizeCh(s32 num);
    // Plays `name` of the motion on channel `index` (0x7100507f98).
    s32 changeAnime(const char* name, s32 index, bool force, u64 flags);
    // The animation `name` of `motion` for the model style `style` (0x7100508340).
    const AnimeEntry* findAnime(std::string_view motion, s32 style, std::string_view name,
                                bool fallback);
    // Draws the models flat or not (0x7100508588; chr::SetFlat).
    void setFlat(bool flat);
    // Plays `name` of render object `model` on channel `index` (0x7100508794).
    s32 changeObjAnime(std::string_view model, std::string_view name, s32 index);
    // Whether playing `name` on channel `index` switches the render object (0x7100508b60).
    bool changesObj(const char* name, s32 index);
    // Whether the animation `name` exists for the model style `style` (0x7100508ce0).
    bool hasAnime(const char* name, s32 style, bool fallback);
    // Whether the current motion has animations of style 1 (a back model, 0x7100508dd0), style 2
    // (a model without one, 0x7100508ec8), style 3 (0x7100508fc0), styles 4 and 5
    // (0x71005090b8), and whether the motion exists at all (0x71005091bc).
    bool hasBackModel();
    bool hasNoBackModel();
    bool hasAltModel();
    bool hasAltBackModels();
    bool hasMotion();
    // Inlined helpers of the members above.
    const Motion* findMotion() const;
    void selectObj(const AnimeEntry* anime, s32 index);

    std::unique_ptr<ModelSet> m_Set;   // 0x000: owned
    Variant m_Variants[8];             // 0x008
    s32 m_Variant;                     // 0x088
    u8 pad_8c[0x90 - 0x8c];
    gfx::Handle<base::Model> m_Model;  // 0x090
    // 1 for a model that can have a back face (party::Party::onAnimeEvent); SlitModelCtrl sets
    // it once initialize built the model.
    s32 m_ModelKind;                   // 0x0b0
    u8 pad_b4[0xb8 - 0xb4];
    gfx::SceneObj* m_Scene;            // 0x0b8: the world's scene unless the constructor got one
    s32 m_ModelStyle;                  // 0x0c0: the model style the animations are looked up for
    bool m_Flat;                       // 0x0c4
    u8 pad_c5[0xc8 - 0xc5];
    // The animation playing on each channel (changeAnime; 16 from the constructor), and the
    // light animation playing on each (chr::ChangeLightAnime; 2).
    std::vector<std::string> m_AnimeNames;       // 0x0c8
    std::vector<std::string> m_LightAnimeNames;  // 0x0e0
    std::string m_UnkF8;                         // 0x0f8
    // What m_MotionName follows, or null.
    const ModelData* m_MotionSource;             // 0x110
    std::map<s32, s32> m_ObjIndices;             // 0x118: render objects by model index
    // The motion the animations follow (npc::PopActionPrev).
    std::string m_MotionName;                    // 0x130
    std::vector<Motion> m_Motions;               // 0x148
};
static_assert(sizeof(ModelCtrl) == 0x160, "ModelCtrl size");
static_assert(sizeof(ModelCtrl::AnimeEntry) == 0x38, "ModelCtrl::AnimeEntry layout");
static_assert(offsetof(ModelCtrl::AnimeEntry, style) == 0x34, "ModelCtrl::AnimeEntry layout");
static_assert(sizeof(ModelCtrl::Motion) == 0xa8, "ModelCtrl::Motion layout");
static_assert(offsetof(ModelCtrl::Motion, styles) == 0x18, "ModelCtrl::Motion layout");
static_assert(sizeof(ModelCtrl::Variant) == 0x10, "ModelCtrl::Variant layout");
static_assert(offsetof(ModelCtrl::Variant, objBase) == 0x8, "ModelCtrl::Variant layout");

// The clock a character's owner runs by (the class is not mapped).
struct FrameClock {
    u8 pad_0[0x10];
    f32 m_Frames;  // 0x10: frames since the last update
};
static_assert(sizeof(FrameClock) == 0x14, "FrameClock layout");
static_assert(offsetof(FrameClock, m_Frames) == 0x10, "FrameClock layout");

// What a character belongs to (the object Chr + 0x6a8 points at; the class is not mapped).
struct Owner {
    virtual void ownerSlot0() = 0;
    virtual void ownerSlot1() = 0;
    virtual void ownerSlot2() = 0;
    virtual void ownerSlot3() = 0;
    virtual void attach(class Chr* chr) = 0;
    u8 pad_8[0x20 - 0x8];
    FrameClock* m_Clock;  // 0x20
};
static_assert(sizeof(Owner) == 0x28, "Owner layout");
static_assert(offsetof(Owner, m_Clock) == 0x20, "Owner layout");

// The ground contact of a character (the object at 0x350; the class is not mapped).
class Chr;

// A character thrown back by a hit: it slides in one direction while it bounces (the object at
// 0xa10; the class name is not known).
struct Bound {
    // 0x7100421288: one frame of the slide and the bounce (the player's damage and knock-back
    // states).
    void update();
    // Starts a slide towards `slideDir`.
    void start(f32 slideDir, f32 slideSpeed) {
        dir = slideDir;
        speed = slideSpeed;
    }
    // Starts a throw of `speed` (divided by the character's weight) at `angle` degrees above the
    // ground, sliding towards `dir`; the character leaves the ground (0x7100421488).
    void start(f32 speed, f32 dir, f32 angle);

    Chr* chr;  // the owner
    u8 pad_8[0x58 - 0x8];
    f32 speedY;   // 0x58
    f32 speed;    // 0x5c: the sliding speed, 0 once it has stopped
    f32 dir;      // 0x60: the direction of the slide
    // The frames a battle item's Bound state lasts at most (60 from its enter).
    f32 time;  // 0x64
    u8 pad_68[0x70 - 0x68];
    // What a battle item's Fall and Get states take off speedY each frame, the Fall state's
    // landings (the Get state's frames to wait) and the height it lands at (Fall::enter).
    f32 fallGravity;  // 0x70
    u8 pad_74[0x80 - 0x74];
    f32 landCount;  // 0x80
    f32 groundY;    // 0x84
    u8 pad_88[0x90 - 0x88];
    f32 gravity;  // 0x90
    f32 damping;  // 0x94
    f32 bounce;   // 0x98
    u8 pad_9c[0xa0 - 0x9c];
};
static_assert(offsetof(Bound, landCount) == 0x80, "Bound layout");
static_assert(offsetof(Bound, bounce) == 0x98, "Bound layout");

// A flight of the character to a point (_FlyPos, 0x710059a180), kept in the words of the bound
// (Chr + 0xa10). Main addresses its members from the character, not from the bound's start.
struct Flight {
    u8 pad_0[0x10];
    math::Vec3 start;  // 0x10 (Chr + 0xa20): where the flight began
    u8 pad_20[0x30 - 0x20];
    math::Vec3 delta;      // 0x30: what the last step moved
    math::Vec3 prevDelta;  // 0x40: what the step before moved
    f32 distance;          // 0x50: the length of the flight (at least 1)
    u8 pad_54[0x5c - 0x54];
    f32 speed;     // 0x5c
    f32 dir;       // 0x60: the direction of the last step
    f32 elapsed;   // 0x64: frames flown
    f32 duration;  // 0x68: frames the flight takes
};
static_assert(sizeof(Flight) == 0x70, "Flight layout");
static_assert(offsetof(Flight, duration) == 0x68, "Flight layout");

// What a character rides on (the object at 0xde0; the class is not mapped). Chr::updateAttached
// recurses into the character it names.
// The transform of a rider's model as Ride::apply writes it (a wld::base::Srt, a gfx::Srt with
// more members; FIXME: the class is not mapped, these are gfx::Srt's members at their offsets).
struct RiderSrt {
    u8 pad_0[0x20];
    nn::util::MatrixRowMajor4x3fType worldMatrix;  // 0x20 (gfx::Srt::m_WorldMatrix)
    bool isDirty;      // 0x60
    bool isMatrixSet;  // 0x61
    bool keepMatrix;   // 0x62
    bool isIdentity;   // 0x63
    u8 pad_64[0xb0 - 0x64];
    gfx::SrtOrderVec3* translateOrder;  // 0xb0: the translation order of the model's transform
    u8 pad_b8[0xf6 - 0xb8];
    // Which parts of the parent's transform the model takes (set by apply; not traced further).
    bool applyFlags[4];  // 0xf6
};
static_assert(offsetof(RiderSrt, applyFlags) == 0xf6, "RiderSrt layout");

struct Ride {
    // Nothing ridden, with identity matrices (0x7100503388; 0x1d0 bytes, made by Chr::setFollow).
    Ride();
    // 0x7100503e90: lets go of the character ridden (chr::ClearFollow), clearing its rider flag
    // (+0xde9) first, and starts over as a new Ride.
    void detach();
    // Rides `target` (on its locator param.locator, if any); false when there is no such
    // character or locator (0x71005035dc).
    bool attach(const ChrHandle& target, const RideRequest& request);
    // Whether the character ridden has a model with a back face (0x7100504174; applyRideMtx then
    // flips the rider's model the same way).
    bool isFlipped() const;
    // Takes the matrix to follow and the flip of the character ridden, and whether the rider is
    // shown (0x71005041cc; Chr::applyRideMtx).
    void update();
    // The rider's world matrix from the followed one (0x7100504718).
    const math::Mtx43& getMtx();
    // Places the rider's model (0x710050494c; RiderScope::updateRiders).
    void apply();
    // The matrix followed on `rideModel` (inlined into attach and update).
    const nn::util::MatrixRowMajor4x3fType* getFollowMtx(base::Model* rideModel);

    ChrHandle chr;  // the character ridden
    base::Model* model;  // 0x20: its model when the locator was looked up
    base::ModelUnit* unit;  // 0x28: and the model's render unit
    char locator[0x40];  // 0x30: the locator followed, empty for the model itself
    s32 boneIndex;       // 0x70: the locator's bone, -1 for none
    bool ignoreVisible;  // 0x74 (chr::SetIgnoreVisibleOfFollow)
    bool keepHitMap;  // 0x75 (chr::SetIgnoreHitOfFollow stores its argument here): the rider still collides with the map itself
    // Whether the character ridden is shown (update); Chr::applyRideMtx sets FOLLOW_FLAG_RIDING
    // while it is not.
    bool keepFollowFlag;  // 0x76
    bool keepRelative;    // 0x77 (FollowParam::keepRelative)
    bool relativeFirst;   // 0x78 (FollowParam+0x9): the placement applies before the locator's
                          // rotation
    // 0x79 (FollowParam+0xa): only the position follows; Chr::updateRide applies the ride first.
    bool moveOnly;
    bool boneLocal;  // 0x7a (FollowParam::boneLocal)
    bool field_7b;   // 0x7b: cleared by the constructor
    bool field_7c;   // 0x7c: cleared by the constructor
    // The rider's placement relative to the locator it follows (chr::ClearRelativeFollowMtx,
    // ClearRelativeFollowTranslate).
    math::Mtx43 relativeMtx;  // 0x80
    math::Mtx43 localMtx;     // 0xc0: identity
    math::Mtx43 mtx;          // 0x100: the rider's world matrix (getMtx)
    math::Mtx43 flipMtx;      // 0x140: the flip of the character ridden
    math::Mtx43 boneMtx;  // 0x180: a bone's local matrix (boneLocal)
    const nn::util::MatrixRowMajor4x3fType* locatorMtx;  // 0x1c0: the matrix followed, or null
    f32 flipDir;    // 0x1c8: the ridden model's flip direction
    f32 flipScale;  // 0x1cc: its flip scale (negative: the rider's model is flipped)
};
static_assert(sizeof(Ride) == 0x1d0, "Ride layout");
static_assert(offsetof(Ride, boneIndex) == 0x70, "Ride layout");
static_assert(offsetof(Ride, localMtx) == 0xc0, "Ride layout");
static_assert(offsetof(Ride, flipScale) == 0x1cc, "Ride layout");

// Extended Ride layout whose trailing pointer at 0x1d0 is read by Ride::apply.
struct Rider : Ride {
    RiderSrt* riderSrt;  // 0x1d0
};
static_assert(sizeof(Rider) == 0x1e0, "Rider layout");
static_assert(offsetof(Rider, riderSrt) == 0x1d0, "Rider layout");

// The characters riding one (Chr::updateRide builds it on the stack around the character).
struct RiderScope {
    // Whether `owner` carries any rider (0x7100504b84).
    bool hasRiders() const;
    // Places every rider of `chr` (0x7100504c98).
    void updateRiders();

    Chr* chr;    // 0x0
    Chr* owner;  // 0x8
};
static_assert(sizeof(RiderScope) == 0x10, "RiderScope layout");
static_assert(offsetof(RiderScope, owner) == 0x8, "RiderScope layout");

// A character's jump (Chr::m_Jump, 0x9a0; the class name is not known).
struct Jump {
    // The height after one frame of the jump from `y` (0x7100504ebc; the field items' moves and
    // the player's height).
    f32 calcHeight(f32 y, Chr* chr, bool noRise, bool fixed);
    // Steps the jump until its speed falls under `target` (0x7100504ffc).
    void skipTo(f32 target);

    // The parameters by name.
    f32& speed() { return params[0]; }
    f32& accelBase() { return params[1]; }
    f32& accel() { return params[2]; }
    f32& accelStep() { return params[3]; }

    bool falling;     // 0x0: past the peak
    // Cleared with `falling` when a field item starts a jump (Item::setEntryJump).
    bool started;     // 0x1
    // speed, accelBase, accel and accelStep: copied whole from JumpData::params or fallParams
    // (main stores the 16 bytes from two bases, this + 0x9a4 and + 0x9ac, as only a member array
    // of a struct at 0x9a0 gives).
    f32 params[4];    // 0x4
    f32 step;         // 0x14: the frames stepped; the speed changes on odd ones
    const JumpData* data;  // 0x18: an entry of wld::chr::s_jumpData (player::ChangeJumpParamOnce)
    f32 scale;        // 0x20: the gravity scale
};
static_assert(offsetof(Jump, scale) == 0x20, "Jump layout");

struct GroundInfo {
    bool isResolved;        // 0x00
    bool moving;            // 0x01
    u8 pad_02[2];
    union {
        u32 partId;         // 0x04
        s32 part;           // 0x04
    };
    u8 pad_08[0x10 - 0x08];
    nn::util::Vector3fType origin;          // 0x10
    u8 pad_20[0x30 - 0x20];
    bool hasTransform;                      // 0x30
    u8 pad_31[0x40 - 0x31];
    nn::util::MatrixRowMajor4x3fType invMatrix;  // 0x40
    u8 pad_80[0xa0 - 0x80];
};
static_assert(sizeof(GroundInfo) == 0xa0, "GroundInfo layout");
static_assert(offsetof(GroundInfo, invMatrix) == 0x40, "GroundInfo layout");

// The per-player action counts read by GetPlayerDirCount, GetPlayerHammerCount and
// GetPlayerJumpCount (0xab4 onward).
enum PlayerActionCount {
    PLAYER_ACTION_DIR = 0,
    PLAYER_ACTION_HAMMER = 1,
    PLAYER_ACTION_JUMP = 2,
    PLAYER_ACTION_COUNT_MAX = 9,
};

// Bits of Chr::m_StatusFlags (script constants chr::STATUS_*).
const s32 STATUS_GROUND = 0x1;
const s32 STATUS_JUMP = 0x2;
const s32 STATUS_FALL = 0x4;
// The bits of the ground, jump and fall state (chr::SetFlgJump keeps one of them).
const s32 STATUS_AIR_MASK = STATUS_GROUND | STATUS_JUMP | STATUS_FALL;
const s32 STATUS_NO_FOOT_MATERIAL_MASK = 0x206;  // chr::GetFootCollisionMaterial reports none
const s32 STATUS_MUTEKI = 0x40;
// Set while the character is in the air (player::PlayerStateManager::isStartHipAttack needs it).
const s32 STATUS_AIRBORNE = 0x80;
const s32 STATUS_NO_HIP_ATTACK = 0x400;
// Set by the Zombie states of map objects and items: the character can be removed.
const s32 STATUS_REMOVABLE = 0x20000000;
const s32 STATUS_NO_HIT_MAP = 0x20000;  // Chr::isCheckToHitMap
// Set while the hit box has no area (its height times width is 0; the partner's EndSlitMode
// state; name invented).
const s32 STATUS_NO_HIT_SIZE = 0x2000;
const s32 STATUS_NO_CTRL = 0x40000;
const s32 STATUS_NO_PINCH = 0x80000;

// Pera types (script constants chr::PeraType_*).
enum PeraType {
    PeraType_Nothing = 0,
    PeraType_Normal = 1,
    PeraType_HaveBackModel = 2,
    PeraType_NoFlip = 3,
    PeraType_FixFront = 4,
    PeraType_3D = 5,
    // Types 6-8 have no script constant: Normal, HaveBackModel and NoFlip done by a
    // PeraCalculator (Direction::setPeraType).
    PeraType_CalcNormal = 6,
    PeraType_CalcHaveBackModel = 7,
    PeraType_CalcNoFlip = 8,
    PeraType_PaperMode = 9,
    PeraType_Hammer = 10,
    PeraType_DotMode = 11,
    PeraType_NoFlip_ForPeraDirCheck = 12,
};

// FAKE: FixFrontDir and EntryVirtualScene inline the PeraType_FixFront setup instead of calling
// setPeraType out of line (the member pointer assignment uses a GOT load there, so it came from
// this header).
inline void Direction::setFixFront(f32 angle) {
    m_FixFrontAngle = angle;
    s32 type = m_PeraType;
    m_Started = false;
    std::unique_ptr<PeraCalculator> prev = std::move(m_Pera);
    u32 flags = m_Flags;
    m_PeraType = PeraType_FixFront;
    flags = (flags & ~DIRECTION_PERA_MASK) | DIRECTION_PERA_DEFAULT;
    m_Calc = &Direction::calcFixFront;
    m_PrevPeraType = type;
    m_FlipScale = 1.0f;
    m_FlipDir = 1.0f;
    m_Flags = flags | DIRECTION_PERA_MASK;
    m_BaseFlipDir = m_FlipDir;
    m_BaseFlipScale = m_FlipScale;
}

// Bits of Chr::m_StyleFlags.
const u32 STYLE_LOCATOR_VISIBILITY = 0x1;  // chr::SetLctVisible, TrySetLctVisible
const u32 STYLE_SPEEDUP = 0x40;        // chr::EnableSpeedup
const u32 STYLE_BLINK = 0x10;          // cleared by player::EndBlink
const u32 STYLE_SLOWDOWN = 0x80;       // chr::EnableSlowdown
const u32 STYLE_BACKGROUND = 0x100;    // chr::EnableBackGroundMode
const u32 STYLE_SLIT_MODE = 0x200;     // party::IsSlitModeStyle
const u32 STYLE_SLIT_NARROW = 0x400;   // cleared with STYLE_SLIT_MODE as the slit mode ends
// FIXME: the same bit; Player::toRollModeImmediate sets it with the motion "ロールモード".
const u32 STYLE_ROLL_MODE = 0x400;
const u32 STYLE_SHIP_MODE = 0x800;     // Player::applyEntryMode, with the motion "ボートモード"
const u32 STYLE_YOSHI_RIDE = 0x1000;   // player::BeginYoshiRide
const u32 STYLE_BARREL_LIFT = 0x2000;  // player::BeginBarrelLift
const u32 STYLE_DOT = 0x4000;          // chr::EnableDotMode

// The bit of Chr::m_DrawFlags that isDrawn tests.
const u32 DRAW_FLAG_DRAWN = 0x80;
// Bits of Chr::m_DrawFlags that Access::update tests: the character offers its access (0x1000),
// is hidden (0x2000) or culled (0x4000; the names of the last two are invented).
const u32 DRAW_FLAG_ACCESS = 0x1000;
const u32 DRAW_FLAG_HIDDEN = 0x2000;
const u32 DRAW_FLAG_CULLED = 0x4000;

// Chr::m_ExistState: left out of the managers' lists.
const s32 EXIST_STATE_REMOVED = 2;

// Bits of Chr::m_HitCheckFlags (script constants chr::CHECK_FLG_*).
const u32 CHECK_FLG_PLAYER_ACCESS = 0x4;       // npc::EnableTalk, DisableTalk
const u32 CHECK_FLG_COLLISION_FLY = 0x100000;  // npc::SetEnableCollision_Fly
// The two bits npc::SetEnableCollision_BoundWeapon sets.
const u32 CHECK_FLG_COLLISION_BOUND = 0x200000;
const u32 CHECK_FLG_COLLISION_WEAPON = 0x400000;

// The number of floor material names (Chr::playMaterialSE; 0x7100ecce98).
const u32 MATERIAL_NAME_COUNT = 0x84;

// Chr::m_SurfaceMaterial values.
const s32 SURFACE_WATER = 10;
const s32 SURFACE_WATER_SORP = 0x66;

// The number of private work variables (GetPrivWork) before the script work (GetWork).
const s32 PRIV_WORK_COUNT = 8;

// A node of the characters' own type tree: each class's node points at its base class's. The
// nodes are function-local statics of each class's GetStaticType(); virtual slot 7 returns the
// node of the object's class. The class name is not known.
class ChrType {
public:
    explicit ChrType(const ChrType* parent) : m_Parent(parent) {}

    // This node is `type` or below it (the managers' lists; `this` is known not to be null).
    bool isKindOf(const ChrType* type) const {
        for (const ChrType* node = this; node != nullptr; node = node->m_Parent) {
            if (node == type) {
                return true;
            }
        }
        return false;
    }

    const ChrType* m_Parent;
};

// The node of class T, whose base class is B (NoBase for Chr): a function-local static.
// FAKE: always_inline. main has no out-of-line copy of it or of the GetStaticType functions; a unit
// with cold GetStaticType calls makes clang defer inlining it into them. Whether T's node inlines
// Chr's guard and node in its cold path instead of calling Chr::GetStaticType.
// FAKE: main does this for Player's node (Check_Door::check, Check_Bero::check) and calls it for
// the others (btl::mobj::Mobj's, fld::mobj::Mobj's); wld/fld/player/player.h specialises it.
struct NoBase;

template <class T>
struct InlinesChrNode {
    static constexpr bool value = false;
};

// FAKE: always_inline, so that it is inlined at every use, as in main.
template <class T, class B>
__attribute__((always_inline)) inline const ChrType* StaticChrType() {
    if constexpr (!InlinesChrNode<T>::value) {
        static ChrType s_Type(B::GetStaticType());
        return &s_Type;
    } else {
        static ChrType s_Type(StaticChrType<B, NoBase>());
        return &s_Type;
    }
}

// The base of the tree's root.
struct NoBase {
    static const ChrType* GetStaticType() { return nullptr; }
};

// How an emotion balloon ("!", "?") is shown (chr::Bikkuri and its variants).
enum EmotionBalloonViewType {
    EMOTION_BALLOON_VIEW_NORMAL = 0,
    EMOTION_BALLOON_VIEW_UPSIDE_DOWN = 1,
    EMOTION_BALLOON_VIEW_DEFERRED = 2,
    EMOTION_BALLOON_VIEW_FRONT = 3,
};

// The balloons EmotionBalloon::start shows.
enum EmotionBalloonType {
    EMOTION_BALLOON_BIKKURI = 0,  // "!" (Chr::bikkuri)
    EMOTION_BALLOON_HATENA = 1,   // "?" (Chr::hatena)
};

// The "!" or "?" balloon over a character (the object at Chr + 0x6b8, 0x28 bytes; the class is not
// mapped).
struct EmotionBalloon {
    // Shows balloon `type` for `frame` frames, replacing the one shown (0x7100503214).
    void start(f32 frame, s32 type, EmotionBalloonViewType view, bool deferred);
    // Turns the effect to `angle` degrees around the vertical axis, where its first emitter is
    // (provisional name; main has it only inlined, in DirectEmotionBalloonCtrl).
    void setAngle(f32 angle);

    bool m_Deferred = false;  // 0x0
    f32 m_Elapsed = 0.0f;     // 0x4: cleared by start; frames (Chr::update and DirectEmotionBalloonCtrl add the frame rate)
    f32 m_Frame = 60.0f;      // 0x8: how long the balloon stays
    eft::Handle m_Effect;     // 0x10

    // Fades the balloon's effect out (inlined in Chr's destructor; defined in chr.cpp).
    inline ~EmotionBalloon();
};
static_assert(sizeof(EmotionBalloon) == 0x28, "EmotionBalloon layout");
static_assert(offsetof(EmotionBalloon, m_Effect) == 0x10, "EmotionBalloon layout");

// The damage event script's context: stopped when the character goes (main's Chr destructor
// stops a running one; defined in chr.cpp).
class DamageEventContext : public as::ContextHandle {
public:
    using as::ContextHandle::operator=;
    inline ~DamageEventContext();
};

// The effects of the "!" balloon for the views 1 to 3 (0x7100ed2970; relocated pointers, the names
// are not read yet).
extern const char* const s_BikkuriEffects[3];

// The name of the model file for `name` (0x7100417570).
std::string FindModelName(const std::string& name);

// An event sent to a character (Chr::onEvent): the event object and its type
// (color::SetBadgeColor sends a color::OnSetBadgeColor).
struct ChrEvent {
    const void* data;            // 0x0
    const std::type_info* type;  // 0x8

    // The event as a `T`, or null when it is another type.
    template <typename T>
    const T* get() const {
        return type == &typeid(T) ? static_cast<const T*>(data) : nullptr;
    }
};
static_assert(sizeof(ChrEvent) == 0x10, "ChrEvent layout");
static_assert(offsetof(ChrEvent, type) == 0x8, "ChrEvent layout");

class Chr : public nn::util::IntrusiveListBaseNode<Chr>, public Param, public Object {
public:
    // 0x710040f238: a character of `owner` with the model data `data`.
    Chr(Owner* owner, void* data);
    virtual ~Chr();
    virtual void attach();             // slot 2 (0x7100410f6c): forwards to the object at 0x6a8
    virtual void updateVisibility();   // slot 3 (0x7100410f80)
    virtual void updateBefore();       // slot 4 (0x7100411728)
    virtual void updateMove();         // slot 5 (0x7100411cd8)
    virtual void updateHit();          // slot 6 (0x7100412df8)
    // Slot 7 (0x710041d498): the node of the object's class in the type tree (a ChrType).
    virtual void* getDefaultParam();
    virtual void onUpdateBegin();      // slot 8 (0x71004151f8): empty
    // Slot 9 (0x7100411a28): empty; the partner and the player pass a badge colour change to
    // their slit models.
    virtual void onEvent(const ChrEvent& event);
    virtual void updateChildren();     // slot 10 (0x7100411a2c)
    // The id scripts know the character by; the base returns m_Name (slot 11, 0x71004151fc).
    virtual const char* getId();
    virtual void updateShadow();       // slot 12 (0x7100415204)
    virtual f32 getFaceAngle();        // slot 13 (0x7100416940)
    virtual bool isHidden();           // slot 14 (0x7100416bd8): !m_Visible
    virtual bool isActive();           // slot 15 (0x7100416be8)
    virtual bool isVisible();          // slot 16 (0x7100416cd0)
    virtual void show();               // slot 17 (0x7100416cd8): npc::Show
    virtual void hide();               // slot 18 (0x7100416ce4): npc::Hide
    virtual void setHouseOut();        // slot 19 (0x7100416cec)
    virtual void clearHouseOut();      // slot 20 (0x7100416cf8)
    virtual bool isHouseOut();         // slot 21 (0x7100416d00)
    virtual void setPos(f32 x, f32 y, f32 z);  // slot 22 (0x7100416d08)
    virtual f32 getPosX();             // slot 23 (0x710040d3e0)
    virtual f32 getPosY();             // slot 24
    virtual f32 getPosZ();             // slot 25
    virtual f32 getCenterX();          // slot 26 (0x710040d3f8)
    virtual f32 getCenterY();          // slot 27: y + 1
    virtual f32 getCenterZ();          // slot 28
    virtual void onPosSet();           // slot 29 (0x710040d418): empty
    virtual f32 getHitOffsetY();       // slot 30: 0
    virtual f32 getHitOffsetZ();       // slot 31: 0
    virtual bool isWalkSpeed();        // slot 32 (0x7100416ea8): move speed <= run speed
    virtual void updateDisp();         // slot 33 (0x7100417364)
    virtual void updateModelSrt();     // slot 34 (0x71004173ac)
    virtual void updateModelAnime();   // slot 35 (0x71004176fc)
    virtual void updateDispModel(bool on);  // slot 36 (0x7100417bcc)
    virtual void setHitActive(bool active);  // slot 37 (0x7100417f44)
    virtual void updateHitShape();     // slot 38 (0x7100417fa8)
    virtual void playInSE();           // slot 39 (0x71004180a8): tests m_InSE
    virtual void playOutSE();          // slot 40 (0x71004181a8): tests m_OutSE
    // Whether a footstep of the model's sound signal is due (slot 41, 0x71004182a8).
    virtual bool isFootstepsTiming();
    // Slot 42 (0x7100418344): runs `event` on the model loads.
    virtual void notifyEvent(const std::function<void(ModelCtrl&)>& event);
    virtual void checkHit(void* result, bool react);  // slot 43 (0x710041910c)
    virtual void updateHitAfter();     // slot 44 (0x7100419df8)
    // The collision kinds the character's segment tests use (slot 45, 0x710041a044): none.
    virtual u64 getCollisionMask();
    virtual void setHitSize(const math::Vec3& size);  // slot 46 (0x710041a04c): chr::SetHitSize
    virtual void setSeparateHammerHit(bool enable);  // slot 47 (0x710041a0ac)
    virtual math::Vec3 getHammerHitSize();            // slot 48 (0x710041a0b8)
    virtual void setHammerHitSize(const math::Vec3& size);  // slot 49 (0x710041a0f0)
    virtual math::Vec3 getHammerHitOffsetPos();       // slot 50 (0x710041a184)
    virtual void setHammerHitOffsetPos(const math::Vec3& pos);  // slot 51 (0x710041a1a4)
    virtual bool isSeparateHammerHit();               // slot 52 (0x710041a238)
    virtual void setCheckToHitMap(bool enable);       // slot 53 (0x710041a240)
    virtual void setCheckToHitMapUpper(bool enable);  // slot 54
    virtual void setCheckToHitMapLower(bool enable);  // slot 55
    virtual void setCheckToHitMapSide(bool enable);   // slot 56
    // Whether the character collides with the map at all, and with each side (slots 57-60).
    virtual bool isCheckToHitMap();       // slot 57 (0x710041a2c0)
    virtual bool isCheckToHitMapUpper();  // slot 58 (0x710041a32c)
    virtual bool isCheckToHitMapLower();  // slot 59 (0x710041a398)
    virtual bool isCheckToHitMapSide();   // slot 60 (0x710041a404)
    virtual void setCheckMapWaterSurface(bool enable);  // slot 61 (0x710041a470)
    virtual bool isCheckMapWaterSurface();              // slot 62
    virtual void setCheckMapAdhere(bool enable);        // slot 63 (0x710041a484)
    virtual bool isCheckMapAdhere();                    // slot 64
    virtual bool isPlayer();           // slot 65 (0x710041a498): false
    virtual bool isParty();            // slot 66: false
    virtual void onEncount();          // slot 67: empty
    virtual void forceHitMapFoot(bool on);  // slot 68 (0x710041a4a0): chr::ForceHitMapFoot
    virtual void setupHitObj();        // slot 69 (0x710041a4e4)
    virtual bool isBeginSlitMode();  // slot 70: false (the player: beginning the slit mode)
    virtual bool isEndSlitMode();    // slot 71: false (the player: ending it)
    virtual bool isSlitMode();       // slot 72: false (the player: in it, neither)
    virtual bool isRollMode();       // slot 73: false
    virtual bool isModeDirLeft();    // slot 74: false (the player: facing left in those modes)
    virtual void onAnimeEvent(s32 event);  // slot 75 (0x710041a7ac)
    virtual void onRemove();           // slot 76: empty
    virtual bool isDrawn();            // slot 77 (0x710041b5d4)
    virtual bool isCulled();           // slot 78 (0x710041b5e0)
    virtual math::Vec3 getPos();       // slot 79 (0x710041b5e8)
    virtual void* getKeyControl();     // slot 80 (0x710041d4ec): null
    // Slots 81 and 82: start the talk animation `name` (TalkAnim::start, TalkAnim::startLoop) when
    // the character has one, else play the animation (changeAnime on channel 0).
    virtual void startTalk(const char* name);      // slot 81 (0x710041c3ac)
    virtual void startTalkLoop(const char* name);  // slot 82 (0x710041c3dc)
    virtual bool hasTalkAnime(const char* name);  // slot 83 (0x710041c40c): the model has the animation
    virtual f32 getModelAlpha();       // slot 84 (0x710041c420)
    virtual f32 getModelFrame();       // slot 85 (0x710041c47c)

    static const ChrType* GetStaticType() { return StaticChrType<Chr, NoBase>(); }

    // The model fade (chr::StartModelFadeIn, StartModelFadeOut, SetModelFadeToDefault).
    void startModelFadeIn();       // 0x710041cbe8
    void startModelFadeOut();      // 0x710041cf80
    void setModelFadeToDefault();  // 0x710041d350

    // Plays the sound effect `flagName` (with the voice `name`) from the character's actor, when
    // its sound effects are on (0x7100416ebc, 0x7100416fa0); stops the voice `name` (0x710041708c).
    snd::VoiceHandle playSE(const char* flagName, f32 vol, f32 fade);
    snd::VoiceHandle playSE(const char* name, const char* flagName, f32 vol, f32 fade);
    // The effect (0x710041e480) and the sound (0x710041e890) `name` made for the floor
    // `material`: the first of the names built from `name`, `suffix`, the material, the floor
    // `attribute`, the `style` and the map that the resources have, else `name` itself. `follow`
    // makes the effect follow `mtx`; `ray` marks the voice as the character's.
    eft::Handle playMaterialEffect(const char* name, const char* suffix, u32 material,
                                   const math::Mtx43* mtx, const char* attribute, const char* style,
                                   bool follow);
    snd::VoiceHandle playMaterialSE(const char* name, const char* suffix, u32 material, bool ray,
                                    f32 vol, f32 lpf);
    void stopSE(const char* name);

    // Shows the "!" (0x710041bb94) or "?" (0x710041bed0) balloon over `chr` for `frame` frames.
    // Static: the natives keep the call for a null character (a member call would let the
    // compiler assume `this` is not null).
    static void bikkuri(Chr* chr, EmotionBalloonViewType view, f32 frame);
    static void hatena(Chr* chr, EmotionBalloonViewType view, f32 frame);

    // The position of the model's locator `name`; false when it has none (0x710041a830).
    bool getLocatorPos(math::Vec3* pos, const char* name);

    // The talk animation's state, created on first use.
    TalkAnim* getTalkAnim() {
        if (m_TalkAnim == nullptr) {
            TalkAnim* old = m_TalkAnim;
            m_TalkAnim = new TalkAnim();
            delete old;
        }
        return m_TalkAnim;
    }

    // The wind sway, created on first use.
    Wind* getWind() {
        if (m_Wind == nullptr) {
            m_Wind.reset(new Wind("Chara"));
        }
        return m_Wind.get();
    }

    // Records that the position was changed this frame (sys::g_Counter): counts the frames in
    // which it changed, skipping 0.
    void markPositionChanged() {
        if (m_PosChangeCount == 0) {
            m_PosChangeCount = 1;
        } else if (m_PosChangeFrame != sys::g_Counter) {
            if (++m_PosChangeCount == 0) {
                m_PosChangeCount = 1;
            }
        } else {
            return;
        }
        m_PosChangeFrame = sys::g_Counter;
    }

    // The base isCheckToHitMap (inlined into the overrides): the map collision is not turned
    // off, and the character rides on nothing that carries it.
    bool checksHitMap() const {
        if (m_HitMapDisabled) {
            return false;
        }
        Ride* ride = m_Ride;
        if (ride != nullptr && ride->chr.get() != nullptr && !ride->keepHitMap) {
            return false;
        }
        return !(m_StatusFlags & STATUS_NO_HIT_MAP);
    }

    // The motion's name, or null when there is none.
    const char* getMotionName() const {
        return m_ModelLoads.m_MotionName.empty() ? nullptr : m_ModelLoads.m_MotionName.c_str();
    }

    void setHouseId(const std::string& id) { m_HouseId = id; }
    void setHelpLabel(const std::string& label) { m_HelpLabel = label; }

    void disableBackFace();  // 0x71004162c0
    void enableBackFace();   // 0x71004165fc
    // Defined in src/wld/chr/chr.cpp; the game has no out-of-line copy.
    void setImageFlip(bool flip);

    Access* createAccess();                                 // 0x710041b5f4
    void setAccessBalloonType(s32 type, s32 subType);       // 0x710041b6f4
    void setAccessLimit(f32 min, f32 max);                  // 0x710041b84c
    void setAccessBalloonOffsRate(f32 rate);                // 0x710041b964
    void setAccessBalloonOffsHeight(f32 height);            // 0x710041ba7c
    // 0x7100412b00: rebuilds the collision and access shapes after their sizes changed.
    void refreshHitShape();

    // The material under the character's feet: the water surface, else the lower map check's or the
    // map's (chr::GetFootCollisionMaterial, hit::GetFootMaterial).
    u32 getFootMaterial() {
        if (m_SurfaceFound) {
            return m_SurfaceMaterial;
        }
        if (isCheckToHitMapLower()) {
            return m_HitFootMaterials[1];
        }
        if ((m_StatusFlags & STATUS_NO_FOOT_MATERIAL_MASK) != 0) {
            return 0;
        }
        return m_HitFootMaterials[0];
    }

    // 0x7100419dfc: moves what is attached to the character after its position changed.
    void updateAttached();

    // 0x710041a8d0: refreshes the character's placement after its ride changed (chr::ClearFollow).
    void updateRide();

    // 0x71004183e4: plays the animation `name` on channel `index` (chr::ChaseLoopInit, the jump
    // natives).
    s32 changeAnime(const char* name, s32 index, f32 blend, bool force, bool keepFrame);
    // 0x7100418370: makes `name` the motion (m_MotionName) when the character has animations
    // and it differs; whether it changed (msg::Message::stateScroll).
    bool changeMotion(const char* name);

    // The animation on channel `index` of the model (the character's natives chr::GetAnimeFrame,
    // IsAnimeEnd, ...). Without a frame control: frame and end frame 0, and the animation ended.
    f32 getAnimeFrame(s32 index);        // 0x71004188e0
    void setAnimeFrame(f32 frame, s32 index);  // 0x710041893c
    bool isAnimeEnd(s32 index);          // 0x7100418a14
    bool isAnimeLoopTiming(s32 index);   // 0x7100418a84
    f32 getAnimeEndFrame(s32 index);     // 0x7100418ae4

    // 0x7100415b9c: turns the character to m_Dir, at once when `direct` (chr::SetDir, Look).
    void applyDir(bool direct, bool);

    // The camera's angle around the character's model (0x7100415ac0), turning to it (0x7100415aec)
    // and the camera's side vector (0x71004169fc).
    f32 getCameraAngle();
    void setDirFromCamera(bool finish);
    math::Vec3 getCameraSideVec();
    // The model styles of the back (0x710041680c) and without a back model (0x71004164c0).
    void selectBackModel();
    void selectNoBackModel();
    // Pauses the animations of `sub` (a slit model) under the character's system flags
    // (0x71004110b4).
    void applySystemFlag(const ModelCtrl* sub);
    void updatePlayerActionCount();  // 0x7100411198
    void updateBomBreath();          // 0x71004114d8
    void updateHitShapeMtx();        // 0x7100412cd4
    // 0x7100414b58: the "access" part from `shape` (a box when `box`).
    void setupAccessShape(const AccessShape& shape, bool box);
    // The effect `label` at the character, `offset` away (0x7100417120), or at `offset`
    // (0x7100417270); the footstep effect `label` (0x71004177dc).
    eft::Handle entryEffect(const char* label, const math::Vec3& offset);
    eft::Handle entryEffectAtPos(const char* label, const math::Vec3& offset);
    eft::Handle entryFootstepEffect(std::string_view label);
    const char* getMotionAnimeName(const char* name);    // 0x7100418968
    void changeLightAnime(const char* name, s32 index);  // 0x7100418b40
    // `obj` is the character's collision object (CollisionStep::updatePositions passes it in x1);
    // the body never reads it.
    void updatePosition(collision::object::ObjRoot* obj);  // 0x7100418bac
    // Records what the hit shape touched this frame: m_DrawFlags, m_HitChr and m_HitChrs, then
    // updateHit (0x7100418cfc; name invented). `obj` is the character's collision object
    // (CollisionWorld::update passes it in x1, as for updatePosition); the body never reads it.
    void updateHitChr(collision::object::ObjRoot* obj);
    void setGroundPart(u32 part);                        // 0x710041a680
    void applyRideMtx();                                 // 0x710041a9f4
    void updateFollowChain();                            // 0x710041ae3c
    // 0x710041b078: rides `target` as `param` says (chr::SetFollow).
    void setFollow(const ChrHandle& target, const FollowParam& param);
    u32 getFollowDepth(u32 level);                       // 0x710041b424
    void setWorkCount(s32 count);                        // 0x710041c20c
    // 0x710041c4e4: the hit size from the bounds of `mesh` when none was given.
    void fitHitSizeToModel(const collision::mesh::MeshData* mesh);
    // Pushes the character and `other` apart (0x710041c7a0), or the party apart (0x710041ca80).
    void correctOverlap(Chr* other, f32 range, f32 scale, bool onlyInEvent, bool half, bool force);
    void correctOverlapParty(bool a, f32 range, f32 push, bool b, bool c, bool checkMode);

    // Param members (0x20..0x6a8) live in Param above.
    Owner* m_Owner;  // 0x6a8: what the character belongs to (attach() forwards to it)
    bool m_UpdateEnabled;  // 0x6b0: the NPC runs the base updateBefore and updateChildren
    u8 pad_6b1[0x6b8 - 0x6b1];
    EmotionBalloon m_EmotionBalloon;  // 0x6b8 (Chr::bikkuri, hatena)
    // The collision mesh of the map the character is in (collision::hit::CheckBranch).
    std::shared_ptr<collision::mesh::MeshData> m_MapMesh;  // 0x6e0
    std::unique_ptr<SyncBones> m_SyncBones;                // 0x6f0
    char m_Name[0x40];  // 0x6f8
    // 3 from the constructor; the managers' character lists (chr::Manager::getChrList,
    // party::Manager::getActivePartyList) leave out EXIST_STATE_REMOVED.
    s32 m_ExistState;  // 0x738
    u8 pad_73c[0x740 - 0x73c];
    // The model, its style, animations and motion (m_ModelLoads.m_Model at 0x7d0,
    // m_ModelLoads.m_ModelStyle at 0x800, m_ModelLoads.m_MotionName at 0x870).
    ModelCtrl m_ModelLoads;  // 0x740
    Direction m_Direction;  // 0x8a0
    // FIXME: the swing (PrBase, 0x50 bytes) starts here and overlaps the bounce members below;
    // only its two lists are members, so the destructor frees them in main's place.
    struct PrBaseLists {
        std::vector<gfx::models::DefaultObj*> m_Models;  // 0x00
        std::vector<PrBase::Bone> m_Bones;               // 0x18
    } m_PrBaseLists;
    PrBase& getPrBase() { return *reinterpret_cast<PrBase*>(&m_PrBaseLists); }
    // The squash of the model as the character lands (set by updateBefore and the partner's
    // Landing and Stay states from player::g_MoveWork; the names are ours).
    f32 m_BounceTime;     // 0x958
    f32 m_BounceScaleX;   // 0x95c
    f32 m_BounceScaleY;   // 0x960
    u8 pad_964[0x968 - 0x964];
    f32 m_BounceFrame;    // 0x968
    f32 m_BounceSpeed;    // 0x96c
    bool m_Bouncing;      // 0x970
    bool m_BounceLoop;    // 0x971
    bool m_BounceEnabled; // 0x972
    u8 pad_973[0x978 - 0x973];
    bool m_WasPeraEnd;    // 0x978
    u8 pad_979[0x984 - 0x979];
    u32 m_StatusFlags;  // 0x984 (chr::STATUS_*)
    u32 m_StyleFlags;   // 0x988 (STYLE_*)
    u32 m_AttributeFlags;  // 0x98c (chr::ATTR_*)
    u32 m_HitResultFlags;  // 0x990 (chr::CheckHits)
    u32 m_HitCheckFlags;  // 0x994 (chr::CHECK_FLG_*)
    u32 m_ReactionFlags;  // 0x998
    u32 m_FollowFlags;  // 0x99c: bit 26 is cleared by chr::ClearFollow
    Jump m_Jump;  // 0x9a0 (isCulled reads its `falling`)
    bool m_DamageEventStarted;  // 0x9c8: a damage reaction was started (the party damage* functions)
    u8 pad_9c9[0x9cc - 0x9c9];
    s32 m_DamageEventCount;     // 0x9cc
    DamageEventContext m_DamageEvent;  // 0x9d0: the damage event script (party::SetDamageEvent)
    ChrHandle m_DamageHitChr;       // 0x9e8
    u8 pad_a08[0xa10 - 0xa08];
    // The bound lives in a buffer of 8-byte words (0xa10) and is reached through a cast: main
    // addresses its members at odd multiples of 4 from the buffer's start and the others from
    // the character.
    union {
        u64 m_BoundBuffer[sizeof(Bound) / sizeof(u64)];
        Flight m_Flight;  // 0xa10 (_FlyPos)
    };
    Bound& getBound() { return *reinterpret_cast<Bound*>(m_BoundBuffer); }
    bool m_GetPlayerAction;  // 0xab0
    u8 pad_ab1[0xab4 - 0xab1];
    s32 m_PlayerActionCounts[PLAYER_ACTION_COUNT_MAX];  // 0xab4
    f32 m_PlayerActionLastDir;                          // 0xad8
    bool m_PlayerActionHammerHeld;                      // 0xadc
    bool m_PlayerActionJumpHeld;                        // 0xadd
    bool m_PlayerActionDirHeld;                         // 0xade
    u8 pad_adf;
    std::unique_ptr<Target> m_CamTarget;  // 0xae0: what the camera follows (cam::SetRoadTargetChr)
    Tail* m_Tail;  // 0xae8 (owned: m_TailOwner frees it) (party::VivianTailOn)
    [[no_unique_address]] TailOwner m_TailOwner;  // no storage
    HitShape* m_HitShape;  // 0xaf0
    HitObject* m_HitObject;  // 0xaf8
    bool m_FollowsHit;    // 0xb00: moves with its hit shape (updatePosition)
    bool m_MoveByOwner;   // 0xb01: moved by its owner, not by itself (updatePosition)
    u8 pad_b02[0xb08 - 0xb02];
    Access* m_Access;      // 0xb08 (chr::CreateAccess)
    s32 m_AccessDirType;   // 0xb10
    u8 pad_b14[0xb18 - 0xb14];
    ActionScripts m_ActionScripts;  // 0xb18
    as::Variable** m_Works;  // 0xc58: PRIV_WORK_COUNT private variables, then the script's
    s32 m_WorkCount;         // 0xc60
    u8 pad_c64[0xc68 - 0xc64];
    snd::Handle m_SoundActor;    // 0xc68: the sound actor its voices play from (chr::PlaySE)
    bool m_HidingSE;             // 0xc78 (chr::EnableHidingSE, DisableHidingSE)
    bool m_ForceDir;             // 0xc79
    bool m_HitMapDisabled;       // 0xc7a: no collision with the map at all
    bool m_StateReady;           // 0xc7b: state changes run at once (else an NPC keeps the request)
    bool m_Visible;              // 0xc7c (show, hide, isHidden)
    bool m_HouseOut;             // 0xc7d (setHouseOut, clearHouseOut, isHouseOut)
    bool m_ForceShowEffect;      // 0xc7e
    bool m_DisableDistanceHide;  // 0xc7f
    bool m_DistanceHidden;       // 0xc80: hidden by its distance from the camera
    u8 pad_c81;
    bool m_DistErased;           // 0xc82
    bool m_FollowHidden;         // 0xc83
    u8 pad_c84[0xc88 - 0xc84];
    std::unique_ptr<Wind> m_Wind;  // 0xc88
    std::unique_ptr<StyleMode> m_Pera;  // 0xc90
    std::unique_ptr<Footprints> m_Footprints;  // 0xc98
    u8 pad_ca0[0xcac - 0xca0];
    bool m_UnkCAC;  // 0xcac: cleared in Npc::entry; tested in Chr::updateHit
    u8 pad_cad[0xcb0 - 0xcad];
    snd::Handle m_SoundTrigger;  // 0xcb0 (chr::SoundTriggerSetString)
    // The sound action set it takes (snd::GogoS::PrepareField gives Mario his map's).
    snd::Handle m_SoundAction;  // 0xcc0
    // Set by the field item's constructor after setWorkCount.
    bool m_UseWorkCount;  // 0xcd0
    u8 pad_cd1[0xcdc - 0xcd1];
    bool m_LockLook;             // 0xcdc: chr::LockLook, UnlockLook
    u8 pad_cdd[0xce0 - 0xcdd];
    math::Vec3 m_LockLookPos;    // 0xce0: the position chr::LockLook keeps the character facing
    ChrHandle m_LockLookTarget;  // 0xcf0: the character chr::LockLook keeps it facing
    bool m_WasWalkSpeed;                 // 0xd10
    bool m_WasFlowAttr;                  // 0xd11
    u8 pad_d12[0xd18 - 0xd12];
    snd::Handle m_LoopSEHandle;          // 0xd18
    eft::Handle m_LoopEffectHandle;      // 0xd28
    eft::Handle m_LoopStopEffectHandle;  // 0xd40
    u8 pad_d58[0xd60 - 0xd58];
    math::Mtx43 m_EffectMtx;      // 0xd60: where the footstep effect is placed (entryFootstepEffect)
    std::string m_LoopEffectAttr;  // 0xda0
    std::string m_EffectLctName;  // 0xdb8
    f32 m_BlendFrame;             // 0xdd0
    f32 m_BlendDuration;          // 0xdd4
    s32 m_BlendCh;                // 0xdd8 (chr::SetBlendCh)
    bool m_CheckGroundShadow;     // 0xddc
    bool m_OverrideMaterialSet;   // 0xddd
    u8 pad_dde[0xde0 - 0xdde];
    Ride* m_Ride;  // 0xde0: what the character rides on, or null
    u8 pad_de8;
    bool m_Ridden;  // 0xde9: a character rides this one (Ride::attach, detach)
    union {
        bool m_FollowUpdated;  // 0xdea
        bool m_RideMoved;      // 0xdea
    };
    bool m_RideFadeOut;  // 0xdeb
    u8 pad_dec[0xdf0 - 0xdec];
    // The rides of the characters riding this one.
    Ride* m_Riders[32];  // 0xdf0
    TalkAnim* m_TalkAnim;  // 0xef0 (chr::SetupTalk*; owned, deleted by the destructor body)
    s32 m_HitMoveReaction;        // 0xef8 (chr::HIT_MOVE_REACTION_*)
    bool m_BomBreath;             // 0xefc
    u8 pad_efd[0xf00 - 0xefd];
    f32 m_BomBreathTimer;         // 0xf00
    u8 pad_f04[0xf08 - 0xf04];
    eft::Handle m_BomBreathEffect;  // 0xf08
};
static_assert(offsetof(Chr::PrBaseLists, m_Bones) == 0x18, "Chr::PrBaseLists layout");

// Kept (possibly original): the nodes are reached through the GOT, as when another unit defines them; the
// instantiations are in src/wld/chr/chr_handle.cpp and src/wld/fld/handles.cpp.
extern template const ChrType* StaticChrType<Chr, NoBase>();

// `chr` as a T, or null when it is null or of another class (T::GetStaticType() is its node).
template <class T>
inline T* DynamicCast(Chr* chr) {
    if (chr == nullptr) {
        return nullptr;
    }
    const ChrType* type = static_cast<const ChrType*>(chr->getDefaultParam());
    const ChrType* target = T::GetStaticType();
    // The first node is never null, so only the parent links are tested.
    if (type != target) {
        do {
            type = type->m_Parent;
        } while (type != nullptr && type != target);
        if (type == nullptr) {
            return nullptr;
        }
    }
    return static_cast<T*>(chr);
}

static_assert(offsetof(Chr, m_DrawFlags) == 0x214, "Chr layout");
static_assert(offsetof(Chr, m_ModelLoads) == 0x740, "Chr layout");
static_assert(offsetof(Chr, m_Direction) == 0x8a0, "Chr layout");
static_assert(offsetof(Chr, m_ActionScripts) == 0xb18, "Chr layout");
static_assert(offsetof(Chr, m_LoopSEHandle) == 0xd18, "Chr layout");
static_assert(offsetof(Chr, m_LoopEffectHandle) == 0xd28, "Chr layout");
static_assert(offsetof(Chr, m_LoopStopEffectHandle) == 0xd40, "Chr layout");
static_assert(offsetof(Chr, m_LoopEffectAttr) == 0xda0, "Chr layout");
static_assert(offsetof(Chr, m_CheckGroundShadow) == 0xddc, "Chr layout");
static_assert(offsetof(Chr, m_OverrideMaterialSet) == 0xddd, "Chr layout");
static_assert(sizeof(TailOwner) == 1, "no storage in Chr (no_unique_address)");

inline ChrHandle& ChrHandle::operator=(const ChrHandle& h) {
    assign(h.get());
    return *this;
}

// Frees the owning character's tail (see TailOwner).
inline TailOwner::~TailOwner() {
    Chr* chr = reinterpret_cast<Chr*>(reinterpret_cast<char*>(this) - offsetof(Chr, m_TailOwner));
    Tail* tail = chr->m_Tail;
    chr->m_Tail = nullptr;
    delete tail;
}

// Calls `func` with each of the character's render objects, making each the current one in turn
// (nothing when `chr` is null; 0x7100510ec0).
void ForEachModel(Chr* chr, const std::function<void(gfx::models::DefaultObj*)>& func);

// The model setups' helpers (NPC entry, partner init, item setup, battle unit models): the
// reflection drawn after the scene (0x7100510fb0; the item's, switched off, 0x71005114e0), the
// paper shadow (0x71005115c0) and the field's versions of the "_MM"/"_DM" textures (0x7100511820).
void SetupAfterReflection(Chr* chr, const char* kind, size_t category, s32 priority, s32 flags);
void SetupItemAfterReflection(Chr* chr);
void EnablePeraShadow(Chr* chr, bool castShadow);
void SetupMapTextures(Chr* chr);

// FAKE: helpers with the bodies of the chr/npc natives kept out of line in another unit, so that
// ThinLTO inlines them only at the link, after the native's handle lookup (its null path stays in
// front of their accesses). Direction::finishTurn (chr::FinishPera) and the animation slot teardown
// (chr::DestroyAnime) are in pera_calculator_have_back_model.cpp; the paused-script test
// (npc::IsPausedAction) in pera_calculator_no_flip_for_pera_dir_check.cpp.
void FinishDirectionTurn(Direction& direction);
void DestroyModelAnime(ModelCtrl& ctrl, s32 index);
bool IsActionPaused(const ActionScripts* actions);

}  // namespace chr
}  // namespace wld
