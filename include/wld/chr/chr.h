#pragma once

// A character: anything that stands and moves in the world (players, partners, NPCs, map
// objects, items; RTTI wld::chr::Chr). Its bases are wld::Object at 0, the node of its manager's
// list at 0x10 and its parameters (wld::chr::Param) at 0x20. The constructor is at 0x710040f238.
// Only the members the script natives use are mapped; offsets in comments are from the character.

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "as/context.h"
#include "eft/handle.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "nn/util/util_IntrusiveList.h"
#include "snd/handle_ptr.h"
#include "sys/system.h"
#include "types.h"
#include "wld/chr/model.h"
#include "wld/chr/pera_calculator.h"
#include "wld/chr/script_func.h"
#include "wld/chr/style_mode.h"
#include "wld/chr/talk_anim.h"
#include "wld/chr/wind.h"
#include "wld/handle.h"

namespace as {
class Variable;
}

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
    void update(f32 camDir, f32 dir, f32 viewAngle, Chr* chr, const math::Vec3& pos,
                const math::Vec3& view, bool fixPeraDir, bool paused);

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
    u8 pad_49[0x4a - 0x49];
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

// What a character is and how it moves (RTTI wld::chr::Param; battle effects have one too). Where
// it ends is not known: the members up to 0x200 are placed here.
class Param {
public:
    // The unit vector of m_Dir (0x71005109f0; chr::GetDirVec).
    math::Vec3 getDirVec() const;

    math::Vec3 m_FirstPos;  // 0x20: where the character was placed
    math::Vec3 m_Position;  // 0x30
    math::Vec3 m_DispOffsetPos;  // 0x40: where the model is drawn, from the position
    u8 pad_50[0x60 - 0x50];
    math::Vec3 m_SetPos;      // 0x60: the position as last set from outside
    math::Vec3 m_SetPosPrev;  // 0x70
    u8 pad_80[0x90 - 0x80];
    math::Vec3 m_MoveVec;  // 0x90: the last frame's movement
    math::Vec3 m_HitOffsetPos;  // 0xa0
    u8 pad_b0[0xc0 - 0xb0];
    math::Vec3 m_Scale;  // 0xc0
    u8 pad_d0[0xe0 - 0xd0];
    math::Vec3 m_Rot;        // 0xe0
    math::Vec3 m_2ndRot;     // 0xf0
    math::Vec3 m_RotCenter;  // 0x100
    u8 pad_110[0x120 - 0x110];
    f32 m_AccessRangePlus;  // 0x120
    f32 m_HitHeight;  // 0x124
    f32 m_HitWidth;   // 0x128
    f32 m_HitDepth;   // 0x12c
    f32 m_Weight;      // 0x130: divides the bound's speeds (Bound::update)
    u8 pad_134[0x138 - 0x134];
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
    u8 pad_1c4[0x1d0 - 0x1c4];
    math::Vec3 m_AccessBaseSize;   // 0x1d0: the size as last set by the script
    u8 pad_1e0[0x1f0 - 0x1e0];
    math::Vec3 m_TalkableIconOffset;  // 0x1f0
};

// The collision object that follows a character (the object at 0x348; the class is not mapped).
struct HitObj {
    // A point where the object touched the map (0x70 bytes; the class is not mapped).
    struct Contact {
        // Forgets the contact: no part, the normal straight up.
        void reset() {
            part = 0;
            normal = math::Vec3(0.0f, 1.0f, 0.0f);
            group = -2;
        }

        u8 pad_0[0x20];
        s16 part;  // 0x20
        u8 pad_22[0x30 - 0x22];
        math::Vec3 normal;  // 0x30
        u8 pad_40[0x60 - 0x40];
        s16 group;  // 0x60
        u8 pad_62[0x70 - 0x62];
    };

    // Places the probe contacts around the position from the shape (0x71008fd670).
    void updateProbes();

    math::Vec3 pos;
    math::Vec3 nextPos;  // 0x10
    bool isResolved;
    u8 pad_21[0x60 - 0x21];
    math::Vec3 pushes[5];  // 0x60: cleared when the object is set up
    s32 pushCount;  // 0xb0
    f32 jumpParam;  // 0xb4: the character's jump data + 0x38
    u8 pad_b8[0xc0 - 0xb8];
    math::Vec3 prevPos;
    u8 pad_d0[0x170 - 0xd0];
    f32 offsetY;    // 0x170: 1.2 for characters, the style's for the player
    f32 maxRadius;  // 0x174: the larger of the size's x and z
    f32 minRadius;  // 0x178: the smaller
    u8 pad_17c[0x190 - 0x17c];
    math::Vec3 size;      // 0x190
    u8 pad_1a0[0x1b0 - 0x1a0];
    math::Vec3 baseSize;  // 0x1b0
    math::Mtx43 matrix;  // 0x1c0: identity when set up
    u8 pad_200[0x122e0 - 0x200];
    math::Vec3 startPos;  // 0x122e0
    u8 pad_122f0[0x122f4 - 0x122f0];
    f32 probeRate;      // 0x122f4: 0.11 over the radius for the player
    f32 probeRateWide;  // 0x122f8: 0.77 over the radius for the player
    u8 pad_122fc[0x12a00 - 0x122fc];
    Contact* contacts;  // 0x12a00: the probes (in the object's own buffer)
    s32 contactCount;   // 0x12a08
    u8 pad_12a0c[0x12c40 - 0x12a0c];
    Contact groundContact;  // 0x12c40
    u8 pad_12cb0[0x12ce0 - 0x12cb0];
    bool stayPushed;  // 0x12ce0: cleared when the player's stop state starts
    bool stayPushedPrev;  // 0x12ce1: cleared with it when the object is set up
    u8 pad_12ce2[0x12cf4 - 0x12ce2];
    f32 stayTime;  // 0x12cf4: frames the player has stood still, up to 1000 (the stop state)
    u8 pad_12cf8[0x17f50 - 0x12cf8];
    // Which sides of the map the character collides with (Chr::setCheckToHitMapUpper, ...).
    bool checkUpper;  // 0x17f50
    bool checkSide;   // 0x17f51
    bool checkLower;  // 0x17f52
    u8 pad_17f53[0x17f66 - 0x17f53];
    bool fallFromWalk;  // 0x17f66: follows Player::m_FallFromWalk
};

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

            u8 pad_0[0x108];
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
        u8 pad_34[0x90 - 0x34];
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
    };

    // The shape called `name` (0x71008cb710).
    Part* findPart(std::string_view name);

    // Sets the collision mask of every part and the mask new parts get (mobj::EnableShapeHitMaskParty).
    void setCollideMask(u32 mask) {
        for (std::vector<Part*>::iterator it = parts.begin(), end = parts.end(); it != end; ++it) {
            (*it)->setCollideMask(mask);
        }
        collideMask = mask;
    }

    u8 pad_0[0x20];
    std::vector<Part*> parts;  // 0x20
    u8 pad_38[0x104 - 0x38];
    u32 collideMask;  // 0x104: the mask of the parts added later
    bool enabled;  // 0x108 (chr::EnableHit, DisableHit)
    u8 pad_109[0x10c - 0x109];
    bool active;   // 0x10c (chr::IsEnabledHit)

    // Both flags set (chr::IsEnabledHit).
    bool isEnabled() const { return enabled && active; }
};

// What registers the parts of a character's HitShape (the object at 0xaf8; the class is not
// mapped).
class HitObject {
public:
    // Slots 0 to 3 (the destructors and two not traced).
    virtual ~HitObject();
    virtual void slot2();
    virtual void slot3();
    // Slot 4: sets the box of `part` (size, then offset from the character).
    virtual void resizePart(HitShape::Part* part, f32 sizeX, f32 sizeY, f32 sizeZ, f32 offsetX,
                            f32 offsetY, f32 offsetZ);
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
};

// The access balloon and state of a character (the object at 0xb08; the class is not mapped).
struct Access {
    u8 pad_0[0x14];
    s32 balloonDir;  // 0x14 (chr::BalloonDir_*)
    u8 pad_18[0x1c - 0x18];
    s32 state;       // 0x1c: 0 when enabled, -1 when disabled
};

// How a character jumps: an entry of the table the executable exports as the symbol
// "wld::chr::s_jumpData" (0x48 bytes each, ended by a null name; the class name is not known).
struct JumpData {
    const char* name;  // "mario_jumpstand", ...
    u8 pad_8[0x38 - 0x8];
    f32 hitObjParam;  // 0x38: copied into the player's HitObj (HitObj::jumpParam)
    u8 pad_3c[0x48 - 0x3c];
};

// The clock a character's owner runs by (the class is not mapped).
struct FrameClock {
    u8 pad_0[0x10];
    f32 m_Frames;  // 0x10: frames since the last update
};

// What a character belongs to (the object Chr + 0x6a8 points at; the class is not mapped).
struct Owner {
    u8 pad_0[0x20];
    FrameClock* m_Clock;  // 0x20
};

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

    Chr* chr;  // the owner
    u8 pad_8[0x58 - 0x8];
    f32 speedY;   // 0x58
    f32 speed;    // 0x5c: the sliding speed, 0 once it has stopped
    f32 dir;      // 0x60: the direction of the slide
    u8 pad_64[0x90 - 0x64];
    f32 gravity;  // 0x90
    f32 damping;  // 0x94
    f32 bounce;   // 0x98
    u8 pad_9c[0xa0 - 0x9c];
};

// What a character rides on (the object at 0xde0; the class is not mapped). Chr::updateAttached
// recurses into the character it names.
struct Ride {
    Handle<Chr> chr;  // the character ridden
    u8 pad_20[0x74 - 0x20];
    bool ignoreVisible;  // 0x74 (chr::SetIgnoreVisibleOfFollow)
    bool keepHitMap;  // 0x75 (chr::SetIgnoreHitOfFollow stores its argument here): the rider still collides with the map itself
    u8 pad_76[0x80 - 0x76];
    // The rider's placement relative to the locator it follows (chr::ClearRelativeFollowMtx,
    // ClearRelativeFollowTranslate).
    math::Mtx43 relativeMtx;  // 0x80
};

struct GroundInfo {
    bool isResolved;
};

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
const s32 STATUS_NO_HIP_ATTACK = 0x400;
// Set by the Zombie states of map objects and items: the character can be removed.
const s32 STATUS_REMOVABLE = 0x20000000;
const s32 STATUS_NO_HIT_MAP = 0x20000;  // Chr::isCheckToHitMap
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

// Bits of Chr::m_StyleFlags.
const u32 STYLE_LOCATOR_VISIBILITY = 0x1;  // chr::SetLctVisible, TrySetLctVisible
const u32 STYLE_SPEEDUP = 0x40;        // chr::EnableSpeedup
const u32 STYLE_BLINK = 0x10;          // cleared by player::EndBlink
const u32 STYLE_SLOWDOWN = 0x80;       // chr::EnableSlowdown
const u32 STYLE_BACKGROUND = 0x100;    // chr::EnableBackGroundMode
const u32 STYLE_SLIT_MODE = 0x200;     // party::IsSlitModeStyle
const u32 STYLE_YOSHI_RIDE = 0x1000;   // player::BeginYoshiRide
const u32 STYLE_BARREL_LIFT = 0x2000;  // player::BeginBarrelLift
const u32 STYLE_DOT = 0x4000;          // chr::EnableDotMode

// The bit of Chr::m_DrawFlags that isDrawn tests.
const u32 DRAW_FLAG_DRAWN = 0x80;

// Chr::m_ExistState: left out of the managers' lists.
const s32 EXIST_STATE_REMOVED = 2;

// Bits of Chr::m_HitCheckFlags (script constants chr::CHECK_FLG_*).
const u32 CHECK_FLG_PLAYER_ACCESS = 0x4;       // npc::EnableTalk, DisableTalk
const u32 CHECK_FLG_COLLISION_FLY = 0x100000;  // npc::SetEnableCollision_Fly
// The two bits npc::SetEnableCollision_BoundWeapon sets.
const u32 CHECK_FLG_COLLISION_BOUND = 0x200000;
const u32 CHECK_FLG_COLLISION_WEAPON = 0x400000;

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
template <class T, class B>
inline const ChrType* StaticChrType() {
    static ChrType s_Type(B::GetStaticType());
    return &s_Type;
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

class Chr : public Object, public nn::util::IntrusiveListBaseNode<Chr>, public Param {
public:
    virtual ~Chr();
    virtual void attach();             // slot 2 (0x7100410f6c): forwards to the object at 0x6a8
    virtual void updateVisibility();   // slot 3 (0x7100410f80)
    virtual void updateBefore();       // slot 4 (0x7100411728)
    virtual void updateMove();         // slot 5 (0x7100411cd8)
    virtual void updateHit();          // slot 6 (0x7100412df8)
    // Slot 7 (0x710041d498): the node of the object's class in the type tree (a ChrType).
    virtual void* getDefaultParam();
    virtual void onUpdateBegin();      // slot 8 (0x71004151f8): empty
    virtual void onUpdateEnd();        // slot 9 (0x7100411a28): empty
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
    virtual void notifyEvent(void* event);  // slot 42 (0x7100418344)
    virtual void checkHit(void* result, s32 kind);  // slot 43 (0x710041910c)
    virtual void updateHitAfter();     // slot 44 (0x7100419df8)
    virtual Chr* getRideChr();         // slot 45 (0x710041a044): null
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
    virtual void stopAnime();          // slot 83 (0x710041c40c)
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
            m_TalkAnim.reset(new TalkAnim());
        }
        return m_TalkAnim.get();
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
        return m_MotionName.empty() ? nullptr : m_MotionName.c_str();
    }

    void setHouseId(const std::string& id) { m_HouseId = id; }
    void setHelpLabel(const std::string& label) { m_HelpLabel = label; }

    void disableBackFace();  // 0x71004162c0
    void enableBackFace();   // 0x71004165fc
    // Defined in src/wld/chr/chr.cpp; the game has no out-of-line copy.
    void setImageFlip(bool flip);

    void createAccess();                                    // 0x710041b5f4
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

    // 0x71004183e4: plays the animation `name` on channel `index` (chr::ChaseLoopInit, the jump
    // natives).
    void changeAnime(const char* name, f32, s32 index, bool, bool);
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

    u32 m_PosChangeFrame;  // 0x200
    u32 m_PosChangeCount;  // 0x204
    u8 pad_208[0x210 - 0x208];
    s32 m_HitCorrect;              // 0x210 (chr::Correct*)
    u32 m_DrawFlags;               // 0x214: bit 7 is isDrawn
    u8 pad_218[0x220 - 0x218];
    u64 m_HitMapFlag;              // 0x220
    u32 m_HitMapSideMaterial;      // 0x228
    u8 pad_22c[0x230 - 0x22c];
    math::Vec3 m_HitMapSidePos;    // 0x230
    math::Vec3 m_HitMapSideNormal; // 0x240
    u8 pad_250[0x2d8 - 0x250];
    u64 m_HitFootFlag;             // 0x2d8
    u32 m_HitFootMaterials[2];     // 0x2e0 (chr::GetFootCollisionMaterial)
    u8 pad_2e8[0x320 - 0x2e8];
    bool m_CheckMapWaterSurface;   // 0x320 (setCheckMapWaterSurface)
    bool m_SurfaceFound;           // 0x321 (chr::IsInWaterSurface)
    u8 pad_322[0x324 - 0x322];
    f32 m_SurfaceHeight;           // 0x324
    s32 m_SurfaceMaterial;         // 0x328 (SURFACE_*)
    u8 pad_32c[0x340 - 0x32c];
    bool m_CheckMapAdhere;         // 0x340 (setCheckMapAdhere)
    u8 pad_341[0x348 - 0x341];
    HitObj* m_HitObj;          // 0x348
    GroundInfo* m_GroundInfo;  // 0x350
    u8 pad_358[0x35c - 0x358];
    bool m_FixAnime;           // 0x35c (chr::FixAnime, IsFixAnime)
    u8 pad_35d[0x364 - 0x35d];
    // Sound and effect switches and labels (EnableSE, SetLandingSE, EnableEffect, ...).
    bool m_SE;                    // 0x364
    bool m_FootstepSE;            // 0x365
    bool m_FootstepSESub;         // 0x366: set and cleared with m_FootstepSE
    u8 pad_367;
    f32 m_FootstepSEVolume;       // 0x368
    f32 m_FootstepSELpf;          // 0x36c
    char m_LandingSELabel[0x40];  // 0x370
    bool m_LandingSE;             // 0x3b0
    u8 pad_3b1[0x3f1 - 0x3b1];
    bool m_JumpSE;                // 0x3f1
    char m_HammerSELabel[0x40];   // 0x3f2
    bool m_HammerSE;              // 0x432 (player::EnableHammerSE)
    u8 pad_433[0x4b3 - 0x433];
    bool m_HammerEffect;          // 0x4b3 (player::EnableHammerEffect)
    f32 m_HammerEffectScale;      // 0x4b4
    u8 pad_4b8[0x520 - 0x4b8];
    char m_LandingEffectLabel[0x40];  // 0x520
    u8 pad_560[0x564 - 0x560];
    bool m_FootstepEffect;        // 0x564
    u8 pad_565;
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
    s32 m_GroundHitIndex;  // 0x620
    u8 pad_624[0x628 - 0x624];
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
    u8 pad_69a[0x6a0 - 0x69a];
    s32 m_SlitFrame;  // 0x6a0: cleared when the player's stop state starts
    u8 pad_6a4[0x6a8 - 0x6a4];
    Owner* m_Owner;  // 0x6a8: what the character belongs to (attach() forwards to it)
    bool m_UpdateEnabled;  // 0x6b0: the NPC runs the base updateBefore and updateChildren
    u8 pad_6b1[0x6f8 - 0x6b1];
    char m_Name[0x40];  // 0x6f8
    // 3 from the constructor; the managers' character lists (chr::Manager::getChrList,
    // party::Manager::getActivePartyList) leave out EXIST_STATE_REMOVED.
    s32 m_ExistState;  // 0x738
    u8 pad_73c[0x7d0 - 0x73c];
    gfx::Handle<base::Model> m_Model;  // 0x7d0
    u8 pad_7f0[0x808 - 0x7f0];
    std::string* m_AnimeNames;  // 0x808: the animation playing, by anime index (changeAnime)
    u8 pad_810[0x820 - 0x810];
    std::string* m_LightAnimeNames;  // 0x820: the light animation playing, by index (chr::ChangeLightAnime)
    u8 pad_828[0x870 - 0x828];
    std::string m_MotionName;   // 0x870: the motion the animations follow (npc::PopActionPrev)
    u8 pad_888[0x8a0 - 0x888];
    Direction m_Direction;  // 0x8a0
    u8 pad_928[0x984 - 0x928];
    u32 m_StatusFlags;  // 0x984 (chr::STATUS_*)
    u32 m_StyleFlags;   // 0x988 (STYLE_*)
    u32 m_AttributeFlags;  // 0x98c (chr::ATTR_*)
    u32 m_HitResultFlags;  // 0x990 (chr::CheckHits)
    u32 m_HitCheckFlags;  // 0x994 (chr::CHECK_FLG_*)
    u32 m_ReactionFlags;  // 0x998
    u8 pad_99c[0x9a0 - 0x99c];
    bool m_Culled;  // 0x9a0 (isCulled)
    u8 pad_9a1[0x9b8 - 0x9a1];
    const JumpData* m_JumpData;  // 0x9b8: an entry of wld::chr::s_jumpData (player::ChangeJumpParamOnce)
    u8 pad_9c0[0x9c8 - 0x9c0];
    bool m_DamageEventStarted;  // 0x9c8: a damage reaction was started (the party damage* functions)
    u8 pad_9c9[0x9d0 - 0x9c9];
    as::ContextHandle m_DamageEvent;  // 0x9d0: the damage event script (party::SetDamageEvent)
    u8 pad_9e8[0xa10 - 0x9e8];
    // The bound lives in a buffer of 8-byte words (0xa10) and is reached through a cast: main
    // addresses its members at odd multiples of 4 from the buffer's start and the others from
    // the character.
    u64 m_BoundBuffer[sizeof(Bound) / sizeof(u64)];
    Bound& getBound() { return *reinterpret_cast<Bound*>(m_BoundBuffer); }
    bool m_GetPlayerAction;  // 0xab0
    u8 pad_ab1[0xab4 - 0xab1];
    s32 m_PlayerActionCounts[PLAYER_ACTION_COUNT_MAX];  // 0xab4
    u8 pad_ad8[0xae0 - 0xad8];
    Target* m_CamTarget;  // 0xae0: what the camera follows (cam::SetRoadTargetChr)
    Tail* m_Tail;          // 0xae8 (party::VivianTailOn)
    HitShape* m_HitShape;  // 0xaf0
    HitObject* m_HitObject;  // 0xaf8
    u8 pad_b00[0xb08 - 0xb00];
    Access* m_Access;      // 0xb08 (chr::CreateAccess)
    s32 m_AccessDirType;   // 0xb10
    u8 pad_b14[0xb18 - 0xb14];
    ActionScripts m_ActionScripts;  // 0xb18
    as::Variable** m_Works;  // 0xc58: PRIV_WORK_COUNT private variables, then the script's
    u8 pad_c60[0xc68 - 0xc60];
    snd::Handle m_SoundActor;    // 0xc68: the sound actor its voices play from (chr::PlaySE)
    bool m_HidingSE;             // 0xc78 (chr::EnableHidingSE, DisableHidingSE)
    u8 pad_c79;
    bool m_HitMapDisabled;       // 0xc7a: no collision with the map at all
    bool m_StateReady;           // 0xc7b: state changes run at once (else an NPC keeps the request)
    bool m_Visible;              // 0xc7c (show, hide, isHidden)
    bool m_HouseOut;             // 0xc7d (setHouseOut, clearHouseOut, isHouseOut)
    bool m_ForceShowEffect;      // 0xc7e
    bool m_DisableDistanceHide;  // 0xc7f
    bool m_DistanceHidden;       // 0xc80: hidden by its distance from the camera
    u8 pad_c81[0xc88 - 0xc81];
    std::unique_ptr<Wind> m_Wind;  // 0xc88
    StyleMode* m_Pera;  // 0xc90 (owned; freed by the destructor)
    u8 pad_c98[0xcb0 - 0xc98];
    snd::Handle m_SoundTrigger;  // 0xcb0 (chr::SoundTriggerSetString)
    u8 pad_cc0[0xcdc - 0xcc0];
    bool m_LockLook;             // 0xcdc: chr::LockLook, UnlockLook
    u8 pad_cdd[0xce0 - 0xcdd];
    math::Vec3 m_LockLookPos;    // 0xce0: the position chr::LockLook keeps the character facing
    Handle<Chr> m_LockLookTarget;  // 0xcf0: the character chr::LockLook keeps it facing
    u8 pad_d10[0xdb8 - 0xd10];
    std::string m_EffectLctName;  // 0xdb8
    u8 pad_dd0[0xdd8 - 0xdd0];
    s32 m_BlendCh;                // 0xdd8 (chr::SetBlendCh)
    u8 pad_ddc;
    bool m_OverrideMaterialSet;   // 0xddd
    u8 pad_dde[0xde0 - 0xdde];
    Ride* m_Ride;  // 0xde0: what the character rides on, or null
    u8 pad_de8[0xef0 - 0xde8];
    std::unique_ptr<TalkAnim> m_TalkAnim;  // 0xef0 (chr::SetupTalk*)
    s32 m_HitMoveReaction;        // 0xef8 (chr::HIT_MOVE_REACTION_*)
    bool m_BomBreath;             // 0xefc
    u8 pad_efd[0xf08 - 0xefd];
    eft::Handle m_BomBreathEffect;  // 0xf08
};

// FAKE: the nodes are reached through the GOT, as when another unit defines them; the
// instantiations are in src/wld/chr/chr_handle.cpp and src/wld/fld/handles.cpp.
extern template const ChrType* StaticChrType<Chr, NoBase>();

// `chr` as a T, or null when it is null or of another class (T::GetStaticType() is its node).
template <class T>
T* DynamicCast(Chr* chr) {
    if (chr == nullptr) {
        return nullptr;
    }
    const ChrType* type = static_cast<const ChrType*>(chr->getDefaultParam());
    const ChrType* target = T::GetStaticType();
    for (; type != nullptr; type = type->m_Parent) {
        if (type == target) {
            return static_cast<T*>(chr);
        }
    }
    return nullptr;
}

static_assert(offsetof(Chr, m_DrawFlags) == 0x214, "Chr layout");
static_assert(offsetof(Chr, m_ActionScripts) == 0xb18, "Chr layout");

// Calls `func` with each of the character's render objects, making each the current one in turn
// (nothing when `chr` is null; 0x7100510ec0).
void ForEachModel(Chr* chr, const std::function<void(gfx::models::DefaultObj*)>& func);

}  // namespace chr
}  // namespace wld
