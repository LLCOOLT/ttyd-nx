#pragma once

// One part of a battle unit (RTTI wld::btl::unit::UNITPARTS, derived from wld::HandlePtr): the
// pieces a unit is hit on. A unit's parts form a list from BTLUNIT::m_Parts.

#include "math/vector.h"
#include "script/game.h"
#include "snd/handle_ptr.h"
#include "types.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/unit/model.h"

namespace wld {
namespace btl {
namespace unit {

// The elements a part's defence is kept for (UNITPARTS::m_Defence, m_DefenceAttr).
enum {
    DEFENCE_NORMAL,
    DEFENCE_FIRE,
    DEFENCE_ICE,
    DEFENCE_EXP,
    DEFENCE_THUNDER,
    DEFENCE_MAX,
};

// The type tag of a UnitWork value.
const s32 UNITWORK_INT = -10000000;
const s32 UNITWORK_FLOAT = -230000000;
const s32 UNITWORK_STRING = -260000000;
const s32 UNITWORK_POINTER = -270000000;

// The number of values of each kind a script can keep in a unit.
const s32 UNIT_WORK_MAX = 16;

// A value a script keeps in a unit (BTLUNIT::m_UnitWork), with its type tag.
struct UnitWork {
    s32 m_Type;  // UNITWORK_*
    union {
        s64 i;
        f32 f;
        const char* str;  // the script's string, not copied
        void* pointer;
    } m_Value;

    UnitWork() = default;
    // The values of the units' data tables (wld/btl/unit/<kind>/<name>.cpp): an event function's
    // name, a number.
    UnitWork(const char* str) {
        m_Type = UNITWORK_STRING;
        m_Value.str = str;
    }
    UnitWork(s32 i) {
        m_Type = UNITWORK_INT;
        // FAKE: the pointer member, not `m_Value.i = i`, so that the files whose data tables hold
        // no string still fill them in their static initialisers instead of as constant data.
        m_Value.pointer = reinterpret_cast<void*>(static_cast<s64>(i));
    }
    UnitWork(void* pointer) {
        m_Type = UNITWORK_POINTER;
        m_Value.pointer = pointer;
    }

    // The value as a pointer or a 64-bit integer (0 for a float or none).
    s64 getPointer() const {
        switch (m_Type) {
        case UNITWORK_POINTER:
            return reinterpret_cast<s64>(m_Value.pointer);
        case UNITWORK_STRING:
            return reinterpret_cast<s64>(m_Value.str);
        case UNITWORK_INT:
            return m_Value.i;
        default:
            return 0;
        }
    }

    // The value as the name of an event function (null for a float or none).
    s64 getEventFunc() const {
        if (m_Type == UNITWORK_POINTER || m_Type == UNITWORK_INT || m_Type == UNITWORK_STRING) {
            return m_Value.i;
        }
        return 0;
    }

    // The value as an integer (0 for none).
    s32 getInt() const {
        switch (m_Type) {
        case UNITWORK_POINTER:
            return reinterpret_cast<s64>(m_Value.pointer);
        case UNITWORK_STRING:
            return reinterpret_cast<s64>(m_Value.str);
        case UNITWORK_INT:
            return m_Value.i;
        case UNITWORK_FLOAT:
            return m_Value.f;
        default:
            return 0;
        }
    }
};

class BTLUNIT;


class UNITPARTS : public HandlePtr {
public:
    virtual ~UNITPARTS();

    // The part's id, from its fixed data.
    s32 getId() const { return m_Data->m_Id; }

    // The sound to play when the part lands, for the ground below it ("" for none; 0x7100721c04).
    const char* getLandSound();
    // The sound signal of the part's character (0x710072222c onward).
    void stopSoundSignal(f32 fade);                // 0x710072222c
    void setSoundSignalAddName(const char* name);  // 0x7100722300
    void clearSoundSignalAddName();                // 0x71007223c8
    // True once the part's model is set up (btl::unit::WaitSetupReady, CheckSetupModel).
    bool isSetupReady();  // 0x7100720c08
    // The animation of the part's character (btl::unit::Anime*).
    void changeGroup(const char* group);                    // 0x71007a6908
    void changePoseCh(s32 ch, const char* pose, bool force);  // 0x71007a69e8
    void deletePoseCh(s32 ch);                              // 0x71007a6b80
    // Starts the pose `pose` with the unit's automatic blend (0x71007a6c48).
    void changePoseAutoBlend(const char* pose, bool keepMotion);
    // Starts the pose of type `type` (see FindPose); damage poses set bit 3 of the anime flags and
    // the fire damage poses bit 4.
    void changePoseType(s32 type);       // 0x71007208c8
    // The same for a type the part is known to have a pose for, keeping the motion's frame and
    // speed (anime flag bit 9); the second also sets bit 11.
    void changePoseTypeForce(s32 type);      // 0x71007209d4
    void changePoseTypeForceHold(s32 type);  // 0x7100720a98
    // The part's world position: its own for a PARTSATTR_Independence part, else the unit's
    // plus the part's offset, mirrored by the unit's facing (0x7100720864).
    void getPosition(f32* x, f32* y, f32* z);
    // Textures of the material `material` of the part's model, if it has one (0x7100721820,
    // 0x7100721868).
    void setBakeFadeSrcTexture(const char* material, const char* texture);
    void setBakeFadeDstTexture(const char* material, const char* texture);
    // The translation, scale and rotation of the locator called `name` on the current render
    // object of the part's model (zero without one; 0x71007a3a4c, 0x71007a3b14, 0x71007a3bdc).
    math::Vec3 getLocatorPos(const char* name);
    // The name of the animation the part's model plays ("" without a model).
    const char* getAnimeName();
    math::Vec3 getLocatorScale(const char* name);
    math::Vec3 getLocatorRotate(const char* name);

    UNITPARTS* m_Next;
    const data::UNITPARTSFIXDATA* m_Data;
    u8 pad_20[0x30 - 0x20];
    math::Vec3 m_HomePosition;
    // The world position of a PARTSATTR_Independence part; the others sit at m_OffsetPos from
    // their unit (x mirrored by the unit's facing).
    math::Vec3 m_Position;
    math::Vec3 m_OffsetPos;
    math::Vec3 m_DispOffset;
    math::Vec3 m_BaseRotate;
    math::Vec3 m_Rotate;
    math::Vec3 m_RotateOffset;
    math::Vec3 m_Scale;
    math::Vec3 m_BaseScale;
    f32 m_ShadowScale;
    u8 pad_c4[0x100 - 0xc4];
    f32 m_JumpFrame;
    f32 m_MoveSpeed;
    f32 m_FallAccel;
    f32 m_JumpSpeed;
    u8 pad_110[0x11c - 0x110];
    s32 m_MoveDirection;
    s32 m_FaceDirection;
    // The direction the part's model is turned, in degrees.
    f32 m_RotDir;
    u8 pad_128[0x160 - 0x128];
    // The sounds of the part's jumps and landings: null, or the copies in the name buffers.
    const char* m_JumpSound;
    const char* m_LandSound;
    char m_JumpSoundName[0x40];
    char m_LandSoundName[0x40];
    // Values the part's scripts keep (btl::unit::SetPartsWork and the like).
    UnitWork m_PartsWork[UNIT_WORK_MAX];
    // Sounds the part's scripts keep (btl::unit::SetPartsWorkVoiceHandle).
    snd::VoiceHandle m_PartsWorkVoiceHandle[UNIT_WORK_MAX];
    // The hit offsets from the part's fixed data (SetHitOffsetFromPartsData), and the ones the
    // scripts set.
    math::Vec3 m_HitBaseOffset;
    math::Vec3 m_HitOffset;
    math::Vec3 m_HitCursorBaseOffset;
    math::Vec3 m_HitCursorOffset;
    s32 m_HitSortOffset;
    s32 m_Width;
    u8 pad_438[0x440 - 0x438];
    // PARTSATTR_*
    u32 m_Attribute;
    // PARTSATTRCOUNTER_*
    u32 m_CounterAttribute;
    // Indexed by DEFENCE_*.
    s32 m_Defence[DEFENCE_MAX];
    s32 m_DefenceAttr[DEFENCE_MAX];
    // The part's poses by POSETYPE_*, ended by an entry past POSETYPE_DEFAULT.
    const data::BATTLEPOSE* m_PoseTable;
    // The pose to play (btl::unit::AnimeChangePose and the like).
    char m_PoseName[0x40];
    u32 m_AnimeFlags;
    // Reset to 1 when a pose is changed.
    f32 m_PoseSpeedRate;
    f32 m_PoseFrameRate;
    f32 m_MotionSpeed;
    f32 m_MotionFrame;
    f32 m_PoseBlend;
    u8 pad_4d0[0x4e4 - 0x4d0];
    // The two colours of the part's motion blur, red, green, blue and alpha each
    // (btl::unit::SetPartsBlur).
    u8 m_BlurColor[2][4];
    u8 pad_4ec[0x9a0 - 0x4ec];
    // The part's model; empty while the part has none.
    ModelHandle m_Model;
    u8 pad_9c0[0x9d8 - 0x9c0];
    // The unit the part belongs to.
    BTLUNIT* m_Unit;
    u8 pad_9e0[0x9e3 - 0x9e0];
    u8 m_Alpha;
    u8 m_Red;
    u8 m_Green;
    u8 m_Blue;
    u8 pad_9e7[0x9ed - 0x9e7];
    bool m_SoundSignalDisabled;
    u8 pad_9ee[0x9f4 - 0x9ee];
    f32 m_BarrelBombHitLeft;
    f32 m_BarrelBombHitRight;
    u8 pad_9fc[0xa00 - 0x9fc];
};

// Stops the part's character following another (btl::unit::ClearFollow; 0x71007a7178).
void ClearFollowTarget(UNITPARTS* parts);

}  // namespace unit
}  // namespace btl
}  // namespace wld
