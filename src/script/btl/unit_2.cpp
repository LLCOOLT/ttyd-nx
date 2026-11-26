// The second half of the script namespace `btl::unit`: natives that work on the parts of a
// battle unit (wld::btl::unit::UNITPARTS).

#include <cstring>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/lct/locator.h"
#include "math/angle.h"
#include "wld/btl/battle.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/constants.h"
#include "wld/chr/handle.h"

using namespace wld::btl;
using namespace wld::btl::unit;

// A coordinate argument that keeps the current value.
static const s32 KEEP = -250000000;
static const f32 KEEP_F = -250000000.0f;

// Sets the components of `v` that are not KEEP_F.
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

// The part `parts` of the unit a script means by `id`, or null.
static inline UNITPARTS* GetParts(s32 id, s32 parts) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        return unit->getParts(parts);
    }
    return nullptr;
}

// ChangePose for a pose type: damage poses add bit 3, the fire damage poses bit 4.
static inline void ChangePoseType(UNITPARTS* p, s32 type, f32 blend, u32 flags, bool keepMotion) {
    const char* pose = keepMotion ? FindPoseUnchecked(p, type) : FindPoseEntry(p, type);
    if (keepMotion || pose != nullptr) {
        ChangePose(p, pose, blend, flags, keepMotion, IsDamagePose(type));
        if (type == POSETYPE_DMG_FIRE_1 || type == POSETYPE_DMG_FIRE_2) {
            p->m_AnimeFlags |= 0x10;
        }
    }
}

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

static void OnPartsAttribute(s32 id, s32 parts, s32 attr) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Attribute |= attr;
    }
    as::Context::current()->done();
}

static void OffPartsAttribute(s32 id, s32 parts, s32 attr) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Attribute &= ~attr;
    }
    as::Context::current()->done();
}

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

static void OnPartsCounterAttribute(s32 id, s32 parts, s32 attr) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_CounterAttribute |= attr;
    }
    as::Context::current()->done();
}

static void OffPartsCounterAttribute(s32 id, s32 parts, s32 attr) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_CounterAttribute &= ~attr;
    }
    as::Context::current()->done();
}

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

static void AddDefenceNormal(s32 id, s32 parts, s32 point) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Defence[DEFENCE_NORMAL] += point;
    }
    as::Context::current()->done();
}

static void AddDefenceFire(s32 id, s32 parts, s32 point) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Defence[DEFENCE_FIRE] += point;
    }
    as::Context::current()->done();
}

static void AddDefenceIce(s32 id, s32 parts, s32 point) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Defence[DEFENCE_ICE] += point;
    }
    as::Context::current()->done();
}

static void AddDefenceExp(s32 id, s32 parts, s32 point) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Defence[DEFENCE_EXP] += point;
    }
    as::Context::current()->done();
}

static void AddDefenceThunder(s32 id, s32 parts, s32 point) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Defence[DEFENCE_THUNDER] += point;
    }
    as::Context::current()->done();
}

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

static void ChangeDefenceAttrNormal(s32 id, s32 parts, s32 normal) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_DefenceAttr[DEFENCE_NORMAL] = normal;
    }
    as::Context::current()->done();
}

static void ChangeDefenceAttrFire(s32 id, s32 parts, s32 fire) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_DefenceAttr[DEFENCE_FIRE] = fire;
    }
    as::Context::current()->done();
}

static void ChangeDefenceAttrIce(s32 id, s32 parts, s32 ice) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_DefenceAttr[DEFENCE_ICE] = ice;
    }
    as::Context::current()->done();
}

static void ChangeDefenceAttrExp(s32 id, s32 parts, s32 exp) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_DefenceAttr[DEFENCE_EXP] = exp;
    }
    as::Context::current()->done();
}

static void ChangeDefenceAttrThunder(s32 id, s32 parts, s32 thunder) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_DefenceAttr[DEFENCE_THUNDER] = thunder;
    }
    as::Context::current()->done();
}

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

static f32 GetPartsWidth(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    f32 width = 0.0f;
    if (p != nullptr) {
        width = p->m_Width;
    }
    as::Context::current()->done();
    return width;
}

static void SetPartsWork(s32 id, s32 parts, s32 no, s32 value) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_PartsWork[no].m_Type = UNITWORK_INT;
        p->m_PartsWork[no].m_Value.i = value;
    }
    as::Context::current()->done();
}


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


static void SetPartsWorkFloat(s32 id, s32 parts, s32 no, f32 value) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_PartsWork[no].m_Type = UNITWORK_FLOAT;
        p->m_PartsWork[no].m_Value.f = value;
    }
    as::Context::current()->done();
}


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


static void SetPartsWorkString(s32 id, s32 parts, s32 no, const as::string& value) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        const char* str = value.c_str();
        p->m_PartsWork[no].m_Type = UNITWORK_STRING;
        p->m_PartsWork[no].m_Value.str = str;
    }
    as::Context::current()->done();
}

static void AnimeChangePose(s32 id, s32 parts, const as::string& pose) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ChangePose(p, pose.c_str(), 0.0f, 3, false);
    }
    as::Context::current()->done();
}


static void AnimeChangePoseBlend(s32 id, s32 parts, const as::string& pose, f32 blend) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ChangePose(p, pose.c_str(), blend, 0x403, false);
    }
    as::Context::current()->done();
}


static void AnimeChangePoseForce(s32 id, s32 parts, const as::string& pose) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ChangePose(p, pose.c_str(), 0.0f, 0x203, true);
    }
    as::Context::current()->done();
}


static void AnimeChangePoseForce(s32 id, s32 parts, const as::string& pose, f32 blend) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ChangePose(p, pose.c_str(), blend, 0x603, true);
    }
    as::Context::current()->done();
}

static void AnimeChangePoseType(s32 id, s32 parts, s32 type) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ChangePoseType(p, type, 0.0f, 3, false);
    }
    as::Context::current()->done();
}


static void AnimeChangePoseTypeBlend(s32 id, s32 parts, s32 type, f32 blend) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ChangePoseType(p, type, blend, 0x403, false);
    }
    as::Context::current()->done();
}


static void AnimeChangePoseTypeForce(s32 id, s32 parts, s32 type) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ChangePoseType(p, type, 0.0f, 0x203, true);
    }
    as::Context::current()->done();
}


static void AnimeChangePoseTypeForceBlend(s32 id, s32 parts, s32 type, f32 blend) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ChangePoseType(p, type, blend, 0x603, true);
    }
    as::Context::current()->done();
}

static void SetTalkBodyId(s32 id, s32 parts) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_TalkBodyId = parts;
    }
    as::Context::current()->done();
}

static void AnimeSetTalkPose(s32 id, const as::string& anime) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        strcpy(unit->m_TalkPoseName, anime.c_str());
        unit->m_TalkPose = unit->m_TalkPoseName;
    }
    as::Context::current()->done();
}

static void AnimeGetTalkPose(s32 id, as::string& anime) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        anime = unit->m_TalkPose;
    } else {
        anime = "";
    }
    as::Context::current()->done();
}

static void AnimeSetStayPose(s32 id, const as::string& anime) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        strcpy(unit->m_StayPoseName, anime.c_str());
        unit->m_StayPose = unit->m_StayPoseName;
    }
    as::Context::current()->done();
}

static void AnimeChangePoseFromTable(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_AnimeFlags = (p->m_AnimeFlags & ~0x497) | 1;
        p->m_MotionSpeed = 1.0f;
    }
    as::Context::current()->done();
}

static void AnimeChangePoseFromTableForce(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_AnimeFlags = (p->m_AnimeFlags & ~0x697) | 0x201;
        p->m_MotionSpeed = 1.0f;
    }
    as::Context::current()->done();
}

static void AnimeChangePoseFromTableBlend(s32 id, s32 parts, f32 blend) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_AnimeFlags = (p->m_AnimeFlags & ~0x497) | 0x401;
        p->m_PoseBlend = blend;
        p->m_MotionSpeed = 1.0f;
    }
    as::Context::current()->done();
}

static void AnimeFlagOn(s32 id, s32 parts, s32 flag) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_AnimeFlags |= flag;
    }
    as::Context::current()->done();
}

static void AnimeFlagOff(s32 id, s32 parts, s32 flag) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_AnimeFlags &= ~flag;
    }
    as::Context::current()->done();
}

static void AnimeSetMotionSpeed(s32 id, s32 parts, f32 speed) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_MotionSpeed = speed;
    }
    as::Context::current()->done();
}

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

static void GetPartsPosition(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    UNITPARTS* p = GetParts(id, parts);
    f32 px = 0.0f;
    f32 py = 0.0f;
    f32 pz = 0.0f;
    if (p != nullptr) {
        if (p->m_Attribute & PARTSATTR_Independence) {
            px = p->m_Position.get_x();
            py = p->m_Position.get_y();
            pz = p->m_Position.get_z();
        } else {
            BTLUNIT* unit = p->m_Unit;
            f32 ox = p->m_OffsetPos.get_x();
            f32 oy = p->m_OffsetPos.get_y();
            f32 oz = p->m_OffsetPos.get_z();
            px = unit->m_Position.get_x() + ox * unit->m_FaceDirection;
            py = unit->m_Position.get_y() + oy;
            pz = unit->m_Position.get_z() + oz;
        }
    }
    x = px;
    y = py;
    z = pz;
    as::Context::current()->done();
}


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
                SetKeep(p->m_OffsetPos, x - unit->m_Position.get_x(), y - unit->m_Position.get_y(),
                        z - unit->m_Position.get_z());
            }
        }
    }
    as::Context::current()->done();
}


static void AddPartsPosition(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        const math::Vec3& from = (p->m_Attribute & PARTSATTR_Independence) ? p->m_Position : p->m_OffsetPos;
        math::Vec3 pos(from.get_x() + x, from.get_y() + y, from.get_z() + z);
        if (p->m_Attribute & PARTSATTR_Independence) {
            p->m_Position = pos;
        } else {
            p->m_OffsetPos = pos;
        }
    }
    as::Context::current()->done();
}

static void GetPartsHomePosition(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    GET_PARTS_VEC3(m_HomePosition)
}

static void SetPartsHomePosition(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_HomePosition = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

static void AddPartsHomePosition(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        math::Vec3& pos = p->m_HomePosition;
        pos = math::Vec3(pos.get_x() + x, pos.get_y() + y, pos.get_z() + z);
    }
    as::Context::current()->done();
}

static void GetPartsBaseRotate(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    GET_PARTS_VEC3(m_BaseRotate)
}

static void SetPartsBaseRotate(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_BaseRotate = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

static void GetPartsRotate(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    GET_PARTS_VEC3(m_Rotate)
}

static void SetPartsRotate(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Rotate = math::Vec3(x, y, z);
    }
    as::Context::current()->done();
}

static void GetPartsRotateOffset(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    GET_PARTS_VEC3(m_RotateOffset)
}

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

static void AddPartsRotateOffset(s32 id, s32 parts, f32 x, f32 y, f32 z) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        math::Vec3& offset = p->m_RotateOffset;
        offset = math::Vec3(offset.get_x() + x, offset.get_y() + y, offset.get_z() + z);
    }
    as::Context::current()->done();
}

static void GetPartsBaseScale(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    GET_PARTS_VEC3(m_BaseScale)
}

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

static void GetPartsScale(s32 id, s32 parts, f32& x, f32& y, f32& z) {
    GET_PARTS_VEC3(m_Scale)
}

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

static void PartsRotDir(s32 id, s32 parts, f32 rot) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr && p->m_Model.get() != nullptr) {
        p->m_RotDir = math::CorrectDeg(p->m_RotDir + rot);
    }
    as::Context::current()->done();
}


static void SetPartsRotDir(s32 id, s32 parts, f32 rot) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr && p->m_Model.get() != nullptr) {
        p->m_RotDir = math::CorrectDeg(rot);
    }
    as::Context::current()->done();
}


static f32 GetPartsRotDir(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    f32 rot = 0.0f;
    if (p != nullptr && p->m_Model.get() != nullptr) {
        rot = p->m_RotDir;
    }
    as::Context::current()->done();
    return rot;
}


static void ResetPartsRotDir(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr && p->m_Model.get() != nullptr) {
        p->m_RotDir = 0.0f;
    }
    as::Context::current()->done();
}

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

static f32 GetPartsFaceDirection(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    f32 dir = 0.0f;
    if (p != nullptr) {
        dir = p->m_FaceDirection;
    }
    as::Context::current()->done();
    return dir;
}

static void ChangePartsFaceDirection(s32 id, s32 parts, f32 dir) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_FaceDirection = dir;
    }
    as::Context::current()->done();
}

static void PartsFaceDirectionAdd(s32 id, s32 parts, f32& val, f32 param) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        val += p->m_FaceDirection * param;
    }
    as::Context::current()->done();
}

static void PartsFaceDirectionSub(s32 id, s32 parts, f32& val, f32 param) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        val -= p->m_FaceDirection * param;
    }
    as::Context::current()->done();
}

static void SetAlpha(s32 id, s32 parts, s32 alpha) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Alpha = alpha;
    }
    as::Context::current()->done();
}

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

static void SetRGB(s32 id, s32 parts, s32 r, s32 g, s32 b) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_Red = r;
        p->m_Green = g;
        p->m_Blue = b;
    }
    as::Context::current()->done();
}

static void GetRGB(s32 id, s32 parts, s32& r, s32& g, s32& b) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        r = p->m_Red;
        g = p->m_Green;
        b = p->m_Blue;
    }
    as::Context::current()->done();
}

static void SetPartsShadowScale(s32 id, s32 parts, f32 scale) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_ShadowScale = scale;
    }
    as::Context::current()->done();
}

static f32 GetPartsShadowScale(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    f32 scale = 0.0f;
    if (p != nullptr) {
        scale = p->m_ShadowScale;
    }
    as::Context::current()->done();
    return scale;
}

static void SetBarrelBombHitArea(s32 id, s32 parts, f32 left, f32 right) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_BarrelBombHitLeft = left;
        p->m_BarrelBombHitRight = right;
    }
    as::Context::current()->done();
}

static void SetPartsRunSound(s32 id, s32 parts, const as::string& se1, const as::string& se2, s32 fi, s32 i,
                             s32 i2) {
    as::Context::current()->done();
}

static void SetPartsWalkSound(s32 id, s32 parts, const as::string& se1, const as::string& se2, s32 fi, s32 i,
                              s32 i2) {
    as::Context::current()->done();
}

static void SetPartsDiveSound(s32 id, s32 parts, const as::string& se1, const as::string& se2, s32 fi, s32 i,
                              s32 i2) {
    as::Context::current()->done();
}

static void SetPartsJumpSound(s32 id, s32 parts, const as::string& se1, const as::string& se2) {
    as::Context::current()->done();
}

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


static as::string GetPartsLandSound(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    as::string se("");
    if (p != nullptr) {
        se = p->getLandSound();
    }
    as::Context::current()->done();
    return se;
}

static void EnableSoundSignal(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_SoundSignalDisabled = false;
    }
    as::Context::current()->done();
}

static void DisableSoundSignal(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_SoundSignalDisabled = true;
    }
    as::Context::current()->done();
}

static void SetPartsMoveSpeed(s32 id, s32 parts, f32 speed) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_MoveSpeed = speed;
    }
    as::Context::current()->done();
}

static void SetPartsJumpSpeed(s32 id, s32 parts, f32 speed) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_JumpSpeed = speed;
    }
    as::Context::current()->done();
}

static void SetPartsFallAccel(s32 id, s32 parts, f32 acc) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_FallAccel = acc;
    }
    as::Context::current()->done();
}

static void JumpPartsSetting(s32 id, s32 parts, f32 count, f32 speed, f32 fallacc) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_JumpFrame = count;
        p->m_MoveSpeed = speed;
        p->m_FallAccel = fallacc;
    }
    as::Context::current()->done();
}

// FAKE: wld::Handle::get() with the handle's serial read into a local: the natives that reach
// a part's model load it before the slot's, as in script/chr_11 (docs/FAKES.md).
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

// FAKE: natives not decompiled yet. They are declared with external linkage and hidden
// visibility, with stand-in definitions from data/lto_symbols.txt (`direct`), so that the
// records below take their addresses with adrp/add as in main.
__attribute__((visibility("hidden"))) void BlendMM(s32, s32, const as::string&);
static void WaitSetupReady(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr && !p->isSetupReady()) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

__attribute__((visibility("hidden"))) void CreateFloatLocator(s32, s32, const as::string&);
__attribute__((visibility("hidden"))) void OffDecalShadow(s32, s32);
__attribute__((visibility("hidden"))) void OnDecalShadow(s32, s32);
static void SetTranslucencyRenderOrder(s32 id, s32 parts, s32 order) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (!p->isSetupReady()) {
            as::Context::running()->wait();
            return;
        }
        if (Model* model = p->m_Model.get()) {
            if (wld::base::Model* base = GetObject(model->m_Model)) {
                base->getObj()->m_TranslucencyRenderOrder = order;
            }
        }
    }
    as::Context::current()->done();
}

static void AfterReflectionDisableTexture(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (!p->isSetupReady()) {
            as::Context::running()->wait();
            return;
        }
        if (Model* model = p->m_Model.get()) {
            gfx::models::DefaultObj* obj = model->m_Model->getCurrentObj();
            if (gfx::AfterReflectionComponent* reflection = gfx::FindComponent<gfx::AfterReflectionComponent>(obj)) {
                reflection->m_Setting->m_DisableTexture = true;
            }
        }
    }
    as::Context::current()->done();
}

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

// The part `parts` of the unit's fixed data `fix`: its entries are consecutive, and the part is
// known to be among them.
static inline const data::UNITPARTSFIXDATA* FindFixParts(const data::UNITPARTSFIXDATA* fix, s32 parts) {
    while (fix->m_Id != parts) {
        fix++;
    }
    return fix;
}

static void ChangeDefence(s32 id, s32 parts, const as::string& name) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (const s32* defence = data::g_DefenceTable.Find(name.c_str())) {
            memcpy(p->m_Defence, defence, sizeof(p->m_Defence));
        }
    }
    as::Context::current()->done();
}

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

static void ChangeDefenceAttr(s32 id, s32 parts, const as::string& name) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        // Unlike ChangeDefence, the entry is taken to exist.
        const char* str = name.c_str();
        u32 hash = snd::fnd::CalcCrc32(str, 0);
        snd::fnd::StringFind<s32>& table = data::g_DefenceAttrTable;
        const s32* attr = (*snd::fnd::StringFind<s32>::Search(table.m_Sorted, table.m_Count, hash, str, 0))->m_Data;
        memcpy(p->m_DefenceAttr, attr, sizeof(p->m_DefenceAttr));
    }
    as::Context::current()->done();
}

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

__attribute__((visibility("hidden"))) as::Variable GetPartsWork(s32, s32, s32);
__attribute__((visibility("hidden"))) as::Variable GetPartsWorkString(s32, s32, s32);
static snd::VoiceHandle GetPartsWorkVoiceHandle(s32 id, s32 parts, s32 no) {
    UNITPARTS* p = GetParts(id, parts);
    snd::VoiceHandle handle;
    if (p != nullptr) {
        handle = p->m_PartsWorkVoiceHandle[no];
    }
    as::Context::current()->done();
    return handle;
}

static void SetPartsWorkVoiceHandle(s32 id, s32 parts, s32 no, const snd::VoiceHandle& vh) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_PartsWorkVoiceHandle[no] = vh;
    }
    as::Context::current()->done();
}

static void AnimeChangePoseCh(s32 id, s32 parts, s32 ch, const as::string& pose) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->changePoseCh(ch, pose.c_str(), false);
    }
    as::Context::current()->done();
}

__attribute__((visibility("hidden"))) void AnimeChangePoseDirect(s32, s32, const as::string&);
__attribute__((visibility("hidden"))) void AnimeChangePoseDirect(s32, s32, const as::string&, f32);
static void AnimeDeletePoseCh(s32 id, s32 parts, s32 ch) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->deletePoseCh(ch);
    }
    as::Context::current()->done();
}

__attribute__((visibility("hidden"))) void AnimeWaitPlayComplete(s32, s32);
__attribute__((visibility("hidden"))) void AnimeWaitPlayLoopTiming(s32, s32);
static void AnimeChangeGroup(s32 id, s32 parts, const as::string& group) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->changeGroup(group.c_str());
    }
    as::Context::current()->done();
}

static void AnimeSetTalkPoseType(s32 id, s32 type) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_TalkPose = FindPoseEntry(unit->getBodyParts(), type);
    }
    as::Context::current()->done();
}

static void AnimeSetStayPoseType(s32 id, s32 type) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->m_StayPose = FindPoseEntry(unit->getBodyParts(), type);
    }
    as::Context::current()->done();
}

__attribute__((visibility("hidden"))) bool AnimeCmpPoseType(s32, s32, s32, s32);
static void AnimeSetPoseTable(s32 id, s32 parts, const as::string& name) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_PoseTable = data::g_PoseTable.Find(name.c_str());
    }
    as::Context::current()->done();
}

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

static void AnimeGetNamePoseType(s32 id, s32 parts, s32 type, as::string& anime) {
    UNITPARTS* p = GetParts(id, parts);
    const char* name = "";
    if (p != nullptr) {
        name = FindPoseEntry(p, type);
    }
    anime = name;
    as::Context::current()->done();
}

static void AnimeGetNameCurrent(s32 id, s32 parts, as::string& anime) {
    UNITPARTS* p = GetParts(id, parts);
    const char* name = "";
    if (p != nullptr) {
        name = p->getAnimeName();
    }
    anime = name;
    as::Context::current()->done();
}

__attribute__((visibility("hidden"))) bool AnimeCmpNameCurrent(s32, s32, as::string);
// The part is looked up, but this version does nothing with the table.
static void SetPoseSoundTable(s32 id, s32 parts, const as::string& table) {
    GetParts(id, parts);
    as::Context::current()->done();
}

static s32 AnimeGetLocalFrame(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    s32 frame = 0;
    if (p != nullptr) {
        if (Model* model = GetObject(p->m_Model)) {
            gfx::ModelAnim* anim = model->m_Model->getObj()->m_AnimSet->m_Anims[0];
            if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
                frame = anim->m_FrameCtrl->m_Frame;
            }
        }
    }
    as::Context::current()->done();
    return frame;
}

__attribute__((visibility("hidden"))) void SetGfxCharge(s32, s32, bool);
__attribute__((visibility("hidden"))) void AddPartsRotate(s32, s32, f32, f32, f32);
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

static void SetPartsBlur(s32 id, s32 parts, s32 r0, s32 g0, s32 b0, s32 a0, s32 r1, s32 g1, s32 b1, s32 a1) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->m_BlurColor[0][0] = r0;
        p->m_BlurColor[0][1] = g0;
        p->m_BlurColor[0][2] = b0;
        p->m_BlurColor[0][3] = a0;
        p->m_BlurColor[1][0] = r1;
        p->m_BlurColor[1][1] = g1;
        p->m_BlurColor[1][2] = b1;
        p->m_BlurColor[1][3] = a1;
    }
    as::Context::current()->done();
}

__attribute__((visibility("hidden"))) void DisableShadow(s32, s32);
// The locator called `name` on the current render object of the part's model, created if there
// is none yet; null without a model, a render object or such a bone.
static gfx::lct::Locator* FindPartsLocator(UNITPARTS* p, const char* name) {
    if (Model* model = p->m_Model.get()) {
        if (wld::base::Model* base = GetObject(model->m_Model)) {
            if (gfx::models::DefaultObj* obj = base->getCurrentObj()) {
                return obj->m_Locators->find(name);
            }
        }
    }
    return nullptr;
}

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

__attribute__((visibility("hidden"))) void SetFollow(s32, s32, s32, s32, const as::string&, bool);
static void ClearFollow(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        ClearFollowTarget(p);
    }
    as::Context::current()->done();
}

static void MaskFromGfxFilter(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (Model* model = GetObject(p->m_Model)) {
            model->m_Model->getObj()->m_MaskFromGfxFilter = true;
        }
    }
    as::Context::current()->done();
}

static wld::chr::ChrHandle GetChrHandle(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    wld::chr::ChrHandle handle;
    if (p != nullptr) {
        if (Model* model = p->m_Model.get()) {
            handle.set(model);
        }
    }
    as::Context::current()->done();
    return handle;
}

static void SetDepthWriteTranslucentOpacity(s32 id, s32 parts, s32 opacity) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (Model* model = GetObject(p->m_Model)) {
            model->m_Model->getObj()->setDepthWriteTranslucentOpacity(opacity / 255.0f);
        }
    }
    as::Context::current()->done();
}

static void UnmaskFromGfxFilter(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        if (Model* model = GetObject(p->m_Model)) {
            model->m_Model->getObj()->m_MaskFromGfxFilter = false;
        }
    }
    as::Context::current()->done();
}

__attribute__((visibility("hidden"))) void SetBadgeColor(s32, s32, s32);
__attribute__((visibility("hidden"))) void EnableGoldColor(s32, s32);
__attribute__((visibility("hidden"))) void DisableGoldColor(s32, s32);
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

static void SetBakeFade(s32 id, s32 parts, const as::string& name, f32 bake_fade) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        const char* material = name.c_str();
        if (Model* model = p->m_Model.get()) {
            if (gfx::models::DefaultObj* obj = model->m_Model->getCurrentObj()) {
                obj->setBakeFade(material, bake_fade);
            }
        }
    }
    as::Context::current()->done();
}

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

__attribute__((visibility("hidden"))) snd::VoiceHandle PlaySE(s32, s32, const as::string&);
static void StopSoundSignal(s32 id, s32 parts, f32 fade) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->stopSoundSignal(fade);
    }
    as::Context::current()->done();
}

static void SetSoundSignalAddName(s32 id, s32 parts, const as::string& name) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->setSoundSignalAddName(name.c_str());
    }
    as::Context::current()->done();
}

static void ClearSoundSignalAddName(s32 id, s32 parts) {
    UNITPARTS* p = GetParts(id, parts);
    if (p != nullptr) {
        p->clearSoundSignalAddName();
    }
    as::Context::current()->done();
}

__attribute__((visibility("hidden"))) void JumpPartsPosition(s32, s32, f32, f32, f32, f32, s32);
__attribute__((visibility("hidden"))) void JumpPartsContinue(s32, s32);
__attribute__((visibility("hidden"))) void FallPartsPosition(s32, s32, f32, f32, f32, f32);
__attribute__((visibility("hidden"))) void MovePartsPosition(s32, s32, f32, f32, f32, f32, s32, s32);
__attribute__((visibility("hidden"))) void DivePartsPosition(s32, s32, f32, f32, f32, f32, s32, s32, s32, s32);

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
