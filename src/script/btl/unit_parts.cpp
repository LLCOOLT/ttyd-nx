// The second half of the script namespace `btl::unit`: natives that work on the parts of a
// battle unit (wld::btl::unit::UNITPARTS).

#include <cmath>
#include <cstring>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "fake.h"
#include "gfx/anim/anim_set.h"
#include "gfx/charge_component.h"
#include "gfx/lct/locator.h"
#include "gfx/model_obj.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/pera_chara.h"
#include "math/angle.h"
#include "math/math.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/angle.h"
#include "wld/base/model.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/blend_mm.h"
#include "wld/btl/disp/constants.h"
#include "wld/btl/stage.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/unit/model.h"
#include "wld/chr/color.h"
#include "wld/chr/handle.h"
#include "wld/chr/pera_model.h"
#include "wld/res/res.h"
#include "wld/system.h"

using namespace wld::btl;
using namespace wld::btl::unit;

// A coordinate argument that keeps the current value.
static const s32 KEEP = -250000000;
static const f32 KEEP_F = -250000000.0f;

/** Sets the components of `v` that are not KEEP_F. */
static inline void SetKeep(math::Vec3& v, f32 x, f32 y, f32 z) {
    if (x != KEEP_F) {
        v.set_x(x);
    }
    if (y != KEEP_F) {
        v.set_y(y);
    }
    if (z != KEEP_F) {
        v.set_z(z);
    }
}

/** The part `parts` of the unit a script means by `id`, or null. */
static inline UNITPARTS* GetParts(s32 id, s32 parts) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        return unit->getParts(parts);
    }
    return nullptr;
}

/** ChangePose for a pose type: damage poses add bit 3, the fire damage poses bit 4. */
static inline void ChangePoseType(UNITPARTS* p, s32 type, f32 blend, u32 flags, bool keepMotion) {
    const char* pose = keepMotion ? FindPoseUnchecked(p, type) : FindPoseEntry(p, type);
    if (keepMotion || pose != nullptr) {
        ChangePose(p, pose, blend, flags, keepMotion, IsDamagePose(type));
        if (type == POSETYPE_DMG_FIRE_1 || type == POSETYPE_DMG_FIRE_2) {
            p->m_AnimeFlags |= wld::btl::disp::BTL_ANMFLG_BURNED;
        }
    }
}

/** Whether a unit's part has any of the properties `attr` (PARTSATTR_*). */
static bool CheckPartsAttribute(s32 id, s32 parts, s32 attr) {
    UNITPARTS* p = GetParts(id, parts);
    bool on;
    if (p != nullptr) {
        on = (p->m_Attribute & attr) != 0;
    } else {
        on = false;
    }
    as::Context::current()->done();
    return on;
}

/** Gives a unit's part properties (PARTSATTR_*). */
static void OnPartsAttribute(s32 id, s32 parts, s32 attr) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Attribute |= attr;
    }
    as::Context::current()->done();
}

/** Takes properties from a unit's part (PARTSATTR_*). */
static void OffPartsAttribute(s32 id, s32 parts, s32 attr) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Attribute &= ~attr;
    }
    as::Context::current()->done();
}

/** Whether a unit's part hits back in any of the ways `attr`, such as with spikes or fire. */
static bool CheckPartsCounterAttribute(s32 id, s32 parts, s32 attr) {
    UNITPARTS* p = GetParts(id, parts);
    bool on;
    if (p != nullptr) {
        on = (p->m_CounterAttribute & attr) != 0;
    } else {
        on = false;
    }
    as::Context::current()->done();
    return on;
}

/** Makes a unit's part hit back in the ways `attr`. */
static void OnPartsCounterAttribute(s32 id, s32 parts, s32 attr) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_CounterAttribute |= attr;
    }
    as::Context::current()->done();
}

/** Stops a unit's part from hitting back in the ways `attr`. */
static void OffPartsCounterAttribute(s32 id, s32 parts, s32 attr) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_CounterAttribute &= ~attr;
    }
    as::Context::current()->done();
}

/** Sets the defence of a unit's part against each kind of attack: normal, fire, ice, explosion, electric. */
static void ChangeDefence(s32 id, s32 parts, s32 normal, s32 fire, s32 ice, s32 exp, s32 thunder) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Defence[DEFENCE_NORMAL] = normal;
        p->m_Defence[DEFENCE_FIRE] = fire;
        p->m_Defence[DEFENCE_ICE] = ice;
        p->m_Defence[DEFENCE_EXP] = exp;
        p->m_Defence[DEFENCE_THUNDER] = thunder;
    }
    as::Context::current()->done();
}

/** Adds to the defence of a unit's part against normal attacks. */
static void AddDefenceNormal(s32 id, s32 parts, s32 point) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Defence[DEFENCE_NORMAL] += point;
    }
    as::Context::current()->done();
}

/** Adds to the defence of a unit's part against fire. */
static void AddDefenceFire(s32 id, s32 parts, s32 point) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Defence[DEFENCE_FIRE] += point;
    }
    as::Context::current()->done();
}

/** Adds to the defence of a unit's part against ice. */
static void AddDefenceIce(s32 id, s32 parts, s32 point) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Defence[DEFENCE_ICE] += point;
    }
    as::Context::current()->done();
}

/** Adds to the defence of a unit's part against explosions. */
static void AddDefenceExp(s32 id, s32 parts, s32 point) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Defence[DEFENCE_EXP] += point;
    }
    as::Context::current()->done();
}

/** Adds to the defence of a unit's part against electricity. */
static void AddDefenceThunder(s32 id, s32 parts, s32 point) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Defence[DEFENCE_THUNDER] += point;
    }
    as::Context::current()->done();
}

/** The defence of a unit's part against normal attacks. */
static s32 GetDefenceNormal(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    s32 defence;
    if (p != nullptr) {
        defence = p->m_Defence[DEFENCE_NORMAL];
    } else {
        defence = 0;
    }
    as::Context::current()->done();
    return defence;
}

/** The defence of a unit's part against fire. */
static s32 GetDefenceFire(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    s32 defence;
    if (p != nullptr) {
        defence = p->m_Defence[DEFENCE_FIRE];
    } else {
        defence = 0;
    }
    as::Context::current()->done();
    return defence;
}

/** The defence of a unit's part against ice. */
static s32 GetDefenceIce(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    s32 defence;
    if (p != nullptr) {
        defence = p->m_Defence[DEFENCE_ICE];
    } else {
        defence = 0;
    }
    as::Context::current()->done();
    return defence;
}

/** The defence of a unit's part against explosions. */
static s32 GetDefenceExp(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    s32 defence;
    if (p != nullptr) {
        defence = p->m_Defence[DEFENCE_EXP];
    } else {
        defence = 0;
    }
    as::Context::current()->done();
    return defence;
}

/** The defence of a unit's part against electricity. */
static s32 GetDefenceThunder(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    s32 defence;
    if (p != nullptr) {
        defence = p->m_Defence[DEFENCE_THUNDER];
    } else {
        defence = 0;
    }
    as::Context::current()->done();
    return defence;
}

/**
 * Sets how a unit's part takes each kind of attack (weak, immune, healed and so on): normal, fire, ice,
 * explosion, electric.
 */
static void ChangeDefenceAttr(s32 id, s32 parts, s32 normal, s32 fire, s32 ice, s32 exp, s32 thunder) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_DefenceAttr[DEFENCE_NORMAL] = normal;
        p->m_DefenceAttr[DEFENCE_FIRE] = fire;
        p->m_DefenceAttr[DEFENCE_ICE] = ice;
        p->m_DefenceAttr[DEFENCE_EXP] = exp;
        p->m_DefenceAttr[DEFENCE_THUNDER] = thunder;
    }
    as::Context::current()->done();
}

/** Sets how a unit's part takes normal attacks. */
static void ChangeDefenceAttrNormal(s32 id, s32 parts, s32 normal) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_DefenceAttr[DEFENCE_NORMAL] = normal;
    }
    as::Context::current()->done();
}

/** Sets how a unit's part takes fire. */
static void ChangeDefenceAttrFire(s32 id, s32 parts, s32 fire) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_DefenceAttr[DEFENCE_FIRE] = fire;
    }
    as::Context::current()->done();
}

/** Sets how a unit's part takes ice. */
static void ChangeDefenceAttrIce(s32 id, s32 parts, s32 ice) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_DefenceAttr[DEFENCE_ICE] = ice;
    }
    as::Context::current()->done();
}

/** Sets how a unit's part takes explosions. */
static void ChangeDefenceAttrExp(s32 id, s32 parts, s32 exp) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_DefenceAttr[DEFENCE_EXP] = exp;
    }
    as::Context::current()->done();
}

/** Sets how a unit's part takes electricity. */
static void ChangeDefenceAttrThunder(s32 id, s32 parts, s32 thunder) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_DefenceAttr[DEFENCE_THUNDER] = thunder;
    }
    as::Context::current()->done();
}

/** Whether normal attacks hurt a unit's part in the usual way. */
static bool CheckDefenceAttrNormal(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    bool normal;
    if (p != nullptr) {
        normal = p->m_DefenceAttr[DEFENCE_NORMAL] == 0 || p->m_DefenceAttr[DEFENCE_NORMAL] == 1;
    } else {
        normal = false;
    }
    as::Context::current()->done();
    return normal;
}

/** The width of a unit's part. */
static f32 GetPartsWidth(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    f32 width = 0.0f;
    if (p != nullptr) {
        width = p->m_Width;
    }
    as::Context::current()->done();
    return width;
}

/** Sets one of the numbers that the scripts keep for a unit's part. */
static void SetPartsWork(s32 id, s32 parts, s32 no, s32 value) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_PartsWork[no].m_Type = UNITWORK_INT;
        p->m_PartsWork[no].m_Value.i = value;
    }
    as::Context::current()->done();
}

/** Adds to one of the numbers that the scripts keep for a unit's part. */
static void AddPartsWork(s32 id, s32 parts, s32 no, s32 value) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (p->m_PartsWork[no].m_Type == UNITWORK_INT) {
            p->m_PartsWork[no].m_Value.i += value;
        } else if (p->m_PartsWork[no].m_Type == UNITWORK_FLOAT) {
            p->m_PartsWork[no].m_Value.f += value;
        }
    }
    as::Context::current()->done();
}

/** One of the numbers that the scripts keep for a unit's part, with fractions. */
static f32 GetPartsWorkFloat(s32 id, s32 parts, s32 no) {
    UNITPARTS* p = GetParts(id, parts);
    f32 value = 0.0f;
    if (p != nullptr) {
        if (p->m_PartsWork[no].m_Type == UNITWORK_FLOAT) {
            value = p->m_PartsWork[no].m_Value.f;
        } else if (p->m_PartsWork[no].m_Type == UNITWORK_INT) {
            value = p->m_PartsWork[no].m_Value.i;
        }
    }
    as::Context::current()->done();
    return value;
}

/** Sets one of the numbers that the scripts keep for a unit's part, with fractions. */
static void SetPartsWorkFloat(s32 id, s32 parts, s32 no, f32 value) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_PartsWork[no].m_Type = UNITWORK_FLOAT;
        p->m_PartsWork[no].m_Value.f = value;
    }
    as::Context::current()->done();
}

/**
 * Adds to one of the numbers that the scripts keep for a unit's part. When it is a whole number, only the
 * whole part is added.
 */
static void AddPartsWorkFloat(s32 id, s32 parts, s32 no, f32 value) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (p->m_PartsWork[no].m_Type == UNITWORK_INT) {
            p->m_PartsWork[no].m_Value.i += static_cast<s32>(value);
        } else if (p->m_PartsWork[no].m_Type == UNITWORK_FLOAT) {
            p->m_PartsWork[no].m_Value.f += value;
        }
    }
    as::Context::current()->done();
}

/** Sets one of the texts that the scripts keep for a unit's part. */
static void SetPartsWorkString(s32 id, s32 parts, s32 no, const as::string& value) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        const char* str = value.c_str();
        p->m_PartsWork[no].m_Type = UNITWORK_STRING;
        p->m_PartsWork[no].m_Value.str = str;
    }
    as::Context::current()->done();
}

/** Plays the animation `pose` of a unit's part, unless it is playing already. */
static void AnimeChangePose(s32 id, s32 parts, const as::string& pose) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ChangePose(p, pose.c_str(), 0.0f, ANIME_FLAGS_SET_POSE, false);
    }
    as::Context::current()->done();
}

/** Plays the animation `pose` of a unit's part, blending into it over `blend`. */
static void AnimeChangePoseBlend(s32 id, s32 parts, const as::string& pose, f32 blend) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ChangePose(p, pose.c_str(), blend, ANIME_FLAGS_SET_POSE | ANIME_FLAG_BLEND, false);
    }
    as::Context::current()->done();
}

/** Plays the animation `pose` of a unit's part from the start, even if it is playing already. */
static void AnimeChangePoseForce(s32 id, s32 parts, const as::string& pose) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ChangePose(p, pose.c_str(), 0.0f, ANIME_FLAGS_SET_POSE | wld::btl::disp::BTL_ANMFLG_FORCE_POSE_CHANGE, true);
    }
    as::Context::current()->done();
}

/** Plays the animation `pose` of a unit's part from the start, blending into it over `blend`. */
static void AnimeChangePoseForce(s32 id, s32 parts, const as::string& pose, f32 blend) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ChangePose(p, pose.c_str(), blend, ANIME_FLAGS_SET_POSE | wld::btl::disp::BTL_ANMFLG_FORCE_POSE_CHANGE |
                   ANIME_FLAG_BLEND, true);
    }
    as::Context::current()->done();
}

/**
 * Plays the animation that a unit's part has for the situation `type` (POSETYPE_*), unless it is playing
 * already.
 */
static void AnimeChangePoseType(s32 id, s32 parts, s32 type) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ChangePoseType(p, type, 0.0f, ANIME_FLAGS_SET_POSE, false);
    }
    as::Context::current()->done();
}

/**
 * Plays the animation that a unit's part has for the situation `type` (POSETYPE_*), blending into it over
 * `blend`.
 */
static void AnimeChangePoseTypeBlend(s32 id, s32 parts, s32 type, f32 blend) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ChangePoseType(p, type, blend, ANIME_FLAGS_SET_POSE | ANIME_FLAG_BLEND, false);
    }
    as::Context::current()->done();
}

/** Plays the animation that a unit's part has for the situation `type` (POSETYPE_*) from the start. */
static void AnimeChangePoseTypeForce(s32 id, s32 parts, s32 type) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ChangePoseType(p, type, 0.0f, ANIME_FLAGS_SET_POSE | wld::btl::disp::BTL_ANMFLG_FORCE_POSE_CHANGE, true);
    }
    as::Context::current()->done();
}

/**
 * Plays the animation that a unit's part has for the situation `type` (POSETYPE_*) from the start, blending
 * into it over `blend`.
 */
static void AnimeChangePoseTypeForceBlend(s32 id, s32 parts, s32 type, f32 blend) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ChangePoseType(p, type, blend, ANIME_FLAGS_SET_POSE | wld::btl::disp::BTL_ANMFLG_FORCE_POSE_CHANGE |
                       ANIME_FLAG_BLEND, true);
    }
    as::Context::current()->done();
}

/** Sets which part of a unit moves when the unit speaks. */
static void SetTalkBodyId(s32 id, s32 parts) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_TalkBodyId = parts;
    }
    as::Context::current()->done();
}

/** Sets the animation a unit plays while it speaks. */
static void AnimeSetTalkPose(s32 id, const as::string& anime) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        strcpy(unit->m_TalkPoseName, anime.c_str());
        unit->m_TalkPose = unit->m_TalkPoseName;
    }
    as::Context::current()->done();
}

/** The animation a unit plays while it speaks, empty when there is no such unit. */
static void AnimeGetTalkPose(s32 id, as::string& anime) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        anime = unit->m_TalkPose;
    } else {
        anime = "";
    }
    as::Context::current()->done();
}

/** Sets the animation a unit plays after it has spoken. */
static void AnimeSetStayPose(s32 id, const as::string& anime) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        strcpy(unit->m_StayPoseName, anime.c_str());
        unit->m_StayPose = unit->m_StayPoseName;
    }
    as::Context::current()->done();
}

/** Lets the unit's condition choose the animation of its part again. */
static void AnimeChangePoseFromTable(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_AnimeFlags = (p->m_AnimeFlags & ~ANIME_FLAGS_TABLE_MASK) | wld::btl::disp::BTL_ANMFLG_CHANGE_TRG;
        p->m_MotionSpeed = 1.0f;
    }
    as::Context::current()->done();
}

/** Lets the unit's condition choose the animation of its part again, and starts it anew. */
static void AnimeChangePoseFromTableForce(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_AnimeFlags =
            (p->m_AnimeFlags & ~(ANIME_FLAGS_TABLE_MASK | wld::btl::disp::BTL_ANMFLG_FORCE_POSE_CHANGE)) |
            (wld::btl::disp::BTL_ANMFLG_CHANGE_TRG | wld::btl::disp::BTL_ANMFLG_FORCE_POSE_CHANGE);
        p->m_MotionSpeed = 1.0f;
    }
    as::Context::current()->done();
}

/** Lets the unit's condition choose the animation of its part again, blending into it over `blend`. */
static void AnimeChangePoseFromTableBlend(s32 id, s32 parts, f32 blend) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_AnimeFlags = (p->m_AnimeFlags & ~ANIME_FLAGS_TABLE_MASK) |
            (wld::btl::disp::BTL_ANMFLG_CHANGE_TRG | ANIME_FLAG_BLEND);
        p->m_PoseBlend = blend;
        p->m_MotionSpeed = 1.0f;
    }
    as::Context::current()->done();
}

/** Sets animation flags of a unit's part. */
static void AnimeFlagOn(s32 id, s32 parts, s32 flag) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_AnimeFlags |= flag;
    }
    as::Context::current()->done();
}

/** Clears animation flags of a unit's part. */
static void AnimeFlagOff(s32 id, s32 parts, s32 flag) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_AnimeFlags &= ~flag;
    }
    as::Context::current()->done();
}

/** Sets the speed of the animation of a unit's part. */
static void AnimeSetMotionSpeed(s32 id, s32 parts, f32 speed) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_MotionSpeed = speed;
    }
    as::Context::current()->done();
}

/** Sets the frame of the animation of a unit's part. */
static void AnimeSetMotionFrame(s32 id, s32 parts, f32 frame) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_MotionFrame = frame;
    }
    as::Context::current()->done();
}

// Copies a vector member of a part to three script references (zero without the part).
#define GET_PARTS_VEC3(member)                \
    UNITPARTS* p = GetParts(id, parts);       \
    f32 vx, vy, vz;                           \
    if (p != nullptr) {                       \
        vx = p->member.get_x();               \
        vy = p->member.get_y();               \
        vz = p->member.get_z();               \
    } else {                                  \
        vx = 0.0f;                            \
        vy = 0.0f;                            \
        vz = 0.0f;                            \
    }                                         \
    x = vx;                                   \
    y = vy;                                   \
    z = vz;                                   \
    as::Context::current()->done();

/** The position of a unit's part, or zero. */
static void GetPartsPosition(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    UNITPARTS* p = GetParts(id, parts);
    f32 pz = 0.0f;
    f32 py = 0.0f;
    f32 px = 0.0f;
    if (p != nullptr) {
        if (p->m_Attribute & PARTSATTR_Independence) {
            px = p->m_Position.get_x();
            py = p->m_Position.get_y();
            pz = p->m_Position.get_z();
        } else {
            BTLUNIT* unit = p->m_Unit;
            f32 ux = unit->m_Position.get_x();
            f32 uy = unit->m_Position.get_y();
            f32 uz = unit->m_Position.get_z();
            f32 ox = p->m_OffsetPos.get_x();
            f32 oy = p->m_OffsetPos.get_y();
            f32 oz = p->m_OffsetPos.get_z();
            px = ux + ox * unit->m_FaceDirection;
            py = uy + oy;
            pz = uz + oz;
        }
    }
    x = px;
    y = py;
    z = pz;
    as::Context::current()->done();
}

/**
 * Sets the position of a unit's part: its place on the stage for a part that moves by itself, otherwise its
 * place on the unit. A value of KEEP leaves that part as it is.
 */
static void SetPartsPosition(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        UNITPARTS* p = unit->getParts(parts);
        if (p != nullptr) {
            if (p->m_Attribute & PARTSATTR_Independence) {
                f32 px = p->m_Position.get_x();
                f32 py = p->m_Position.get_y();
                f32 pz = p->m_Position.get_z();
                if (static_cast<s32>(x) != KEEP) {
                    px = x;
                }
                if (static_cast<s32>(y) != KEEP) {
                    py = y;
                }
                if (static_cast<s32>(z) != KEEP) {
                    pz = z;
                }
                p->m_Position = math::Vec3(px, py, pz);
            } else {
                f32 ux = unit->m_Position.get_x();
                f32 uy = unit->m_Position.get_y();
                f32 uz = unit->m_Position.get_z();
                SetKeep(p->m_OffsetPos, x - ux, y - uy, z - uz);
            }
        }
    }
    as::Context::current()->done();
}

/**
 * Moves a unit's part: its place on the stage for a part that moves by itself, otherwise its place on the
 * unit.
 */
static void AddPartsPosition(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if ((p->m_Attribute & PARTSATTR_Independence) == 0) {
            math::Vec3& pos = p->m_OffsetPos;
            pos = math::Vec3(pos.get_x() + x, pos.get_y() + y, pos.get_z() + z);
        } else {
            math::Vec3& pos = p->m_Position;
            pos = math::Vec3(pos.get_x() + x, pos.get_y() + y, pos.get_z() + z);
        }
    }
    as::Context::current()->done();
}

/** The position a unit's part goes back to. */
static void GetPartsHomePosition(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    GET_PARTS_VEC3(m_HomePosition)
}

/** Sets the position a unit's part goes back to. */
static void SetPartsHomePosition(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_HomePosition = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

/** Moves the position a unit's part goes back to. */
static void AddPartsHomePosition(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        math::Vec3& pos = p->m_HomePosition;
        pos = math::Vec3(pos.get_x() + x, pos.get_y() + y, pos.get_z() + z);
    }
    as::Context::current()->done();
}

/** The base rotation of a unit's part. */
static void GetPartsBaseRotate(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    GET_PARTS_VEC3(m_BaseRotate)
}

/** Sets the base rotation of a unit's part. */
static void SetPartsBaseRotate(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_BaseRotate = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

/** The rotation of a unit's part. */
static void GetPartsRotate(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    GET_PARTS_VEC3(m_Rotate)
}

/** Sets the rotation of a unit's part. */
static void SetPartsRotate(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Rotate = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

/** The point a unit's part turns about, as an offset. */
static void GetPartsRotateOffset(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    GET_PARTS_VEC3(m_RotateOffset)
}

/** Sets the point a unit's part turns about, as an offset. A value of KEEP leaves that part as it is. */
static void SetPartsRotateOffset(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (x != KEEP_F) {
            p->m_RotateOffset.set_x(x);
        }
        if (y != KEEP_F) {
            p->m_RotateOffset.set_y(y);
        }
        if (z != KEEP_F) {
            p->m_RotateOffset.set_z(z);
        }
    }
    as::Context::current()->done();
}

/** Moves the point a unit's part turns about. */
static void AddPartsRotateOffset(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        math::Vec3& offset = p->m_RotateOffset;
        offset = math::Vec3(offset.get_x() + x, offset.get_y() + y, offset.get_z() + z);
    }
    as::Context::current()->done();
}

/** The base size of a unit's part. */
static void GetPartsBaseScale(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    GET_PARTS_VEC3(m_BaseScale)
}

/** Sets the base size of a unit's part. A value of KEEP leaves that part as it is. */
static void SetPartsBaseScale(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (x != KEEP_F) {
            p->m_BaseScale.set_x(x);
        }
        if (y != KEEP_F) {
            p->m_BaseScale.set_y(y);
        }
        if (z != KEEP_F) {
            p->m_BaseScale.set_z(z);
        }
    }
    as::Context::current()->done();
}

/** The size of a unit's part. */
static void GetPartsScale(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    GET_PARTS_VEC3(m_Scale)
}

/** Sets the size of a unit's part. A value of KEEP leaves that part as it is. */
static void SetPartsScale(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        f32 sx = p->m_Scale.get_x();
        f32 sy = p->m_Scale.get_y();
        f32 sz = p->m_Scale.get_z();
        if (static_cast<s32>(x) != KEEP) {
            sx = x;
        }
        if (static_cast<s32>(y) != KEEP) {
            sy = y;
        }
        if (static_cast<s32>(z) != KEEP) {
            sz = z;
        }
        if (sx != KEEP_F) {
            p->m_Scale.set_x(sx);
        }
        if (sy != KEEP_F) {
            p->m_Scale.set_y(sy);
        }
        if (sz != KEEP_F) {
            p->m_Scale.set_z(sz);
        }
    }
    as::Context::current()->done();
}

/** Adds to the size of a unit's part. A value of KEEP leaves that part as it is. */
static void AddPartsScale(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (x != KEEP_F) {
            p->m_Scale.set_x(p->m_Scale.get_x() + x);
        }
        if (y != KEEP_F) {
            p->m_Scale.set_y(p->m_Scale.get_y() + y);
        }
        if (z != KEEP_F) {
            p->m_Scale.set_z(p->m_Scale.get_z() + z);
        }
    }
    as::Context::current()->done();
}

/** Turns the paper of a unit's part further by `rot` degrees. */
static void PartsRotDir(s32 id, s32 parts, f32 rot) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr && p->m_Model.get() != nullptr) {
        p->m_RotDir = math::CorrectDeg(p->m_RotDir + rot);
    }
    as::Context::current()->done();
}

/** Sets how far the paper of a unit's part is turned, in degrees. */
static void SetPartsRotDir(s32 id, s32 parts, f32 rot) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr && p->m_Model.get() != nullptr) {
        p->m_RotDir = math::CorrectDeg(rot);
    }
    as::Context::current()->done();
}

/** How far the paper of a unit's part is turned, in degrees. */
static f32 GetPartsRotDir(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    f32 rot = 0.0f;
    if (p != nullptr && p->m_Model.get() != nullptr) {
        rot = p->m_RotDir;
    }
    as::Context::current()->done();
    return rot;
}

/** Turns the paper of a unit's part back to the front. */
static void ResetPartsRotDir(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr && p->m_Model.get() != nullptr) {
        p->m_RotDir = 0.0f;
    }
    as::Context::current()->done();
}

/** The place of a unit's part on the unit. */
static void GetPartsOffsetPos(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        f32 vx = p->m_OffsetPos.get_x();
        f32 vy = p->m_OffsetPos.get_y();
        f32 vz = p->m_OffsetPos.get_z();
        x = vx;
        y = vy;
        z = vz;
    }
    as::Context::current()->done();
}

/** Sets the place of a unit's part on the unit. A value of KEEP leaves that part as it is. */
static void SetPartsOffsetPos(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (x != KEEP_F) {
            p->m_OffsetPos.set_x(x);
        }
        if (y != KEEP_F) {
            p->m_OffsetPos.set_y(y);
        }
        if (z != KEEP_F) {
            p->m_OffsetPos.set_z(z);
        }
    }
    as::Context::current()->done();
}

/** Sets how far a unit's part is shown from its position. A value of KEEP leaves that part as it is. */
static void SetPartsDispOffset(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (x != KEEP_F) {
            p->m_DispOffset.set_x(x);
        }
        if (y != KEEP_F) {
            p->m_DispOffset.set_y(y);
        }
        if (z != KEEP_F) {
            p->m_DispOffset.set_z(z);
        }
    }
    as::Context::current()->done();
}

/** How far a unit's part is shown from its position. */
static void GetPartsDispOffset(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        f32 vx = p->m_DispOffset.get_x();
        f32 vy = p->m_DispOffset.get_y();
        f32 vz = p->m_DispOffset.get_z();
        x = vx;
        y = vy;
        z = vz;
    }
    as::Context::current()->done();
}

/** Adds to how far a unit's part is shown from its position. A value of KEEP leaves that part as it is. */
static void AddPartsDispOffset(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (x != KEEP_F) {
            p->m_DispOffset.set_x(p->m_DispOffset.get_x() + x);
        }
        if (y != KEEP_F) {
            p->m_DispOffset.set_y(p->m_DispOffset.get_y() + y);
        }
        if (z != KEEP_F) {
            p->m_DispOffset.set_z(p->m_DispOffset.get_z() + z);
        }
    }
    as::Context::current()->done();
}

/** Which way a unit's part looks: 1 or -1 along the stage. */
static f32 GetPartsFaceDirection(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    f32 dir = 0.0f;
    if (p != nullptr) {
        dir = p->m_FaceDirection;
    }
    as::Context::current()->done();
    return dir;
}

/** Sets which way a unit's part looks: 1 or -1 along the stage. */
static void ChangePartsFaceDirection(s32 id, s32 parts, f32 dir) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_FaceDirection = dir;
    }
    as::Context::current()->done();
}

/** Moves `val` forwards by `param`, in the direction a unit's part looks. */
static void PartsFaceDirectionAdd(s32 id, s32 parts, f32& val, f32 param) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        val += p->m_FaceDirection * param;
    }
    as::Context::current()->done();
}

/** Moves `val` backwards by `param`, against the direction a unit's part looks. */
static void PartsFaceDirectionSub(s32 id, s32 parts, f32& val, f32 param) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        val -= p->m_FaceDirection * param;
    }
    as::Context::current()->done();
}

/** Sets how solid a unit's part is, from 0 (not to be seen) to 255. */
static void SetAlpha(s32 id, s32 parts, s32 alpha) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Alpha = alpha;
    }
    as::Context::current()->done();
}

/** How solid a unit's part is, from 0 (not to be seen) to 255. */
static s32 GetAlpha(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    s32 alpha;
    if (p != nullptr) {
        alpha = p->m_Alpha;
    } else {
        alpha = 0xff;
    }
    as::Context::current()->done();
    return alpha;
}

/** Sets the colour of a unit's part. */
static void SetRGB(s32 id, s32 parts, s32 r, s32 g, s32 b) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Red = r;
        p->m_Green = g;
        p->m_Blue = b;
    }
    as::Context::current()->done();
}

/** The colour of a unit's part. */
static void GetRGB(s32 id, s32 parts, s32& r, s32& g, s32& b) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        r = p->m_Red;
        g = p->m_Green;
        b = p->m_Blue;
    }
    as::Context::current()->done();
}

/** Sets the size of the shadow of a unit's part. */
static void SetPartsShadowScale(s32 id, s32 parts, f32 scale) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_ShadowScale = scale;
    }
    as::Context::current()->done();
}

/** The size of the shadow of a unit's part. */
static f32 GetPartsShadowScale(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    f32 scale = 0.0f;
    if (p != nullptr) {
        scale = p->m_ShadowScale;
    }
    as::Context::current()->done();
    return scale;
}

/** Sets how far to the left and right of a unit's part Bobbery's bomb hits it. */
static void SetBarrelBombHitArea(s32 id, s32 parts, f32 left, f32 right) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_BarrelBombHitLeft = left;
        p->m_BarrelBombHitRight = right;
    }
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void SetPartsRunSound(s32 id, s32 parts, const as::string& se1, const as::string& se2, s32 fi, s32 i,
                             s32 i2) {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void SetPartsWalkSound(s32 id, s32 parts, const as::string& se1, const as::string& se2, s32 fi, s32 i,
                              s32 i2) {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void SetPartsDiveSound(s32 id, s32 parts, const as::string& se1, const as::string& se2, s32 fi, s32 i,
                              s32 i2) {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void SetPartsJumpSound(s32 id, s32 parts, const as::string& se1, const as::string& se2) {
    as::Context::current()->done();
}

/** Sets the jump sound of a unit's part. An empty name takes it away. */
static void SetPartsJumpSound(s32 id, s32 parts, const as::string& se) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        const char* name = se.c_str();
        if (name != nullptr && name[0] != '\0') {
            p->m_JumpSound = strcpy(p->m_JumpSoundName, name);
        } else {
            p->m_JumpSoundName[0] = '\0';
            p->m_JumpSound = nullptr;
        }
    }
    as::Context::current()->done();
}

/** Sets the landing sound of a unit's part. An empty name takes it away. */
static void SetPartsLandSound(s32 id, s32 parts, const as::string& se) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        const char* name = se.c_str();
        if (name != nullptr && name[0] != '\0') {
            p->m_LandSound = strcpy(p->m_LandSoundName, name);
        } else {
            p->m_LandSoundName[0] = '\0';
            p->m_LandSound = nullptr;
        }
    }
    as::Context::current()->done();
}

/** The landing sound of a unit's part. */
static as::string GetPartsLandSound(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    as::string se("");
    if (p != nullptr) {
        se = p->getLandSound();
    }
    as::Context::current()->done();
    return se;
}

/** Lets the animations of a unit's part play their sounds. */
static void EnableSoundSignal(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_SoundSignalDisabled = false;
    }
    as::Context::current()->done();
}

/** Keeps the animations of a unit's part from playing their sounds. */
static void DisableSoundSignal(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_SoundSignalDisabled = true;
    }
    as::Context::current()->done();
}

/** Sets how fast a unit's part moves along the ground. */
static void SetPartsMoveSpeed(s32 id, s32 parts, f32 speed) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_MoveSpeed = speed;
    }
    as::Context::current()->done();
}

/** Sets the upward speed of a unit's part. */
static void SetPartsJumpSpeed(s32 id, s32 parts, f32 speed) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_JumpSpeed = speed;
    }
    as::Context::current()->done();
}

/** Sets how fast a unit's part speeds up while falling. */
static void SetPartsFallAccel(s32 id, s32 parts, f32 acc) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_FallAccel = acc;
    }
    as::Context::current()->done();
}

/** Sets the time, the moving speed and the fall of the next jump of a unit's part. */
static void JumpPartsSetting(s32 id, s32 parts, f32 count, f32 speed, f32 fallacc) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_JumpFrame = count;
        p->m_MoveSpeed = speed;
        p->m_FallAccel = fallacc;
    }
    as::Context::current()->done();
}

/** The object a handle points at, or null once it is gone. */
// FAKE: wld::Handle::get() with the handle's serial number read before the slot's, as in
// src/script/chr_model.cpp.
template <class T>
static T* GetObject(const util::Handle<T>& handle) {
    if (handle.m_Index == util::HANDLE_INDEX_NONE) {
        return nullptr;
    }
    util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][handle.m_Index];
    if (slot.object == nullptr) {
        return nullptr;
    }
    u64 serial = handle.m_Serial;
    return slot.serial == serial ? static_cast<T*>(slot.object) : nullptr;
}

/** The frame of the animation on channel 0 of the part's model (0 without one). */
static inline f32 GetPartsAnimeFrame(UNITPARTS* p) {
    gfx::ModelAnim* anim = p->m_Model.get()->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        return anim->m_FrameCtrl->m_Frame;
    }
    return 0.0f;
}

/**
 * Applies step `step` of a bake fade to the part's model at the fade's `rate` (0 to 1).
 */
// Not static, like GetBlendMMRate: the game reads the step's fields inside the function and not before the call.
inline void ApplyBlendMMStep(UNITPARTS* p, const BlendMMStep& step, f32 rate) {
    p->setBakeFadeSrcTexture(step.material, step.src);
    p->setBakeFadeDstTexture(step.material, step.dst);
    p->setBakeFade(step.material, rate);
}

/** The rate of `step` at `frame`. */
inline f32 GetBlendMMRate(const BlendMMStep& step, f32 frame) {
    return IntplValue(0.0f, 1.0f, 0, static_cast<s32>(frame - step.start), static_cast<s32>(step.end - step.start),
                      false);
}

/**
 * The bake fade `id_name` of "wld::btl::data::s_blendMMData" on the part's model, step by step as its
 * animation plays (btl::mobj::BlendMM's for a part); the native waits until the last step is done. The work
 * variables: the step's state, the entry, the step, whether it waits for no animation, the frame and the
 * frames waited.
 */
static void BlendMM(s32 id, s32 parts, const as::string& id_name) {
    as::Context* context = as::Context::current();
    s32& state = context->m_NativeWork.refInt();
    void*& dataPtr = context->m_NativeWork2.refPointer();
    s32& index = context->m_NativeWorks[0].refInt();
    bool& noAnime = context->m_NativeWorks[1].refBool();
    f32& frame = context->m_NativeWorks[2].refFloat();
    f32& waited = context->m_NativeWorks[3].refFloat();

    BTLUNIT* unit = GetUnit(context, id);
    UNITPARTS* p = unit != nullptr ? unit->getParts(parts) : nullptr;
    as::Context* current = as::Context::current();
    if (p != nullptr) {
        if (current->isFirstCall()) {
            state = BLEND_MM_STATE_WAIT_ANIME;
            const char* name = id_name.c_str();
            // Finds the entry (the first one when none is called `id_name`).
            const BlendMMData* data = static_cast<const BlendMMData*>(
                g_BlendMMDataRes.getAs<wld::res::ResElf>()->getSymbol("wld::btl::data::s_blendMMData"));
            const BlendMMData* found = data;
            if (found->id != nullptr && std::strcmp(found->id, name) != 0) {
                const BlendMMData* it = found;
                while (it[1].id != nullptr) {
                    bool match = std::strcmp(it[1].id, name) == 0;
                    it++;
                    if (match) {
                        found = it;
                        break;
                    }
                }
            }
            dataPtr = const_cast<BlendMMData*>(found);
            index = 0;
            frame = 0.0f;
            noAnime = false;
            waited = 0.0f;
            // FAKE: the hint, a little stronger than the compiler's own estimate, keeps this done() apart
            // from the one at the end, as in btl::mobj's RunBlendMM.
            if (__builtin_expect_with_probability(found->count == 0, 1, 0.38)) {
                as::Context::current()->done();
                return;
            }
            if (found->steps[0].anime == nullptr) {
                noAnime = true;
            }
        }
        while (true) {
            const BlendMMData* data = static_cast<const BlendMMData*>(dataPtr);
            const BlendMMStep& step = data->steps[index];
            if (noAnime) {
                // No animation: the steps run on the native's own clock.
                f32 rate;
                switch (state) {
                case BLEND_MM_STATE_WAIT_ANIME:
                    if (step.start == 0.0f && step.end == 0.0f) {
                        rate = 1.0f;
                        goto apply;
                    }
                    state = BLEND_MM_STATE_FADE;
                    [[fallthrough]];
                case BLEND_MM_STATE_FADE:
                    if (frame >= step.start) {
                        rate = GetBlendMMRate(step, frame);
                    apply:
                        ApplyBlendMMStep(p, step, rate);
                    }
                    state = BLEND_MM_STATE_NEXT;
                    [[fallthrough]];
                case BLEND_MM_STATE_NEXT:
                    if (frame >= step.end) {
                        index++;
                        if (index >= data->count) {
                            as::Context::current()->done();
                            return;
                        }
                        state = BLEND_MM_STATE_WAIT_ANIME;
                        continue;
                    }
                    state = BLEND_MM_STATE_FADE;
                    break;
                }
                frame += pouch::g_PouchData->fieldTimeStep;
                goto wait;
            }
            if (state == BLEND_MM_STATE_WAIT_ANIME) {
                // Waits (ten frames at most) for the model to play the step's animation.
                Model* model = p->m_Model.get();
                const char* anime = model != nullptr ? model->m_ModelLoads.m_AnimeNames[0].c_str() : "";
                if (std::strcmp(anime, step.anime) != 0) {
                    waited += pouch::g_PouchData->fieldTimeStep;
                    if (waited > 10.0f) {
                        as::Context::current()->done();
                        return;
                    }
                    goto wait;
                }
                if (step.start != 0.0f || step.end != 0.0f) {
                    state = BLEND_MM_STATE_FADE;
                } else {
                    ApplyBlendMMStep(p, step, 1.0f);
                    as::Context::current()->done();
                    return;
                }
            } else if (state != BLEND_MM_STATE_FADE) {
                goto wait;
            }
            frame = GetPartsAnimeFrame(p);
            if (frame >= step.start) {
                ApplyBlendMMStep(p, step, GetBlendMMRate(step, frame));
            }
            if (!(frame >= step.end)) {
                goto wait;
            }
            index++;
            if (index >= data->count) {
                as::Context::current()->done();
                return;
            }
        }
    wait:
        as::Context::running()->wait();
        return;
    }
    current->done();
}

/** Waits until the model of a unit's part has loaded. */
static void WaitSetupReady(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr && !p->isSetupReady()) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/**
 * Makes the locator `locator` of the part's model what the model is drawn at (Model::m_Placement,
 * "Lct_Float" by default), if the skeleton has such a bone; waits for the model's setup.
 */
static void CreateFloatLocator(s32 id, s32 parts, const as::string& locator) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (!p->isSetupReady()) {
            as::Context::running()->wait();
            return;
        }
        if (p->m_Model.get()->m_ModelLoads.m_Model->getCurrentObj()->m_Locators->findBoneIndex(locator.c_str()) >= 0) {
            Model* m = p->m_Model.get();
            gfx::models::DefaultObj* obj = m->m_ModelLoads.m_Model->getCurrentObj();
            const char* name = locator.c_str();
            m->m_Placement = reinterpret_cast<ModelPlacement*>(obj->m_Locators->find(name));
        }
    }
    as::Context::current()->done();
}

/**
 * The locator `name` of the part's model, enabled, with m_IsShownByScale set to `on`; nothing when the
 * skeleton has no such bone.
 */
// FAKE: always_inline: the game inlines both calls of OffDecalShadow.
__attribute__((always_inline)) static inline void SetDecalLocator(UNITPARTS* p, const char* name, bool on) {
    Model* model = p->m_Model.get();
    if (model->m_ModelLoads.m_Model->getCurrentObj()->m_Locators->findBoneIndex(name) < 0) {
        return;
    }
    gfx::lct::Locator* locator = p->m_Model.get()->m_ModelLoads.m_Model->getCurrentObj()->m_Locators->find(name);
    if (!locator->m_IsEnabled) {
        locator->m_IsEnabled = true;
    }
    locator->m_IsShownByScale = on;
}

/**
 * Turns the decal shadow (the bones "Decal" and "Decal1") of the part's model off; waits for the model's
 * setup.
 */
static void OffDecalShadow(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (!p->isSetupReady()) {
            as::Context::running()->wait();
            return;
        }
        SetDecalLocator(p, "Decal", false);
        SetDecalLocator(p, "Decal1", false);
    }
    as::Context::current()->done();
}

/**
 * Turns the decal shadow of the part's model back on (only on the locators that have it off); waits for the
 * model's setup.
 */
static void OnDecalShadow(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (!p->isSetupReady()) {
            as::Context::running()->wait();
            return;
        }
        if (p->m_Model.get() != nullptr) {
            static const char* const NAMES[] = {"Decal", "Decal1"};
            for (const char* name : NAMES) {
                Model* model = p->m_Model.get();
                if (model->m_ModelLoads.m_Model->getCurrentObj()->m_Locators->findBoneIndex(name) < 0) {
                    continue;
                }
                gfx::lct::Locator* locator =
                    p->m_Model.get()->m_ModelLoads.m_Model->getCurrentObj()->m_Locators->find(name);
                if (!locator->m_IsShownByScale) {
                    if (!locator->m_IsEnabled) {
                        locator->m_IsEnabled = true;
                    }
                    locator->m_IsShownByScale = true;
                }
            }
        }
    }
    as::Context::current()->done();
}

/** Sets when a unit's part is drawn among the translucent things. Waits until its model has loaded. */
static void SetTranslucencyRenderOrder(s32 id, s32 parts, s32 order) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (!p->isSetupReady()) {
            as::Context::running()->wait();
            return;
        }
        if (Model* model = p->m_Model.get()) {
            if (wld::base::Model* base = GetObject(model->m_ModelLoads.m_Model)) {
                base->getObj()->m_TranslucencyRenderOrder = order;
            }
        }
    }
    as::Context::current()->done();
}

/** The component of type `T` of a model, or null. */
// FAKE: calls gfx::FindComponent through a template of this file, so that the test for a missing object stays
// and a missing model reaches the search.
template <class T>
static T* FindModelComponent(gfx::models::DefaultObj* model) {
    return gfx::FindComponent<T>(model);
}

/** Keeps a unit's part from being shown in reflections. Waits until its model has loaded. */
static void AfterReflectionDisableTexture(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (!p->isSetupReady()) {
            as::Context::running()->wait();
            return;
        }
        if (Model* model = p->m_Model.get()) {
            gfx::models::DefaultObj* obj = model->m_ModelLoads.m_Model->getCurrentObj();
            if (gfx::AfterReflectionComponent* reflection = FindModelComponent<gfx::AfterReflectionComponent>(obj)) {
                reflection->m_Setting->m_DisableTexture = true;
            }
        }
    }
    as::Context::current()->done();
}

/** Whether the model of a unit's part has loaded. */
static bool CheckSetupModel(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    bool ready;
    if (p != nullptr && p->m_Model.get() != nullptr) {
        ready = p->isSetupReady();
    } else {
        ready = false;
    }
    as::Context::current()->done();
    return ready;
}

/**
 * The part `parts` of the unit's fixed data `fix`: its entries are consecutive, and the part is known to be
 * among them.
 */
static inline const data::UNITPARTSFIXDATA* FindFixParts(const data::UNITPARTSFIXDATA* fix, s32 parts) {
    while (fix->m_Id != parts) {
        fix++;
    }
    return fix;
}

/** Gives a unit's part the defence values of the table `name`. */
static void ChangeDefence(s32 id, s32 parts, const as::string& name) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (const s32* defence = data::g_DefenceTable.Find(name.c_str())) {
            memcpy(p->m_Defence, defence, sizeof(p->m_Defence));
        }
    }
    as::Context::current()->done();
}

/** Gives a unit's part the defence values of the part data called `name`. */
static void ChangeDefenceFromPartsData(s32 id, s32 parts, const as::string& name) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (const data::UNITPARTSFIXDATA* fix = data::g_UnitPartsFixDataTable.Find(name.c_str())) {
            if (const s32* defence = data::g_DefenceTable.Find(fix->m_Defence)) {
                memcpy(p->m_Defence, defence, sizeof(p->m_Defence));
            }
        }
    }
    as::Context::current()->done();
}

/** Gives a unit's part the defence values of part `fixParts` of the part data called `name`. */
static void ChangeDefenceFromPartsData(s32 id, s32 parts, const as::string& name, s32 fixParts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (const data::UNITPARTSFIXDATA* fix = data::g_UnitPartsFixDataTable.Find(name.c_str())) {
            fix = FindFixParts(fix, fixParts);
            if (const s32* defence = data::g_DefenceTable.Find(fix->m_Defence)) {
                memcpy(p->m_Defence, defence, sizeof(p->m_Defence));
            }
        }
    }
    as::Context::current()->done();
}

/** Sets how a unit's part takes each kind of attack, from the table `name`. */
static void ChangeDefenceAttr(s32 id, s32 parts, const as::string& name) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        // Unlike ChangeDefence, the entry is taken to exist.
        const char* str = name.c_str();
        u32 hash = snd::fnd::CalcCrc32(str, 0);
        snd::fnd::StringFind<s32>& table = data::g_DefenceAttrTable;
        snd::fnd::StringFindSearchData<s32>* entry = *snd::fnd::StringFind<s32>::Search(table.m_Sorted, table.m_Count, hash, str, 0);
        s32* dst = p->m_DefenceAttr;
        const s32* attr = entry->m_Data;
        // Five element copies, the last element first.
        s32 a0 = attr[0], a1 = attr[1], a2 = attr[2], a3 = attr[3], a4 = attr[4];
        dst[4] = a4;
        dst[0] = a0;
        dst[1] = a1;
        dst[2] = a2;
        dst[3] = a3;
    }
    as::Context::current()->done();
}

/** Sets how a unit's part takes each kind of attack, from the part data called `name`. */
static void ChangeDefenceAttrFromPartsData(s32 id, s32 parts, const as::string& name) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (const data::UNITPARTSFIXDATA* fix = data::g_UnitPartsFixDataTable.Find(name.c_str())) {
            if (const s32* attr = data::g_DefenceAttrTable.Find(fix->m_DefenceAttr)) {
                memcpy(p->m_DefenceAttr, attr, sizeof(p->m_DefenceAttr));
            }
        }
    }
    as::Context::current()->done();
}

/** Sets how a unit's part takes each kind of attack, from part `fixParts` of the part data called `name`. */
static void ChangeDefenceAttrFromPartsData(s32 id, s32 parts, const as::string& name, s32 fixParts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (const data::UNITPARTSFIXDATA* fix = data::g_UnitPartsFixDataTable.Find(name.c_str())) {
            fix = FindFixParts(fix, fixParts);
            if (const s32* attr = data::g_DefenceAttrTable.Find(fix->m_DefenceAttr)) {
                memcpy(p->m_DefenceAttr, attr, sizeof(p->m_DefenceAttr));
            }
        }
    }
    as::Context::current()->done();
}

/** The part's work `no` as a script value of its type (0 for an unknown type). */
static as::Variable GetPartsWork(s32 id, s32 parts, s32 no) {
    UNITPARTS* p = GetParts(id, parts);
    as::Variable value;
    if (p != nullptr) {
        const UnitWork& work = p->m_PartsWork[no];
        switch (work.m_Type) {
        case UNITWORK_POINTER:
            value.setPointer(work.m_Value.pointer);
            break;
        case UNITWORK_STRING:
            value.setString(as::string(work.m_Value.str));
            break;
        case UNITWORK_FLOAT:
            value.setFloat(work.m_Value.f);
            break;
        case UNITWORK_INT:
            value.setInt(static_cast<s32>(work.m_Value.i));
            break;
        default:
            value.setInt(0);
            break;
        }
    }
    as::Context::current()->done();
    return value;
}

/**
 * The part's work `no` as a string: its pointer for a string, pointer or number work, else null (tested in
 * that order, as GetUnitWorkString does).
 */
static as::Variable GetPartsWorkString(s32 id, s32 parts, s32 no) {
    UNITPARTS* p = GetParts(id, parts);
    as::Variable value;
    if (p != nullptr) {
        UnitWork& work = p->m_PartsWork[no];
        const char* str;
        if (work.m_Type == UNITWORK_STRING) {
            str = work.m_Value.str;
        } else if (work.m_Type == UNITWORK_POINTER) {
            str = static_cast<const char*>(work.m_Value.pointer);
        } else if (work.m_Type == UNITWORK_INT) {
            str = reinterpret_cast<const char*>(work.m_Value.i);
        } else {
            str = nullptr;
        }
        value.setString(as::string(str));
    }
    as::Context::current()->done();
    return value;
}

/** One of the sounds that the scripts keep for a unit's part. */
static snd::VoiceHandle GetPartsWorkVoiceHandle(s32 id, s32 parts, s32 no) {
    UNITPARTS* p = GetParts(id, parts);
    snd::VoiceHandle handle;
    if (p != nullptr) {
        handle = p->m_PartsWorkVoiceHandle[no];
    }
    as::Context::current()->done();
    return handle;
}

/** Sets one of the sounds that the scripts keep for a unit's part. */
static void SetPartsWorkVoiceHandle(s32 id, s32 parts, s32 no, const snd::VoiceHandle& vh) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_PartsWorkVoiceHandle[no] = vh;
    }
    as::Context::current()->done();
}

/** Plays the animation `pose` of a unit's part on channel `ch`. */
static void AnimeChangePoseCh(s32 id, s32 parts, s32 ch, const as::string& pose) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->changePoseCh(ch, pose.c_str(), false);
    }
    as::Context::current()->done();
}

/**
 * Plays the animation `pose` on the part's model at once instead of asking for it through the anime flags, of
 * which it takes `clear` away. The part is drawn see-through while the unit is under STATUS_TRANS.
 */
static inline void ChangePoseDirect(BTLUNIT* unit, UNITPARTS* p, const as::string& pose, f32 blend, u32 clear) {
    std::strcpy(p->m_PoseName, pose.c_str());
    p->m_AnimeFlags &= ~clear;
    if (Model* model = p->m_Model.get()) {
        if (model->m_ModelLoads.m_Model.get() != nullptr) {
            model->changeAnime(pose.c_str(), 0, blend, true, false);
        }
    }
    p->m_DispMode = PARTS_DISP_MODE_NORMAL;
    s32 turn;
    s32 power;
    // FAKE: the call is made through a type that promises not to keep the two pointers; without the promise
    // the closing done() is not the last jump of the native.
    using NoEscapeGetStatus = void (BTLUNIT::*)(s32, __attribute__((noescape)) s32*, __attribute__((noescape)) s32*);
    (unit->*reinterpret_cast<NoEscapeGetStatus>(&BTLUNIT::getStatus))(STATUS_TRANS, &turn, &power);
    if (turn != 0) {
        p->m_DispMode = PARTS_DISP_MODE_TRANS;
    }
}

/** Changes the animation of a unit's part to `pose` at once. */
static void AnimeChangePoseDirect(s32 id, s32 parts, const as::string& pose) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (UNITPARTS* p = unit->getParts(parts)) {
            ChangePoseDirect(unit, p, pose, 0.0f,
                             wld::btl::disp::BTL_ANMFLG_BURNED | wld::btl::disp::BTL_ANMFLG_COMMAND);
        }
    }
    as::Context::current()->done();
}

/** Changes the animation of a unit's part to `pose` at once, blending into it over `blend`. */
static void AnimeChangePoseDirect(s32 id, s32 parts, const as::string& pose, f32 blend) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        if (UNITPARTS* p = unit->getParts(parts)) {
            ChangePoseDirect(unit, p, pose, blend, wld::btl::disp::BTL_ANMFLG_BURNED |
                             wld::btl::disp::BTL_ANMFLG_COMMAND | ANIME_FLAG_BLEND);
        }
    }
    as::Context::current()->done();
}

/** Ends the animation of a unit's part on channel `ch`. */
static void AnimeDeletePoseCh(s32 id, s32 parts, s32 ch) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->deletePoseCh(ch);
    }
    as::Context::current()->done();
}

/** The animation on channel 0 of the part's model, or null without a model or one. */
static gfx::ModelAnim* GetPartsAnime(Model* model) {
    wld::base::Model* base = GetObject(model->m_ModelLoads.m_Model);
    if (base == nullptr) {
        return nullptr;
    }
    return base->getObj()->m_AnimSet->m_Anims[0].get();
}

/**
 * Waits until the animation of the part's model has ended (always at least one frame, and while the model is
 * not ready for state changes).
 */
static void AnimeWaitPlayComplete(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (as::Context::current()->isFirstCall()) {
        as::g_Manager->getCurrentContext()->wait();
        return;
    }
    if (p != nullptr) {
        Model* model = p->m_Model.get();
        if (model == nullptr || !model->m_StateReady) {
            as::g_Manager->getCurrentContext()->wait();
            return;
        }
        gfx::ModelAnim* anim = GetPartsAnime(model);
        if (anim != nullptr && !anim->isEnd()) {
            as::g_Manager->getCurrentContext()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

/** Waits until the animation of the part's model has looped. */
static void AnimeWaitPlayLoopTiming(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (as::Context::running()->isFirstCall()) {
        as::Context::running()->wait();
        return;
    }
    if (p != nullptr) {
        Model* model = p->m_Model.get();
        if (model == nullptr || !model->m_StateReady) {
            as::Context::running()->wait();
            return;
        }
        gfx::ModelAnim* anim = GetPartsAnime(model);
        if (anim != nullptr && !anim->m_IsLooped) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

/** Changes the group of animations a unit's part uses. */
static void AnimeChangeGroup(s32 id, s32 parts, const as::string& group) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->changeGroup(group.c_str());
    }
    as::Context::current()->done();
}

/**
 * Sets the animation a unit plays while it speaks to the one its body has for the situation `type`
 * (POSETYPE_*).
 */
static void AnimeSetTalkPoseType(s32 id, s32 type) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_TalkPose = FindPoseEntry(unit->getBodyParts(), type);
    }
    as::Context::current()->done();
}

/**
 * Sets the animation a unit plays after it has spoken to the one its body has for the situation `type`
 * (POSETYPE_*).
 */
static void AnimeSetStayPoseType(s32 id, s32 type) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_StayPose = FindPoseEntry(unit->getBodyParts(), type);
    }
    as::Context::current()->done();
}

/** Whether the poses of types `type1` and `type2` of the part are different animations. */
static bool AnimeCmpPoseType(s32 id, s32 parts, s32 type1, s32 type2) {
    UNITPARTS* p = GetParts(id, parts);
    bool differ = false;
    if (p != nullptr) {
        const char* pose = FindPoseEntry(p, type1);
        differ = std::strcmp(pose, FindPoseUnchecked(p, type2)) != 0;
    }
    as::Context::current()->done();
    return differ;
}

/** Gives a unit's part the table `name` of animations for each situation. */
static void AnimeSetPoseTable(s32 id, s32 parts, const as::string& name) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_PoseTable = data::g_PoseTable.Find(name.c_str());
    }
    as::Context::current()->done();
}

/** Gives a unit's part the table of animations of the part data called `name`. */
static void AnimeSetPoseTableFromPartsData(s32 id, s32 parts, const as::string& name) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (const data::UNITPARTSFIXDATA* fix = data::g_UnitPartsFixDataTable.Find(name.c_str())) {
            if (const data::BATTLEPOSE* table = data::g_PoseTable.Find(fix->m_PoseTable)) {
                p->m_PoseTable = table;
            }
        }
    }
    as::Context::current()->done();
}

/** Gives a unit's part the table of animations of part `fixParts` of the part data called `name`. */
static void AnimeSetPoseTableFromPartsData(s32 id, s32 parts, const as::string& name, s32 fixParts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (const data::UNITPARTSFIXDATA* fix = data::g_UnitPartsFixDataTable.Find(name.c_str())) {
            fix = FindFixParts(fix, fixParts);
            if (const data::BATTLEPOSE* table = data::g_PoseTable.Find(fix->m_PoseTable)) {
                p->m_PoseTable = table;
            }
        }
    }
    as::Context::current()->done();
}

/** The animation that a unit's part has for the situation `type` (POSETYPE_*). */
static void AnimeGetNamePoseType(s32 id, s32 parts, s32 type, as::string& anime) {
    UNITPARTS* p = GetParts(id, parts);
    const char* name = "";
    if (p != nullptr) {
        name = FindPoseEntry(p, type);
    }
    anime = name;
    as::Context::current()->done();
}

/** The animation a unit's part is playing. */
static void AnimeGetNameCurrent(s32 id, s32 parts, as::string& anime) {
    UNITPARTS* p = GetParts(id, parts);
    const char* name = "";
    if (p != nullptr) {
        name = p->getAnimeName();
    }
    anime = name;
    as::Context::current()->done();
}

/** Whether the part's pose is `name`. */
static bool AnimeCmpNameCurrent(s32 id, s32 parts, as::string name) {
    UNITPARTS* p = GetParts(id, parts);
    bool same = false;
    if (p != nullptr) {
        same = std::strcmp(p->m_PoseName, name.c_str()) == 0;
    }
    as::Context::current()->done();
    return same;
}

/** The part is looked up, but this version does nothing with the table. */
static void SetPoseSoundTable(s32 id, s32 parts, const as::string& table) {
    GetParts(id, parts);
    as::Context::current()->done();
}

/** The frame that the animation of a unit's part is at. */
static s32 AnimeGetLocalFrame(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    s32 frame = 0;
    if (p != nullptr) {
        if (Model* model = GetObject(p->m_Model)) {
            gfx::ModelAnim* anim = model->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
            if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
                frame = anim->m_FrameCtrl->m_Frame;
            }
        }
    }
    as::Context::current()->done();
    return frame;
}

/**
 * Turns the charge glow (gfx::ChargeComponent) of the part's model on or off; its model's default shader
 * becomes the charge's (0x23) while it is on. Inline in the game: the bool is converted where it is
 * stored.
 */
static inline void SetChargeEnable(gfx::ChargeComponent* charge, bool enable) {
    charge->m_Enable = enable;
}

/** Turns the glow of a charged-up attack on a unit's part on or off. */
static void SetGfxCharge(s32 id, s32 parts, bool enable) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (Model* model = p->m_Model.get()) {
            if (gfx::models::DefaultObj* obj = model->m_ModelLoads.m_Model->getCurrentObj()) {
                gfx::ChargeComponent* charge = gfx::FindComponent<gfx::ChargeComponent>(obj);
                if (charge != nullptr && charge->m_Enable != enable) {
                    SetChargeEnable(charge, enable);
                    if (charge->m_Model != nullptr) {
                        charge->m_Model->m_DefaultShaderType =
                            enable ? gfx::MODEL_SHADER_CHARGE : gfx::MODEL_SHADER_BASE;
                    }
                }
            }
        }
    }
    as::Context::current()->done();
}

/** Turns the part by (x, y, z) degrees. */
static void AddPartsRotate(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        math::Vec3 rot = p->m_Rotate;
        rot.set_x(rot.get_x() + x);
        if (rot.get_x() > 360.0f) {
            rot.set_x(rot.get_x() - 360.0f);
        } else if (rot.get_x() < 0.0f) {
            rot.set_x(rot.get_x() + 360.0f);
        }
        rot.set_y(rot.get_y() + y);
        if (rot.get_y() > 360.0f) {
            rot.set_y(rot.get_y() - 360.0f);
        } else if (rot.get_y() < 0.0f) {
            rot.set_y(rot.get_y() + 360.0f);
        }
        rot.set_z(rot.get_z() + z);
        p->m_Rotate = rot;
        if (p->m_Rotate.get_z() > 360.0f) {
            p->m_Rotate.set_z(p->m_Rotate.get_z() - 360.0f);
        } else if (p->m_Rotate.get_z() < 0.0f) {
            p->m_Rotate.set_z(p->m_Rotate.get_z() + 360.0f);
        }
    }
    as::Context::current()->done();
}

/** Moves `val` forwards by `param`, in the direction a unit's part moves, or looks when it stands. */
static void PartsMoveDirectionAdd(s32 id, s32 parts, f32& val, f32 param) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (p->m_MoveDirection != 0) {
            param = p->m_MoveDirection * param;
        } else {
            param = p->m_FaceDirection * param;
        }
    }
    val += param;
    as::Context::current()->done();
}

/** Moves `val` backwards by `param`, against the direction a unit's part moves, or looks when it stands. */
static void PartsMoveDirectionSub(s32 id, s32 parts, f32& val, f32 param) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (p->m_MoveDirection != 0) {
            param = p->m_MoveDirection * param;
        } else {
            param = p->m_FaceDirection * param;
        }
    }
    val -= param;
    as::Context::current()->done();
}

/** Whether a unit's part has an animation for the situation `type` (POSETYPE_*). */
static bool CheckDefinePoseType(s32 id, s32 parts, s32 type) {
    UNITPARTS* p = GetParts(id, parts);
    bool defined = false;
    if (p != nullptr) {
        const data::BATTLEPOSE* entry = p->m_PoseTable;
        s32 fallback;
        if (type < POSETYPE_DMG_START) {
            fallback = STATUS_NORMAL;
        } else if (type <= POSETYPE_DMG_DEFAULT) {
            fallback = POSETYPE_DMG_DEFAULT;
        } else if (type <= POSETYPE_DEFAULT) {
            fallback = POSETYPE_DEFAULT;
        } else {
            entry = nullptr;
        }
        if (entry != nullptr) {
            for (;;) {
                if (entry->m_Type > POSETYPE_DEFAULT) {
                    break;
                }
                if (entry->m_Type == type) {
                    defined = true;
                    break;
                }
                if (entry->m_Type == fallback) {
                    break;
                }
                entry++;
            }
        }
    }
    as::Context::current()->done();
    return defined;
}

/** Sets the two colours of the trail that a unit's part leaves behind. */
static void SetPartsBlur(s32 id, s32 parts, s32 r0, s32 g0, s32 b0, s32 a0, s32 r1, s32 g1, s32 b1, s32 a1) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Disp.m_BlurColor[0][0] = r0;
        p->m_Disp.m_BlurColor[0][1] = g0;
        p->m_Disp.m_BlurColor[0][2] = b0;
        p->m_Disp.m_BlurColor[0][3] = a0;
        p->m_Disp.m_BlurColor[1][0] = r1;
        p->m_Disp.m_BlurColor[1][1] = g1;
        p->m_Disp.m_BlurColor[1][2] = b1;
        p->m_Disp.m_BlurColor[1][3] = a1;
    }
    as::Context::current()->done();
}

/** Takes the shadow of the part's model off for good (enableShadow does nothing after it). */
static void DisableShadow(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Model.get()->m_ShadowDisabled = true;
        p->m_Model.get()->disableShadow();
    }
    as::Context::current()->done();
}

/**
 * The locator called `name` on the current render object of the part's model, created if there is none yet;
 * null without a model, a render object or such a bone.
 */
static gfx::lct::Locator* FindPartsLocator(UNITPARTS* p, const char* name) {
    if (Model* model = p->m_Model.get()) {
        if (wld::base::Model* base = GetObject(model->m_ModelLoads.m_Model)) {
            if (gfx::models::DefaultObj* obj = base->getCurrentObj()) {
                return obj->m_Locators->find(name);
            }
        }
    }
    return nullptr;
}

/** Where the point `locator` of the model of a unit's part is on the stage. */
static void GetLocatorWorldPos(s32 id, s32 parts, const as::string& locator, f32& x, f32& y, f32& z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        math::Vec3 pos;
        if (gfx::lct::Locator* l = FindPartsLocator(p, locator.c_str())) {
            f32 scale = wld::btl::ui::g_DispScale;
            pos = math::Vec3(reinterpret_cast<const nn::util::Vector3f&>(l->m_WorldPos)) / scale;
        }
        x = pos.get_x();
        y = pos.get_y();
        z = pos.get_z();
    }
    as::Context::current()->done();
}

/** Sets the position of the point `locator` within the model of a unit's part. */
static void SetLocatorPos(s32 id, s32 parts, const as::string& locator, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (gfx::lct::Locator* l = FindPartsLocator(p, locator.c_str())) {
            l->m_IsEnabled = true;
            l->m_Translate->set(math::Vec3(x, y, z));
        }
    }
    as::Context::current()->done();
}

/** The position of the point `locator` within the model of a unit's part. */
static void GetLocatorPos(s32 id, s32 parts, const as::string& locator, f32& x, f32& y, f32& z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        math::Vec3 pos = p->getLocatorPos(locator.c_str());
        x = pos.get_x();
        y = pos.get_y();
        z = pos.get_z();
    }
    as::Context::current()->done();
}

/** Sets the size of the point `locator` of the model of a unit's part. */
static void SetLocatorScale(s32 id, s32 parts, const as::string& locator, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (gfx::lct::Locator* l = FindPartsLocator(p, locator.c_str())) {
            l->m_IsEnabled = true;
            l->m_Scale->set(math::Vec3(x, y, z));
        }
    }
    as::Context::current()->done();
}

/** The size of the point `locator` of the model of a unit's part. */
static void GetLocatorScale(s32 id, s32 parts, const as::string& locator, f32& x, f32& y, f32& z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        math::Vec3 scale = p->getLocatorScale(locator.c_str());
        x = scale.get_x();
        y = scale.get_y();
        z = scale.get_z();
    }
    as::Context::current()->done();
}

/** Sets the rotation of the point `locator` of the model of a unit's part. */
static void SetLocatorRotate(s32 id, s32 parts, const as::string& locator, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (gfx::lct::Locator* l = FindPartsLocator(p, locator.c_str())) {
            l->m_IsEnabled = true;
            l->m_Rotate->set(math::Vec3(x, y, z));
        }
    }
    as::Context::current()->done();
}

/** The rotation of the point `locator` of the model of a unit's part. */
static void GetLocatorRotate(s32 id, s32 parts, const as::string& locator, f32& x, f32& y, f32& z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        math::Vec3 rotate = p->getLocatorRotate(locator.c_str());
        x = rotate.get_x();
        y = rotate.get_y();
        z = rotate.get_z();
    }
    as::Context::current()->done();
}

/** Turns off the paper turning of a unit's part and sets its rotation to zero. */
static void SetPeraTypeNothing(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (Model* model = p->m_Model.get()) {
            model->m_Direction.setPeraType(wld::chr::PERA_TYPE_NOTHING);
            p->m_Model->m_Rot = math::Vec3(0.0f, 0.0f, 0.0f);
        }
    }
    as::Context::current()->done();
}

/** Makes the part follow the locator `locator` of part `targetParts` of unit `targetId`. */
static void SetFollow(s32 id, s32 parts, s32 targetId, s32 targetParts, const as::string& locator, bool keepRelative) {
    as::Context* context = as::Context::current();
    BTLUNIT* unit = GetUnit(context, id);
    UNITPARTS* p = unit != nullptr ? unit->getParts(parts) : nullptr;
    // FAKE: no code; both unit pointers are tested again. Known to be set, each test would be folded into a
    // flag.
    FAKE_VALUE(unit);
    BTLUNIT* targetUnit = GetUnit(context, targetId);
    UNITPARTS* target = targetUnit != nullptr ? targetUnit->getParts(targetParts) : nullptr;
    FAKE_VALUE(targetUnit);
    if (unit != nullptr && p != nullptr && targetUnit != nullptr && target != nullptr) {
        SetFollowTarget(p, target, locator.c_str(), keepRelative);
    }
    as::Context::current()->done();
}

/** Makes a unit's part stop following what it follows. */
static void ClearFollow(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ClearFollowTarget(p);
    }
    as::Context::current()->done();
}

/** Keeps picture filters from changing a unit's part. */
static void MaskFromGfxFilter(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (Model* model = GetObject(p->m_Model)) {
            model->m_ModelLoads.m_Model->getObj()->m_MaskFromGfxFilter = true;
        }
    }
    as::Context::current()->done();
}

/** The character object that shows a unit's part. */
static wld::chr::ChrHandle GetChrHandle(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    wld::chr::ChrHandle handle;
    if (p != nullptr) {
        if (Model* model = p->m_Model.get()) {
            handle.assign(model);
        }
    }
    as::Context::current()->done();
    return handle;
}

/**
 * Sets how solid a unit's part is, from 0 to 255, without its own far side showing through. 255 draws it
 * normally again.
 */
static void SetDepthWriteTranslucentOpacity(s32 id, s32 parts, s32 opacity) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (Model* model = GetObject(p->m_Model)) {
            model->m_ModelLoads.m_Model->getObj()->setDepthWriteTranslucentOpacity(opacity / 255.0f);
        }
    }
    as::Context::current()->done();
}

/** Lets picture filters change a unit's part again. */
static void UnmaskFromGfxFilter(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (Model* model = GetObject(p->m_Model)) {
            model->m_ModelLoads.m_Model->getObj()->m_MaskFromGfxFilter = false;
        }
    }
    as::Context::current()->done();
}

/**
 * Draws the part's model in badge colour `color` (chr::SetBadgeColor's for a part); waits for the model's
 * setup.
 */
static void SetBadgeColor(s32 id, s32 parts, s32 color) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (Model* model = p->m_Model.get()) {
            wld::chr::color::SetBadgeColor(wld::chr::ChrHandle(model), static_cast<wld::chr::color::Color>(color));
        }
    }
    as::Context::current()->done();
}

/** Turns the gold effect of the part's paper models on; waits for the model's setup. */
static void EnableGoldColor(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (Model* model = p->m_Model.get()) {
            wld::chr::pera_model::SetEffectEnable(&model->m_ModelLoads, gfx::models::PeraChara::EFFECT_TYPE_GOLD, true);
        }
    }
    as::Context::current()->done();
}

/** Turns the gold effect of the part's paper models off; waits for the model's setup. */
static void DisableGoldColor(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (Model* model = p->m_Model.get()) {
            wld::chr::pera_model::SetEffectEnable(&model->m_ModelLoads, gfx::models::PeraChara::EFFECT_TYPE_GOLD, false);
        }
    }
    as::Context::current()->done();
}

/**
 * How far to the left and right of a unit's part Bobbery's bomb hits it; 50 each when there is no such part.
 */
static void GetBarrelBombHitArea(s32 id, s32 parts, f32& left, f32& right) {
    UNITPARTS* p = GetParts(id, parts);
    left = 50.0f;
    right = 50.0f;
    if (p != nullptr) {
        left = p->m_BarrelBombHitLeft;
        right = p->m_BarrelBombHitRight;
    }
    as::Context::current()->done();
}

/** Fades the baked lighting of a material of a unit's part to its second picture, by `rate` from 0 to 1. */
static void SetBakeFade(s32 id, s32 parts, const as::string& name, f32 bake_fade) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        const char* material = name.c_str();
        if (Model* model = p->m_Model.get()) {
            if (gfx::models::DefaultObj* obj = model->m_ModelLoads.m_Model->getCurrentObj()) {
                obj->setBakeFade(material, bake_fade);
            }
        }
    }
    as::Context::current()->done();
}

/** Sets the first picture of the baked lighting of a material of a unit's part. */
static void SetBakeFadeSrcTextureForBattle(s32 id, s32 parts, const as::string& material, const as::string& texture) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        const char* m = material.c_str();
        const char* t = texture.c_str();
        if (Model* model = p->m_Model.get()) {
            model->setBakeFadeSrcTexture(m, t);
        }
    }
    as::Context::current()->done();
}

/** Sets the second picture of the baked lighting of a material of a unit's part. */
static void SetBakeFadeDstTextureForBattle(s32 id, s32 parts, const as::string& material, const as::string& texture) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        const char* m = material.c_str();
        const char* t = texture.c_str();
        if (Model* model = p->m_Model.get()) {
            model->setBakeFadeDstTexture(m, t);
        }
    }
    as::Context::current()->done();
}

/** Sets the detail picture of a material of a unit's part. */
static void SetDetailTextureForBattle(s32 id, s32 parts, const as::string& material, const as::string& texture) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        const char* m = material.c_str();
        const char* t = texture.c_str();
        if (Model* model = p->m_Model.get()) {
            model->setDetailTexture(m, t);
        }
    }
    as::Context::current()->done();
}

/** Plays the sound `name` from the part. */
static snd::VoiceHandle PlaySE(s32 id, s32 parts, const as::string& name) {
    UNITPARTS* p = GetParts(id, parts);
    snd::VoiceHandle handle;
    if (p != nullptr) {
        handle = p->playSe(name.c_str(), 0.0f, 1.0f, 0.0f);
    }
    as::Context::current()->done();
    return handle;
}

/** Fades out the sounds that the animations of a unit's part have started. */
static void StopSoundSignal(s32 id, s32 parts, f32 fade) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->stopSoundSignal(fade);
    }
    as::Context::current()->done();
}

/** Sets the text that is added to the sound names of a unit's part. */
static void SetSoundSignalAddName(s32 id, s32 parts, const as::string& name) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->setSoundSignalAddName(name.c_str());
    }
    as::Context::current()->done();
}

/** Takes away the text that is added to the sound names of a unit's part. */
static void ClearSoundSignalAddName(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->clearSoundSignalAddName();
    }
    as::Context::current()->done();
}

/**
 * The part jumps to (x, y, z) in `frame` frames (0: at its move speed) under its fall
 * acceleration, landing no lower than the target. The last argument is not read.
 */
static void JumpPartsPosition(s32 id, s32 parts, f32 x, f32 y, f32 z, f32 frame, s32) {
    UNITPARTS* p = GetParts(id, parts);
    as::Context* context = as::Context::current();
    if (p != nullptr) {
        if (context->isFirstCall()) {
            p->m_MoveMode = MOVEMODE_MOVE;
            if (frame != 0.0f) {
                p->m_JumpFrame = frame;
            }
            p->setMoveTargetPosition(x, y, z);
            math::Vec3 pos = p->m_Position;
            SetKeep(p->m_MovePosition, pos.get_x(), pos.get_y(), pos.get_z());
            f32 dx = x - pos.get_x();
            f32 dz = z - pos.get_z();
            p->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), x, z);
            f32 distance = std::sqrt(dx * dx + dz * dz);
            if (dx > 0.0f) {
                p->m_MoveDirection = 1;
            } else if (dx < 0.0f) {
                p->m_MoveDirection = -1;
            }
            f32 count = p->m_JumpFrame;
            f32 speed;
            f32 moved;
            if (!count) {
                speed = p->m_MoveSpeed;
                count = static_cast<f32>(static_cast<s32>(distance / speed));
                p->m_JumpFrame = count;
                moved = speed * count;
            } else {
                speed = distance / count;
                moved = count * speed;
                p->m_MoveSpeed = speed;
            }
            p->m_MoveDistance = distance - moved;
            if (count) {
                p->m_JumpSpeed = (y - pos.get_y()) / count + count * p->m_FallAccel * 0.5f;
                p->m_MoveSpeed = speed + (distance - moved) / count;
            } else {
                as::Context::current()->done();
                return;
            }
        }
        f32 step = pouch::g_PouchData->fieldTimeStep;
        while (step > 0.0f) {
            f32 t = std::fmin(step, 1.0f);
            f32 rise = p->m_JumpSpeed * t;
            f32 py = p->m_MovePosition.get_y() + rise;
            p->m_JumpSpeed -= t * p->m_FallAccel;
            p->m_MovePosition.set_y(py);
            if (p->m_JumpSpeed < 0.0f && py < p->m_MoveTargetPosition.get_y()) {
                p->m_MovePosition.set_y(p->m_MoveTargetPosition.get_y());
            }
            wld::btl::MovePos(t * p->m_MoveSpeed, p->m_MoveAngle, p->m_MovePosition);
            p->m_Position = p->m_MovePosition;
            p->m_JumpFrame -= t;
            if (p->m_JumpFrame <= 0.0f) {
                break;
            }
            step -= t;
        }
        if (p->m_JumpFrame <= 0.0f) {
            p->m_Position = p->m_MoveTargetPosition;
            as::Context::current()->end(as::NATIVE_SUSPEND);
            return;
        }
        as::Context::current()->wait();
    } else {
        context->done();
    }
}

/**
 * The part's jump goes on from where it is until it lands: on the audience's area beyond the stage's depth,
 * else on the floor.
 */
static void JumpPartsContinue(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    as::Context* context = as::Context::current();
    if (p == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        p->m_MoveMode = MOVEMODE_MOVE;
        SetKeep(p->m_MovePosition, p->m_Position.get_x(), p->m_Position.get_y(), p->m_Position.get_z());
    }
    // FAKE: the move's start, current and target positions read as an array, so that the loop works out the
    // address of the current one on its own.
    math::Vec3* moves = &p->m_MoveStartPosition;
    f32 step = pouch::g_PouchData->fieldTimeStep;
    while (step > 0.0f) {
        f32 t = std::fmin(step, 1.0f);
        f32 speedY = p->m_JumpSpeed;
        p->m_JumpSpeed = speedY - t * p->m_FallAccel;
        // The rise is not scaled by the frame's time.
        moves[1].set_y(moves[1].get_y() + speedY);
        wld::btl::MovePos(t * p->m_MoveSpeed, p->m_MoveAngle, p->m_MovePosition);
        step -= t;
        p->m_Position = p->m_MovePosition;
    }
    StageData* stage = g_BattleWork->m_StageData;
    f32 floor = stage->m_Depth >= p->m_MovePosition.get_z() ? 0.0f : stage->m_AudienceAreaHeight;
    if (p->m_MovePosition.get_y() < floor) {
        p->m_MovePosition.set_y(floor);
        p->m_Position = math::Vec3(p->m_MovePosition.get_x(), p->m_MovePosition.get_y(), p->m_MovePosition.get_z());
        as::Context::current()->end(as::NATIVE_SUSPEND);
    } else {
        as::Context::current()->wait();
    }
}

/**
 * The part falls to (x, y, z) in `frame` frames (0: at its move speed), the fall acceleration worked out to
 * land there.
 */
static void FallPartsPosition(s32 id, s32 parts, f32 x, f32 y, f32 z, f32 frame) {
    UNITPARTS* p = GetParts(id, parts);
    as::Context* context = as::Context::current();
    if (p == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        p->m_JumpFrame = frame;
        p->m_MoveMode = MOVEMODE_MOVE;
        math::Vec3 pos = p->m_Position;
        SetKeep(p->m_MovePosition, pos.get_x(), pos.get_y(), pos.get_z());
        p->setMoveTargetPosition(x, y, z);
        f32 dx = x - pos.get_x();
        f32 dz = z - pos.get_z();
        p->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), x, z);
        f32 distance = std::sqrt(dx * dx + dz * dz);
        p->m_MoveDistance = distance;
        if (dx > 0.0f) {
            p->m_MoveDirection = 1;
        } else if (dx < 0.0f) {
            p->m_MoveDirection = -1;
        }
        f32 dy = y - pos.get_y();
        f32 frame = p->m_JumpFrame;
        if (frame != 0.0f) {
            p->m_MoveSpeed = distance / frame;
        } else {
            if (p->m_MoveSpeed == 0.0f) {
                p->m_MoveSpeed = 1.0f;
            }
            s32 frames = static_cast<s32>(distance / p->m_MoveSpeed);
            frame = frames != 0 ? static_cast<f32>(frames) : 1.0f;
            p->m_JumpFrame = frame;
        }
        p->m_JumpSpeed = 0.0f;
        p->m_FallAccel = (dy / frame) / (frame * -0.5f);
    }
    f32 step = pouch::g_PouchData->fieldTimeStep;
    while (step > 0.0f) {
        f32 t = std::fmin(step, 1.0f);
        f32 speed = p->m_JumpSpeed;
        p->m_JumpSpeed = speed - t * p->m_FallAccel;
        p->m_MovePosition.set_y(p->m_MovePosition.get_y() + speed);
        wld::btl::MovePos(t * p->m_MoveSpeed, p->m_MoveAngle, p->m_MovePosition);
        p->m_Position = p->m_MovePosition;
        p->m_JumpFrame -= t;
        if (p->m_JumpFrame <= 0.0f) {
            break;
        }
        step -= t;
    }
    if (p->m_JumpFrame <= 0.0f) {
        p->m_Position = p->m_MoveTargetPosition;
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    as::Context::current()->wait();
}

/**
 * The part moves on the XZ plane toward (x, y, z) in `frame` frames (0: at its move speed); its height is
 * not moved until it arrives. The last two arguments are not read.
 */
static void MovePartsPosition(s32 id, s32 parts, f32 x, f32 y, f32 z, f32 frame, s32, s32) {
    UNITPARTS* p = GetParts(id, parts);
    as::Context* context = as::Context::current();
    if (p == nullptr) {
        context->done();
        return;
    }
    if (context->isFirstCall()) {
        p->m_JumpFrame = frame;
        p->m_MoveMode = MOVEMODE_MOVE;
        math::Vec3 pos = p->m_Position;
        SetKeep(p->m_MovePosition, pos.get_x(), pos.get_y(), pos.get_z());
        p->setMoveTargetPosition(x, y, z);
        f32 dx = x - pos.get_x();
        f32 dz = z - pos.get_z();
        p->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), x, z);
        f32 distance = std::sqrt(dx * dx + dz * dz);
        p->m_MoveDistance = distance;
        if (dx > 0.0f) {
            p->m_MoveDirection = 1;
        } else if (dx < 0.0f) {
            p->m_MoveDirection = -1;
        }
        if (p->m_JumpFrame != 0.0f) {
            p->m_MoveSpeed = distance / p->m_JumpFrame;
        } else {
            f32 speed = p->m_MoveSpeed;
            s32 frames = static_cast<s32>(distance / speed);
            f32 count = frames != 0 ? static_cast<f32>(frames) : 1.0f;
            p->m_JumpFrame = count;
            p->m_MoveSpeed = speed + (distance - speed * count) / count;
        }
    }
    f32 step = pouch::g_PouchData->fieldTimeStep;
    if (step > 0.0f) {
        do {
            f32 t = std::fmin(step, 1.0f);
            // The step is the whole move speed, whatever the frame's time.
            wld::btl::MovePos(p->m_MoveSpeed, p->m_MoveAngle, p->m_MovePosition);
            p->m_Position = p->m_MovePosition;
            p->m_JumpFrame -= t;
            if (p->m_JumpFrame <= 0.0f) {
                break;
            }
            step -= t;
        } while (step > 0.0f);
    }
    if (p->m_JumpFrame <= 0.0f) {
        p->m_Position = p->m_MoveTargetPosition;
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    as::Context::current()->wait();
}

// DivePartsPosition's `type` from this value on also stops the move on the ground.
static const s32 DIVE_PARTS_TYPE_GROUND_STOP = 100;
/**
 * The phase of the dive's arc (degrees, 0 to 180) for `rest` units still to go; a zero distance counts as 1.
 */
static inline f32 DivePhase(UNITPARTS* p, f32 rest) {
    if (p->m_MoveDistance == 0.0f) {
        p->m_MoveDistance = 1.0f;
    }
    return (1.0f - rest / p->m_MoveDistance) * 180.0f;
}

/**
 * The part moves to (ex, ey, ez) in `count` frames (or at the move speed) by the interpolation `type`
 * (modulo 100), with an arc of height `mode` up (linetype 0) or across the line of the move (other
 * linetypes), as btl::unit::DivePosition does for a unit. The ground stops it unless the end is below it.
 * `se_mode` is not read.
 */
static void DivePartsPosition(s32 id, s32 parts, f32 ex, f32 ey, f32 ez, f32 count, s32 mode, s32 type,
                              s32 linetype, s32 se_mode) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        s32 intpl = type >= DIVE_PARTS_TYPE_GROUND_STOP ? type - DIVE_PARTS_TYPE_GROUND_STOP : type;
        if (as::Context::running()->isFirstCall()) {
            p->m_JumpFrame = count;
            p->m_MoveMode = MOVEMODE_MOVE;
            math::Vec3 pos = p->m_Position;
            SetKeep(p->m_MoveStartPosition, pos.get_x(), pos.get_y(), pos.get_z());
            SetKeep(p->m_MovePosition, pos.get_x(), pos.get_y(), pos.get_z());
            p->setMoveTargetPosition(ex, ey, ez);
            f32 dx = pos.get_x() - ex;
            f32 dy = pos.get_y() - ey;
            f32 dz = pos.get_z() - ez;
            f32 distance = std::sqrt(dx * dx + dy * dy + dz * dz);
            p->m_MoveDistance = distance;
            f32 frame = p->m_JumpFrame;
            if (frame == 0.0f) {
                frame = static_cast<s32>(distance / p->m_MoveSpeed);
                p->m_JumpFrame = frame;
            } else {
                p->m_MoveSpeed = distance / frame;
            }
            if (frame == 0.0f) {
                as::Context::current()->done();
                return;
            }
            p->m_MoveElapsed = 0.0f;
            p->m_MoveAngle = 0.0f;
            s32 direction = 0;
            if (ex - pos.get_x() > 0.0f) {
                direction = 1;
            } else if (ex - pos.get_x() < 0.0f) {
                direction = -1;
            }
            if (direction != 0) {
                p->m_MoveDirection = direction;
            }
        }
        const math::Vec3& start = p->m_MoveStartPosition;
        p->m_MovePosition.set_x(IntplSub(intpl, start.get_x(), p->m_MoveTargetPosition.get_x(),
                                         static_cast<s32>(p->m_MoveElapsed), static_cast<s32>(p->m_JumpFrame)));
        p->m_MovePosition.set_y(IntplSub(intpl, start.get_y(), p->m_MoveTargetPosition.get_y(),
                                         static_cast<s32>(p->m_MoveElapsed), static_cast<s32>(p->m_JumpFrame)));
        p->m_MovePosition.set_z(IntplSub(intpl, start.get_z(), p->m_MoveTargetPosition.get_z(),
                                         static_cast<s32>(p->m_MoveElapsed), static_cast<s32>(p->m_JumpFrame)));
        math::Vec3 cur = p->m_MovePosition;
        if (type >= DIVE_PARTS_TYPE_GROUND_STOP) {
            f32 ground = GetFloorHeightAt(cur);
            if (cur.get_y() < ground) {
                p->m_MoveElapsed = p->m_JumpFrame;
                p->setMoveTargetPosition(cur.get_x(), ground, cur.get_z());
            }
        }
        p->m_MoveElapsed += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(p->m_MoveElapsed) > static_cast<s32>(p->m_JumpFrame)) {
            p->m_Position = p->m_MoveTargetPosition;
            as::Context::current()->done();
            return;
        }
        const math::Vec3& end = p->m_MoveTargetPosition;
        // The arc: its height is the sine of how far along the move is (0 to 180 degrees).
        // FAKE: the barrier keeps the read of the target below the test above, and the assume keeps it one
        // read of the whole vector.
        FAKE_BARRIER();
        math::Vec3 target = end;
        FAKE_KEEP_VECTOR(target._v);
        f32 rx = target.get_x() - cur.get_x();
        f32 ry = target.get_y() - cur.get_y();
        f32 rz = target.get_z() - cur.get_z();
        f32 rest = std::sqrt(rz * rz + (rx * rx + ry * ry));

        // FAKE: the height is kept as the two terms of its sum, in another order in each arm.
        f32 x, y1, y0, z;
        if (linetype != 0) {
            math::Vec3 line = end - start;
            bool front;
            if (line.get_x() > 0.0f) {
                front = true;
            } else if (line.get_x() < 0.0f) {
                front = false;
            } else {
                front = !(end.get_y() - start.get_y() < 0.0f);
            }
            if (rest == 0.0f) {
                rest = 1.0f;
            }
            f32 wave = math::SinDeg(DivePhase(p, rest));
            f32 ay = std::fabs(line.get_y()) < 0.0001 ? 0.0001f : line.get_y();
            f32 ax = std::fabs(line.get_x()) < 0.0001 ? 0.0001f : line.get_x();
            f32 angle = wld::Atan2(ax, ay) * 360.0f / 6.2831855f;
            if (!front) {
                angle += 180.0f;
            }
            f32 offsetX = 0.0f;
            f32 offsetY = 0.0f;
            if (mode != 0) {
                f32 cos = math::CosDeg(angle + 180.0f);
                f32 sin = math::SinDeg(angle);
                f32 waveX = wave * cos;
                f32 waveY = wave * sin;
                offsetY = waveY * static_cast<f32>(mode);
                offsetX = waveX * static_cast<f32>(mode);
            }
            float32x4_t pos = p->m_MovePosition._v;
            x = pos[0] + offsetX;
            y0 = pos[1];
            z = pos[2];
            y1 = offsetY;
        } else {
            if (rest == 0.0f) {
                rest = 1.0f;
            }
            f32 wave = math::SinDeg(DivePhase(p, rest));
            if (mode == 0) {
                wave = 0.0f;
            }
            f32 offsetY = mode < 0 ? static_cast<f32>(-mode) * -wave : wave;
            y0 = mode >= 1 ? offsetY * static_cast<f32>(mode) : offsetY;
            float32x4_t pos = p->m_MovePosition._v;
            x = pos[0];
            y1 = pos[1];
            z = pos[2];
        }
        p->m_Position = math::Vec3(x, y0 + y1, z);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("btl::unit");
static as::RegisterGlobalFunction s_BlendMM("btl::unit", asFUNCTION(BlendMM), "void BlendMM(as_s32 id, as_s32 parts, const string& id_name)");
static as::RegisterGlobalFunction s_WaitSetupReady("btl::unit", asFUNCTION(WaitSetupReady), "void WaitSetupReady(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_CreateFloatLocator("btl::unit", asFUNCTION(CreateFloatLocator), "void CreateFloatLocator(as_s32 id, as_s32 parts, const string& name)");
static as::RegisterGlobalFunction s_OffDecalShadow("btl::unit", asFUNCTION(OffDecalShadow), "void OffDecalShadow(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_OnDecalShadow("btl::unit", asFUNCTION(OnDecalShadow), "void OnDecalShadow(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_SetTranslucencyRenderOrder("btl::unit", asFUNCTION(SetTranslucencyRenderOrder), "void SetTranslucencyRenderOrder(as_s32 id, as_s32 parts, as_s32 pri)");
static as::RegisterGlobalFunction s_AfterReflectionDisableTexture("btl::unit", asFUNCTION(AfterReflectionDisableTexture), "void AfterReflectionDisableTexture(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_CheckSetupModel("btl::unit", asFUNCTION(CheckSetupModel), "bool CheckSetupModel(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_CheckPartsAttribute("btl::unit", asFUNCTION(CheckPartsAttribute), "bool CheckPartsAttribute(as_s32 id, as_s32 parts, as_s32 attr)");
static as::RegisterGlobalFunction s_OnPartsAttribute("btl::unit", asFUNCTION(OnPartsAttribute), "void OnPartsAttribute(as_s32 id, as_s32 parts, as_s32 attr)");
static as::RegisterGlobalFunction s_OffPartsAttribute("btl::unit", asFUNCTION(OffPartsAttribute), "void OffPartsAttribute(as_s32 id, as_s32 parts, as_s32 attr)");
static as::RegisterGlobalFunction s_CheckPartsCounterAttribute("btl::unit", asFUNCTION(CheckPartsCounterAttribute), "bool CheckPartsCounterAttribute(as_s32 id, as_s32 parts, as_s32 attr)");
static as::RegisterGlobalFunction s_OnPartsCounterAttribute("btl::unit", asFUNCTION(OnPartsCounterAttribute), "void OnPartsCounterAttribute(as_s32 id, as_s32 parts, as_s32 attr)");
static as::RegisterGlobalFunction s_OffPartsCounterAttribute("btl::unit", asFUNCTION(OffPartsCounterAttribute), "void OffPartsCounterAttribute(as_s32 id, as_s32 parts, as_s32 attr)");
static as::RegisterGlobalFunction s_ChangeDefence("btl::unit", asFUNCTIONPR(ChangeDefence, (s32, s32, s32, s32, s32, s32, s32), void), "void ChangeDefence(as_s32 id, as_s32 parts, as_s32 normal, as_s32 fire, as_s32 ice, as_s32 exp, as_s32 thunder)");
static as::RegisterGlobalFunction s_ChangeDefence2("btl::unit", asFUNCTIONPR(ChangeDefence, (s32, s32, const as::string&), void), "void ChangeDefence(as_s32 id, as_s32 parts, const string& defence)");
static as::RegisterGlobalFunction s_AddDefenceNormal("btl::unit", asFUNCTION(AddDefenceNormal), "void AddDefenceNormal(as_s32 id, as_s32 parts, as_s32 point)");
static as::RegisterGlobalFunction s_AddDefenceFire("btl::unit", asFUNCTION(AddDefenceFire), "void AddDefenceFire(as_s32 id, as_s32 parts, as_s32 point)");
static as::RegisterGlobalFunction s_AddDefenceIce("btl::unit", asFUNCTION(AddDefenceIce), "void AddDefenceIce(as_s32 id, as_s32 parts, as_s32 point)");
static as::RegisterGlobalFunction s_AddDefenceExp("btl::unit", asFUNCTION(AddDefenceExp), "void AddDefenceExp(as_s32 id, as_s32 parts, as_s32 point)");
static as::RegisterGlobalFunction s_AddDefenceThunder("btl::unit", asFUNCTION(AddDefenceThunder), "void AddDefenceThunder(as_s32 id, as_s32 parts, as_s32 point)");
static as::RegisterGlobalFunction s_ChangeDefenceFromPartsData("btl::unit", asFUNCTIONPR(ChangeDefenceFromPartsData, (s32, s32, const as::string&), void), "void ChangeDefenceFromPartsData(as_s32 id, as_s32 parts, const string& name)");
static as::RegisterGlobalFunction s_ChangeDefenceFromPartsData2("btl::unit", asFUNCTIONPR(ChangeDefenceFromPartsData, (s32, s32, const as::string&, s32), void), "void ChangeDefenceFromPartsData(as_s32 id, as_s32 parts, const string& name, as_s32 no)");
static as::RegisterGlobalFunction s_GetDefenceNormal("btl::unit", asFUNCTION(GetDefenceNormal), "as_s32 GetDefenceNormal(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_GetDefenceFire("btl::unit", asFUNCTION(GetDefenceFire), "as_s32 GetDefenceFire(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_GetDefenceIce("btl::unit", asFUNCTION(GetDefenceIce), "as_s32 GetDefenceIce(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_GetDefenceExp("btl::unit", asFUNCTION(GetDefenceExp), "as_s32 GetDefenceExp(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_GetDefenceThunder("btl::unit", asFUNCTION(GetDefenceThunder), "as_s32 GetDefenceThunder(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_ChangeDefenceAttr("btl::unit", asFUNCTIONPR(ChangeDefenceAttr, (s32, s32, const as::string&), void), "void ChangeDefenceAttr(as_s32 id, as_s32 parts, const string& attr)");
static as::RegisterGlobalFunction s_ChangeDefenceAttr2("btl::unit", asFUNCTIONPR(ChangeDefenceAttr, (s32, s32, s32, s32, s32, s32, s32), void), "void ChangeDefenceAttr(as_s32 id, as_s32 parts, as_s32 normal, as_s32 fire, as_s32 ice, as_s32 exp, as_s32 thunder)");
static as::RegisterGlobalFunction s_ChangeDefenceAttrNormal("btl::unit", asFUNCTION(ChangeDefenceAttrNormal), "void ChangeDefenceAttrNormal(as_s32 id, as_s32 parts, as_s32 normal)");
static as::RegisterGlobalFunction s_ChangeDefenceAttrFire("btl::unit", asFUNCTION(ChangeDefenceAttrFire), "void ChangeDefenceAttrFire(as_s32 id, as_s32 parts, as_s32 fire)");
static as::RegisterGlobalFunction s_ChangeDefenceAttrIce("btl::unit", asFUNCTION(ChangeDefenceAttrIce), "void ChangeDefenceAttrIce(as_s32 id, as_s32 parts, as_s32 ice)");
static as::RegisterGlobalFunction s_ChangeDefenceAttrExp("btl::unit", asFUNCTION(ChangeDefenceAttrExp), "void ChangeDefenceAttrExp(as_s32 id, as_s32 parts, as_s32 exp)");
static as::RegisterGlobalFunction s_ChangeDefenceAttrThunder("btl::unit", asFUNCTION(ChangeDefenceAttrThunder), "void ChangeDefenceAttrThunder(as_s32 id, as_s32 parts, as_s32 thunder)");
static as::RegisterGlobalFunction s_ChangeDefenceAttrFromPartsData("btl::unit", asFUNCTIONPR(ChangeDefenceAttrFromPartsData, (s32, s32, const as::string&), void), "void ChangeDefenceAttrFromPartsData(as_s32 id, as_s32 parts, const string& name)");
static as::RegisterGlobalFunction s_ChangeDefenceAttrFromPartsData2("btl::unit", asFUNCTIONPR(ChangeDefenceAttrFromPartsData, (s32, s32, const as::string&, s32), void), "void ChangeDefenceAttrFromPartsData(as_s32 id, as_s32 parts, const string& name, as_s32 no)");
static as::RegisterGlobalFunction s_CheckDefenceAttrNormal("btl::unit", asFUNCTION(CheckDefenceAttrNormal), "bool CheckDefenceAttrNormal(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_GetPartsWidth("btl::unit", asFUNCTION(GetPartsWidth), "as_f32 GetPartsWidth(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_GetPartsWork("btl::unit", asFUNCTION(GetPartsWork), "as::Variable GetPartsWork(as_s32 id, as_s32 parts, as_s32 no)");
static as::RegisterGlobalFunction s_SetPartsWork("btl::unit", asFUNCTION(SetPartsWork), "void SetPartsWork(as_s32 id, as_s32 parts, as_s32 no, as_s32 val)");
static as::RegisterGlobalFunction s_AddPartsWork("btl::unit", asFUNCTION(AddPartsWork), "void AddPartsWork(as_s32 id, as_s32 parts, as_s32 no, as_s32 val)");
static as::RegisterGlobalFunction s_GetPartsWorkFloat("btl::unit", asFUNCTION(GetPartsWorkFloat), "as_f32 GetPartsWorkFloat(as_s32 id, as_s32 parts, as_s32 no)");
static as::RegisterGlobalFunction s_SetPartsWorkFloat("btl::unit", asFUNCTION(SetPartsWorkFloat), "void SetPartsWorkFloat(as_s32 id, as_s32 parts, as_s32 no, as_f32 val)");
static as::RegisterGlobalFunction s_AddPartsWorkFloat("btl::unit", asFUNCTION(AddPartsWorkFloat), "void AddPartsWorkFloat(as_s32 id, as_s32 parts, as_s32 no, as_f32 val)");
static as::RegisterGlobalFunction s_SetPartsWorkString("btl::unit", asFUNCTION(SetPartsWorkString), "void SetPartsWorkString(as_s32 id, as_s32 parts, as_s32 no, const string& val)");
static as::RegisterGlobalFunction s_GetPartsWorkString("btl::unit", asFUNCTION(GetPartsWorkString), "as::Variable GetPartsWorkString(as_s32 id, as_s32 parts, as_s32 no)");
static as::RegisterGlobalFunction s_GetPartsWorkVoiceHandle("btl::unit", asFUNCTION(GetPartsWorkVoiceHandle), "snd::VoiceHandle GetPartsWorkVoiceHandle(as_s32 id, as_s32 parts, as_s32 no)");
static as::RegisterGlobalFunction s_SetPartsWorkVoiceHandle("btl::unit", asFUNCTION(SetPartsWorkVoiceHandle), "void SetPartsWorkVoiceHandle(as_s32 id, as_s32 parts, as_s32 no, const snd::VoiceHandle& vh)");
static as::RegisterGlobalFunction s_AnimeChangePose("btl::unit", asFUNCTION(AnimeChangePose), "void AnimeChangePose(as_s32 id, as_s32 parts, const string& pose)");
static as::RegisterGlobalFunction s_AnimeChangePoseCh("btl::unit", asFUNCTION(AnimeChangePoseCh), "void AnimeChangePoseCh(as_s32 id, as_s32 parts, as_s32 ch, const string& pose)");
static as::RegisterGlobalFunction s_AnimeChangePoseBlend("btl::unit", asFUNCTION(AnimeChangePoseBlend), "void AnimeChangePoseBlend(as_s32 id, as_s32 parts, const string& pose, as_f32 blend)");
static as::RegisterGlobalFunction s_AnimeChangePoseForce("btl::unit", asFUNCTIONPR(AnimeChangePoseForce, (s32, s32, const as::string&), void), "void AnimeChangePoseForce(as_s32 id, as_s32 parts, const string& pose)");
static as::RegisterGlobalFunction s_AnimeChangePoseForce2("btl::unit", asFUNCTIONPR(AnimeChangePoseForce, (s32, s32, const as::string&, f32), void), "void AnimeChangePoseForce(as_s32 id, as_s32 parts, const string& pose, as_f32 blend)");
static as::RegisterGlobalFunction s_AnimeChangePoseType("btl::unit", asFUNCTION(AnimeChangePoseType), "void AnimeChangePoseType(as_s32 id, as_s32 parts, as_s32 type)");
static as::RegisterGlobalFunction s_AnimeChangePoseTypeBlend("btl::unit", asFUNCTION(AnimeChangePoseTypeBlend), "void AnimeChangePoseTypeBlend(as_s32 id, as_s32 parts, as_s32 type, as_f32 blend)");
static as::RegisterGlobalFunction s_AnimeChangePoseTypeForce("btl::unit", asFUNCTION(AnimeChangePoseTypeForce), "void AnimeChangePoseTypeForce(as_s32 id, as_s32 parts, as_s32 type)");
static as::RegisterGlobalFunction s_AnimeChangePoseTypeForceBlend("btl::unit", asFUNCTION(AnimeChangePoseTypeForceBlend), "void AnimeChangePoseTypeForceBlend(as_s32 id, as_s32 parts, as_s32 type, as_f32 blend)");
static as::RegisterGlobalFunction s_AnimeChangePoseDirect("btl::unit", asFUNCTIONPR(AnimeChangePoseDirect, (s32, s32, const as::string&), void), "void AnimeChangePoseDirect(as_s32 id, as_s32 parts, const string& pose)");
static as::RegisterGlobalFunction s_AnimeChangePoseDirect2("btl::unit", asFUNCTIONPR(AnimeChangePoseDirect, (s32, s32, const as::string&, f32), void), "void AnimeChangePoseDirect(as_s32 id, as_s32 parts, const string& pose, as_f32 blend)");
static as::RegisterGlobalFunction s_AnimeDeletePoseCh("btl::unit", asFUNCTION(AnimeDeletePoseCh), "void AnimeDeletePoseCh(as_s32 id, as_s32 parts, as_s32 ch)");
static as::RegisterGlobalFunction s_AnimeWaitPlayComplete("btl::unit", asFUNCTION(AnimeWaitPlayComplete), "void AnimeWaitPlayComplete(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_AnimeWaitPlayLoopTiming("btl::unit", asFUNCTION(AnimeWaitPlayLoopTiming), "void AnimeWaitPlayLoopTiming(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_AnimeChangeGroup("btl::unit", asFUNCTION(AnimeChangeGroup), "void AnimeChangeGroup(as_s32 id, as_s32 parts, const string& group)");
static as::RegisterGlobalFunction s_SetTalkBodyId("btl::unit", asFUNCTION(SetTalkBodyId), "void SetTalkBodyId(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_AnimeSetTalkPose("btl::unit", asFUNCTION(AnimeSetTalkPose), "void AnimeSetTalkPose(as_s32 id, const string& anime)");
static as::RegisterGlobalFunction s_AnimeGetTalkPose("btl::unit", asFUNCTION(AnimeGetTalkPose), "void AnimeGetTalkPose(as_s32 id, string& anime)");
static as::RegisterGlobalFunction s_AnimeSetStayPose("btl::unit", asFUNCTION(AnimeSetStayPose), "void AnimeSetStayPose(as_s32 id, const string& anime)");
static as::RegisterGlobalFunction s_AnimeSetTalkPoseType("btl::unit", asFUNCTION(AnimeSetTalkPoseType), "void AnimeSetTalkPoseType(as_s32 id, as_s32 type)");
static as::RegisterGlobalFunction s_AnimeSetStayPoseType("btl::unit", asFUNCTION(AnimeSetStayPoseType), "void AnimeSetStayPoseType(as_s32 id, as_s32 type)");
static as::RegisterGlobalFunction s_AnimeCmpPoseType("btl::unit", asFUNCTION(AnimeCmpPoseType), "bool AnimeCmpPoseType(as_s32 id, as_s32 parts, int posetype1, int posetype2)");
static as::RegisterGlobalFunction s_AnimeChangePoseFromTable("btl::unit", asFUNCTION(AnimeChangePoseFromTable), "void AnimeChangePoseFromTable(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_AnimeChangePoseFromTableForce("btl::unit", asFUNCTION(AnimeChangePoseFromTableForce), "void AnimeChangePoseFromTableForce(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_AnimeChangePoseFromTableBlend("btl::unit", asFUNCTION(AnimeChangePoseFromTableBlend), "void AnimeChangePoseFromTableBlend(as_s32 id, as_s32 parts, as_f32 blend)");
static as::RegisterGlobalFunction s_AnimeFlagOn("btl::unit", asFUNCTION(AnimeFlagOn), "void AnimeFlagOn(as_s32 id, as_s32 parts, as_s32 flag)");
static as::RegisterGlobalFunction s_AnimeFlagOff("btl::unit", asFUNCTION(AnimeFlagOff), "void AnimeFlagOff(as_s32 id, as_s32 parts, as_s32 flag)");
static as::RegisterGlobalFunction s_AnimeSetPoseTable("btl::unit", asFUNCTION(AnimeSetPoseTable), "void AnimeSetPoseTable(as_s32 id, as_s32 parts, const string& table)");
static as::RegisterGlobalFunction s_AnimeSetPoseTableFromPartsData("btl::unit", asFUNCTIONPR(AnimeSetPoseTableFromPartsData, (s32, s32, const as::string&), void), "void AnimeSetPoseTableFromPartsData(as_s32 id, as_s32 parts, const string& name)");
static as::RegisterGlobalFunction s_AnimeSetPoseTableFromPartsData2("btl::unit", asFUNCTIONPR(AnimeSetPoseTableFromPartsData, (s32, s32, const as::string&, s32), void), "void AnimeSetPoseTableFromPartsData(as_s32 id, as_s32 parts, const string& name, as_s32 no)");
static as::RegisterGlobalFunction s_AnimeGetNamePoseType("btl::unit", asFUNCTION(AnimeGetNamePoseType), "void AnimeGetNamePoseType(as_s32 id, as_s32 parts, int type, string& anime)");
static as::RegisterGlobalFunction s_AnimeGetNameCurrent("btl::unit", asFUNCTION(AnimeGetNameCurrent), "void AnimeGetNameCurrent(as_s32 id, as_s32 parts, string& anime)");
static as::RegisterGlobalFunction s_AnimeCmpNameCurrent("btl::unit", asFUNCTION(AnimeCmpNameCurrent), "bool AnimeCmpNameCurrent(as_s32 id, as_s32 parts, string anime)");
static as::RegisterGlobalFunction s_SetPoseSoundTable("btl::unit", asFUNCTION(SetPoseSoundTable), "void SetPoseSoundTable(as_s32 id, as_s32 parts, const string& table)");
static as::RegisterGlobalFunction s_AnimeSetMotionSpeed("btl::unit", asFUNCTION(AnimeSetMotionSpeed), "void AnimeSetMotionSpeed(as_s32 id, as_s32 parts, as_f32 speed)");
static as::RegisterGlobalFunction s_AnimeSetMotionFrame("btl::unit", asFUNCTION(AnimeSetMotionFrame), "void AnimeSetMotionFrame(as_s32 id, as_s32 parts, as_f32 frame)");
static as::RegisterGlobalFunction s_AnimeGetLocalFrame("btl::unit", asFUNCTION(AnimeGetLocalFrame), "as_s32 AnimeGetLocalFrame(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_SetGfxCharge("btl::unit", asFUNCTION(SetGfxCharge), "void SetGfxCharge(as_s32 id, as_s32 parts, bool onoff)");
static as::RegisterGlobalFunction s_GetPartsPosition("btl::unit", asFUNCTION(GetPartsPosition), "void GetPartsPosition(as_s32 id, as_s32 parts, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetPartsPosition("btl::unit", asFUNCTION(SetPartsPosition), "void SetPartsPosition(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_AddPartsPosition("btl::unit", asFUNCTION(AddPartsPosition), "void AddPartsPosition(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetPartsHomePosition("btl::unit", asFUNCTION(GetPartsHomePosition), "void GetPartsHomePosition(as_s32 id, as_s32 parts, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetPartsHomePosition("btl::unit", asFUNCTION(SetPartsHomePosition), "void SetPartsHomePosition(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_AddPartsHomePosition("btl::unit", asFUNCTION(AddPartsHomePosition), "void AddPartsHomePosition(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetPartsBaseRotate("btl::unit", asFUNCTION(GetPartsBaseRotate), "void GetPartsBaseRotate(as_s32 id, as_s32 parts, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetPartsBaseRotate("btl::unit", asFUNCTION(SetPartsBaseRotate), "void SetPartsBaseRotate(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetPartsRotate("btl::unit", asFUNCTION(GetPartsRotate), "void GetPartsRotate(as_s32 id, as_s32 parts, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetPartsRotate("btl::unit", asFUNCTION(SetPartsRotate), "void SetPartsRotate(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_AddPartsRotate("btl::unit", asFUNCTION(AddPartsRotate), "void AddPartsRotate(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetPartsRotateOffset("btl::unit", asFUNCTION(GetPartsRotateOffset), "void GetPartsRotateOffset(as_s32 id, as_s32 parts, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetPartsRotateOffset("btl::unit", asFUNCTION(SetPartsRotateOffset), "void SetPartsRotateOffset(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_AddPartsRotateOffset("btl::unit", asFUNCTION(AddPartsRotateOffset), "void AddPartsRotateOffset(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetPartsBaseScale("btl::unit", asFUNCTION(GetPartsBaseScale), "void GetPartsBaseScale(as_s32 id, as_s32 parts, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetPartsBaseScale("btl::unit", asFUNCTION(SetPartsBaseScale), "void SetPartsBaseScale(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetPartsScale("btl::unit", asFUNCTION(GetPartsScale), "void GetPartsScale(as_s32 id, as_s32 parts, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetPartsScale("btl::unit", asFUNCTION(SetPartsScale), "void SetPartsScale(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_AddPartsScale("btl::unit", asFUNCTION(AddPartsScale), "void AddPartsScale(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_PartsRotDir("btl::unit", asFUNCTION(PartsRotDir), "void PartsRotDir(as_s32 id, as_s32 parts, as_f32 rot)");
static as::RegisterGlobalFunction s_SetPartsRotDir("btl::unit", asFUNCTION(SetPartsRotDir), "void SetPartsRotDir(as_s32 id, as_s32 parts, as_f32 rot)");
static as::RegisterGlobalFunction s_GetPartsRotDir("btl::unit", asFUNCTION(GetPartsRotDir), "as_f32 GetPartsRotDir(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_ResetPartsRotDir("btl::unit", asFUNCTION(ResetPartsRotDir), "void ResetPartsRotDir(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_GetPartsOffsetPos("btl::unit", asFUNCTION(GetPartsOffsetPos), "void GetPartsOffsetPos(as_s32 id, as_s32 parts, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetPartsOffsetPos("btl::unit", asFUNCTION(SetPartsOffsetPos), "void SetPartsOffsetPos(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetPartsDispOffset("btl::unit", asFUNCTION(SetPartsDispOffset), "void SetPartsDispOffset(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetPartsDispOffset("btl::unit", asFUNCTION(GetPartsDispOffset), "void GetPartsDispOffset(as_s32 id, as_s32 parts, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_AddPartsDispOffset("btl::unit", asFUNCTION(AddPartsDispOffset), "void AddPartsDispOffset(as_s32 id, as_s32 parts, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetPartsFaceDirection("btl::unit", asFUNCTION(GetPartsFaceDirection), "as_f32 GetPartsFaceDirection(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_ChangePartsFaceDirection("btl::unit", asFUNCTION(ChangePartsFaceDirection), "void ChangePartsFaceDirection(as_s32 id, as_s32 parts, as_f32 dir)");
static as::RegisterGlobalFunction s_PartsFaceDirectionAdd("btl::unit", asFUNCTION(PartsFaceDirectionAdd), "void PartsFaceDirectionAdd(as_s32 id, as_s32 parts, as_f32& val, as_f32 param)");
static as::RegisterGlobalFunction s_PartsFaceDirectionSub("btl::unit", asFUNCTION(PartsFaceDirectionSub), "void PartsFaceDirectionSub(as_s32 id, as_s32 parts, as_f32& val, as_f32 param)");
static as::RegisterGlobalFunction s_PartsMoveDirectionAdd("btl::unit", asFUNCTION(PartsMoveDirectionAdd), "void PartsMoveDirectionAdd(as_s32 id, as_s32 parts, as_f32& val, as_f32 param)");
static as::RegisterGlobalFunction s_PartsMoveDirectionSub("btl::unit", asFUNCTION(PartsMoveDirectionSub), "void PartsMoveDirectionSub(as_s32 id, as_s32 parts, as_f32& val, as_f32 param)");
static as::RegisterGlobalFunction s_CheckDefinePoseType("btl::unit", asFUNCTION(CheckDefinePoseType), "bool CheckDefinePoseType(as_s32 id, as_s32 parts, as_s32 posetype)");
static as::RegisterGlobalFunction s_SetAlpha("btl::unit", asFUNCTION(SetAlpha), "void SetAlpha(as_s32 id, as_s32 parts, as_s32 alpha)");
static as::RegisterGlobalFunction s_GetAlpha("btl::unit", asFUNCTION(GetAlpha), "as_s32 GetAlpha(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_SetRGB("btl::unit", asFUNCTION(SetRGB), "void SetRGB(as_s32 id, as_s32 parts, as_s32 r, as_s32 g, as_s32 b)");
static as::RegisterGlobalFunction s_GetRGB("btl::unit", asFUNCTION(GetRGB), "void GetRGB(as_s32 id, as_s32 parts, as_s32& r, as_s32& g, as_s32& b)");
static as::RegisterGlobalFunction s_SetPartsBlur("btl::unit", asFUNCTION(SetPartsBlur), "void SetPartsBlur(as_s32 id, as_s32 parts, as_s32 r0, as_s32 g0, as_s32 b0, as_s32 a0, as_s32 r1, as_s32 g1, as_s32 b1, as_s32 a1)");
static as::RegisterGlobalFunction s_DisableShadow("btl::unit", asFUNCTION(DisableShadow), "void DisableShadow(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_SetPartsShadowScale("btl::unit", asFUNCTION(SetPartsShadowScale), "void SetPartsShadowScale(as_s32 id, as_s32 parts, as_f32 scale)");
static as::RegisterGlobalFunction s_GetPartsShadowScale("btl::unit", asFUNCTION(GetPartsShadowScale), "as_f32 GetPartsShadowScale(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_GetLocatorWorldPos("btl::unit", asFUNCTION(GetLocatorWorldPos), "void GetLocatorWorldPos(as_s32 id, as_s32 parts, const string& locator, as_f32& x, as_f32& y, as_f32& z )");
static as::RegisterGlobalFunction s_SetLocatorPos("btl::unit", asFUNCTION(SetLocatorPos), "void SetLocatorPos(as_s32 id, as_s32 parts, const string& locator, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetLocatorPos("btl::unit", asFUNCTION(GetLocatorPos), "void GetLocatorPos(as_s32 id, as_s32 parts, const string& locator, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetLocatorScale("btl::unit", asFUNCTION(SetLocatorScale), "void SetLocatorScale(as_s32 id, as_s32 parts, const string& locator, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetLocatorScale("btl::unit", asFUNCTION(GetLocatorScale), "void GetLocatorScale(as_s32 id, as_s32 parts, const string& locator, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetLocatorRotate("btl::unit", asFUNCTION(SetLocatorRotate), "void SetLocatorRotate(as_s32 id, as_s32 parts, const string& locator, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetLocatorRotate("btl::unit", asFUNCTION(GetLocatorRotate), "void GetLocatorRotate(as_s32 id, as_s32 parts, const string& locator, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetPeraTypeNothing("btl::unit", asFUNCTION(SetPeraTypeNothing), "void SetPeraTypeNothing(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_SetFollow("btl::unit", asFUNCTION(SetFollow), "void SetFollow(as_s32 id, as_s32 parts, as_s32 t_id, as_s32 t_parts, const string& node, bool pos_only)");
static as::RegisterGlobalFunction s_ClearFollow("btl::unit", asFUNCTION(ClearFollow), "void ClearFollow(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_MaskFromGfxFilter("btl::unit", asFUNCTION(MaskFromGfxFilter), "void MaskFromGfxFilter(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_GetChrHandle("btl::unit", asFUNCTION(GetChrHandle), "chr::Handle GetChrHandle(int id, int parts)");
static as::RegisterGlobalFunction s_SetDepthWriteTranslucentOpacity("btl::unit", asFUNCTION(SetDepthWriteTranslucentOpacity), "void SetDepthWriteTranslucentOpacity(as_s32 id, as_s32 parts, as_s32 alpha)");
static as::RegisterGlobalFunction s_UnmaskFromGfxFilter("btl::unit", asFUNCTION(UnmaskFromGfxFilter), "void UnmaskFromGfxFilter(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_SetBadgeColor("btl::unit", asFUNCTION(SetBadgeColor), "void SetBadgeColor(as_s32 id, as_s32 parts, as_s32 color)");
static as::RegisterGlobalFunction s_EnableGoldColor("btl::unit", asFUNCTION(EnableGoldColor), "void EnableGoldColor(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_DisableGoldColor("btl::unit", asFUNCTION(DisableGoldColor), "void DisableGoldColor(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_SetBarrelBombHitArea("btl::unit", asFUNCTION(SetBarrelBombHitArea), "void SetBarrelBombHitArea(as_s32 id, as_s32 parts, as_f32 left, as_f32 right)");
static as::RegisterGlobalFunction s_GetBarrelBombHitArea("btl::unit", asFUNCTION(GetBarrelBombHitArea), "void GetBarrelBombHitArea(as_s32 id, as_s32 parts, as_f32& left, as_f32& right)");
static as::RegisterGlobalFunction s_SetBakeFade("btl::unit", asFUNCTION(SetBakeFade), "void SetBakeFade(as_s32 id, as_s32 parts, const string& name, as_f32 alpha)");
static as::RegisterGlobalFunction s_SetBakeFadeSrcTextureForBattle("btl::unit", asFUNCTION(SetBakeFadeSrcTextureForBattle), "void SetBakeFadeSrcTextureForBattle(as_s32 id, as_s32 parts, const string& name, const string& texture)");
static as::RegisterGlobalFunction s_SetBakeFadeDstTextureForBattle("btl::unit", asFUNCTION(SetBakeFadeDstTextureForBattle), "void SetBakeFadeDstTextureForBattle(as_s32 id, as_s32 parts, const string& name, const string& texture)");
static as::RegisterGlobalFunction s_SetDetailTextureForBattle("btl::unit", asFUNCTION(SetDetailTextureForBattle), "void SetDetailTextureForBattle(as_s32 id, as_s32 parts, const string& name, const string& texture)");
static as::RegisterGlobalFunction s_SetPartsRunSound("btl::unit", asFUNCTION(SetPartsRunSound), "void SetPartsRunSound(as_s32 id, as_s32 parts, const string& se1, const string& se2, as_s32 fi, as_s32 i, as_s32 i2)");
static as::RegisterGlobalFunction s_SetPartsWalkSound("btl::unit", asFUNCTION(SetPartsWalkSound), "void SetPartsWalkSound(as_s32 id, as_s32 parts, const string& se1, const string& se2, as_s32 fi, as_s32 i, as_s32 i2)");
static as::RegisterGlobalFunction s_SetPartsDiveSound("btl::unit", asFUNCTION(SetPartsDiveSound), "void SetPartsDiveSound(as_s32 id, as_s32 parts, const string& se1, const string& se2, as_s32 fi, as_s32 i, as_s32 i2)");
static as::RegisterGlobalFunction s_SetPartsJumpSound("btl::unit", asFUNCTIONPR(SetPartsJumpSound, (s32, s32, const as::string&, const as::string&), void), "void SetPartsJumpSound(as_s32 id, as_s32 parts, const string& se1, const string& se2)");
static as::RegisterGlobalFunction s_SetPartsJumpSound2("btl::unit", asFUNCTIONPR(SetPartsJumpSound, (s32, s32, const as::string&), void), "void SetPartsJumpSound(as_s32 id, as_s32 parts, const string& se)");
static as::RegisterGlobalFunction s_SetPartsLandSound("btl::unit", asFUNCTION(SetPartsLandSound), "void SetPartsLandSound(as_s32 id, as_s32 parts, const string& se)");
static as::RegisterGlobalFunction s_GetPartsLandSound("btl::unit", asFUNCTION(GetPartsLandSound), "string GetPartsLandSound(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_PlaySE("btl::unit", asFUNCTION(PlaySE), "snd::VoiceHandle PlaySE(as_s32 id, as_s32 parts, const string& flag)");
static as::RegisterGlobalFunction s_EnableSoundSignal("btl::unit", asFUNCTION(EnableSoundSignal), "void EnableSoundSignal(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_DisableSoundSignal("btl::unit", asFUNCTION(DisableSoundSignal), "void DisableSoundSignal(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_StopSoundSignal("btl::unit", asFUNCTION(StopSoundSignal), "void StopSoundSignal(as_s32 id, as_s32 parts, as_f32 fade)");
static as::RegisterGlobalFunction s_SetSoundSignalAddName("btl::unit", asFUNCTION(SetSoundSignalAddName), "void SetSoundSignalAddName(as_s32 id, as_s32 parts, const string& name)");
static as::RegisterGlobalFunction s_ClearSoundSignalAddName("btl::unit", asFUNCTION(ClearSoundSignalAddName), "void ClearSoundSignalAddName(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_SetPartsMoveSpeed("btl::unit", asFUNCTION(SetPartsMoveSpeed), "void SetPartsMoveSpeed(as_s32 id, as_s32 parts, as_f32 speed)");
static as::RegisterGlobalFunction s_SetPartsJumpSpeed("btl::unit", asFUNCTION(SetPartsJumpSpeed), "void SetPartsJumpSpeed(as_s32 id, as_s32 parts, as_f32 speed)");
static as::RegisterGlobalFunction s_SetPartsFallAccel("btl::unit", asFUNCTION(SetPartsFallAccel), "void SetPartsFallAccel(as_s32 id, as_s32 parts, as_f32 acc)");
static as::RegisterGlobalFunction s_JumpPartsPosition("btl::unit", asFUNCTION(JumpPartsPosition), "void JumpPartsPosition(int id, int patrs, float ex, float ey, float ez, float count, int se_mode=-1)");
static as::RegisterGlobalFunction s_JumpPartsSetting("btl::unit", asFUNCTION(JumpPartsSetting), "void JumpPartsSetting(as_s32 id, as_s32 parts, as_f32 count, as_f32 speed, as_f32 fallacc)");
static as::RegisterGlobalFunction s_JumpPartsContinue("btl::unit", asFUNCTION(JumpPartsContinue), "void JumpPartsContinue(as_s32 id, as_s32 parts)");
static as::RegisterGlobalFunction s_FallPartsPosition("btl::unit", asFUNCTION(FallPartsPosition), "void FallPartsPosition(as_s32 id, as_s32 parts, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_MovePartsPosition("btl::unit", asFUNCTION(MovePartsPosition), "void MovePartsPosition(int id, int parts, float ex, float ey, float ez, float count, int se_mode=-1, int se_type=0)");
static as::RegisterGlobalFunction s_DivePartsPosition("btl::unit", asFUNCTION(DivePartsPosition), "void DivePartsPosition(int id, int parts, float ex, float ey, float ez, float count, int mode, int type, int linetype, int se_mode=-1)");
