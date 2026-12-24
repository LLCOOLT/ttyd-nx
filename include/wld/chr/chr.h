#pragma once

// A character: anything that stands and moves in the world (players, partners, NPCs, map objects, items, maps). Its
// bases are the node in its manager's list, its parameters (wld::chr::Param) and the object that handles name
// (wld::Object). Offsets in the comments are from the character.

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
#include "collision/object/obj_root.h"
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
#include "wld/fld/data.h"

namespace wld {
namespace chr {
class SyncBones;
}  // namespace chr
}  // namespace wld
#include "wld/handle.h"
#include "wld/res/manager.h"
#include "wld/res/res.h"

/** The map's octree (global/c_tree_wii_u.h); HitObj walks it. */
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

/** The character as a camera target (include/wld/cam/target.h). */
class Target;
class Chr;

/** Pera types (script constants chr::PeraType_*). */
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

// Bits of Direction::m_Flags.
// Bits 5-8 are cleared and set again by setPeraType (the types that turn by flipping set them all).
const u32 DIRECTION_PERA_MASK = 0x1e0;
const u32 DIRECTION_PERA_DEFAULT = 0x180;
// Without a pera calculator, the model is flipping (chr::IsDoingPeraFlip); update also records m_ViewSide.
const u32 DIRECTION_PERA_FLIP = 0x20;
const u32 DIRECTION_FIX_PERA_DIR = 0x400000;  // chr::IsFixPeraDir
// Bits 0-4 are cleared at the start of every update.
const u32 DIRECTION_FRAME_MASK = 0x1f;
const u32 DIRECTION_CHECK_VIEW_SIDE = DIRECTION_PERA_FLIP;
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
// The model style follows the side shown (Chr::applyDir).
const u32 DIRECTION_STYLE_BY_SIDE = 0x40;
const u32 DIRECTION_CORRECT_ANGLE = 0x800000;  // the target angle leans by m_CorrectAngle
// Without a pera calculator, the side shown follows m_Angle rather than the flip (isLeft).
const u32 DIRECTION_SIDE_FROM_ANGLE = 0x200000;
// Cleared whenever a direction is set (chr::SetDir, Look).
const u32 DIRECTION_DIR_OVERRIDE = 0x2000000;

/** Which way a character faces and how its paper model turns there. */
class Direction {
public:
    /** Whether the model shows its left side. */
    bool isLeft() const;
    /** Whether the side the model turns to is a left one. */
    bool isTargetLeft() const;
    /** The target angle lies past a half turn: below 0, or between 360 and 720. */
    bool isTargetTurned() const {
        f32 angle = m_TargetAngle;
        bool turned = angle < 0.0f;
        if (angle > 360.0f) {
            turned = angle < 720.0f;
        }
        return turned;
    }
    /** The paper turn has ended: within 10 degrees of its target (chr::WaitPeraEnd). */
    bool isPeraEnd() const;
    /** Whether the paper turn has ended, as isPeraEnd, for the calc functions. */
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
    /**
     * How the paper character turns (chr::SetPeraType; btl::unit::SetPeraTypeNothing passes
     * PERA_TYPE_NOTHING).
     */
    void setPeraType(s32 type);
    f32 calcFlipTarget(f32 angle, const f32* sideAngles) const;
    /**
     * The front face shows: the calculator's side is 0, 1 or 4; a fixed front has the view in
     * front; otherwise the flip direction is positive.
     */
    bool isFrontFace() const {
        if (PeraCalculator* pera = m_Pera.get()) {
            return pera->getSide() == 1 || pera->getSide() == 0 || pera->getSide() == 4;
        }
        if (m_PeraType == PeraType_FixFront) {
            return (m_Flags & DIRECTION_FRONT) != 0;
        }
        return m_FlipDir > 0.0f;
    }
    /** Records the face the model turned to (DIRECTION_FACE_MASK). */
    void setFaceSide(u32 face) { m_Flags = (m_Flags & ~DIRECTION_FACE_MASK) | face; }
    /** The flip or the face changed this frame (DIRECTION_FLIP_MASK, DIRECTION_FACE_MASK). */
    // FAKE: the cast reads only the low byte of m_Flags, so that this test isn't joined with the next one of
    // DIRECTION_FRONT.
    bool isFlipChanged() const { return (*reinterpret_cast<const u8*>(&m_Flags) & 0xf) != 0; }
    void updateBackFlip();
    void stepTurn();
    /** Ends the turn at the target angle. */
    void finishTurn() {
        if (m_Pera != nullptr) {
            m_Pera->finish();
        }
        m_Angle = m_TargetAngle;
    }
    /** Records the side the flip turned to (DIRECTION_FLIP_MASK). */
    void setFlipSide(u32 side) { m_Flags = (m_Flags & ~DIRECTION_FLIP_MASK) | side; }
    /** Moves the angle by `angle` on a frame that steps. */
    void turn(f32 angle) { m_Angle += m_FrameStep * angle; }
    /** The side a model at `angle` from the camera shows. */
    u32 calcSide(f32 angle) const;
    /** Sets the flip from the angle's and the target angle's sides. */
    void updateFlip();
    /**
     * One frame of the turn: runs the calculator or m_Calc for the frames that passed. `chr` is the character
     * turned.
     */
    void update(Chr* chr, const math::Vec3& pos, f32 camDir, f32 dir, f32 viewAngle, const math::Vec3& view,
                bool fixPeraDir, bool paused);

    // One frame of the turn for the pera types without a PeraCalculator (Direction::m_Calc): called with the
    // camera's and the character's directions, the character's position and the camera's view.
    using CalcFunc = void (Direction::*)(f32 camDir, f32 dir, f32 viewAngle, const math::Vec3& pos,
                                         const math::Vec3& view, bool fixPeraDir);
    /** PeraType_Nothing: the model faces the character's direction itself. */
    void calcNothing(f32 camDir, f32 dir, f32 viewAngle, const math::Vec3& pos,
                     const math::Vec3& view, bool fixPeraDir);
    /** PeraType_Normal: the paper turns about its middle until it shows the side of the character's direction. */
    void calcNormal(f32 camDir, f32 dir, f32 viewAngle, const math::Vec3& pos,
                    const math::Vec3& view, bool fixPeraDir);
    /** PeraType_HaveBackModel: the same with a front and a back for each side, over two whole turns. */
    void calcHaveBackModel(f32 camDir, f32 dir, f32 viewAngle, const math::Vec3& pos,
                           const math::Vec3& view, bool fixPeraDir);
    /** PeraType_NoFlip: the model only keeps facing the camera. */
    void calcNoFlip(f32 camDir, f32 dir, f32 viewAngle, const math::Vec3& pos,
                    const math::Vec3& view, bool fixPeraDir);
    /** PeraType_FixFront: the paper faces m_FixFrontAngle and not the camera. */
    void calcFixFront(f32 camDir, f32 dir, f32 viewAngle, const math::Vec3& pos,
                      const math::Vec3& view, bool fixPeraDir);
    /** PeraType_3D: a solid model that turns to the character's direction by at most m_CorrectAngleMax a step. */
    void calc3D(f32 camDir, f32 dir, f32 viewAngle, const math::Vec3& pos,
                const math::Vec3& view, bool fixPeraDir);
    /** Makes the type PeraType_FixFront with `angle`; m_PrevPeraType keeps the type before. */
    void setFixFront(f32 angle);

    s32 m_PeraType;   // 0x0 (PeraType_*; chr::GetPeraType)
    s32 m_PrevPeraType;  // 0x4: the type chr::FixFrontDir replaced (UnfixFrontDir restores it)
    // The side shown (0-5, as PeraCalculator's): from calcSide, or the calculator's.
    u32 m_Side;       // 0x8
    u32 m_Flags;      // 0xc (DIRECTION_*)
    f32 m_TargetAngle;  // 0x10: the angle the model turns to (chr::FinishPera copies it to m_Angle)
    f32 m_TargetOffset;  // 0x14: added to the target angle of a model with a back face
    f32 reserved_18[6];  // 0x18: an angle for each side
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

// Direction::setPeraType: no paper turning.
const s32 PERA_TYPE_NOTHING = 0;

struct HitObj;
struct GroundInfo;

/**
 * What a character is and how it moves (wld::chr::Param). The offsets are the character's, where Param starts at 0x20;
 * members from 0x290 on are placed here although Param's end is not known.
 */
class Param {
public:
    Param();
    ~Param();
    /** Adds `chr` to the characters hit this frame, once (m_HitChrs). */
    void addHitChr(class Chr* chr);

    /** The unit vector of m_Dir (chr::GetDirVec). */
    math::Vec3 getDirVec() const;

    math::Vec3 m_FirstPos;  // 0x20: where the character was last placed (setPos)
    math::Vec3 m_Position;  // 0x30
    math::Vec3 m_DispOffsetPos;  // 0x40: where the model is drawn, from the position
    // 0x50: moves the model aside so that it doesn't overlap another character (correctOverlap)
    math::Vec3 m_SubOffsetPos;
    math::Vec3 m_SetPos;       // 0x60: the position at the end of the last frame
    math::Vec3 m_SetPosPrev;   // 0x70: and one frame earlier
    math::Vec3 m_SetPosPrev2;  // 0x80: and two frames earlier
    math::Vec3 m_MoveVec;  // 0x90: the last frame's movement
    math::Vec3 m_HitOffsetPos;  // 0xa0
    // The model's own scale under m_Scale (sac::CreateStarModel sets 0.75).
    math::Vec3 m_ModelScale;  // 0xb0
    math::Vec3 m_Scale;  // 0xc0
    // The tilt of an NPC falling over (npc::state::Fall; name invented).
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
    // the camera's; name invented).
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
    // The frame of the last change of the position from outside (sys::g_Counter), how often it was changed, and the
    // low byte of that number in the last three frames (markPositionChanged).
    u32 m_PosChangeFrame;  // 0x200
    u32 m_PosChangeCount;  // 0x204
    u8 m_PosChangeHistory[3];  // 0x208
    u8 pad_20b;
    // The kind of the hit shape's controller (an index into the shape object manager's
    // controllers, -1 for none; chr::SetHitShape).
    s32 m_HitShapeKind;            // 0x20c
    s32 m_HitCorrect;              // 0x210 (chr::Correct*)
    // Where the character was touched this frame (the collision::hit::HIT_PLACE_FLAG_* bits), and the frame before.
    u32 m_HitPlaceFlags;           // 0x214
    u32 m_PrevHitPlaceFlags;       // 0x218
    // The hit places directReaction answers besides the reaction mask's; nothing sets any.
    u32 m_ExtraReactionMask;       // 0x21c
    u64 m_HitMapFlag;              // 0x220
    u32 m_HitMapSideMaterial;      // 0x228
    u8 pad_22c[0x230 - 0x22c];
    math::Vec3 m_HitMapSidePos;    // 0x230
    math::Vec3 m_HitMapSideNormal; // 0x240
    u8 pad_250[0x258 - 0x250];
    ChrHandle m_HitChr;  // 0x258: the character hit last (chr::GetHitChr, IsHitChrPlayer)
    // The characters hit this frame, each of its hits once (addHitChr).
    std::vector<ChrHandle> m_HitChrs;  // 0x278

    // The map object the character stands on (set on Mario by Mobj::updateBefore).
    ChrHandle m_StandMobj;       // 0x290
    // The NPC Mario is talking to (set by the NPC's talking state).
    ChrHandle m_TalkNpc;         // 0x2b0
    u8 pad_2d0[0x2d8 - 0x2d0];
    u64 m_HitFootFlag;             // 0x2d8
    u32 m_HitFootMaterials[2];     // 0x2e0 (chr::GetFootCollisionMaterial)
    // 0x2e8: while the character stands on a map object, that object's name (updateHit); picks the ground's sounds
    std::string m_ModelName;
    // How far the floor has risen under the character while a script walks it at a fixed height; the collision step
    // looks for the ground from that much higher.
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
    // 0x344: 0 for the player, 1 a partner, 2 an NPC, 3 an item, 4 the others; nothing reads it.
    s32 m_HitObjMode;
    HitObj* m_HitObj;          // 0x348
    GroundInfo* m_GroundInfo;  // 0x350
    u8 pad_358[0x35c - 0x358];
    bool m_FixAnime;           // 0x35c (chr::FixAnime, IsFixAnime)
    u8 pad_35d[0x360 - 0x35d];
    f32 reserved_360;              // 0x360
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
    /** The hammer's hit effects (Player::playHammerHitEffect; the second for its other hit). */
    char m_HammerHitEffectLabel[0x40];   // 0x433
    char m_HammerHitEffectLabel2[0x40];  // 0x473
    bool m_HammerEffect;          // 0x4b3 (player::EnableHammerEffect)
    f32 m_HammerEffectScale;      // 0x4b4
    bool reserved_4b8;            // 0x4b8
    char m_HammerEffectLabel[0x40];  // 0x4b9 (party::ChangeEffectSESet)
    u8 pad_4f9[0x4fc - 0x4f9];
    f32 reserved_4fc;                 // 0x4fc
    f32 reserved_500;                 // 0x500
    u8 pad_504[0x510 - 0x504];
    math::Vec3 reserved_510;          // 0x510
    char m_LandingEffectLabel[0x40];  // 0x520
    f32 reserved_560;                 // 0x560
    bool m_FootstepEffect;        // 0x564
    bool reserved_565;                // 0x565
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
    s32 reserved_69c;                   // 0x69c
    s32 m_SlitFrame;  // 0x6a0: cleared when the player's stop state starts
    u8 pad_6a4[0x6a8 - 0x6a4];
};
static_assert(offsetof(Param, m_RotOrder) + 0x20 == 0x160, "Param layout");
static_assert(offsetof(Param, m_HitShapeKind) + 0x20 == 0x20c, "Param layout");
static_assert(offsetof(Param, m_FixAnime) + 0x20 == 0x35c, "Param layout");
static_assert(offsetof(Param, m_OutSELabel) + 0x20 == 0x588, "Param layout");
static_assert(offsetof(Param, m_SlitFrame) + 0x20 == 0x6a0, "Param layout");

/** What the collision object's ground and ceiling tests return (include/wld/chr/hit_obj_walk.h). */
struct GroundHit;
struct HeadBumpHit;
struct FaceHit;

/** A face the collision object's walk met (the name is invented). */
// FAKE: the two vectors are copied in a loop, so that HitObj's copy constructor copies the 16 walls one by one.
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

/** The buffer of a ContactList and its size. */
template <typename T>
struct ContactBuffer {
    ContactBuffer() = default;
    ContactBuffer(T* data_, s32 capacity_) : data(data_), capacity(capacity_) {}

    T* data;       // 0x00
    s32 capacity;  // 0x08
};

/** Up to `capacity` records in a buffer of the object. */
template <typename T>
struct ContactList : ContactBuffer<T> {
    using ContactBuffer<T>::data;
    using ContactBuffer<T>::capacity;

    ContactList() : ContactBuffer<T>(nullptr, 0), count(0) {}
    /** The buffer is cleared first, then assigned. */
    ContactList(const ContactList& other) : ContactBuffer<T>(nullptr, 0) {
        ContactBuffer<T>::operator=(other);
        count = other.count;
    }

    /** Adds `record` unless the buffer is full. */
    void add(const T& record) {
        if (count != static_cast<u64>(static_cast<s64>(capacity))) {
            data[count++] = record;
        }
    }

    /** The first record, or null when the list is empty. */
    T* begin() { return count == 0 ? nullptr : data; }

    u64 count;  // 0x10
};

/** A pointer into one of HitObj's buffers and its size. */
// FAKE: the copy constructor is written out, so that the 4 bytes after the two members are left alone.
template <typename T>
struct HitObjSpan {
    HitObjSpan() : data(nullptr), size(0) {}
    HitObjSpan(const HitObjSpan& other) : data(other.data), size(other.size) {}

    T* data;   // 0x00
    u32 size;  // 0x08
};

/** A record of HitObj's list that the walk only empties, copied one by one. */
struct ExtraContact {
    ExtraContact() = default;
    ExtraContact(const ExtraContact& other) : value(other.value) {}
    ExtraContact& operator=(u64 v) {
        value = v;
        return *this;
    }

    u64 value;
};

// FAKE: an empty member with its own copy constructor: it keeps HitObj's copy constructor from copying the members
// before and after it as one run of bytes.
struct HitObjCopyFence {
    HitObjCopyFence() = default;
    HitObjCopyFence(const HitObjCopyFence&) {}
};

/** The collision object that follows a character (Chr::m_HitObj). */
struct HitObj {
    /** The player's (0x17f70 bytes; Player::setupStyle). */
    HitObj();

    /**
     * Where a probe starts, from the object's shape centre (the ground contact keeps the centre itself here),
     * and the way it looks: down for the ground probes, up for the head probes.
     */
    struct ContactRay {
        math::Vec3 offset;  // 0x00
        math::Vec3 dir;     // 0x10
    };

    /** A point where the object touched the map. */
    struct Contact : ContactRay {
        /** Forgets the contact: no hit, the normal straight up. */
        void reset() {
            hit = false;
            reserved_21 = false;
            normal = math::Vec3(0.0f, 1.0f, 0.0f);
            group = -2;
        }

        bool hit;     // 0x20: the probe stands on (or touches) a face
        bool reserved_21;  // cleared with `hit`, except by HitObj's constructor
        math::Vec3 normal;  // 0x30
        math::Vec3 pos;  // 0x40: where the probe met the face
        /**
         * The face's CFaceHitQuery::FaceInfo: its attribute (the collision kinds), its word and,
         * in `group`, the model mesh it belongs to (-1 for the scene's mesh, -2 for none).
         */
        union {
            CFaceHitQuery::FaceInfo info;  // 0x50
            struct {
                u64 attribute;  // 0x50
                u64 faceWord;   // 0x58
                s16 group;      // 0x60
            };
        };
    };

    /** Places the probe contacts around the position from the shape. */
    void updateProbes();
    /**
     * Puts the object at `pos` at once: no move, no pushes, every contact forgotten (the falls back to the
     * origin, the characters' entries).
     */
    void setPos(const math::Vec3& pos);
    /**
     * The start of a frame's move toward `next` through `scene`, `step` frames long; with bit 0 of `flags`
     * the object only takes the position (CheckCTree::_checkMap).
     */
    void begin(const math::Vec3& next, const CCollisionSceneWiiU* scene, u32 flags, f32 step);
    /**
     * The frame's move through the map: the faces near the path, then the floor, wall and ceiling passes
     * (CheckCTree::_checkMap).
     */
    void walk(const CTreeWiiU* tree, const CCollisionSceneWiiU* scene, u64 exclude);
    /** The faces near the object from the scene's and the model's meshes. */
    bool collectNearFaces(const CTreeWiiU* tree, const CCollisionSceneWiiU* scene, u64 exclude, u64 mask);
    /**
     * Whether a moving model mesh of `scene` passed through the object since the last frame; if so the object
     * is put where the mesh's face crossed it.
     */
    static bool checkMeshPassThrough(const void* unused, HitObj* obj, const CCollisionSceneWiiU* scene,
                                     u64 exclude);
    /**
     * Looks for the ground under the probes after a vertical move of `dy`: a ray from each ground probe, from
     * where it was before the move down to the step height below the feet (to the feet while airborne),
     * against the floors of the face list that are not of `exclude`; the highest floor met goes to `out` and
     * the ground contact.
     */
    bool resolveGround(f32 dy, const CTreeWiiU* tree, const CCollisionSceneWiiU* scene, const math::Vec3& moveDir,
                       const u64& exclude, GroundHit* out);
    /** Whether a ceiling of the face list lies between the feet and the top of the head. */
    bool checkHead(const CCollisionScene* scene, u64 exclude, FaceHit* out);
    /**
     * Whether one of the head probes, rising by `move`, meets a ceiling of the face list, not below `floorY`.
     */
    bool checkHeadBump(f32 floorY, const CTreeWiiU* tree, const CCollisionSceneWiiU* scene, const math::Vec3& move,
                       const u64& exclude, HeadBumpHit* out);
    /**
     * Lifts the frame's centre by half the step height and grows the half height by 0.49 of it, the shape
     * checkHead and checkHeadBump test; `size` keeps the size.
     */
    void growForHead();
    /** Keeps the object's position relative to the model mesh it stands on. */
    void updateRidePos(const CCollisionSceneWiiU* scene);

    /** Forgets the push and the last frames' ones. */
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
    // The model mesh the object stands on and its position there (updateRidePos).
    s32 rideMesh;  // 0x24
    math::Vec3 ridePos;    // 0x30: in the mesh's space, through its normal matrix
    math::Vec3 rideWorld;  // 0x40: ridePos through the mesh's matrix
    math::Vec3 rideLocal;  // 0x50: from the mesh's origin
    // What the mesh under the object pushes it by in a frame, and the last frames' pushes it is averaged from
    // (pushCount of them).
    math::Vec3 push;            // 0x60
    math::Vec3 pushHistory[4];  // 0x70
    s32 pushCount;  // 0xb0
    f32 jumpParam;  // 0xb4: JumpData::hitObjParam of the character's jump
    math::Vec3 prevPos;
    // The walk keeps the object inside the box of this half size about boundsMtx's position when the end-of-frame
    // wall test meets nothing.
    math::Vec3 boundsHalf;  // 0xd0
    // collectNearFaces' last search box (half size, the object's axes, centre) and the move's
    // box, set each walk.
    math::Mtx43 boundsMtx;    // 0xe0
    math::Vec3 moveBoxHalf;   // 0x120
    math::Mtx43 moveBoxMtx;   // 0x130
    f32 offsetY;    // 0x170: 1.2 for characters, the style's for the player
    f32 maxRadius;  // 0x174: the larger of the size's x and z
    f32 minRadius;  // 0x178: the smaller
    // The radius of the ring of ground rays tried when no probe stands on a face (0 for none; GroundRing).
    f32 groundRingRadius;  // 0x17c
    // Cleared as the roll mode ends under DebugFlag::m_EllipseTest; nothing here reads them (the names are guesses).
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
    /** The storage of the face list (collectNearFaces). */
    CFaceHitQuery::Face faceStorage[0x300];  // 0x210
    CFaceList faceBuffer;  // 0x12210: faceStorage, 0x300
    // The faces near the move, gathered by collectNearFaces (a normal x of 2 ends the list).
    CFaceList faces;  // 0x12220
    u32 faceCount;  // 0x12230
    // What collectNearFaces' first gathering found and left out, and its last one left out.
    u32 firstFaceFound;    // 0x12234
    u32 faceLeftOut;       // 0x12238
    u32 firstFaceLeftOut;  // 0x1223c
    // What the last walk did: 8 when the object was put on the ground, 4 when its head hit a ceiling while it
    // rose (HIT_OBJ_MOVE_*).
    u32 moveResult;  // 0x12240
    bool reserved_12244;
    math::Mtx43 pad_12250;
    math::Mtx43 pad_12290;
    bool reserved_122d0;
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
    /**
     * Five upward probes: the corners of the size times probeRateWide and the centre
     * (checkHeadBump).
     */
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
    // The constructor clears these; nothing here reads them.
    bool reserved_12ce2;
    bool reserved_12ce3;
    bool reserved_12ce4;
    bool headBlocked;  // 0x12ce5: a ceiling lies within the head's height (headInfo)
    // The step pass of the walls (ResolveStep) is skipped (set outside the walk).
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
    /**
     * The faces of the list whose triangle meets the move's box, for the debug display
     * (collectNearFaces).
     */
    CFaceHitQuery::FaceInfo nearInfos[0x300];  // 0x12d00
    HitObjSpan<CFaceHitQuery::FaceInfo> nearInfoList;  // 0x17500: nearInfos (null for none), the count
    /** The faces the probes stand on, copied at the end of each walk for the debug display. */
    CFaceHitQuery::FaceInfo probeInfos[16];  // 0x17510
    bool wallTouched;  // 0x17690: a wall pass met a face this frame
    math::Vec3 wallPush;  // 0x176a0: the last push out of the walls (PushOutOfWalls)
    /**
     * The faces the walk met this frame, in the object's own buffers: the ceilings above the
     * head, the walls it was pushed from and the floors under it (the player's states read
     * them), and a list of 8-byte records the walk only empties.
     */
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
    // The walls pass (ResolveWalls, PushOutOfWalls, ResolveStep):
    bool stuckInWalls;   // 0x17f55: the walls were cut down to the water kinds and none pushed
    bool wallKind15;     // 0x17f56: a wall met was of the kind FACE_STUCK_WALL (bit 15; hit_obj_walk.h)
    bool wallWater;      // 0x17f57: a wall met was of the kinds FACE_WATER
    bool stuckKind15;    // 0x17f58: after the cut, a wall left is of the kind FACE_STUCK_WALL
    bool stuckWater;     // 0x17f59: after the cut, a wall left is of the water kinds
    bool stuck;          // 0x17f5a: the body started inside the walls
    // When stuck, the object takes stuckSize instead of leaving out more kinds.
    bool shrinkWhenStuck;  // 0x17f5b
    // Frames left while the kind FACE_STUCK_PASS is left out too (walk; counted down by
    // CheckCTree::_checkMap).
    f32 extraExcludeTime;  // 0x17f5c
    // The player's paper modes (Player::onAnimeEvent sets them with the style).
    bool slitMode;  // 0x17f60
    bool rollMode;  // 0x17f61
    bool shipMode;  // 0x17f62
    bool hipAttack;  // 0x17f63: set while the player's hip attack runs
    bool koopa2D;   // 0x17f64: Bowser's 2D stages (Player::setKoopa2DMode)
    bool noStepWalls;  // PushOutOfWalls makes no step pass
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


/**
 * What builds the parts of a character's hit shape in one form, a box or a cylinder for example (Chr::m_HitObject). It
 * is the same class as collision::hit::ShapeObjCtrl.
 */
class HitObject {
public:
    virtual ~HitObject();
    /** Builds the parts of `shape` from the character's hit size and offset (Chr::setHitSize, chr::SetHitShape). */
    virtual void setupShape(collision::object::ObjRoot* shape, Chr* chr);
    /** The same from a size and an offset (ShapeObjCtrl::Attach). */
    virtual void slot3();
    /** Sets the size of `part` and its offset from the character. */
    virtual void resizePart(collision::hit::ShapeObj* part, f32 sizeX, f32 sizeY, f32 sizeZ, f32 offsetX,
                            f32 offsetY, f32 offsetZ);
    /** Places the shape at a point (ShapeObjCtrl::Move). */
    virtual void slot5();
    /** Places `shape` at the character's hit offset. */
    virtual void updateShape(collision::object::ObjRoot* shape, Chr* chr);
};

/** The tail a character can trail (Chr::m_Tail). */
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
    // Unknown: a string the destructor frees; nothing here sets it.
    std::string label;  // 0x60
    u8 pad_78[0x80 - 0x78];

    /** One frame: the tail's points follow the locators of the character's body ("Lct_Body%d_Jnt"). */
    void update();
};
static_assert(sizeof(Tail) == 0x80, "Tail layout");

// FAKE: the original keeps the tail in a std::unique_ptr. Here m_Tail is a plain pointer, which keeps the tests for a
// missing character in the script functions of the tail, and this empty member, declared after it, frees the tail.
struct TailOwner {
    inline ~TailOwner();
};

/**
 * The footprints a character leaves on some maps (bom, tik_22; the object at 0xc98).
 * Sixteen prints alternate between the two feet; a step takes the oldest free one, and a shown
 * print fades out and goes back to the free list.
 */
class Footprints {
public:
    /** One print (0x40 bytes). */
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

    /** The look of a kind of footprints (s_FootprintsData, 0x28 bytes). */
    struct Data {
        const char* m_FileR;   // 0x00: "contents:/mobj/bom/Mobj_Footprints..."
        const char* m_FileL;   // 0x08: the left foot's file
        f32 m_Scale;           // 0x10
        f32 m_FootOffset;      // 0x14
        f32 m_FadeMsec;        // 0x18
        f32 m_StepMin;         // 0x1c: the step length at rest
        f32 m_StepMax;         // 0x20: the step length at full speed
        s32 m_StepMinMsec;     // 0x24: the least time between two steps
    };

    static const s32 PRINT_COUNT = 16;

    /** Releases the prints' models and the two files. */
    ~Footprints();
    /** Loads the files of kind `type` and makes the prints' models, on the maps that have footprints only. */
    void init(u32 type);
    /** Puts a print down at `pos` when the character has gone a step from the last one. */
    void updateHit(const math::Vec3& pos, f32 dir, f32 speed);
    /** Fades the shown prints and frees those faded out. */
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

/** The access balloon and state of a character (Chr::m_Access). */
struct Access {
    /** Made by Chr::createAccess (0x50 bytes). */
    explicit Access(Chr* owner)
        : chr(owner), offerState(0), offered(false), offeredSeen(false), balloonType(0), balloonDir(0), accessType(0),
          disabledTypes(0), balloonOffsRate(0.5f) {
        // The zero vector is read before the limits are cleared; `offset`, which has no constructor of its own in the
        // unnamed union, is copied last.
        const math::Vec3& zero = math::Vec3Static::Zero();
        new (&offset) math::Vec3(zero);
        limitMin = 0.0f;
        limitMax = 0.0f;
        reserved_48 = 0;
    }

    /**
     * Offers the access to Mario while he is in its range, and withdraws it when he leaves, when its type is disabled
     * or once he has pressed the button (updateHit calls it each frame). `player` is not read.
     */
    void update(Chr* player);

    // Values of offerState.
    enum {
        OFFER_NONE = 0,
        OFFER_SHOWN = 1,
        OFFER_TAKEN = 2,  // Mario pressed the button; for one frame
    };

    Chr* chr;  // 0x0: the owner
    s32 offerState;    // 0x8: OFFER_*
    bool offered;      // 0xc: set while update offers the access
    bool offeredSeen;  // 0xd: `offered` as of the owner's last Chr::update
    s32 balloonType;  // 0x10 (chr::SetAccessBalloonType)
    s32 balloonDir;  // 0x14 (chr::BalloonDir_*)
    // 0x18: what the access is for (chr::AccessType_*). SetAccessBalloonType takes the balloon type's own for 0.
    s32 accessType;
    s32 disabledTypes;       // 0x1c: a bit for each access type that is disabled (0 when enabled, -1 for all)
    f32 balloonOffsRate;  // 0x20 (chr::SetAccessBalloonOffsRate): 0.5
    u8 pad_24[0x30 - 0x24];
    union {
        math::Vec3 offset;  // 0x30; its y word is the balloon height (SetAccessBalloonOffsHeight)
    };
    f32 limitMin;  // 0x40 (chr::SetAccessLimit)
    f32 limitMax;  // 0x44
    s32 reserved_48;  // 0x48: cleared by the constructor
    u8 pad_4c[0x50 - 0x4c];
};
static_assert(sizeof(Access) == 0x50, "Access layout");
static_assert(offsetof(Access, accessType) == 0x18, "Access layout");
static_assert(offsetof(Access, reserved_48) == 0x48, "Access layout");

/** What belongs to a balloon type (Access::balloonType): "wld::chr::s_actionballoonData" of the game's data. */
struct ActionBalloonData {
    u32 flags;    // 0x00
    u8 pad_4[4];
    const char* label;  // 0x08
    s32 accessType;  // 0x10: the access type (chr::AccessType_*)
    u8 pad_14[0x18 - 0x14];
};
static_assert(sizeof(ActionBalloonData) == 0x18, "ActionBalloonData layout");
static_assert(offsetof(ActionBalloonData, accessType) == 0x10, "ActionBalloonData layout");

/** The access shape a character asks for (Chr::setupAccessShape; built on the stack by updateHit). */
struct AccessShape {
    s32 type;
    f32 size[3];    // 0x4: width, height, depth
    f32 offset[3];  // 0x10
};
static_assert(sizeof(AccessShape) == 0x1c, "AccessShape layout");
static_assert(offsetof(AccessShape, offset) == 0x10, "AccessShape layout");

/** How Chr::setFollow attaches the character. */
struct FollowParam {
    const char* locator;  // the locator of the followed character's model, or null
    bool keepRelative;    // 0x8: keep the placement relative to the locator
    bool posRelative;     // 0x9: the placement is relative to the locator's position and not to its rotation
    bool moveOnly;        // 0xa: only the character's position follows, its model isn't turned
    // Follow the bone's matrix in the space of its parent bone (Ride::boneLocal).
    bool boneLocal;       // 0xb
};
static_assert(sizeof(FollowParam) == 0x10, "FollowParam layout");
static_assert(offsetof(FollowParam, boneLocal) == 0xb, "FollowParam layout");

/**
 * What Chr::setFollow hands Ride::attach: the follow parameters, the rider's position and the
 * placement to keep (null for none).
 */
struct RideRequest {
    FollowParam param;            // 0x0
    math::Vec3 pos;               // 0x10
    const math::Mtx43* relative;  // 0x20
};
static_assert(sizeof(RideRequest) == 0x30, "RideRequest layout");
static_assert(offsetof(RideRequest, relative) == 0x20, "RideRequest layout");

/** How a character jumps: an entry of the table "wld::chr::s_jumpData" of the game's data, ended by a null name. */
struct JumpData {
    const char* name;  // "mario_jumpstand", ...
    /** The words a jump starts from: Jump's speed and its three accelerations (Jump::params). */
    f32 params[4];  // 0x8
    u8 pad_18[0x1c - 0x18];
    /** The words of the fall after the jump's peak: its speed and three accelerations. */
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

/**
 * A resource handle of the model loads with the path it was asked for, one per resource class (the class name
 * is invented).
 */
template <class T>
struct ResSlot {
    ResSlot() = default;
    /** Asks the resource manager for `path` (now: on this thread), or names nothing for null. */
    ResSlot(const char* path, bool now);
    /** Names `path` without asking for it yet (the extra model). */
    explicit ResSlot(const char* path) : name(path), loadNow(true) {}
    /** Releases the resource. */
    ~ResSlot();
    ResSlot(ResSlot&& other);
    /** Takes `other`'s resource unless `isSelf`: the caller has tested whether the two are one (Load's move). */
    ResSlot(ResSlot&& other, bool isSelf);
    /** Releases the resource, then takes `other`'s. */
    ResSlot& operator=(ResSlot&& other);
    /** Whether the slot holds a resource that is a T, loaded or not. */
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

/** The files of a character's models (ModelCtrl::m_Set; the name is invented). */
struct ModelSet {
    /** The files of one render object (0x100 bytes). */
    struct Load {
        Load(ResSlot<res::ResModel>&& model, ResSlot<res::ResTexture>&& texture,
             ResSlot<res::ResLight>&& light, ResSlot<res::ResModel>&& extra);
        /** isSelf: `other` is this entry. */
        Load(Load&& other);
        Load(Load&& other, bool isSelf);

        ResSlot<res::ResModel> model;      // 0x0
        ResSlot<res::ResTexture> texture;  // 0x40
        ResSlot<res::ResLight> light;      // 0x80
        // A second model whose textures the map's Prepare state copies (copyExtraTextures).
        ResSlot<res::ResModel> extra;      // 0xc0
    };

    /** Lets every file go that was asked for. */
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
    /** Whether every file asked for has loaded (the battle states' Init updates). */
    bool isDone() const;
    /** Asks for the files of one render object (empty paths for none). */
    void load(const char* model, const char* texture, const char* light, const char* extra,
              bool now);
    /** Copies the textures of the first load's extra model into `model` (gmap::state::Prepare). */
    void copyExtraTextures(base::Model* model);
    /** Asks for the texture `name` of render object `index` (chr::SetBadgeColor). */
    void requestTexture(u32 index, std::string_view name, bool now);
    /** Puts the textures asked for on `model` once they have loaded. */
    void applyTextures(base::Model* model);
    /**
     * Adds a render object to `model` for each load that has loaded, with its texture and its light animations.
     * `option` is passed on to base::Model::addObj (not read there).
     */
    void build(base::Model* model, const char* name, s32 type, const s32& option = 1);

    std::vector<Load> loads;                           // 0x0
    std::map<s32, ResSlot<res::ResTexture>> textures;  // 0x18: by render object
};
static_assert(sizeof(ModelSet) == 0x30, "ModelSet layout");
static_assert(offsetof(ModelSet, textures) == 0x18, "ModelSet layout");
static_assert(sizeof(ModelSet::Load) == 0x100, "ModelSet::Load layout");
static_assert(offsetof(ModelSet::Load, extra) == 0xc0, "ModelSet::Load layout");

/** Which of a character's models ModelCtrl::setup loads: those the function accepts, or all when it is empty. */
typedef std::function<bool(const fld::data::ModelFile&)> ModelFilter;

/**
 * A character's models and what they play (Chr::m_ModelLoads; the slit models have their own). A character has several
 * render objects, of which one shows at a time. The motion ("歩く") says which animations its names stand for, and the
 * model style picks the front or the back of the paper: 0 front, 1 back, 2 and 3 the same of a second set for one that
 * faces right, 4 and 5 of a third set for sides 4 and 5 of the turn.
 */
class ModelCtrl {
public:
    /** The entry of an animation for a motion and model style (0x38 bytes). */
    struct AnimeEntry {
        std::string key;   // 0x0: the name the motion's animation is asked for by
        std::string name;  // 0x18: the model's animation played
        s32 objIndex;      // 0x30: the render object that has it
        s32 style;         // 0x34: the model style it was entered for (the odd styles go on to it)
    };
    /** A motion and its animations for each of the six model styles (0xa8 bytes). */
    struct Motion {
        std::string name;                   // 0x0
        std::array<std::vector<AnimeEntry>, 6> styles;  // 0x18: by model style
    };
    /** An offset for the render objects of a variant of the model; nothing here uses another than the first. */
    struct Variant {
        u8 pad_0[0x8];
        s32 objBase;  // 0x8: the first render object of the variant
        u8 pad_c[0x10 - 0xc];
    };

    /** No models yet; `scene` is null for the world's scene. */
    explicit ModelCtrl(gfx::SceneObj* scene);
    ~ModelCtrl();
    /** Loads the models of `data` and builds the motions (the characters' entries). */
    void setup(const fld::data::ModelSet* data, bool now, const char* textureSuffix, bool noLight,
               const ModelFilter& filter);
    /** Loads the one model `model` from `dir`, without motions (map::MapBase::load). */
    void request(const char* dir, const char* model, bool now, bool noTexture,
                 const char* textureSuffix, const char* extraSuffix);
    /** Takes the texture of render object `index` off (chr::SetBadgeColor). */
    void resetTexture(u32 index);
    /** Flips the picture of a paper model with a back (Chr::applyRideMtx). */
    void setFlip(bool flip);
    /** Plays every channel's animation again for the present motion and model style, at the same frame. */
    void reload(bool = false);
    /** Makes `name` the motion and stops all animations; with `check` only when it isn't the motion already. */
    bool setMotion(const char* name, bool check);
    /** Sets the number of animation channels to `num` (chr::ResizeCh). */
    void resizeCh(s32 num);
    /**
     * Plays `name` of the motion on channel `index`; `flags` is passed on to base::Model::changeAnime. Returns 1 when it
     * plays already and `force` isn't set, else 0.
     */
    s32 changeAnime(const char* name, s32 index, bool force, u64 flags);
    /**
     * The entry of the animation `name` in `motion` for the model style `style`, or null. With `fallback` style 0 is
     * looked up when the style has none.
     */
    const AnimeEntry* findAnime(std::string_view motion, s32 style, std::string_view name,
                                bool fallback);
    /** Keeps the paper from bending, or lets it bend again (chr::SetFlat). */
    void setFlat(bool flat);
    /**
     * Plays the animation `name` of the model called `model` on channel `index`, whatever the motion says. Returns 1
     * when it plays there already, 2 when there is no such model, else 0.
     */
    s32 changeObjAnime(std::string_view model, std::string_view name, s32 index);
    /** Whether playing `name` on channel `index` switches the render object. */
    bool changesObj(const char* name, s32 index);
    /** Whether the animation `name` exists for the model style `style`. */
    bool hasAnime(const char* name, s32 style, bool fallback);
    /**
     * Whether the present motion has animations of style 1 (a back), style 2 (a second front), style 3 (its back),
     * styles 4 and 5 (the third set), and whether there is such a motion at all.
     */
    bool hasBackModel();
    bool hasNoBackModel();
    bool hasAltModel();
    bool hasAltBackModels();
    bool hasMotion();
    /** The present motion, or null. */
    const Motion* findMotion() const;
    /** Makes the render object of `anime` the one that shows (changeAnime). */
    util::HandlePtr* selectObj(const AnimeEntry* anime, s32 index);

    std::unique_ptr<ModelSet> m_Set;   // 0x000: owned
    Variant m_Variants[8];             // 0x008
    s32 m_Variant;                     // 0x088
    u8 pad_8c[0x90 - 0x8c];
    gfx::Handle<base::Model> m_Model;  // 0x090
    enum { KIND_PAPER = 1 };  // m_ModelKind: a paper model, which can have a back
    // KIND_PAPER or 0; SlitModelCtrl sets it once initialize built the model.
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
    std::string m_SavedAnime;                    // 0x0f8: what an NPC plays again after a menu stopped it (sys.cpp)
    // The data that m_Motions was made from, or null for a model without motions.
    const fld::data::ModelSet* m_MotionSource;    // 0x110
    std::map<s32, s32> m_ObjIndices;             // 0x118: render objects by model index
    // The motion the animations are looked up in (npc::PopActionPrev).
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

/** The clock a character's manager runs by. */
struct FrameClock {
    u8 pad_0[0x10];
    f32 m_Frames;  // 0x10: frames since the last update
};
static_assert(sizeof(FrameClock) == 0x14, "FrameClock layout");
static_assert(offsetof(FrameClock, m_Frames) == 0x10, "FrameClock layout");

/**
 * What a character belongs to (Chr::m_Owner): its manager. It stands for chr::Manager, whose virtual functions these
 * are, in their order.
 */
struct Owner {
    /** Slots 0 and 1: the two destructors of chr::Manager, never called from here. */
    virtual void destroy() = 0;
    virtual void destroyAndDelete() = 0;
    /** Slot 2: chr::Manager::update. */
    virtual void update() = 0;
    /** Slot 3: chr::Manager::updateBefore. */
    virtual void updateBefore() = 0;
    /** Slot 4: chr::Manager::remove: takes the character out and deletes it. */
    virtual void remove(class Chr* chr) = 0;
    u8 pad_8[0x20 - 0x8];
    FrameClock* m_Clock;  // 0x20
};
static_assert(sizeof(Owner) == 0x28, "Owner layout");
static_assert(offsetof(Owner, m_Clock) == 0x20, "Owner layout");

class Chr;

/** A character thrown back by a hit: it slides in one direction while it bounces (the class name is not known). */
struct Bound {
    /** One frame of the slide and the bounce (the player's damage and knock-back states). */
    void update();
    /** Starts a slide towards `slideDir`. */
    void start(f32 slideDir, f32 slideSpeed) {
        dir = slideDir;
        speed = slideSpeed;
    }
    /**
     * Starts a throw of `speed` (divided by the character's weight) at `angle` degrees above the ground,
     * sliding towards `dir`; the character leaves the ground.
     */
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

/** A flight of the character to a point (_FlyPos), kept in the words of the bound (Chr + 0xa10). */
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

/** The transform of a rider's model as Ride::apply writes it: the members of gfx::Srt at their offsets. */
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
    /** Which parts of the parent's transform the model takes (set by apply). Unknown: which flag is which part. */
    bool applyFlags[4];  // 0xf6
};
static_assert(offsetof(RiderSrt, applyFlags) == 0xf6, "RiderSrt layout");

/** What a character rides on (Chr::m_Ride): another character or one of its locators. */
struct Ride {
    /** Nothing ridden, with identity matrices (0x1d0 bytes, made by Chr::setFollow). */
    Ride();
    /** Lets go of the character ridden, which is told so (m_Ridden), and starts over as a new Ride. */
    void detach();
    /**
     * Rides `target` (on its locator param.locator, if any); false when there is no such character or
     * locator.
     */
    bool attach(const ChrHandle& target, const RideRequest& request);
    /**
     * Whether the character ridden is a paper model, which can be turned over (applyRideMtx then flips the rider's
     * model the same way).
     */
    bool isFlipped() const;
    /**
     * Takes the matrix to follow and the flip of the character ridden, and whether the rider is shown
     * (Chr::applyRideMtx).
     */
    void update();
    /** The rider's world matrix: its own (localMtx) and its placement, on the matrix followed. */
    const math::Mtx43& getMtx();
    /** Places the rider's model (RiderScope::updateRiders). */
    void apply();
    /** The matrix followed on `rideModel` (attach and update). */
    const nn::util::MatrixRowMajor4x3fType* getFollowMtx(base::Model* rideModel);

    ChrHandle chr;  // the character ridden
    base::Model* model;  // 0x20: its model when the locator was looked up
    base::ModelUnit* unit;  // 0x28: and the model's render unit
    char locator[0x40];  // 0x30: the locator followed, empty for the model itself
    s32 boneIndex;       // 0x70: the locator's bone, -1 for none
    bool ignoreVisible;  // 0x74 (chr::SetIgnoreVisibleOfFollow)
    // 0x75: the rider still collides with the map itself (chr::SetIgnoreHitOfFollow stores its argument here)
    bool keepHitMap;
    // 0x76: the character ridden is shown (update), and the locator with it; the rider hides with it
    // (FOLLOW_FLAG_HIDDEN).
    bool keepFollowFlag;
    bool keepRelative;    // 0x77 (FollowParam::keepRelative)
    // 0x78 (FollowParam at 0x9): only the followed position counts for the placement, not the rotation
    bool posRelative;
    // 0x79 (FollowParam at 0xa): only the character's position follows; Chr::updateRide applies the ride first
    bool moveOnly;
    bool boneLocal;  // 0x7a (FollowParam::boneLocal)
    bool hasLocalMtx;   // 0x7b: localMtx holds the model's own matrix (Chr::applyRideMtx)
    bool keepLocalMtx;  // 0x7c: applyRideMtx leaves localMtx alone; only the constructor sets it, to false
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

/** What a rider's slot in Chr::m_Riders points at: a Ride with the transform it writes to (Ride::apply). */
struct Rider : Ride {
    RiderSrt* riderSrt;  // 0x1d0
};
static_assert(sizeof(Rider) == 0x1e0, "Rider layout");
static_assert(offsetof(Rider, riderSrt) == 0x1d0, "Rider layout");

/** The characters riding one (Chr::updateRide builds it on the stack around the character). */
struct RiderScope {
    /** Whether `owner` carries any rider. */
    bool hasRiders() const;
    /** Places every rider of `chr`. */
    void updateRiders();

    Chr* chr;    // 0x0
    Chr* owner;  // 0x8
};
static_assert(sizeof(RiderScope) == 0x10, "RiderScope layout");
static_assert(offsetof(RiderScope, owner) == 0x8, "RiderScope layout");

/** A character's jump (Chr::m_Jump; the class name is not known). */
struct Jump {
    /**
     * The height after one frame of the jump from `y`. With `fixed` the speed doesn't change; with `noRise` a rise is
     * left out, as under a ceiling.
     */
    f32 calcHeight(f32 y, Chr* chr, bool noRise, bool fixed);
    /** In a fall, lets time pass until the speed is `target` or less; in a rise, only sets the speed. */
    void skipTo(f32 target);

    /** The parameters by name. */
    f32& speed() { return params[0]; }
    f32& accelBase() { return params[1]; }
    f32& accel() { return params[2]; }
    f32& accelStep() { return params[3]; }

    bool falling;     // 0x0: past the peak
    // Cleared with `falling` when a field item starts a jump (Item::setEntryJump).
    bool started;     // 0x1
    /** speed, accelBase, accel and accelStep: copied whole from JumpData::params or fallParams. */
    f32 params[4];    // 0x4
    f32 step;         // 0x14: the frames stepped; the speed changes on odd ones
    const JumpData* data;  // 0x18: an entry of wld::chr::s_jumpData (player::ChangeJumpParamOnce)
    f32 scale;        // 0x20: the gravity scale
};
static_assert(offsetof(Jump, scale) == 0x20, "Jump layout");

/** The moving ground a character stands on: the map object's part, and how it moved this frame. */
struct GroundInfo {
    bool isResolved;       // 0x00: the ground was found this frame
    bool moving;           // 0x01: isResolved as the move was worked out
    u8 pad_02[2];
    s32 part;              // 0x04: the part of the mesh, -1 for none
    u8 pad_08[0x10 - 0x08];
    math::Vec3 origin;     // 0x10: of the part
    math::Vec3 move;       // 0x20: how far the ground moved the character this frame
    bool hasTransform;     // 0x30: the part has a matrix of its own (invMatrix)
    u8 pad_31[0x40 - 0x31];
    math::Mtx43 invMatrix;  // 0x40: the inverse of the part's matrix, a frame ago
    // Chr::updateMove hands these on from frame to frame; nothing here sets them.
    bool prevResolved;     // 0x80
    bool prevTransform;    // 0x81
    bool reserved_82;
    u8 pad_83[0x88 - 0x83];
    u64 prevState;         // 0x88
    u64 reserved_90;
    u32 reserved_98;
    u8 pad_9c[0xa0 - 0x9c];
};
static_assert(sizeof(GroundInfo) == 0xa0, "GroundInfo layout");
static_assert(offsetof(GroundInfo, invMatrix) == 0x40, "GroundInfo layout");

/**
 * The per-player action counts read by GetPlayerDirCount, GetPlayerHammerCount and
 * GetPlayerJumpCount (0xab4 onward).
 */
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
const s32 STATUS_TALKABLE = 0x8;
const s32 STATUS_TALKING = 0x10;
const s32 STATUS_EXIT = 0x20;
const s32 STATUS_MUTEKI = 0x40;
// Set while the character is in the air (player::PlayerStateManager::isStartHipAttack needs it).
const s32 STATUS_AIRBORNE = 0x80;
const s32 STATUS_FLOAT = 0x200;
const s32 STATUS_NO_HIP_ATTACK = 0x400;
const s32 STATUS_NO_EFFECT = 0x4000;
const s32 STATUS_CHECK_MOBJ = 0x8000;
const s32 STATUS_NO_TOUCH = 0x10000;
// Set by the Zombie states of map objects and items: the character can be removed.
const s32 STATUS_REMOVABLE = 0x20000000;
const s32 STATUS_NO_HIT_MAP = 0x20000;  // Chr::isCheckToHitMap
// Set while the hit box has no area (its height times width is 0; the partner's EndSlitMode state).
const s32 STATUS_NO_HIT_SIZE = 0x2000;
// chr::GetFootCollisionMaterial reports none while one of them is set.
const s32 STATUS_NO_FOOT_MATERIAL_MASK = STATUS_JUMP | STATUS_FALL | STATUS_FLOAT;
const s32 STATUS_NO_CTRL = 0x40000;
const s32 STATUS_NO_PINCH = 0x80000;
const s32 STATUS_FIX_ROT = 0x1000000;
const s32 STATUS_FIX_TRANS = 0x2000000;
const s32 STATUS_FIX_SRT = STATUS_FIX_ROT | STATUS_FIX_TRANS;

// FAKE: setPeraType's case for PeraType_FixFront, written out in this header, so that FixFrontDir and
// EntryVirtualScene have their own copy as in the original.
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
// Unknown: two bits that setFollow clears as a character starts to ride; nothing here sets them.
const u32 STYLE_CLEARED_BY_RIDE = 0xc;
// The loop sound and effect of moving on the ground run (UpdateLoopEffects).
const u32 STYLE_MOVE_EFFECT = 0x20;
const u32 STYLE_LOCATOR_VISIBILITY = 0x1;  // chr::SetLctVisible, TrySetLctVisible
const u32 STYLE_SPEEDUP = 0x40;        // chr::EnableSpeedup
const u32 STYLE_BLINK = 0x10;          // cleared by player::EndBlink
const u32 STYLE_SLOWDOWN = 0x80;       // chr::EnableSlowdown
const u32 STYLE_BACKGROUND = 0x100;    // chr::EnableBackGroundMode
const u32 STYLE_SLIT_MODE = 0x200;     // party::IsSlitModeStyle
const u32 STYLE_SLIT_NARROW = 0x400;   // cleared with STYLE_SLIT_MODE as the slit mode ends
// The same bit; Player::toRollModeImmediate sets it with the motion "ロールモード".
const u32 STYLE_ROLL_MODE = 0x400;
const u32 STYLE_SHIP_MODE = 0x800;     // Player::applyEntryMode, with the motion "ボートモード"
const u32 STYLE_YOSHI_RIDE = 0x1000;   // player::BeginYoshiRide
const u32 STYLE_BARREL_LIFT = 0x2000;  // player::BeginBarrelLift
const u32 STYLE_DOT = 0x4000;          // chr::EnableDotMode

// Bit of Chr::m_FollowFlags: what the character rides is not shown (applyRideMtx; cleared by chr::ClearFollow).
const u32 FOLLOW_FLAG_HIDDEN = 0x4000000;

// Chr::m_ExistState: the character is being removed and is left out of the managers' lists.
const s32 EXIST_STATE_REMOVED = 2;

// Bits of Chr::m_HitCheckFlags (script constants chr::CHECK_FLG_*).
const u32 CHECK_FLG_PLAYER_BODY = 0x1;
const u32 CHECK_FLG_PLAYER_JUMP = 0x2;
const u32 CHECK_FLG_PLAYER_ACCESS = 0x4;       // npc::EnableTalk, DisableTalk
const u32 CHECK_FLG_PLAYER_FRONT_ACCESS = 0x10;
const u32 CHECK_FLG_PLAYER_TOUCH_ACCESS = 0x20;
const u32 CHECK_FLG_PLAYER_FOOT_ACCESS = 0x40;
const u32 CHECK_FLG_PLAYER_PUSH = 0x80;
const u32 CHECK_FLG_HAMMER = 0x200;
const u32 CHECK_FLG_HAMMER_IMPACT_RANGE = 0x400;
const u32 CHECK_FLG_HAMMER_SHAKE_RANGE = 0x800;
const u32 CHECK_FLG_HAMMER_FRONT = 0x1000;
const u32 CHECK_FLG_SOFT_ENCOUNT = 0x2000;
const u32 CHECK_FLG_PLAYER_JUMP_ADVANTAGE = 0x4000;
const u32 CHECK_FLG_HAMMER_DISABLE_SWING = 0x8000;
const u32 CHECK_FLG_LOCKED = 0x10000;
const u32 CHECK_FLG_SKIP_PLAYER = 0x20000;
const u32 CHECK_FLG_PLAYER_ACCESS_NO_RIDE = 0x40000;
const u32 CHECK_FLG_BLOCK_PLAYER_JUMP_OVER = 0x80000;
const u32 CHECK_FLG_COLLISION_FLY = 0x100000;  // npc::SetEnableCollision_Fly
// The two bits npc::SetEnableCollision_BoundWeapon sets.
const u32 CHECK_FLG_COLLISION_BOUND = 0x200000;
const u32 CHECK_FLG_COLLISION_WEAPON = 0x400000;

// The number of floor material names (Chr::playMaterialSE).
const u32 MATERIAL_NAME_COUNT = 0x84;

// The materials of the ground that the code tests (the script constants hit::COL_MATERIAL_*; Chr::m_SurfaceMaterial,
// m_GroundHitIndex and the low byte of CMeshWiiU::m_Flags).
const s32 COL_MATERIAL_WATER = 10;
const s32 COL_MATERIAL_REPLICATE = 71;  // takes over the material of the ground below
const s32 COL_MATERIAL_WATERSOAP = 102;

// The number of private work variables (GetPrivWork) before the script work (GetWork).
const s32 PRIV_WORK_COUNT = 8;

/**
 * A node of the characters' own type tree: each class's node points at its base class's. The
 * nodes are function-local statics of each class's GetStaticType(); virtual slot 7 returns the
 * node of the object's class. The class name is not known.
 */
class ChrType {
public:
    explicit ChrType(const ChrType* parent) : m_Parent(parent) {}

    /** This node is `type` or below it (the managers' lists; `this` is known not to be null). */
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

/** The node of class T, whose base class is B (NoBase for Chr): a function-local static. */
struct NoBase;

/** Whether T's node makes Chr's node in place instead of calling Chr::GetStaticType(). */
// FAKE: it only says which of the two forms StaticChrType has; wld/fld/player/player.h sets it for the player.
template <class T>
struct InlinesChrNode {
    static constexpr bool value = false;
};

/** The type record of character class T, made on the first call with its base's as parent. */
// FAKE: always_inline: the original has no copy of it on its own.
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

/** The base of the tree's root. */
struct NoBase {
    static const ChrType* GetStaticType() { return nullptr; }
};

/** How an emotion balloon ("!", "?") is shown (chr::Bikkuri and its variants). */
enum EmotionBalloonViewType {
    EMOTION_BALLOON_VIEW_NORMAL = 0,
    EMOTION_BALLOON_VIEW_UPSIDE_DOWN = 1,
    EMOTION_BALLOON_VIEW_DEFERRED = 2,
    EMOTION_BALLOON_VIEW_FRONT = 3,
};

/** The balloons EmotionBalloon::start shows. */
enum EmotionBalloonType {
    EMOTION_BALLOON_BIKKURI = 0,  // "!" (Chr::bikkuri)
    EMOTION_BALLOON_HATENA = 1,   // "?" (Chr::hatena)
};

/** The "!" or "?" balloon over a character (Chr::m_EmotionBalloon). */
struct EmotionBalloon {
    /** Shows balloon `type` for `frame` frames, replacing the one shown. */
    void start(f32 frame, s32 type, EmotionBalloonViewType view, bool deferred);
    /** Turns the effect to `angle` degrees around the vertical axis, where its first emitter is. */
    void setAngle(f32 angle);

    bool m_Deferred = false;  // 0x0
    f32 m_Elapsed = 0.0f;     // 0x4: cleared by start; frames (Chr::update and DirectEmotionBalloonCtrl add the frame rate)
    f32 m_Frame = 60.0f;      // 0x8: how long the balloon stays
    eft::Handle m_Effect;     // 0x10

    /** Fades the balloon's effect out (defined in chr.cpp). */
    inline ~EmotionBalloon();
};
static_assert(sizeof(EmotionBalloon) == 0x28, "EmotionBalloon layout");
static_assert(offsetof(EmotionBalloon, m_Effect) == 0x10, "EmotionBalloon layout");

/** The damage event script's context: stopped when the character goes (defined in chr.cpp). */
class DamageEventContext : public as::ContextHandle {
public:
    using as::ContextHandle::operator=;
    inline ~DamageEventContext();
};

/** The name of the model file for `name`. */
std::string FindModelName(const std::string& name);

/**
 * An event sent to a character (Chr::onEvent): the event object and its type
 * (color::SetBadgeColor sends a color::OnSetBadgeColor).
 */
struct ChrEvent {
    const void* data;            // 0x0
    const std::type_info* type;  // 0x8

    /** The event as a `T`, or null when it is another type. */
    template <typename T>
    const T* get() const {
        return type == &typeid(T) ? static_cast<const T*>(data) : nullptr;
    }
};
static_assert(sizeof(ChrEvent) == 0x10, "ChrEvent layout");
static_assert(offsetof(ChrEvent, type) == 0x8, "ChrEvent layout");

class Chr : public nn::util::IntrusiveListBaseNode<Chr>, public Param, public Object {
public:
    // The virtual functions, by their slots. Slots 0 and 1 are the destructors.

    /** Builds a character of `owner`; `data` is the scene its model belongs to, or null for the world's. */
    Chr(Owner* owner, void* data);
    virtual ~Chr();
    /** Slot 2: has the character's manager take it out and delete it. */
    virtual void remove();
    /**
     * Slot 3: the character's frame. The base pauses its animations under the system flags, steps the paper style and
     * counts Mario's actions; the derived classes run their states.
     */
    virtual void update();
    /** Slot 4: the frame before the collision step: the model's swing, visibility and facing, wind and footprints. */
    virtual void updateBefore();
    /** Slot 5: the collision step's start: the ground carries the character, and its shapes are placed. */
    virtual void updateMove();
    /** Slot 6: the collision step's end: the access, and the sounds and effects of the ground. */
    virtual void updateHit();
    /** Slot 7: the node of the object's class in the type tree (a ChrType). */
    virtual void* getChrType();
    /** Slot 8: does nothing in any class. */
    virtual void onUpdateBegin();
    /** Slot 9: takes an event; the base does nothing, and the partner and the player pass a new badge colour on. */
    virtual void onEvent(const ChrEvent& event);
    /** Slot 10: shows or hides the model, fades the last animation out and turns the character to its direction. */
    virtual void updateModel();
    /** Slot 11: the id scripts know the character by; the base returns m_Name. */
    virtual const char* getId();
    /** Slot 12: places the model, the sounds, the balloon and the tail at the character's position. */
    virtual void updateModelPlacement();
    /** Slot 13: where the character looks from the camera's view, in degrees: 90 right or 270 left, less 45 from behind. */
    virtual f32 getFaceAngle();
    /** Slot 14: it was hidden with hide(). */
    virtual bool isHidden();
    /** Slot 15: it can be seen: shown, out of its house and not faded for being too near the camera. */
    virtual bool isActive();
    /** Slot 16: it is shown (show and hide). */
    virtual bool isVisible();
    virtual void show();  // slot 17: npc::Show
    virtual void hide();  // slot 18: npc::Hide
    /** Slots 19 to 21: whether the character is outside, or in a house that is open; a closed house hides it. */
    virtual void setHouseOut();
    virtual void clearHouseOut();
    virtual bool isHouseOut();
    /** Slot 22: puts the character at a position at once. */
    virtual void setPos(f32 x, f32 y, f32 z);
    virtual f32 getPosX();  // slot 23
    virtual f32 getPosY();  // slot 24
    virtual f32 getPosZ();  // slot 25
    /** Slots 26 to 28: the character's centre, one unit above its position. */
    virtual f32 getCenterX();
    virtual f32 getCenterY();
    virtual f32 getCenterZ();
    /** Slot 29: the position was set; the base does nothing. */
    virtual void onPosSet();
    /** Slots 30 and 31: how far the camera looks ahead of the character, to the side and in depth (Target); 0. */
    virtual f32 getHitOffsetY();
    virtual f32 getHitOffsetZ();
    /** Slot 32: it moves no faster than its run speed. */
    virtual bool isWalkSpeed();
    /** Slot 33: the footstep sounds and effects that the shown model's animations ask for this frame. */
    virtual void updateAnimeSignals();
    /** Slot 34: plays the footstep that the model's sound signal asks for. */
    virtual void updateFootstepSE();
    /** Slot 35: plays the effect that the model's effect signal asks for. */
    virtual void updateSignalEffect();
    /**
     * Slot 36: the landing's sound and effect (chr::PlayLanding). `checkGround` looks the material up under the
     * character instead of taking the one it stood on.
     */
    virtual void playLanding(bool checkGround);
    /** Slot 37: the landing's sound without its effect, even when it is turned off (chr::PlayLandingSE). */
    virtual void playLandingSE(bool checkGround);
    /** Slot 38: the jump's sound (chr::PlayJump). */
    virtual void playJumpSE();
    /** Slots 39 and 40: the sound and effect of coming onto another ground, and of leaving the old one. */
    virtual void playInSE();
    virtual void playOutSE();
    /** Slot 41: whether a footstep of the model's sound signal is due. */
    virtual bool isFootstepsTiming();
    /** Slot 42: calls `func` with the character's models; the player and the partner add their paper forms'. */
    virtual void forEachModelLoads(const std::function<void(ModelCtrl&)>& func);
    /**
     * Slot 43: decides what the touch `hitInfo` (a collision::hit::HitInfo) means and writes its m_Place. With `react`
     * only an enemy keeps it.
     */
    virtual void checkHit(void* hitInfo, bool react);
    /** Slot 44: after the collision step moved the character: moves its hit shape after it. */
    virtual void updateHitAfter();
    /** Slot 45: the collision kinds that the character's segment tests use; none. */
    virtual u64 getCollisionMask();
    /** Slot 46: chr::SetHitSize. */
    virtual void setHitSize(const math::Vec3& size);
    /** Slots 47 to 52: the box the hammer hits, which is the hit box unless it was made separate. */
    virtual void setSeparateHammerHit(bool enable);
    virtual math::Vec3 getHammerHitSize();
    virtual void setHammerHitSize(const math::Vec3& size);
    virtual math::Vec3 getHammerHitOffsetPos();
    virtual void setHammerHitOffsetPos(const math::Vec3& pos);
    virtual bool isSeparateHammerHit();
    /**
     * Slots 53 to 60: whether the character collides with the map, and with its ceilings, floors and walls. The base
     * has one switch for all; the player and the NPC have one for each side.
     */
    virtual void setCheckToHitMap(bool enable);
    virtual void setCheckToHitMapUpper(bool enable);
    virtual void setCheckToHitMapLower(bool enable);
    virtual void setCheckToHitMapSide(bool enable);
    virtual bool isCheckToHitMap();
    virtual bool isCheckToHitMapUpper();
    virtual bool isCheckToHitMapLower();
    virtual bool isCheckToHitMapSide();
    /** Slots 61 and 62: whether water surfaces over the character are looked for. */
    virtual void setCheckMapWaterSurface(bool enable);
    virtual bool isCheckMapWaterSurface();
    /** Slots 63 and 64: whether the character sticks to the ground as it goes downhill. Guess: from the name. */
    virtual void setCheckMapAdhere(bool enable);
    virtual bool isCheckMapAdhere();
    virtual bool isPlayer();   // slot 65: false
    virtual bool isParty();    // slot 66: false
    virtual void onEncount();  // slot 67: a battle begins; the base does nothing
    /** Slot 68: counts the character as standing on the map at once (chr::ForceHitMapFoot). `on` is not read. */
    virtual void forceHitMapFoot(bool on);
    /** Slot 69: sizes the collision object from the hit box and puts it at the position. */
    virtual void setupHitObj();
    /** Slots 70 to 74: the player's Paper Mode and Tube Mode: begins, ends, in it, rolls, faces left; else false. */
    virtual bool isBeginSlitMode();
    virtual bool isEndSlitMode();
    virtual bool isSlitMode();
    virtual bool isRollMode();
    virtual bool isModeDirLeft();
    /** Slot 75: event 0 is a new motion or model: how the model turns is taken from what it has. */
    virtual void onAnimeEvent(s32 event);
    /** Slot 76: called first by updateAttached; does nothing in any class. */
    virtual void onUpdateAttached();
    /** Slot 77: it stands on the ground. */
    virtual bool isGrounded();
    /** Slot 78: its jump is past the peak. */
    virtual bool isFalling();
    /** Slot 79: its position; the partner gives Mario's. */
    virtual math::Vec3 getPos();
    /** Slot 80: the keys that control it (KeyControl), or null. */
    virtual void* getKeyControl();
    /**
     * Slots 81 and 82: start the talk animation `name` (TalkAnim::start, TalkAnim::startLoop) when the character has
     * one, else play the animation (changeAnime on channel 0).
     */
    virtual void startTalk(const char* name);
    virtual void startTalkLoop(const char* name);
    /** Slot 83: the model has the animation `name`. */
    virtual bool hasTalkAnime(const char* name);
    /** Slot 84: the last frame of the animation on channel 0; 0 without one. */
    virtual f32 getMainAnimeEndFrame();
    /** Slot 85: 1 when the animation on channel 0 has just come round or ended, or there is none; else 0. */
    virtual f32 getMainAnimeLooped();

    static const ChrType* GetStaticType() { return StaticChrType<Chr, NoBase>(); }

    /** Fade the model in or out (chr::StartModelFadeIn, StartModelFadeOut), or end its fade and show it plainly. */
    void startModelFadeIn();
    void startModelFadeOut();
    void setModelFadeToDefault();

    /**
     * Plays the sound `flagName` with the voice `name` (the character's name without one) at the character, when its
     * sounds are on.
     */
    snd::VoiceHandle playSE(const char* flagName, f32 vol, f32 fade);
    snd::VoiceHandle playSE(const char* name, const char* flagName, f32 vol, f32 fade);
    /**
     * The effect and the sound `name` made for the floor `material`: the first of the names built from
     * `name`, `suffix`, the material, the floor `attribute`, the `style` and the map that the resources have,
     * else `name` itself. `follow` makes the effect follow `mtx`; `ray` marks the voice as the character's.
     */
    eft::Handle playMaterialEffect(const char* name, const char* suffix, u32 material,
                                   const math::Mtx43* mtx, const char* attribute, const char* style,
                                   bool follow);
    snd::VoiceHandle playMaterialSE(const char* name, const char* suffix, u32 material, bool ray,
                                    f32 vol, f32 lpf);
    /** Stops the voice `name` (the character's name for null). */
    void stopSE(const char* name);

    /**
     * Shows the "!" or "?" balloon over `chr` for `frame` frames. Static: the script functions keep the call for a
     * null character (a member call would let the compiler assume `this` is not null).
     */
    static void bikkuri(Chr* chr, EmotionBalloonViewType view, f32 frame);
    static void hatena(Chr* chr, EmotionBalloonViewType view, f32 frame);

    /** The position of the model's locator `name`; false when it has none. */
    bool getLocatorPos(math::Vec3* pos, const char* name);

    /** The talk animation's state, created on first use. */
    TalkAnim* getTalkAnim() {
        if (m_TalkAnim == nullptr) {
            TalkAnim* old = m_TalkAnim;
            m_TalkAnim = new TalkAnim();
            delete old;
        }
        return m_TalkAnim;
    }

    /** The wind sway, created on first use. */
    Wind* getWind() {
        if (m_Wind == nullptr) {
            m_Wind.reset(new Wind("Chara"));
        }
        return m_Wind.get();
    }

    /**
     * Records that the position was changed this frame (sys::g_Counter): counts the frames in
     * which it changed, skipping 0.
     */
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

    /**
     * The base isCheckToHitMap (the overrides): the map collision is not turned off, and the character rides
     * on nothing that carries it.
     */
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

    /** The motion's name, or null when there is none. */
    const char* getMotionName() const {
        return m_ModelLoads.m_MotionName.empty() ? nullptr : m_ModelLoads.m_MotionName.c_str();
    }

    void setHouseId(const std::string& id) { m_HouseId = id; }
    void setHelpLabel(const std::string& label) { m_HelpLabel = label; }

    /** Keep a model with a back from showing it, and let it again (chr::DisableBackFace, EnableBackFace). */
    void disableBackFace();
    void enableBackFace();
    /** Mirrors the model's picture. */
    void setImageFlip(bool flip);

    /** The access state, made on first use; the "access" part of the hit shape is switched on then. */
    Access* createAccess();
    /** Sets the balloon and the kind of the access (chr::ActionBalloonType_*, chr::AccessType_*). */
    void setAccessBalloonType(s32 type, s32 accessType);
    /** Limits the access to directions within `max` of `min` (chr::SetAccessLimit). */
    void setAccessLimit(f32 min, f32 max);
    /** Sets the balloon's height as a share of the character's, or how far above the character it is. */
    void setAccessBalloonOffsRate(f32 rate);
    void setAccessBalloonOffsHeight(f32 height);
    /** Builds the "access" part of the hit shape again from its size. */
    void refreshHitShape();

    /**
     * The material under the character's feet: the water surface, else the lower map check's or the
     * map's (chr::GetFootCollisionMaterial, hit::GetFootMaterial).
     */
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

    /** Brings the character, and first all that it rides on, to its place and pose at once. */
    void updateAttached();

    /** Places the character on what it rides, its model at the position, and its riders on it. */
    void updateRide();

    /**
     * Plays the animation `name` on channel `index`, with the last one fading out over `blend` frames. Returns 0 when it
     * was started, 1 when it plays already and 2 when the animation is fixed.
     */
    s32 changeAnime(const char* name, s32 index, f32 blend, bool force, bool keepFrame);
    /**
     * Makes `name` the motion (m_MotionName) when the character has animations and it differs; whether it
     * changed (msg::Message::stateScroll).
     */
    bool changeMotion(const char* name);

    /**
     * The animation on channel `index` of the model (the character's script functions chr::GetAnimeFrame,
     * IsAnimeEnd, ...). Without a frame control: frame and end frame 0, and the animation ended.
     */
    f32 getAnimeFrame(s32 index);
    void setAnimeFrame(f32 frame, s32 index);
    bool isAnimeEnd(s32 index);
    bool isAnimeLoopTiming(s32 index);
    f32 getAnimeEndFrame(s32 index);

    /** Turns the character to m_Dir and picks the model for the side shown; `direct` turns at once. */
    void applyDir(bool direct, bool force);

    /** The camera's angle around the character's model. */
    f32 getCameraAngle();
    /** Turns the character's direction to the side it shows, left or right in the view; `finish` ends the turn. */
    void setDirFromCamera(bool finish);
    /** The unit vector of that direction. */
    math::Vec3 getCameraSideVec();
    /** Take the front or the back of the first and of the second set of models, as the character faces. */
    void selectBackModel();
    void selectNoBackModel();
    /** Pauses the animations of `sub` (a slit model) under the character's system flags. */
    void applySystemFlag(const ModelCtrl* sub);
    /**
     * Counts the player's turns, hammer swings and jumps while m_GetPlayerAction is set (chr::GetPlayerDirCount). A
     * count starts over when no new one follows within its limit.
     */
    void updatePlayerActionCount();
    /** Restarts the Bob-omb breath at the locator "Lct_Breath" every 180 frames while m_BomBreath is set. */
    void updateBomBreath();
    /** Moves the hit shape to the character; one that turns freely (3D) also takes the model's rotation. */
    void updateHitShapeMtx();
    /**
     * Makes the "access" part of the hit shape from `shape`, which only answers to the player: a box when `box`, else
     * a cylinder for a round base or an ellipse.
     */
    void setupAccessShape(const AccessShape& shape, bool box);
    /** Starts the effect `label` on the character, `offset` away, so that it follows it. */
    eft::Handle entryEffect(const char* label, const math::Vec3& offset);
    /** Starts the effect `label` at the character's position plus `offset`, where it stays. */
    eft::Handle entryEffectAtPos(const char* label, const math::Vec3& offset);
    /**
     * Starts the footstep effect `label` ("_BG" is added for Mario in the background) on the material under the feet, at
     * the model's effect locator (m_EffectLctName) or the model. On water it is at the surface, and for the paper and
     * the roll mode it faces their way.
     */
    eft::Handle entryFootstepEffect(std::string_view label);
    /** The model's animation that the motion calls `name`, for the present model style; null for none. */
    const char* getMotionAnimeName(const char* name);
    /** Plays the light animation `name` on channel `index` (chr::ChangeLightAnime). */
    void changeLightAnime(const char* name, s32 index);
    /** The collision step's first part for the character: updateMove, or for one that isn't moved here its place. */
    void updatePosition(collision::object::ObjRoot* obj);
    /**
     * The collision step's last part: records what the hit shape touched this frame (m_HitPlaceFlags, m_HitChr and
     * m_HitChrs), then runs updateHit. It does nothing in a battle and for a character that is not moved here.
     */
    void updateHitChr(collision::object::ObjRoot* obj);
    /** Notes that the character stands on the mesh `part` of the map, which carries it along (MoveWithGround). */
    void setGroundPart(u32 part);
    void applyRideMtx();
    /** Brings what the character rides on up to date first, then the character and its pose; once a frame. */
    void updateFollowChain();
    /** Rides `target` as `param` says (chr::SetFollow). */
    void setFollow(const ChrHandle& target, const FollowParam& param);
    /**
     * How many characters hang on each other from this one on, up or down (up to 9 levels; 0 while the field stands
     * still for a battle), plus 0x10000 on moving ground. The collision step takes them in this order.
     */
    u32 getFollowDepth(u32 level);
    /** Makes `count` script work variables and frees the old ones. */
    void setWorkCount(s32 count);
    /** Sizes the hit box to the parts of `mesh` when the data gave no size. */
    void fitHitSizeToModel(const collision::mesh::MeshData* mesh);
    /**
     * Moves this character's model in the depth of the view (m_SubOffsetPos), so that its paper and `other`'s don't
     * lie in one another: each frame a third of the way to `range` toward the camera when it is in front of `other`, or
     * away from it when it is behind. With `half` it goes behind unless it is well in front, and then has no offset.
     * This is done while they are closer than `range` in depth and closer than `scale` times half their widths. The
     * character must collide and ride nothing, and with `onlyInEvent` an item must be shown; `force` skips these tests.
     */
    void correctOverlap(Chr* other, f32 range, f32 scale, bool onlyInEvent, bool half, bool force);
    /**
     * Keeps this character's paper and the partner's apart in depth (correctOverlap). With `checkMode` only while Mario hides with Vivian or uses the shell, or the
     * partner's own action runs; else the offset goes back to none.
     */
    void correctOverlapParty(bool onlyInEvent, f32 range, f32 scale, bool half, bool force, bool checkMode);

    // The members of Param (0x20 to 0x6a8) come first.
    Owner* m_Owner;  // 0x6a8: its manager
    bool m_UpdateEnabled;  // 0x6b0: the character has been set up; before, the derived classes' updates do nothing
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
    /**
     * The swing (PrBase) starts here. Its other members are the bounce members below, so that only its two lists are
     * freed here.
     */
    struct PrBaseLists {
        std::vector<gfx::models::DefaultObj*> m_Models;  // 0x00
        std::vector<PrBase::Bone> m_Bones;               // 0x18
    } m_PrBaseLists;
    PrBase& getPrBase() { return *reinterpret_cast<PrBase*>(&m_PrBaseLists); }
    // The squash of the model as the character lands (set by updateBefore and the partner's
    // Landing and Stay states from player::g_MoveWork; the names are invented).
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
    u8 pad_979[0x97c - 0x979];
    s32 reserved_97c;     // 0x97c: SyncBones::updateVisible takes the flags from here on (SyncBones::ChrState)
    bool reserved_980;    // 0x980
    u8 pad_981[0x984 - 0x981];
    u32 m_StatusFlags;  // 0x984 (chr::STATUS_*)
    u32 m_StyleFlags;   // 0x988 (STYLE_*)
    u32 m_AttributeFlags;  // 0x98c (chr::ATTR_*)
    u32 m_HitResultFlags;  // 0x990 (chr::CheckHits)
    u32 m_HitCheckFlags;  // 0x994 (chr::CHECK_FLG_*)
    u32 m_ReactionFlags;  // 0x998: collision::hit::HIT_PLACE_FLAG_*
    u32 m_FollowFlags;  // 0x99c (FOLLOW_FLAG_HIDDEN; the other bits are not known)
    Jump m_Jump;  // 0x9a0 (isFalling reads its `falling`)
    bool m_DamageEventStarted;  // 0x9c8: a damage reaction was started (the party damage* functions)
    u8 pad_9c9[0x9cc - 0x9c9];
    s32 m_DamageEventCount;     // 0x9cc
    DamageEventContext m_DamageEvent;  // 0x9d0: the damage event script (party::SetDamageEvent)
    ChrHandle m_DamageHitChr;       // 0x9e8
    u8 pad_a08[0xa10 - 0xa08];
    // 0xa10: a throw (Bound) or a flight to a point; reached through getBound.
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
    collision::object::ObjRoot* m_HitShape;  // 0xaf0
    HitObject* m_HitObject;  // 0xaf8
    bool m_FollowsHit;    // 0xb00: moves with its hit shape (updatePosition)
    bool m_MoveByOwner;   // 0xb01: moved by its owner, not by itself (updatePosition)
    u8 pad_b02[0xb08 - 0xb02];
    Access* m_Access;      // 0xb08 (chr::CreateAccess)
    s32 m_AccessDirType;   // 0xb10: from which sides Mario can access it (chr::AccessDirType_*)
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
    std::unique_ptr<StyleMode> m_Pera;  // 0xc90: the paper style it is in (PERA_*)
    std::unique_ptr<Footprints> m_Footprints;  // 0xc98
    u8 pad_ca0[0xcac - 0xca0];
    // 0xcac: it stands still while it is off the screen (updateHit; DisposMobj::screenCull).
    bool m_ScreenCull;
    u8 pad_cad[0xcb0 - 0xcad];
    snd::Handle m_SoundTrigger;  // 0xcb0 (chr::SoundTriggerSetString)
    // The sounds of what the player does here (snd::GogoS::PrepareField gives Mario his map's).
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
    /** The rides of the characters riding this one. */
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

// Kept (possibly original): instantiated in src/wld/chr/chr_handle.cpp and src/wld/fld/handles.cpp only, so that the
// other files reach the nodes as another file's.
extern template const ChrType* StaticChrType<Chr, NoBase>();

/** `chr` as a T, or null when it is null or of another class (T::GetStaticType() is its node). */
template <class T>
inline T* DynamicCast(Chr* chr) {
    if (chr == nullptr) {
        return nullptr;
    }
    const ChrType* type = static_cast<const ChrType*>(chr->getChrType());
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

static_assert(offsetof(Chr, m_HitPlaceFlags) == 0x214, "Chr layout");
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

/** Frees the owning character's tail (see TailOwner). */
inline TailOwner::~TailOwner() {
    Chr* chr = reinterpret_cast<Chr*>(reinterpret_cast<char*>(this) - offsetof(Chr, m_TailOwner));
    Tail* tail = chr->m_Tail;
    chr->m_Tail = nullptr;
    delete tail;
}

/**
 * Calls `func` with each of the character's render objects, making each the current one in turn (nothing when
 * `chr` is null).
 */
void ForEachModel(Chr* chr, const std::function<void(gfx::models::DefaultObj*)>& func);

/**
 * The setup of a character's model: SetupAfterReflection makes its reflection be drawn after the scene (`kind` names
 * its group of settings), SetupItemAfterReflection does it for an item, whose reflection starts off. EnablePeraShadow
 * gives a paper model its shadow, and SetupMapTextures puts the field's own versions of the textures "_MM" and "_DM" on.
 */
void SetupAfterReflection(Chr* chr, const char* kind, size_t category, s32 priority, s32 flags);
void SetupItemAfterReflection(Chr* chr);
void EnablePeraShadow(Chr* chr, bool castShadow);
void SetupMapTextures(Chr* chr);

/** Ends the turn of `direction` at its target. */
// FAKE: these are what the script functions chr::FinishPera, chr::DestroyAnime and npc::IsPausedAction do. They are in
// other files (pera_calculator.cpp, script_func.cpp), so that the functions' test for a missing character stays in front.
void FinishDirectionTurn(Direction& direction);
/** Removes the animation of channel `index`. */
void DestroyModelAnime(ModelCtrl& ctrl, s32 index);
/** Whether the running action script of `actions` is paused. */
bool IsActionPaused(const ActionScripts* actions);

}  // namespace chr
}  // namespace wld
