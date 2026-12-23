// The script namespace `chr`: a character's direction, rotation, pera type and chasing.

#include <cmath>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "collision/hit/check_c_tree.h"
#include "gfx/camera.h"
#include "gfx/models/default_obj.h"
#include "math/angle.h"
#include "math/interp.h"
#include "math/math.h"
#include "math/quat.h"
#include "math/random.h"
#include "math/vector.h"
#include "script/game.h"
#include "sys/time/manager.h"
#include "wld/handle_serial_first.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/chr/pera_calculator.h"
#include "wld/cam/manager.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/player/player.h"
#include "nn/util/util_VectorZeroW.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

#define HIDDEN __attribute__((visibility("hidden")))

// The object a handle points at, or null once it is gone.
// FAKE: the unchecked lookup reading the serial first, as some natives' code does.
static Chr* LookupSerialFirst(const ChrHandle& handle) {
    u64 serial = handle.m_Serial;
    util::HandleSlot* slots = util::g_HandleSlots[handle.m_Type];
    util::HandleSlot& slot = slots[handle.m_Index];
    Chr* chr = static_cast<Chr*>(slot.object);
    return slot.serial == serial ? chr : nullptr;
}

// Keeps the back of a paper character from being drawn.
static void DisableBackFace(ChrHandle handle) {
    handle->disableBackFace();
    as::Context::current()->done();
}

// Lets the back of a paper character be drawn again.
static void EnableBackFace(ChrHandle handle) {
    handle->enableBackFace();
    as::Context::current()->done();
}

// The direction a character faces, in degrees.
static f32 GetDir(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Dir;
}

// Lets the game turn a character again.
static void EnableSetDir(ChrHandle handle) {
    handle->m_SetDirDisabled = false;
    as::Context::current()->done();
}

// Keeps the game from turning a character.
static void DisableSetDir(ChrHandle handle) {
    handle->m_SetDirDisabled = true;
    as::Context::current()->done();
}

// The rotation of a character's model, in degrees.
static math::Vec3 GetRot(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Rot;
}

// The rotation of a character's model about the vertical axis, in degrees.
static f32 GetRotY(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Rot.get_y();
}

// The rotation of a character's model about the z axis, in degrees.
static f32 GetRotZ(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Rot.get_z();
}

// Sets the rotation of a character's model about the x axis, in degrees.
static void SetRotX(ChrHandle handle, f32 x) {
    Chr* chr = LookupSerialFirst(handle);
    chr->m_Rot.set_x(x);
    chr->updateAttached();
    as::Context::current()->done();
}

// Sets the rotation of a character's model about the vertical axis, in degrees.
static void SetRotY(ChrHandle handle, f32 y) {
    Chr* chr = LookupSerialFirst(handle);
    chr->m_Rot.set_y(y);
    chr->updateAttached();
    as::Context::current()->done();
}

// Sets the rotation of a character's model about the z axis, in degrees.
static void SetRotZ(ChrHandle handle, f32 z) {
    Chr* chr = handle.operator->();
    chr->m_Rot.set_z(z);
    chr->updateAttached();
    as::Context::current()->done();
}

// The point a character's model turns around.
static math::Vec3 GetRotCenter(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_RotCenter;
}

// Sets the order in which the three rotations of a character are applied (ROTATE_*).
static void SetRotOrder(ChrHandle handle, s32 order) {
    handle->m_RotOrder = order;
    as::Context::current()->done();
}

// The second rotation of a character's model, which is added to the first, in degrees.
static math::Vec3 Get2ndRot(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_2ndRot;
}

// The second rotation of a character's model about the vertical axis, in degrees.
static f32 Get2ndRotY(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_2ndRot.get_y();
}

// The second rotation of a character's model about the z axis, in degrees.
static f32 Get2ndRotZ(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_2ndRot.get_z();
}

// Sets the second rotation of a character's model about the x axis, in degrees.
static void Set2ndRotX(ChrHandle handle, f32 deg) {
    Chr* chr = handle.operator->();
    chr->m_2ndRot.set_x(deg);
    as::Context::current()->done();
    chr->updateAttached();
}

// Sets the second rotation of a character's model about the vertical axis, in degrees.
static void Set2ndRotY(ChrHandle handle, f32 deg) {
    Chr* chr = handle.operator->();
    chr->m_2ndRot.set_y(deg);
    as::Context::current()->done();
    chr->updateAttached();
}

// The setter stays a call while Set2ndRotZ is simplified, so that the lookup keeps its null tests.
static void Set2ndRotZOf(Chr* chr, f32 deg) {
    chr->m_2ndRot.set_z(deg);
    as::Context::current()->done();
    chr->updateAttached();
}

// Sets the second rotation of a character's model about the z axis, in degrees.
// 0x71005a71f0
static void Set2ndRotZ(ChrHandle handle, f32 deg) {
    Set2ndRotZOf(handle.get(), deg);
}

// Sets the rotation about the x axis without moving what is attached to the character.
static void SetRotX_Fast(ChrHandle handle, f32 x) {
    handle->m_Rot.set_x(x);
    as::Context::current()->done();
}

// Sets the rotation about the vertical axis without moving what is attached to the character.
static void SetRotY_Fast(ChrHandle handle, f32 y) {
    handle->m_Rot.set_y(y);
    as::Context::current()->done();
}

// Sets the rotation about the z axis without moving what is attached to the character.
static void SetRotZ_Fast(ChrHandle handle, f32 z) {
    handle->m_Rot.set_z(z);
    as::Context::current()->done();
}

// Sets the second rotation about the x axis without moving what is attached to the character.
static void Set2ndRotX_Fast(ChrHandle handle, f32 x) {
    handle->m_2ndRot.set_x(x);
    as::Context::current()->done();
}

// Sets the second rotation about the vertical axis without moving what is attached to the
// character.
static void Set2ndRotY_Fast(ChrHandle handle, f32 y) {
    handle->m_2ndRot.set_y(y);
    as::Context::current()->done();
}

// Sets the second rotation about the z axis without moving what is attached to the character.
static void Set2ndRotZ_Fast(ChrHandle handle, f32 z) {
    handle->m_2ndRot.set_z(z);
    as::Context::current()->done();
}

// Whether characters of the turning kind `check_pera_type` (PeraType_*) turn by a direction rather
// than by a rotation of the model.
static bool IsConvertPeraDir(s32 check_pera_type) {
    as::Context::current()->done();
    switch (check_pera_type) {
    case wld::chr::PeraType_Normal:
    case wld::chr::PeraType_HaveBackModel:
    case wld::chr::PeraType_FixFront:
    case wld::chr::PeraType_3D:
    case wld::chr::PeraType_PaperMode:
    case wld::chr::PeraType_Hammer:
        return true;
    default:
        return false;
    }
}

// Mirrors the picture of a character, or not.
static void SetImageFlip(ChrHandle handle, bool flip) {
    handle->setImageFlip(flip);
    as::Context::current()->done();
}

// Whether the direction of a paper character is held fixed.
static bool IsFixPeraDir(ChrHandle handle) {
    as::Context::current()->done();
    return (handle->m_Direction.m_Flags & wld::chr::DIRECTION_FIX_PERA_DIR) != 0;
}

// Flips a paper character to its left side at once, unless it has a model of its own for the back.
static void FlipLeft(ChrHandle handle) {
    Chr* chr = LookupSerialFirst(handle);
    if (chr->m_Direction.m_PeraType != wld::chr::PeraType_HaveBackModel) {
        chr->m_Direction.m_FlipDir = 1.0f;
    }
    as::Context::current()->done();
}

// Flips a paper character to its right side at once, unless it has a model of its own for the back.
static void FlipRight(ChrHandle handle) {
    Chr* chr = LookupSerialFirst(handle);
    if (chr->m_Direction.m_PeraType != wld::chr::PeraType_HaveBackModel) {
        chr->m_Direction.m_FlipDir = -1.0f;
    }
    as::Context::current()->done();
}

// The rotation of a character's model about the x axis, in degrees.
static f32 GetRotX(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_Rot.get_x();
}

// The second rotation of a character's model about the x axis, in degrees.
static f32 Get2ndRotX(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_2ndRot.get_x();
}

// How a character turns (PeraType_*), such as by flipping its paper or as a solid model.
static s32 GetPeraType(ChrHandle handle) {
    s32 type = LookupSerialFirst(handle)->m_Direction.m_PeraType;
    as::Context::current()->done();
    return type;
}

// Sets how a character turns (PeraType_*), such as by flipping its paper or as a solid model.
static void SetPeraType(ChrHandle handle, s32 type) {
    handle.get()->m_Direction.setPeraType(type);
    as::Context::current()->done();
}

// Sets how many degrees a character may turn in one step while it chases or flees.
static void SetCorrectAngleMax(ChrHandle handle, f32 max) {
    handle->m_Direction.m_CorrectAngleMax = max;
    as::Context::current()->done();
}

// Sets the rotation of a character's model, in degrees.
static void SetRot(ChrHandle handle, math::Vec3& rot) {
    Chr* chr = handle.operator->();
    chr->m_Rot = rot;
    chr->updateAttached();
    as::Context::current()->done();
}

// Sets the point a character's model turns around.
static void SetRotCenter(ChrHandle handle, math::Vec3 center) {
    handle->m_RotCenter = center;
    as::Context::current()->done();
}

// Sets the second rotation of a character's model, in degrees.
static void Set2ndRot(ChrHandle handle, math::Vec3& rot) {
    Chr* chr = handle.operator->();
    chr->m_2ndRot = rot;
    chr->updateAttached();
    as::Context::current()->done();
}

// Sets the rotation without moving what is attached to the character.
static void SetRot_Fast(ChrHandle handle, const math::Vec3& rot) {
    handle->m_Rot = rot;
    as::Context::current()->done();
}

// Sets the second rotation without moving what is attached to the character.
static void Set2ndRot_Fast(ChrHandle handle, const math::Vec3& rot) {
    handle->m_2ndRot = rot;
    as::Context::current()->done();
}

// The direction a character faces, as a vector.
static math::Vec3 GetDirVec(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->getDirVec();
}

// Turns a character by `rot` degrees from where it faces now. With `direct` it does so at once.
static void Rot(ChrHandle handle, f32 rot, bool direct) {
    Chr* chr = LookupSerialFirst(handle);
    chr->m_Dir = wld::chr::WrapDeg(chr->m_Dir + rot);
    s32 type = chr->m_Direction.m_PeraType;
    if (type == wld::chr::PeraType_3D || type == wld::chr::PeraType_Nothing) {
        chr->m_Rot.set_y(wld::chr::WrapDeg(chr->m_Rot.get_y() + rot));
    }
    as::Context::current()->done();
}

// Unfixing with `reset_internal_dir` first turns the character to the side it shows: a paper
// model of type Normal or HaveBackModel to an angle off the camera's, any other from its Y
// rotation.
// 0x71005a3580
static void FixPeraDir(ChrHandle handle, bool is_fix, bool reset_internal_dir) {
    Chr* chr = handle.get();
    if (!is_fix && reset_internal_dir) {
        wld::chr::Direction& direction = chr->m_Direction;
        f32 dir;
        if (static_cast<u32>(direction.m_PeraType - 1) < 2) {
            bool left = direction.isLeft();
            bool front = direction.isFrontFace();
            f32 camAngle = chr->m_ModelLoads.m_Model.operator->()->getCameraAngle();
            f32 offset;
            if (left) {
                if (front) {
                    offset = 210.0f;
                    // FAKE: an empty asm, so that the code before and after it is not merged or moved.
                    FAKE_BARRIER();
                } else {
                    offset = 330.0f;
                }
            } else {
                if (front) {
                    offset = 150.0f;
                    // FAKE: an empty asm, so that the code before and after it is not merged or moved.
                    FAKE_BARRIER();
                } else {
                    offset = 20.0f;
                }
            }
            dir = camAngle + offset;
            direction.m_Flags &= ~wld::chr::DIRECTION_DIR_OVERRIDE;
        } else {
            dir = 180.0f - chr->m_Rot.get_y();
        }
        chr->m_Dir = dir;
        chr->applyDir(true, false);
    }
    if (is_fix) {
        chr->m_Direction.m_Flags |= wld::chr::DIRECTION_FIX_PERA_DIR;
    } else {
        chr->m_Direction.m_Flags &= ~wld::chr::DIRECTION_FIX_PERA_DIR;
    }
    as::Context::current()->done();
}

// Lets a paper character always show its front, turned by `angle` degrees.
// 0x71005a38d0
static void FixFrontDir(ChrHandle handle, f32 angle) {
    Chr* chr = handle.operator->();
    chr->m_Direction.setFixFront(angle);
    as::Context::current()->done();
}

// Ends FixFrontDir, so that a character turns as before.
static void UnfixFrontDir(ChrHandle handle) {
    Chr* chr = handle.get();
    chr->m_Direction.m_FixFrontAngle = 0.0f;
    if (chr->m_Direction.m_PeraType == wld::chr::PeraType_FixFront) {
        chr->m_Direction.setPeraType(chr->m_Direction.m_PrevPeraType);
    }
    as::Context::current()->done();
}
// Does nothing in this version.
static void FaceFront(ChrHandle handle) {
    as::Context::current()->done();
}

// Does nothing in this version.
static void FaceBack(ChrHandle handle) {
    as::Context::current()->done();
}

// Draws a character flat, or not.
// 0x71005a3e60
static void SetFlat(ChrHandle handle, bool flat) {
    handle.get()->m_ModelLoads.setFlat(flat);
    as::Context::current()->done();
}

// The direction for an angle seen from the camera, with either the camera of the game or the camera
// angle `mayaRotY`.
// FAKE: hidden visibility: the core of Look and LookSetMayaRotY (main passes the rotation last: its argument
// copies come out in that order): turns the character to the direction
// `dir` (0 to 5) off the camera's angle, or off the rotation `mayaRotY` when `setMayaRotY`.
// Directions 4 and 5 keep the side a turning paper model shows.
static inline f32 LookAngle(Chr* chr, f32 mayaRotY, f32 offset, bool setMayaRotY) {
    return setMayaRotY ? offset - mayaRotY
                       : chr->m_ModelLoads.m_Model.operator->()->getCameraAngle() + offset;
}

// Turns a character towards a side of the screen: 0 and 2 are left, 1 and 3 are right; 4 and 5 are
// the two directions along the view, and keep the side a turning paper shows. With `setMayaRotY` the
// camera angle is given instead of read. Unknown: which of 4 and 5 faces the viewer.
// 0x71005a3160
HIDDEN void LookCore(Chr* chr, s32 dir, bool flag, bool setMayaRotY, f32 mayaRotY) {
    switch (dir) {
    case 0:
        chr->m_Dir = LookAngle(chr, mayaRotY, 210.0f, setMayaRotY);
        break;
    case 1:
        chr->m_Dir = LookAngle(chr, mayaRotY, 150.0f, setMayaRotY);
        break;
    case 2:
        chr->m_Dir = LookAngle(chr, mayaRotY, 330.0f, setMayaRotY);
        break;
    case 3:
        chr->m_Dir = LookAngle(chr, mayaRotY, 20.0f, setMayaRotY);
        break;
    case 4: {
        wld::chr::PeraCalculator* pera = chr->m_Direction.m_Pera.get();
        bool flipping = pera != nullptr ? pera->getFlipRate() != 0.0f
                                        : (chr->m_Direction.m_Flags & wld::chr::DIRECTION_PERA_FLIP) != 0;
        if (flipping) {
            if (chr->m_Direction.isLeft()) {
                chr->m_Dir = LookAngle(chr, mayaRotY, 210.0f, setMayaRotY);
            } else {
                chr->m_Dir = LookAngle(chr, mayaRotY, 150.0f, setMayaRotY);
            }
        } else {
            chr->m_Dir = LookAngle(chr, mayaRotY, 180.0f, setMayaRotY);
        }
        break;
    }
    case 5: {
        wld::chr::PeraCalculator* pera = chr->m_Direction.m_Pera.get();
        bool flipping = pera != nullptr ? pera->getFlipRate() != 0.0f
                                        : (chr->m_Direction.m_Flags & wld::chr::DIRECTION_PERA_FLIP) != 0;
        if (flipping) {
            if (chr->m_Direction.isLeft()) {
                chr->m_Dir = LookAngle(chr, mayaRotY, 330.0f, setMayaRotY);
            } else {
                chr->m_Dir = LookAngle(chr, mayaRotY, 30.0f, setMayaRotY);
            }
        } else {
            chr->m_Dir = LookAngle(chr, mayaRotY, 0.0f, setMayaRotY);
        }
        break;
    }
    default:
        chr->m_Dir = 0.0f;
        break;
    }
    chr->m_Direction.m_Flags &= ~wld::chr::DIRECTION_DIR_OVERRIDE;
    chr->applyDir(flag, false);
}

// Turns a character towards a side of the screen. With `flag` it does so at once.
// 0x71005a3f60
static void Look(ChrHandle handle, s32 dir, bool flag) {
    Chr* chr = wld::GetSerialFirst(handle);
    if (chr != nullptr) {
        LookCore(chr, dir, flag, false, 0.0f);
    }
    as::Context::current()->done();
}

// Turns a character towards a side of the screen, as seen by a camera with the angle `maya_rot_y`.
// With `flag` it does so at once.
static void LookSetMayaRotY(ChrHandle handle, const f32 maya_rot_y, s32 dir, bool flag) {
    LookCore(handle.get(), dir, flag, true, maya_rot_y);
    as::Context::current()->done();
}
// Turns the character all the way round to face `target_pos`; a character without paper turning
// takes the direction as its Y rotation, a 3D one the opposite.
// 0x71005a4160
static void LookToAround(ChrHandle handle, const math::Vec3& target_pos, bool direct) {
    Chr* chr = handle.operator->();
    math::Vec3 diff = target_pos - chr->m_Position;
    f32 angle = nn::util::RadianToDegree(nn::util::Atan2Est(diff.get_x(), -diff.get_z()));
    f32 dir = wld::chr::WrapDeg(angle);
    chr->m_Dir = dir;
    s32 type = chr->m_Direction.m_PeraType;
    if (type == wld::chr::PeraType_Nothing) {
        chr->m_Rot.set_y(dir);
    } else if (type == wld::chr::PeraType_3D) {
        chr->m_Rot.set_y(wld::chr::WrapDeg(dir + 180.0f));
    }
    chr->applyDir(direct, false);
    as::Context::current()->done();
}

// Turns the character all the way round to face `target` (a 3D character keeps its Y rotation
// turned by as much).
// 0x71005a46a0
static void LookToAround(ChrHandle handle, ChrHandle target, bool direct) {
    Chr* chr = handle.unchecked();
    Chr* targetChr = target.unchecked();
    math::Vec3 pos = chr->m_Position;
    math::Vec3 diff = targetChr->m_Position - pos;
    f32 angle = math::CalcDir(diff.get_x(), diff.get_z());
    f32 prevDir = chr->m_Dir;
    chr->m_Dir = wld::chr::WrapDeg(angle);
    if (chr->m_Direction.m_PeraType == wld::chr::PeraType_Nothing) {
        chr->m_Rot.set_y(wld::chr::WrapDeg(angle - prevDir + chr->m_Rot.get_y()));
    }
    chr->applyDir(direct, false);
    as::Context::current()->done();
}

// A paper character turns only to the side of the camera that `pos` lies on: 150 degrees off
// the camera's angle to the right, 210 to the left.
static inline void LookToSide(Chr* chr, const math::Vec3& pos, bool direct) {
    math::Vec3 chrPos = chr->m_Position;
    math::Vec3 toPos = pos;
    toPos -= chrPos;
    toPos.XZ_Normalize();
    math::Vec3 right = wld::cam::GetDirRight();
    f32 offset = !(toPos.Dot(right) >= 0.0f) ? 210.0f : 150.0f;
    f32 camAngle = chr->m_ModelLoads.m_Model.operator->()->getCameraAngle();
    chr->m_Direction.m_Flags &= ~wld::chr::DIRECTION_DIR_OVERRIDE;
    chr->m_Dir = offset + camAngle;
    chr->applyDir(direct, false);
}

// Turns a character left or right, to the side where a point is. With `direct` it does so at once.
// 0x71005a4940
static void LookTo(ChrHandle handle, const math::Vec3& target_pos, bool direct) {
    LookToSide(LookupSerialFirst(handle), target_pos, direct);
    as::Context::current()->done();
}

// Turns a character left or right, to the side where another one is. With `direct` it does so at
// once.
// 0x71005a4b10
static void LookTo(ChrHandle handle, ChrHandle target, bool direct) {
    // The character's handle read in place, interleaved with the target's position (its serial first,
    // the index after the position).
    Chr* targetChr = LookupSerialFirst(target);
    u64 serial = handle.m_Serial;
    math::Vec3 pos = targetChr->m_Position;
    u32 index = handle.m_Index;
    util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][index];
    Chr* chr = static_cast<Chr*>(slot.object);
    LookToSide(slot.serial == serial ? chr : nullptr, pos, direct);
    as::Context::current()->done();
}

// The side by the camera's eye: the target lies left of the character when its angle from the
// eye is the smaller (within half a turn).
// 0x71005a4d00
static void LookToByCamDir(ChrHandle handle, ChrHandle target, bool direct) {
    Chr* chr = handle.get();
    Chr* targetChr = target.get();
    math::Vec3 eye = wld::cam::GetCamera()->m_View->m_Eye;
    f32 chrAngle;
    {
        math::Vec3 pos = chr->m_Position;
        chrAngle = math::AngleABf(pos, eye);
    }
    f32 targetAngle;
    {
        math::Vec3 pos = targetChr->m_Position;
        targetAngle = math::AngleABf(pos, eye);
    }
    chrAngle = wld::chr::WrapDeg(chrAngle);
    targetAngle = wld::chr::WrapDeg(targetAngle);
    if (std::fabs(targetAngle - chrAngle) >= 180.0f) {
        if (targetAngle < chrAngle) {
            targetAngle += 360.0f;
        } else {
            targetAngle -= 360.0f;
        }
    }
    f32 offset = !(targetAngle - chrAngle >= 0.0f) ? 210.0f : 150.0f;
    f32 camAngle = chr->m_ModelLoads.m_Model.operator->()->getCameraAngle();
    chr->m_Direction.m_Flags &= ~wld::chr::DIRECTION_DIR_OVERRIDE;
    chr->m_Dir = offset + camAngle;
    chr->applyDir(direct, false);
    as::Context::current()->done();
}
// Lets a character keep looking at another one.
static void LockLook(ChrHandle handle, ChrHandle target) {
    Chr* chr = handle.operator->();
    ChrHandle lookTarget = target;
    chr->m_LockLook = true;
    chr->m_LockLookTarget.assign(lookTarget.get());
    as::Context::current()->done();
}

// Lets a character keep looking at a point.
static void LockLook(ChrHandle handle, const math::Vec3& target_pos) {
    Chr* chr = handle.operator->();
    chr->m_LockLook = true;
    chr->m_LockLookPos = target_pos;
    as::Context::current()->done();
}

// Ends LockLook.
static void UnlockLook(ChrHandle handle) {
    Chr* chr = handle.operator->();
    chr->m_LockLook = false;
    chr->m_LockLookPos = math::Vec3Static::Zero();
    chr->m_LockLookTarget.reset();
    as::Context::current()->done();
}

// The player in the roll mode, or starting or ending it: its paper side does not turn, so the
// checks below go by its direction from the camera.
static inline bool IsRollingPlayer(Chr* chr) {
    wld::fld::player::Player* player = wld::chr::DynamicCast<wld::fld::player::Player>(chr);
    if (player == nullptr) {
        return false;
    }
    if (player->m_Pera->m_Type == wld::chr::PERA_ROLL) {
        return true;
    }
    wld::base::State<wld::fld::player::Player>* state = player->m_StateManager->m_Current;
    return state != nullptr && (state->m_Id & ~1) == wld::fld::player::STATE_ROLL_MODE_START;
}

// The character's direction seen from the camera, in [0, 360).
static inline f32 GetDirFromCamera(Chr* chr) {
    f32 dir = chr->m_Dir;
    return wld::chr::WrapDeg(dir + chr->m_ModelLoads.m_Model.operator->()->getCameraAngle());
}

// Whether a character shows its front.
// 0x71005a5370
static bool CheckLookFront(ChrHandle handle) {
    as::Context::current()->done();
    Chr* chr = handle.get();
    if (IsRollingPlayer(chr)) {
        f32 dir = GetDirFromCamera(chr);
        return dir >= 90.0f && dir <= 270.0f;
    }
    return handle.get()->m_Direction.isFrontFace();
}

// Whether a character faces left on the screen.
// 0x71005a56b0
static bool CheckLookLeft(ChrHandle handle) {
    as::Context::current()->done();
    Chr* chr = handle.get();
    if (IsRollingPlayer(chr)) {
        f32 dir = GetDirFromCamera(chr);
        return dir >= 180.0f && dir <= 360.0f;
    }
    return handle.get()->m_Direction.isLeft();
}
// A helper for the same reason as Set2ndRotZOf.
static bool IsPeraFlipping(Chr* chr) {
    wld::chr::PeraCalculator* pera = chr->m_Direction.m_Pera.get();
    if (pera != nullptr) {
        return pera->getFlipRate() != 0.0f;
    }
    return (chr->m_Direction.m_Flags & wld::chr::DIRECTION_PERA_FLIP) != 0;
}

// Whether a paper character is flipping to its other side now.
// 0x71005a5980
static bool IsDoingPeraFlip(ChrHandle handle) {
    as::Context::current()->done();
    return IsPeraFlipping(handle.get());
}
// Turns a character to the direction `dir` in degrees. With `direct` it does so at once.
static void SetDir(ChrHandle handle, f32 dir, bool direct) {
    Chr* chr = LookupSerialFirst(handle);
    chr->m_Dir = dir;
    chr->m_Direction.m_Flags &= ~wld::chr::DIRECTION_DIR_OVERRIDE;
    chr->applyDir(direct, false);
    as::Context::current()->done();
}

// `vec` turned by the rotation of the character's model (the rows of its world matrix).
// 0x71005a7a50
static math::Vec3 CalcRotVec(ChrHandle handle, math::Vec3& vec) {
    as::Context::current()->done();
    Chr* chr = handle.operator->();
    wld::base::Model* model = chr->m_ModelLoads.m_Model.operator->();
    const float32x4x4_t m = model->getObj()->m_Srt->m_WorldMatrix._m;
    return math::Vec3(nn::util::neon::VectorTransformNormal(vec._v, m));
}

// Waits until a paper character has finished flipping.
static void WaitPeraEnd(ChrHandle handle) {
    Chr* chr = handle.get();
    if (chr != nullptr && !chr->m_Direction.isPeraEnd()) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

// Main keeps the lookup's null path in front of the first access: both the lookup and the turn's end
// are out of line in other units, so they are inlined only at the link.
// 0x71005a7cd0
static void FinishPera(ChrHandle handle) {
    Chr* chr = static_cast<Chr*>(util::GetHandleObject(handle));
    wld::chr::FinishDirectionTurn(chr->m_Direction);
    as::Context::current()->done();
}
// Only PeraType_Nothing: the listed types are cases of their own, which makes clang build an
// 11-entry bit table (the `tst #0x7ff`).
static bool IsConvertPeraRotY(s32 check_pera_type) {
    as::Context::current()->done();
    switch (check_pera_type) {
    case wld::chr::PeraType_Nothing:
        return true;
    case wld::chr::PeraType_Normal:
    case wld::chr::PeraType_HaveBackModel:
    case wld::chr::PeraType_FixFront:
    case wld::chr::PeraType_3D:
    case wld::chr::PeraType_PaperMode:
    case wld::chr::PeraType_Hammer:
        return false;
    default:
        return false;
    }
}

// Converts a rotation of a model to a direction for the turning kind `check_pera_type`. Returns
// false when that kind turns by a rotation.
static bool RotYConvertPeraDir(f32 input_dir, s32 check_pera_type, float& dir) {
    as::Context::current()->done();
    switch (check_pera_type) {
    case wld::chr::PeraType_Normal:
    case wld::chr::PeraType_HaveBackModel:
    case wld::chr::PeraType_FixFront:
    case wld::chr::PeraType_3D:
    case wld::chr::PeraType_PaperMode:
    case wld::chr::PeraType_Hammer:
        dir = 0.0f + std::fmod(std::fmod(180.0f - input_dir, 360.0f) + 360.0f, 360.0f);
        return true;
    default:
        return false;
    }
}

// Converts a direction to a rotation of a model. Returns false when the turning kind
// `check_pera_type` turns by a direction.
static bool DirConvertPeraRotY(f32 input_dir, s32 check_pera_type, float& rot_y) {
    as::Context::current()->done();
    if (check_pera_type == wld::chr::PeraType_Nothing) {
        rot_y = 0.0f + std::fmod(std::fmod(180.0f - input_dir, 360.0f) + 360.0f, 360.0f);
    }
    return check_pera_type == wld::chr::PeraType_Nothing;
}
// Whether the turning kind `type` (PeraType_*) turns by a direction rather than by a rotation of
// the model.
static bool HasPeraDir(s32 type) {
    switch (type) {
    case wld::chr::PeraType_Normal:
    case wld::chr::PeraType_HaveBackModel:
    case wld::chr::PeraType_FixFront:
    case wld::chr::PeraType_3D:
    case wld::chr::PeraType_PaperMode:
    case wld::chr::PeraType_Hammer:
        return true;
    default:
        return false;
    }
}

// Where a character faces, as a direction for the turning kind `check_pera_type`. Returns false
// when that kind turns by a rotation.
static bool ChrConvertPeraDir(ChrHandle handle, s32 check_pera_type, float& dir) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    s32 type = chr->m_Direction.m_PeraType;
    if (HasPeraDir(type)) {
        if (!HasPeraDir(check_pera_type)) {
            return false;
        }
        dir = chr->m_Dir;
        return true;
    }
    if (type == wld::chr::PeraType_Nothing && HasPeraDir(check_pera_type)) {
        dir = 0.0f + std::fmod(std::fmod(180.0f - (chr->m_Rot.get_y() + chr->m_2ndRot.get_y()), 360.0f) + 360.0f, 360.0f);
        return true;
    }
    return false;
}

// Where a character faces, as a rotation for the turning kind `check_pera_type`. Returns false when
// it cannot be converted.
static bool ChrConvertPeraRotY(ChrHandle handle, s32 check_pera_type, float& rot_y) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    s32 type = chr->m_Direction.m_PeraType;
    bool converted = false;
    switch (type) {
    case wld::chr::PeraType_Normal:
    case wld::chr::PeraType_HaveBackModel:
    case wld::chr::PeraType_FixFront:
    case wld::chr::PeraType_3D:
    case wld::chr::PeraType_PaperMode:
    case wld::chr::PeraType_Hammer:
        if (check_pera_type == wld::chr::PeraType_Nothing) {
            rot_y = 0.0f + std::fmod(std::fmod(180.0f - chr->m_Dir, 360.0f) + 360.0f, 360.0f);
            converted = true;
        }
        break;
    case wld::chr::PeraType_Nothing:
        if (check_pera_type == wld::chr::PeraType_Nothing) {
            rot_y = 0.0f + std::fmod(std::fmod(chr->m_Rot.get_y() + chr->m_2ndRot.get_y(), 360.0f) + 360.0f, 360.0f);
            converted = true;
        }
        break;
    }
    return converted;
}

// Lets a character lean with the slope of the ground it stands on, or not.
// 0x71005a87b0
static void SetUseFootNormal(ChrHandle handle, bool use) {
    Chr* chr = handle.get();
    if (chr->m_UseFootNormal && !use) {
        chr->m_2ndRot = math::Vec3Static::Zero();
    }
    chr->m_UseFootNormal = use;
    as::Context::current()->done();
}

// Spins the character `spin` turns about Y over `frame` frames, interpolated by `type` (a
// math::MOVE_TYPE_*), with no paper turning meanwhile. The native works hold the character, its
// pera type, the start and end rotations, the frame count and the type between calls.
// 0x71005a8930
static void SpinYFrame(ChrHandle handle, f32 spin, f32 frame, s32 type) {
    if (as::Context::running()->isFirstCall()) {
        Chr* chr = LookupSerialFirst(handle);
        f32 startRotY = chr->m_Rot.get_y();
        f32 endRotY = spin * 360.0f + startRotY;
        as::Context::current()->m_NativeWork.setPointer(chr);
        as::Context::current()->m_NativeWork2.setInt(chr->m_Direction.m_PeraType);
        // FAKE: empty asm barrier: main forms &chr->m_Direction at the setPeraType call; without it
        // the address is computed early and kept in a callee-saved register.
        FAKE_VALUE(chr);
        as::Context::current()->m_NativeWorks[0].refFloat() = startRotY;
        as::Context::current()->m_NativeWorks[1].setFloat(endRotY);
        as::Context::current()->m_NativeWorks[2].setInt(0);
        as::Context::current()->m_NativeWorks[3].setInt(type);
        chr->m_Direction.setPeraType(wld::chr::PeraType_Nothing);
    }
    Chr* chr = static_cast<Chr*>(as::Context::current()->m_NativeWork.getPointer());
    f32 startRotY = as::Context::current()->m_NativeWorks[0].getFloat();
    f32 endRotY = as::Context::current()->m_NativeWorks[1].getFloat();
    f32 count = as::Context::current()->m_NativeWorks[2].getFloat();
    s32 interpType = as::Context::current()->m_NativeWorks[3].getInt();
    count += 1.0f;
    as::Context::current()->m_NativeWorks[2].refFloat() = count;
    chr->m_Rot.set_y(::intplGetValue(interpType, startRotY, endRotY, count, frame));
    as::Context* ctx = as::Context::current();
    if (count >= frame) {
        s32 peraType = ctx->m_NativeWork2.getInt();
        chr->m_Direction.setPeraType(peraType);
        chr->m_Dir = wld::chr::WrapDeg(270.0f - endRotY);
        as::Context::current()->done();
        return;
    }
    ctx->wait();
}
// `v` with w cleared.
static inline math::Vec3 WithZeroW(const math::Vec3& v) {
    return math::Vec3(nn::util::neon::VectorZeroW(v._v));
}
// The lanes of `q` (x, y, z, w) into four floats.
static inline void StoreXYZW(const math::Quat& q, f32& x, f32& y, f32& z, f32& w) {
    x = q.get_x();
    y = q.get_y();
    z = q.get_z();
    w = q.get_w();
}
// The lanes of `v` (x, y, z) into three floats.
static inline void StoreXYZ(const math::Vec3& v, f32& x, f32& y, f32& z) {
    x = v.get_x();
    y = v.get_y();
    z = v.get_z();
}
// How far `frame` is through `frames`: 1 at or past the end, or when there are none.
static inline f32 LinearRate(f32 frame, f32 frames) {
    if (frames == 0.0f || frames <= frame) {
        return 1.0f;
    }
    return 0.0f + frame / frames;
}
// The rotation by yaw (z), pitch (y) and roll (x), in double precision with libm's sin and cos; the
// lanes are set one by one, w first (Quat::FromEulerianAngle builds them in another order).
static inline math::Quat EulerToQuat(f32 yaw, f32 pitch, f32 roll) {
    f64 cosYaw = std::cos(yaw * 0.5);
    f64 sinYaw = std::sin(yaw * 0.5);
    f64 cosRoll = std::cos(roll * 0.5);
    f64 sinRoll = std::sin(roll * 0.5);
    f64 cosPitch = std::cos(pitch * 0.5);
    f64 sinPitch = std::sin(pitch * 0.5);
    math::Quat q;
    q.set_w(static_cast<f32>(cosYaw * cosRoll * cosPitch + sinYaw * sinRoll * sinPitch));
    q.set_x(static_cast<f32>(cosYaw * sinRoll * cosPitch - sinYaw * cosRoll * sinPitch));
    q.set_y(static_cast<f32>(cosYaw * cosRoll * sinPitch + sinYaw * sinRoll * cosPitch));
    q.set_z(static_cast<f32>(sinYaw * cosRoll * cosPitch - cosYaw * sinRoll * sinPitch));
    return q;
}
// Puts the normal and the position of `segment`'s nearest hit on the map's mesh into `up` and `pos`;
// false without one.
// Not `static`: with internal linkage the inlined loads are scheduled before the result's stores.
inline bool CheckSceneSegment(const CollisionSegment& segment, CollisionWorld* world, math::Vec3& up,
                              math::Vec3& pos) {
    CollisionResult result;
    if (auto* tree = world->m_Scene->m_Tree.get()) {
        u64 filter = 0;
        tree->checkSegmentScene(segment, &result, &filter, nullptr, 0, 0);
        if (result.m_Object != nullptr) {
            up = WithZeroW(result.m_Hit.m_Normal);
            pos = WithZeroW(result.m_Hit.m_Pos);
            return true;
        }
    }
    return false;
}
// The spin landing behind SpinLandMSec and SpinLandFrame, timed in frames: over `spin_frame` frames
// of the field timer the character's rotation turns from its own to stand on the up vector at
// `dest_pos` (the map's normal under it when `dest_up_pos` is zero), spinning `spin_num` turns
// about that vector on the way, by the interpolation `interp_type` blended with the linear one
// under `interp_pow`. The paper turning is off meanwhile.
// The native works: the frame (m_NativeWork), the frame count (m_NativeWork2), the spin in
// degrees (0), the start rotation (1 to 4: w, x, y, z), the end rotation (5 to 8), the spin axis
// (9 to 11) and the pera type (12).
// 0x71005a92f0
HIDDEN void SpinLandCore(ChrHandle handle, f32 spin_num, f32 spin_frame, const math::Vec3& dest_pos,
                         const math::Vec3& dest_up_pos, s32 interp_type, f32 interp_pow) {
    if (as::Context::running()->isFirstCall()) {
        // The landing point and its up vector.
        math::Vec3 up;
        math::Vec3 pos;
        if (dest_up_pos == math::Vec3::Zero()) {
            up = math::Vec3(0.0f, 1.0f, 0.0f);
            CollisionSegment segment;
            segment.m_Start = dest_pos + math::Vec3(0.0f, 1.0f, 0.0f);
            segment.m_End = dest_pos + math::Vec3(0.0f, -4.0f, 0.0f);
            if (!CheckSceneSegment(segment, g_CollisionScene, up, pos)) {
                pos = math::Vec3(0.0f, 0.0f, 0.0f);
            }
        } else {
            pos = dest_pos;
            up = dest_up_pos;
        }
        s32 peraType = handle->m_Direction.m_PeraType;
        as::Context::current()->m_NativeWorks[12].setInt(peraType);
        handle.get()->m_Direction.setPeraType(wld::chr::PeraType_Nothing);
        as::Context::current()->m_NativeWork2.refFloat() = spin_frame;
        as::Context::current()->m_NativeWorks[0].refFloat() = spin_num * 360.0f;
        if (!up.Normalize()) {
            up = math::Vec3(0.0f, 1.0f, 0.0f);
        }
        Chr* chr = handle.operator->();
        math::Vec3 modelUp(nn::util::neon::VectorTransformNormal(
            math::Vec3(0.0f, 1.0f, 0.0f)._v,
            chr->m_ModelLoads.m_Model.operator->()->getObj()->m_Srt->m_WorldMatrix._m));
        if (!modelUp.Normalize()) {
            modelUp = math::Vec3(0.0f, 1.0f, 0.0f);
        }
        // The start: the character's rotation (degrees about x, y and z) as a quaternion.
        math::Vec3 rot = chr->m_Rot * 0.017453292f;
        math::Quat start = EulerToQuat(rot.get_z(), rot.get_y(), rot.get_x());
        StoreXYZW(start, as::Context::current()->m_NativeWorks[2].refFloat(), as::Context::current()->m_NativeWorks[3].refFloat(), as::Context::current()->m_NativeWorks[4].refFloat(), as::Context::current()->m_NativeWorks[1].refFloat());
        math::Quat end = math::Quat::MakeVectorRotation(modelUp, up) * start;
        StoreXYZW(end, as::Context::current()->m_NativeWorks[6].refFloat(), as::Context::current()->m_NativeWorks[7].refFloat(), as::Context::current()->m_NativeWorks[8].refFloat(), as::Context::current()->m_NativeWorks[5].refFloat());
        math::Vec3 axis = (pos - handle->m_Position).Cross(math::Vec3(0.0f, -1.0f, 0.0f));
        StoreXYZ(axis, as::Context::current()->m_NativeWorks[9].refFloat(), as::Context::current()->m_NativeWorks[10].refFloat(), as::Context::current()->m_NativeWorks[11].refFloat());
        as::Context::current()->m_NativeWork.setFloat(0.0f);
    }

    f32 frames = as::Context::current()->m_NativeWork2.refFloat();
    f32 spinDeg = as::Context::current()->m_NativeWorks[0].refFloat();
    math::Quat start(as::Context::current()->m_NativeWorks[2].refFloat(),
                     as::Context::current()->m_NativeWorks[3].refFloat(),
                     as::Context::current()->m_NativeWorks[4].refFloat(),
                     as::Context::current()->m_NativeWorks[1].refFloat());
    math::Quat end(as::Context::current()->m_NativeWorks[6].refFloat(),
                   as::Context::current()->m_NativeWorks[7].refFloat(),
                   as::Context::current()->m_NativeWorks[8].refFloat(),
                   as::Context::current()->m_NativeWorks[5].refFloat());
    math::Vec3 axis(as::Context::current()->m_NativeWorks[9].refFloat(),
                    as::Context::current()->m_NativeWorks[10].refFloat(),
                    as::Context::current()->m_NativeWorks[11].refFloat());
    f32 frame = as::Context::current()->m_NativeWork.refFloat();
    // FAKE: main looks the current context up here and drops it.
    as::Context::current();
    frame += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    if (frame > frames) {
        frame = frames;
    }
    f32 rate;
    if (!(interp_pow <= 0.0f)) {
        rate = ::intplGetValue(interp_type, 0.0f, 1.0f, frame, frames);
        if (!(interp_pow >= 1.0f)) {
            rate = rate * interp_pow + LinearRate(frame, frames) * (1.0f - interp_pow);
        }
    } else {
        rate = LinearRate(frame, frames);
    }
    math::Quat turn = math::Quat::Slerp(start, end, rate);
    // The spin so far about the axis.
    math::Quat q = math::Quat::FromAxisAngle(axis, spinDeg * rate * 0.017453292f) * turn;
    // Back to the character's rotation in degrees.
    handle->m_Rot = q.ToEulerianAngle() * 57.29578f;
    as::Context::current()->m_NativeWork.setFloat(frame);
    if (frame < frames) {
        as::Context::running()->wait();
        return;
    }
    Chr* chr = handle.get();
    s32 peraType = as::Context::current()->m_NativeWorks[12].refInt();
    chr->m_Direction.setPeraType(peraType);
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

// The time in frames at 60 a second, worked out on the first call only.
// 0x71005ab7a0
static void SpinLandMSec(ChrHandle handle, f32 spin_num, f32 spin_msec, const math::Vec3& dest_pos,
                         const math::Vec3& dest_up_pos, s32 interp_type, f32 interp_pow) {
    f32 spin_frame = as::Context::running()->isFirstCall() ? spin_msec * 0.06f : 0.0f;
    SpinLandCore(handle, spin_num, spin_frame, dest_pos, dest_up_pos, interp_type, interp_pow);
}

// Lets a character spin `spin_num` times within `spin_frame` frames and end upright on the ground
// at `dest_pos`.
static void SpinLandFrame(ChrHandle handle, f32 spin_num, f32 spin_frame, const math::Vec3& dest_pos,
                          const math::Vec3& dest_up_pos, s32 interp_type, f32 interp_pow) {
    SpinLandCore(handle, spin_num, spin_frame, dest_pos, dest_up_pos, interp_type, interp_pow);
}
HIDDEN bool ChaseLoopCore(Chr* chr, Chr* target);

// The first animation of the character's model shown now (its speed survives the change to the
// chase motion).
static inline gfx::ModelAnim* GetFirstAnime(Chr* chr) {
    return chr->m_ModelLoads.m_Model.operator->()->getObj()->m_AnimSet->m_Anims.data()[0].get();
}

// Runs (or walks, below the run speed) after `t_handle`, a frame of ChaseLoopCore per call.
// 0x71005ab9d0
static void Chase(ChrHandle handle, ChrHandle t_handle) {
    Chr* chr = handle.get();
    Chr* target = t_handle.get();
    if (as::Context::running()->isFirstCall()) {
        if (!chr->m_FixAnime) {
            f32 speed = chr->m_MoveSpeed;
            const char* anime = chr->m_RunSpeed <= speed ? "走り" : "歩き";
            gfx::ModelAnim* first = GetFirstAnime(chr);
            f32 animeSpeed = first != nullptr ? first->m_Speed : 1.0f;
            chr->changeAnime(anime, 0, 0.0f, false, false);
            first = GetFirstAnime(chr);
            if (first != nullptr) {
                first->m_Speed = animeSpeed;
            }
        }
        as::Context::running()->wait();
        return;
    }
    bool chasing = ChaseLoopCore(chr, target);
    as::Context* ctx = as::Context::current();
    if (chasing) {
        ctx->wait();
    } else {
        ctx->done();
    }
}
// FIXME: the hit result bit (Chr::m_HitResultFlags) that ends the chase natives; its script name
// is not known.
static const u32 HIT_RESULT_CHASE_STOP = 0x100000;

// The chase motion: running at the run speed or faster, else walking.
static inline void ChangeChaseAnime(Chr* chr) {
    if (!chr->m_FixAnime) {
        // FAKE: the move speed read first, as main loads it.
        f32 speed = chr->m_MoveSpeed;
        chr->changeAnime(chr->m_RunSpeed <= speed ? "走り" : "歩き", 0, 0.0f, false, false);
    }
}

// The direction `angle` limited to m_CorrectAngleMax from the character's, in [0, 360); whether
// it had to be limited.
static inline bool LimitTurn(Chr* chr, f32& angle) {
    f32 dir = chr->m_Dir;
    f32 diff = angle - dir;
    while (diff > 180.0f) {
        diff -= 360.0f;
    }
    while (diff < -180.0f) {
        diff += 360.0f;
    }
    f32 max = chr->m_Direction.m_CorrectAngleMax;
    bool limited;
    if (diff < -max) {
        angle = dir - max;
        limited = true;
    } else if (diff > max) {
        angle = dir + max;
        limited = true;
    } else {
        limited = false;
    }
    if (angle < 0.0f) {
        angle += 360.0f;
    } else if (angle >= 360.0f) {
        angle -= 360.0f;
    }
    return limited;
}

// Limits a turn to the most a character may turn in one step. Returns whether it had to be limited.
// FAKE: LimitTurn with the limit read between the two wrap loops, as RunAway does in main; the
// chase natives need the limit read after them.
static inline bool LimitTurnAway(Chr* chr, f32& angle) {
    f32 dir = chr->m_Dir;
    f32 diff = angle - dir;
    while (diff > 180.0f) {
        diff -= 360.0f;
    }
    f32 max = chr->m_Direction.m_CorrectAngleMax;
    while (diff < -180.0f) {
        diff += 360.0f;
    }
    bool limited;
    if (diff < -max) {
        angle = dir - max;
        limited = true;
    } else if (diff > max) {
        angle = dir + max;
        limited = true;
    } else {
        limited = false;
    }
    if (angle < 0.0f) {
        angle += 360.0f;
    } else if (angle >= 360.0f) {
        angle -= 360.0f;
    }
    return limited;
}

// Flies after `t_handle` (aiming `y_offset` above it) at the move speed, turning at most
// m_CorrectAngleMax a frame, one step per frame of the field timer; until the distance is 0 or
// the chase is stopped by a hit.
// 0x71005ac860
static void ChaseHeight(ChrHandle handle, ChrHandle t_handle, f32 y_offset) {
    Chr* chr = handle.get();
    Chr* target = t_handle.get();
    if (as::Context::running()->isFirstCall()) {
        ChangeChaseAnime(chr);
    } else if ((chr->m_HitResultFlags & HIT_RESULT_CHASE_STOP) == 0) {
        // FAKE: main looks the running context up here and drops it.
        as::Context::current();
        f32 frames = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        math::Vec3 pos = chr->m_Position;
        for (;;) {
            f32 tx = target->m_Position.get_x();
            f32 ty = target->m_Position.get_y();
            f32 tz = target->m_Position.get_z();
            f32 dx = tx - pos.get_x();
            f32 dy = ty - pos.get_y();
            f32 dz = tz - pos.get_z();
            dy += y_offset;
            f32 dist = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (dist == 0.0f) {
                goto done;
            }
            f32 vz = dz / dist;
            f32 vx = dx / dist;
            f32 angle = nn::util::RadianToDegree(nn::util::Atan2Est(vx, -vz));
            if (LimitTurn(chr, angle)) {
                f32 lengthXZ = std::sqrt(vx * vx + vz * vz);
                f32 rad = nn::util::DegreeToRadian(angle);
                vx = nn::util::SinEst(rad) * lengthXZ;
                vz = -nn::util::CosEst(rad) * lengthXZ;
            }
            f32 speed = chr->m_MoveSpeed;
            frames -= 1.0f;
            chr->m_Dir = angle;
            pos = math::Vec3(pos.get_x() + vx * speed, pos.get_y() + (dy / dist) * speed, pos.get_z() + vz * speed);
            chr->m_Position = pos;
            if (frames <= 0.0f) {
                break;
            }
        }
    } else {
    done:
        as::Context::current()->done();
        return;
    }
    as::Context::running()->wait();
}

// FIXME: the draw flag bit (Chr::m_DrawFlags) that ends ChaseForward; its meaning is not known.
static const u32 DRAW_FLAG_CHASE_STOP = 0x100;

// Runs on the ground toward the point `dist` ahead of `t_handle` (along its direction), the
// point drawing in linearly from the target itself as the distance to it shrinks below `range`.
// 0x71005abca0
static void ChaseForward(ChrHandle handle, ChrHandle t_handle, f32 dist, f32 range) {
    Chr* chr = handle.get();
    Chr* target = t_handle.get();
    if (as::Context::running()->isFirstCall()) {
        if (!chr->m_FixAnime) {
            // FAKE: the move speed read first, as main loads it.
            f32 speed = chr->m_MoveSpeed;
            const char* anime = chr->m_RunSpeed <= speed ? "走り" : "歩き";
            gfx::ModelAnim* first = GetFirstAnime(chr);
            f32 animeSpeed = first != nullptr ? first->m_Speed : 1.0f;
            chr->changeAnime(anime, 0, 0.0f, false, false);
            first = GetFirstAnime(chr);
            if (first != nullptr) {
                first->m_Speed = animeSpeed;
            }
        }
    } else if ((chr->m_DrawFlags & DRAW_FLAG_CHASE_STOP) == 0) {
        // FAKE: main looks the running context up here and drops it.
        as::Context::current();
        f32 frames = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        for (;;) {
            math::Vec3 pos = chr->m_Position;
            f32 targetDir = target->m_Dir;
            f32 tx = target->m_Position.get_x() - pos.get_x();
            f32 tz = target->m_Position.get_z() - pos.get_z();
            f32 rate = ::intplGetValue(0, 0.0f, 1.0f, std::sqrt(tx * tx + tz * tz), range);
            rate = std::fmin(std::fmax(rate, 0.0f), 1.0f);
            math::Vec3 targetPos = target->m_Position;
            f32 rad = nn::util::DegreeToRadian(targetDir);
            f32 sinVal = nn::util::SinEst(rad);
            f32 destX = targetPos.get_x() + rate * (sinVal * dist);
            f32 cosVal = nn::util::CosEst(rad);
            f32 destZ = targetPos.get_z() - rate * (cosVal * dist);
            f32 dx = destX - pos.get_x();
            f32 dz = destZ - pos.get_z();
            f32 len = std::sqrt(dx * dx + dz * dz);
            if (len == 0.0f) {
                goto done;
            }
            f32 vz = dz / len;
            f32 vx = dx / len;
            f32 angle = nn::util::RadianToDegree(nn::util::Atan2Est(vx, -vz));
            if (LimitTurn(chr, angle)) {
                f32 turnRad = nn::util::DegreeToRadian(angle);
                vx = nn::util::SinEst(turnRad);
                vz = -nn::util::CosEst(turnRad);
            }
            frames -= 1.0f;
            chr->m_Dir = angle;
            chr->m_Position.set_x(pos.get_x() + vx * chr->m_MoveSpeed);
            chr->m_Position.set_z(pos.get_z() + vz * chr->m_MoveSpeed);
            if (frames <= 0.0f) {
                break;
            }
        }
    } else {
    done:
        as::Context::current()->done();
        return;
    }
    as::Context::running()->wait();
}
// Gets a character ready for ChaseLoop: starts its walk or run animation, by its speed.
static void ChaseLoopInit(ChrHandle handle) {
    Chr* chr = LookupSerialFirst(handle);
    if (!chr->m_FixAnime) {
        // FAKE: the move speed read first, as main loads it.
        f32 speed = chr->m_MoveSpeed;
        chr->changeAnime(chr->m_RunSpeed <= speed ? "走り" : "歩き", 0, 0.0f, false, false);
    }
    // The script yields here: ChaseLoop runs from the next frame.
    as::Context::current()->end(as::NATIVE_SUSPEND);
}


// One frame of the chase behind ChaseLoop: runs `chr` on the ground toward `target` at the move
// speed, turning at most m_CorrectAngleMax a step, one step per frame of the field timer. True
// while it is still chasing; false once it stands on the target or the chase is stopped.
// 0x71005ae190
HIDDEN bool ChaseLoopCore(Chr* chr, Chr* target) {
    if ((chr->m_DrawFlags & DRAW_FLAG_CHASE_STOP) != 0) {
        return false;
    }
    // FAKE: main looks the running context up here and drops it.
    as::Context::current();
    f32 frames = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    f32 dist;
    for (;;) {
        math::Vec3 pos = chr->m_Position;
        math::Vec3 diff = target->m_Position - pos;
        f32 dx = diff.get_x();
        f32 dz = diff.get_z();
        dist = std::sqrt(dx * dx + dz * dz);
        if (dist == 0.0f) {
            break;
        }
        f32 vz = dz / dist;
        f32 vx = dx / dist;
        f32 angle = nn::util::RadianToDegree(nn::util::Atan2Est(vx, -vz));
        if (LimitTurn(chr, angle)) {
            f32 rad = nn::util::DegreeToRadian(angle);
            vx = nn::util::SinEst(rad);
            vz = -nn::util::CosEst(rad);
        }
        frames -= 1.0f;
        chr->m_Dir = angle;
        chr->m_Position.set_x(pos.get_x() + vx * chr->m_MoveSpeed);
        chr->m_Position.set_z(pos.get_z() + vz * chr->m_MoveSpeed);
        if (frames <= 0.0f) {
            break;
        }
    }
    return dist != 0.0f;
}

// Moves a character one step towards another one. Returns false once it is there or was stopped.
static bool ChaseLoop(ChrHandle handle, ChrHandle t_handle) {
    // True while the chase goes on.
    bool chasing = ChaseLoopCore(handle.get(), t_handle.get());
    // The script yields every frame of the chase.
    as::Context::current()->end(as::NATIVE_SUSPEND);
    return chasing;
}
// Runs away from `t_handle`: every `interval_min` to `interval_max` calls (the count kept in the
// native work) it turns from the target by at most m_CorrectAngleMax; each call moves it ahead
// by the move speed for every frame of the field timer. Ends when the chase is stopped by a hit.
// 0x71005ad4f0
static void RunAway(ChrHandle handle, ChrHandle t_handle, s32 interval_min, s32 interval_max) {
    Chr* chr = handle.get();
    Chr* target = t_handle.get();
    if (as::Context::running()->isFirstCall()) {
        ChangeChaseAnime(chr);
        as::Context::running()->wait();
        return;
    }
    if (as::Context::current()->m_NativeWork.refInt() < 1) {
        std::uniform_int_distribution<s32> dist(interval_min, interval_max);
        s32 interval = dist(math::g_RandomEngine);
        as::Context::current()->m_NativeWork.setInt(interval);
        if ((chr->m_HitResultFlags & HIT_RESULT_CHASE_STOP) != 0) {
            goto done;
        }
        f32 x = chr->m_Position.get_x();
        f32 z = chr->m_Position.get_z();
        f32 dx = target->m_Position.get_x() - x;
        f32 dz = target->m_Position.get_z() - z;
        f32 dist2 = std::sqrt(dx * dx + dz * dz);
        if (dist2 != 0.0f) {
            f32 angle = nn::util::RadianToDegree(nn::util::Atan2Est(dx / dist2, -dz / dist2)) + 180.0f;
            if (LimitTurnAway(chr, angle)) {
                chr->m_Dir = angle;
            }
        }
    } else {
        s32 count = as::Context::current()->m_NativeWork.refInt();
        count = count < 1 ? 0 : count - 1;
        as::Context::current()->m_NativeWork.setInt(count);
        if ((chr->m_HitResultFlags & HIT_RESULT_CHASE_STOP) != 0) {
            goto done;
        }
    }
    {
        // FAKE: main looks the running context up here and drops it.
        as::Context::current();
        f32 frames = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        for (;;) {
            f32 x = chr->m_Position.get_x();
            f32 z = chr->m_Position.get_z();
            math::MoveDir(x, z, chr->m_MoveSpeed, chr->m_Dir);
            frames -= 1.0f;
            chr->m_Position.set_x(x);
            chr->m_Position.set_z(z);
            if (frames <= 0.0f) {
                break;
            }
        }
        as::Context::running()->wait();
        return;
    }
done:
    as::Context::current()->done();
}
// Turns the character to face the camera side it shows, at once.
// 0x71005ae000
static void ForceFrontDir(ChrHandle handle) {
    Chr* chr = handle.get();
    bool left = chr->m_Direction.isLeft();
    f32 camAngle = chr->m_ModelLoads.m_Model.operator->()->getCameraAngle();
    chr->m_Dir = (left ? 270.0f : 90.0f) + camAngle;
    chr->applyDir(true, true);
    chr->m_Direction.finishTurn();
    chr->applyDir(true, false);
    as::Context::current()->done();
}

static as::RegisterGlobalFunction s_Rot("chr", asFUNCTION(Rot), "void Rot(Handle handle, float rot, bool direct=false)");
static as::RegisterGlobalFunction s_FixPeraDir("chr", asFUNCTION(FixPeraDir), "void FixPeraDir(Handle handle, bool is_fix, bool reset_internal_dir=false)");
static as::RegisterGlobalFunction s_IsFixPeraDir("chr", asFUNCTION(IsFixPeraDir), "bool IsFixPeraDir(Handle handle)");
static as::RegisterGlobalFunction s_FixFrontDir("chr", asFUNCTION(FixFrontDir), "void FixFrontDir(Handle handle, float dir)");
static as::RegisterGlobalFunction s_UnfixFrontDir("chr", asFUNCTION(UnfixFrontDir), "void UnfixFrontDir(Handle handle)");
static as::RegisterGlobalFunction s_FaceFront("chr", asFUNCTION(FaceFront), "void FaceFront(Handle handle)");
static as::RegisterGlobalFunction s_FaceBack("chr", asFUNCTION(FaceBack), "void FaceBack(Handle handle)");
static as::RegisterGlobalFunction s_FlipLeft("chr", asFUNCTION(FlipLeft), "void FlipLeft(Handle handle)");
static as::RegisterGlobalFunction s_FlipRight("chr", asFUNCTION(FlipRight), "void FlipRight(Handle handle)");
static as::RegisterGlobalFunction s_SetFlat("chr", asFUNCTION(SetFlat), "void SetFlat(Handle handle, bool flat)");
static as::RegisterGlobalFunction s_Look("chr", asFUNCTION(Look), "void Look(Handle handle, int dir, bool direct=false)");
static as::RegisterGlobalFunction s_LookSetMayaRotY("chr", asFUNCTION(LookSetMayaRotY), "void LookSetMayaRotY(Handle handle, const float mayaRotY, int dir, bool direct=false)");
static as::RegisterGlobalFunction s_LookToAround("chr", asFUNCTIONPR(LookToAround, (ChrHandle, const math::Vec3&, bool), void), "void LookToAround(Handle handle, const math::Vec3& target_pos, bool direct = false)");
static as::RegisterGlobalFunction s_LookToAround2("chr", asFUNCTIONPR(LookToAround, (ChrHandle, ChrHandle, bool), void), "void LookToAround(Handle handle, Handle target, bool direct = false)");
static as::RegisterGlobalFunction s_LookTo("chr", asFUNCTIONPR(LookTo, (ChrHandle, const math::Vec3&, bool), void), "void LookTo(Handle handle, const math::Vec3& target_pos, bool direct = false)");
static as::RegisterGlobalFunction s_LookTo2("chr", asFUNCTIONPR(LookTo, (ChrHandle, ChrHandle, bool), void), "void LookTo(Handle handle, Handle target, bool direct = false)");
static as::RegisterGlobalFunction s_LookToByCamDir("chr", asFUNCTION(LookToByCamDir), "void LookToByCamDir(Handle handle, Handle target, bool direct = false)");
static as::RegisterGlobalFunction s_LockLook("chr", asFUNCTIONPR(LockLook, (ChrHandle, ChrHandle), void), "void LockLook(Handle handle, Handle target)");
static as::RegisterGlobalFunction s_LockLook2("chr", asFUNCTIONPR(LockLook, (ChrHandle, const math::Vec3&), void), "void LockLook(Handle handle, const math::Vec3& target_pos)");
static as::RegisterGlobalFunction s_UnlockLook("chr", asFUNCTION(UnlockLook), "void UnlockLook(Handle handle)");
static as::RegisterGlobalFunction s_CheckLookFront("chr", asFUNCTION(CheckLookFront), "bool CheckLookFront(Handle handle)");
static as::RegisterGlobalFunction s_CheckLookLeft("chr", asFUNCTION(CheckLookLeft), "bool CheckLookLeft(Handle handle)");
static as::RegisterGlobalFunction s_IsDoingPeraFlip("chr", asFUNCTION(IsDoingPeraFlip), "bool IsDoingPeraFlip(Handle handle)");
static as::RegisterGlobalFunction s_DisableBackFace("chr", asFUNCTION(DisableBackFace), "void DisableBackFace(Handle handle)");
static as::RegisterGlobalFunction s_EnableBackFace("chr", asFUNCTION(EnableBackFace), "void EnableBackFace(Handle handle)");
static as::RegisterGlobalFunction s_GetDir("chr", asFUNCTION(GetDir), "float GetDir(Handle handle)");
static as::RegisterGlobalFunction s_GetDirVec("chr", asFUNCTION(GetDirVec), "math::Vec3 GetDirVec(Handle handle)");
static as::RegisterGlobalFunction s_SetDir("chr", asFUNCTION(SetDir), "void SetDir (Handle handle, f32 dir, bool direct = false)");
static as::RegisterGlobalFunction s_EnableSetDir("chr", asFUNCTION(EnableSetDir), "void EnableSetDir (Handle handle)");
static as::RegisterGlobalFunction s_DisableSetDir("chr", asFUNCTION(DisableSetDir), "void DisableSetDir (Handle handle)");
static as::RegisterGlobalFunction s_GetRot("chr", asFUNCTION(GetRot), "math::Vec3 GetRot(Handle handle)");
static as::RegisterGlobalFunction s_GetRotX("chr", asFUNCTION(GetRotX), "as_f32 GetRotX(Handle handle)");
static as::RegisterGlobalFunction s_GetRotY("chr", asFUNCTION(GetRotY), "as_f32 GetRotY(Handle handle)");
static as::RegisterGlobalFunction s_GetRotZ("chr", asFUNCTION(GetRotZ), "as_f32 GetRotZ(Handle handle)");
static as::RegisterGlobalFunction s_SetRot("chr", asFUNCTION(SetRot), "void SetRot(Handle handle, math::Vec3& vec)");
static as::RegisterGlobalFunction s_SetRotX("chr", asFUNCTION(SetRotX), "void SetRotX(Handle handle, as_f32 x)");
static as::RegisterGlobalFunction s_SetRotY("chr", asFUNCTION(SetRotY), "void SetRotY(Handle handle, as_f32 y)");
static as::RegisterGlobalFunction s_SetRotZ("chr", asFUNCTION(SetRotZ), "void SetRotZ(Handle handle, as_f32 z)");
static as::RegisterGlobalFunction s_GetRotCenter("chr", asFUNCTION(GetRotCenter), "math::Vec3 GetRotCenter(Handle handle)");
static as::RegisterGlobalFunction s_SetRotCenter("chr", asFUNCTION(SetRotCenter), "void SetRotCenter(Handle handle, math::Vec3 pos)");
static as::RegisterGlobalFunction s_SetRotOrder("chr", asFUNCTION(SetRotOrder), "void SetRotOrder(Handle handle, s32 order)");
static as::RegisterGlobalFunction s_Get2ndRot("chr", asFUNCTION(Get2ndRot), "math::Vec3 Get2ndRot(Handle handle)");
static as::RegisterGlobalFunction s_Get2ndRotX("chr", asFUNCTION(Get2ndRotX), "as_f32 Get2ndRotX(Handle handle)");
static as::RegisterGlobalFunction s_Get2ndRotY("chr", asFUNCTION(Get2ndRotY), "as_f32 Get2ndRotY(Handle handle)");
static as::RegisterGlobalFunction s_Get2ndRotZ("chr", asFUNCTION(Get2ndRotZ), "as_f32 Get2ndRotZ(Handle handle)");
static as::RegisterGlobalFunction s_Set2ndRot("chr", asFUNCTION(Set2ndRot), "void Set2ndRot(Handle handle, math::Vec3& vec)");
static as::RegisterGlobalFunction s_Set2ndRotX("chr", asFUNCTION(Set2ndRotX), "void Set2ndRotX(Handle handle, f32 deg)");
static as::RegisterGlobalFunction s_Set2ndRotY("chr", asFUNCTION(Set2ndRotY), "void Set2ndRotY(Handle handle, f32 deg)");
static as::RegisterGlobalFunction s_Set2ndRotZ("chr", asFUNCTION(Set2ndRotZ), "void Set2ndRotZ(Handle handle, f32 deg)");
static as::RegisterGlobalFunction s_SetRot_Fast("chr", asFUNCTION(SetRot_Fast), "void SetRot_Fast(Handle handle, const math::Vec3& rot)");
static as::RegisterGlobalFunction s_SetRotX_Fast("chr", asFUNCTION(SetRotX_Fast), "void SetRotX_Fast(Handle handle, f32 x)");
static as::RegisterGlobalFunction s_SetRotY_Fast("chr", asFUNCTION(SetRotY_Fast), "void SetRotY_Fast(Handle handle, f32 y)");
static as::RegisterGlobalFunction s_SetRotZ_Fast("chr", asFUNCTION(SetRotZ_Fast), "void SetRotZ_Fast(Handle handle, f32 z)");
static as::RegisterGlobalFunction s_Set2ndRot_Fast("chr", asFUNCTION(Set2ndRot_Fast), "void Set2ndRot_Fast(Handle handle, const math::Vec3& rot)");
static as::RegisterGlobalFunction s_Set2ndRotX_Fast("chr", asFUNCTION(Set2ndRotX_Fast), "void Set2ndRotX_Fast(Handle handle, f32 x)");
static as::RegisterGlobalFunction s_Set2ndRotY_Fast("chr", asFUNCTION(Set2ndRotY_Fast), "void Set2ndRotY_Fast(Handle handle, f32 y)");
static as::RegisterGlobalFunction s_Set2ndRotZ_Fast("chr", asFUNCTION(Set2ndRotZ_Fast), "void Set2ndRotZ_Fast(Handle handle, f32 z)");
static as::RegisterGlobalFunction s_CalcRotVec("chr", asFUNCTION(CalcRotVec), "math::Vec3 CalcRotVec(Handle handle, math::Vec3& vec)");
static as::RegisterGlobalFunction s_WaitPeraEnd("chr", asFUNCTION(WaitPeraEnd), "void WaitPeraEnd(Handle handle)");
static as::RegisterGlobalFunction s_FinishPera("chr", asFUNCTION(FinishPera), "void FinishPera(Handle handle)");
static as::RegisterGlobalFunction s_GetPeraType("chr", asFUNCTION(GetPeraType), "int GetPeraType(Handle handle)");
static as::RegisterGlobalFunction s_SetPeraType("chr", asFUNCTION(SetPeraType), "void SetPeraType(Handle handle, int set_pera_type)");
static as::RegisterGlobalFunction s_IsConvertPeraDir("chr", asFUNCTION(IsConvertPeraDir), "bool IsConvertPeraDir(int check_pera_type)");
static as::RegisterGlobalFunction s_IsConvertPeraRotY("chr", asFUNCTION(IsConvertPeraRotY), "bool IsConvertPeraRotY(int check_pera_type)");
static as::RegisterGlobalFunction s_RotYConvertPeraDir("chr", asFUNCTION(RotYConvertPeraDir), "bool RotYConvertPeraDir(float input_dir, int check_pera_type, float &dir)");
static as::RegisterGlobalFunction s_DirConvertPeraRotY("chr", asFUNCTION(DirConvertPeraRotY), "bool DirConvertPeraRotY(float input_dir, int check_pera_type, float &rot_y)");
static as::RegisterGlobalFunction s_ChrConvertPeraDir("chr", asFUNCTION(ChrConvertPeraDir), "bool ChrConvertPeraDir(Handle handle, int check_pera_type, float &dir)");
static as::RegisterGlobalFunction s_ChrConvertPeraRotY("chr", asFUNCTION(ChrConvertPeraRotY), "bool ChrConvertPeraRotY(Handle handle, int check_pera_type, float &rot_y)");
static as::RegisterGlobalFunction s_SetImageFlip("chr", asFUNCTION(SetImageFlip), "void SetImageFlip(Handle handle, bool flip)");
static as::RegisterGlobalFunction s_SetUseFootNormal("chr", asFUNCTION(SetUseFootNormal), "void SetUseFootNormal(Handle handle, bool use)");
static as::RegisterGlobalFunction s_SpinYFrame("chr", asFUNCTION(SpinYFrame), "void SpinYFrame(Handle handle, float spin, float frame, int type=math::MOVE_TYPE_LINEAR)");
static as::RegisterGlobalFunction s_SpinLandMSec("chr", asFUNCTION(SpinLandMSec), "void SpinLandMSec(Handle handle, float spin_num, float spin_msec, const math::Vec3& dest_pos, const math::Vec3& dest_up_pos=math::Vec3Static::Zero(), int interp_type=math::MOVE_TYPE_DECEL, f32 interp_pow=1.0f)");
static as::RegisterGlobalFunction s_SpinLandFrame("chr", asFUNCTION(SpinLandFrame), "void SpinLandFrame(Handle handle, float spin_num, float spin_frame, const math::Vec3& dest_pos, const math::Vec3& dest_up_pos=math::Vec3Static::Zero(), int interp_type=math::MOVE_TYPE_DECEL, f32 interp_pow=1.0f)");
static as::RegisterGlobalFunction s_SetCorrectAngleMax("chr", asFUNCTION(SetCorrectAngleMax), "void SetCorrectAngleMax(Handle handle, float angle_max)");
static as::RegisterGlobalFunction s_Chase("chr", asFUNCTION(Chase), "void Chase(Handle handle, Handle t_handle)");
static as::RegisterGlobalFunction s_ChaseForward("chr", asFUNCTION(ChaseForward), "void ChaseForward(Handle handle, Handle t_handle, f32 dist, f32 range)");
static as::RegisterGlobalFunction s_ChaseHeight("chr", asFUNCTION(ChaseHeight), "void ChaseHeight(Handle handle, Handle t_handle, f32 y_offset = 0.0f)");
static as::RegisterGlobalFunction s_ChaseLoopInit("chr", asFUNCTION(ChaseLoopInit), "void ChaseLoopInit(Handle handle)");
static as::RegisterGlobalFunction s_ChaseLoop("chr", asFUNCTION(ChaseLoop), "bool ChaseLoop(Handle handle, Handle t_handle)");
static as::RegisterGlobalFunction s_RunAway("chr", asFUNCTION(RunAway), "void RunAway(Handle handle, Handle t_handle, int interval_min, int interval_max)");
static as::RegisterGlobalFunction s_ForceFrontDir("chr", asFUNCTION(ForceFrontDir), "void ForceFrontDir(Handle handle)");
