// The script namespace `btl::audience`: natives that move and query the battle's audience
// (wld::btl::AudienceWork).

#define SND_FND_STRING_FIND_HASH_ESCAPES
#include <cmath>
#include <cstring>
#include <new>
#include <random>
#include <string>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/anim/anim_set.h"
#include "gfx/model_component.h"
#include "gfx/model_obj.h"
#include "gfx/models/default_obj.h"
#include "math/math.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/angle.h"
#include "wld/base/model.h"
#include "wld/btl/ac.h"
#include "wld/btl/audience.h"
#include "wld/btl/audience/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/effect.h"
#include "wld/btl/stage.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/data.h"
#include "wld/res/res.h"
#include "wld/system.h"
#include "wld/btl/seq_command.h"

using namespace wld::btl;
using namespace wld::btl::audience;

// Shares of the base audience count, one unit in the last place below 5%, 10% and 20% as the
// game stores them.
// The as::Context flag bit that follows a member's BATTLE_AUDIENCE_FLAG_EVTCTRL.
static const u16 CONTEXT_FLAG_EVTCTRL = 4;

static const f32 AUDIENCE_RATE_5 = 0.049999997f;
static const f32 AUDIENCE_RATE_10 = 0.099999994f;
static const f32 AUDIENCE_RATE_20 = 0.19999999f;

// The audience member that is attacking and where it stands.
static void GetAttackAudienceInfo(s32& no, f32& x, f32& y, f32& z) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    s32 attackNo = audience->m_AttackAudienceNo;
    f32 ax = audience->m_AttackAudienceX;
    f32 ay = audience->m_AttackAudienceY;
    f32 az = audience->m_AttackAudienceZ;
    no = attackNo;
    x = ax;
    y = ay;
    z = az;
    as::Context::current()->done();
}

// Does nothing in this version.
static void AcrobatNoTry() {
    as::Context::current()->done();
}


// Does nothing in this version.
static void RecoveryAP() {
    as::Context::current()->done();
}



// Makes member `no` drop an object of kind `type`.
static void FallObjectAudience(s32 no, s32 type) {
    g_BattleWork->m_Audience->fallObject(no, type);
    as::Context::current()->done();
}

// Raises the audience's target number by 5% after something fell on the stage.
static void FallObjectStage() {
    AudienceWork* audience = g_BattleWork->m_Audience;
    audience->addTargetNum(audience->m_BaseNum * AUDIENCE_RATE_5, 0.0f);
    as::Context::current()->done();
}

// Plays the sound of the audience coming in.
static void SoundEnter() {
    g_BattleWork->m_Audience->soundEnter();
    as::Context::current()->done();
}


// Plays the audience's cheer. The two times are not used.
static void SoundCheer(s32 play_frame, s32 fade_frame) {
    g_BattleWork->m_Audience->soundCheer();
    as::Context::current()->done();
}


// Plays the audience's cheer.
static void SoundCheer() {
    g_BattleWork->m_Audience->soundCheer();
    as::Context::current()->done();
}


// Plays the audience's booing.
static void SoundBooing() {
    g_BattleWork->m_Audience->soundBooing();
    as::Context::current()->done();
}


// Plays the sound of the audience running away.
static void SoundEscape() {
    g_BattleWork->m_Audience->soundEscape();
    as::Context::current()->done();
}


// Plays the audience's gasp of surprise.
static void SoundSurprise() {
    g_BattleWork->m_Audience->soundSurprise();
    as::Context::current()->done();
}


// Plays the bingo voices of `num` members.
static void SoundBingoOut(s32 num) {
    g_BattleWork->m_Audience->soundBingoOut(num, 0);
    as::Context::current()->done();
}

// Does nothing in this version.
static void SoundSleep(s32 no) {
    as::Context::current()->done();
}


// Does nothing in this version.
static void SoundZZZ(s32 no) {
    as::Context::current()->done();
}




// Plays the fever sound.
static void SoundFever() {
    g_BattleWork->m_Audience->soundFever(0);
    as::Context::current()->done();
}

// Plays the audience's cheer; the same as SoundCheer.
static void SoundCheers() {
    g_BattleWork->m_Audience->soundCheer();
    as::Context::current()->done();
}


// Plays the audience's great cheer.
static void SoundGreatCheers() {
    g_BattleWork->m_Audience->soundGreatCheers();
    as::Context::current()->done();
}


// Plays the other version of the great cheer.
static void SoundGreatCheersEx() {
    g_BattleWork->m_Audience->soundGreatCheersEx();
    as::Context::current()->done();
}


// Plays the audience's special sound. The two times are not used.
static void SoundSpecial(s32 play_frame, s32 fade_frame) {
    g_BattleWork->m_Audience->soundSpecial();
    as::Context::current()->done();
}


// Plays the audience's special sound.
static void SoundSpecial() {
    g_BattleWork->m_Audience->soundSpecial();
    as::Context::current()->done();
}


// Plays the audience's sound for a crisis.
static void SoundCrisis() {
    g_BattleWork->m_Audience->soundCrisis();
    as::Context::current()->done();
}


// Fades out the audience's murmur over `fade`.
static void SoundNoizeStopFade(f32 fade) {
    g_BattleWork->m_Audience->soundNoizeStop(fade);
    as::Context::current()->done();
}

// Does nothing in this version.
static void CaseEscape() {
    as::Context::current()->done();
}


// Lowers the audience's target number by 10% for an escape and plays the sound of members leaving.
static void CaseEscapeGood() {
    AudienceWork* audience = g_BattleWork->m_Audience;
    audience->addTargetNum(audience->m_BaseNum * -AUDIENCE_RATE_10, 0.0f);
    audience->soundEscape();
    as::Context::current()->done();
}


// Lowers the audience's target number by 20% for a bad escape.
static void CaseEscapeBad() {
    AudienceWork* audience = g_BattleWork->m_Audience;
    audience->addTargetNum(audience->m_BaseNum * -AUDIENCE_RATE_20, 0.0f);
    as::Context::current()->done();
}


// Raises the audience's target number by 5% of the base number when a part of the stage set falls.
static void CaseHaikeiSet() {
    AudienceWork* audience = g_BattleWork->m_Audience;
    audience->addTargetNum(audience->m_BaseNum * AUDIENCE_RATE_5, 0.0f);
    as::Context::current()->done();
}


// The unit that a present from the audience is thrown to.
static s32 _get_present_target_id() {
    as::Context::current()->done();
    return g_BattleWork->m_Audience->m_PresentTargetId;
}


// Takes member `no` out of the audience.
static void Delete(s32 no) {
    g_BattleWork->m_Audience->removeMember(no);
    as::Context::current()->done();
}


// Takes member `no` out of the audience; the same as Delete.
static void Remove(s32 no) {
    g_BattleWork->m_Audience->removeMember(no);
    as::Context::current()->done();
}

// Whether any of the flags `flag` (BATTLE_AUDIENCE_FLAG_*) is set for member `no`.
static bool CheckFlag(s32 no, s32 flag) {
    u32 flags = g_BattleWork->m_Audience->m_Members[no].m_Flags;
    as::Context::current()->done();
    return (flags & flag) != 0;
}


// Sets flags of member `no`. The flag for event control also applies to the script the member is
// running.
static void OnFlag(s32 no, s32 flag) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    audience->m_Members[no].m_Flags |= flag;
    if (flag & BATTLE_AUDIENCE_FLAG_EVTCTRL) {
        as::Context* context = audience->m_Members[no].m_Event.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
            context->m_Flags |= CONTEXT_FLAG_EVTCTRL;
        }
    }
    as::Context::current()->done();
}


// Clears flags of member `no`. The flag for event control is also cleared for the script the member
// is running.
static void OffFlag(s32 no, s32 flag) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    audience->m_Members[no].m_Flags &= ~flag;
    if (flag & BATTLE_AUDIENCE_FLAG_EVTCTRL) {
        as::Context* context = audience->m_Members[no].m_Event.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
            context->m_Flags &= ~CONTEXT_FLAG_EVTCTRL;
        }
    }
    as::Context::current()->done();
}

// Replaces the flags of member `no`; 0 takes the member out of the audience.
static void SetFlag(s32 no, s32 flag) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    if (flag != 0) {
        audience->m_Members[no].m_Flags = flag;
    } else {
        audience->removeMember(no);
    }
    as::Context::current()->done();
}

// Sets flags of every member that is there.
static void OnFlagAll(s32 flag) {
    AudienceMember* member = g_BattleWork->m_Audience->m_Members;
    for (s32 i = 0; i < AUDIENCE_MAX; i++, member++) {
        if (member->m_Flags & BATTLE_AUDIENCE_FLAG_ENABLE) {
            member->m_Flags |= flag;
        }
    }
    as::Context::current()->done();
}

// Clears flags of every member that is there.
static void OffFlagAll(s32 flag) {
    AudienceMember* member = g_BattleWork->m_Audience->m_Members;
    for (s32 i = 0; i < AUDIENCE_MAX; i++, member++) {
        if (member->m_Flags & BATTLE_AUDIENCE_FLAG_ENABLE) {
            member->m_Flags &= ~flag;
        }
    }
    as::Context::current()->done();
}

// Whether any of the flags `flag` of the whole audience is set.
static bool CheckBaseFlag(s32 flag) {
    u32 flags = g_BattleWork->m_Audience->m_BaseFlags;
    as::Context::current()->done();
    return (flags & flag) != 0;
}

// Sets flags of the whole audience.
static void OnBaseFlag(s32 flag) {
    g_BattleWork->m_Audience->m_BaseFlags |= flag;
    as::Context::current()->done();
}

// Clears flags of the whole audience.
static void OffBaseFlag(s32 flag) {
    g_BattleWork->m_Audience->m_BaseFlags &= ~flag;
    as::Context::current()->done();
}

// Sets the star power the audience gives for the last act.
static void SetUpDownPP(s32 num) {
    g_BattleWork->m_Audience->m_UpDownPP = num;
    as::Context::current()->done();
}

// One of member `no`'s own numbers for its script.
static f32 GetParam(s32 no, s32 index) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Params[index];
}

// Sets one of member `no`'s own numbers for its script.
static void SetParam(s32 no, s32 index, f32 val) {
    g_BattleWork->m_Audience->m_Members[no].m_Params[index] = val;
    as::Context::current()->done();
}

// Moves member `no` to a point.
static void SetPosition(s32 no, f32 x, f32 y, f32 z) {
    g_BattleWork->m_Audience->m_Members[no].m_Position = math::Vec3(x, y, z);
    as::Context::current()->done();
}

// Sets the x position of member `no`.
static void SetPosX(s32 no, f32 x) {
    math::Vec3& v = g_BattleWork->m_Audience->m_Members[no].m_Position;
    v = math::Vec3(x, v.get_y(), v.get_z());
    as::Context::current()->done();
}

// Sets the y position of member `no`.
static void SetPosY(s32 no, f32 y) {
    math::Vec3& v = g_BattleWork->m_Audience->m_Members[no].m_Position;
    v = math::Vec3(v.get_x(), y, v.get_z());
    as::Context::current()->done();
}

// Sets the z position of member `no`.
// 0x710076b780
static void SetPosZ(s32 no, f32 z) {
    math::Vec3& v = g_BattleWork->m_Audience->m_Members[no].m_Position;
    // Built on a zero vector with z inserted without set_z's lane-3 store: main keeps the
    // zero base (movi, then x, y, z inserted); Vec3(x, y, z) or set_z fold into v with z inserted.
    math::Vec3 r;
    r.set_x(v.get_x());
    r.set_y(v.get_y());
    r._v = vsetq_lane_f32(z, r._v, 2);
    v._v = r._v;
    as::Context::current()->done();
}

// Where member `no` is.
static void GetPosition(s32 no, f32& x, f32& y, f32& z) {
    AudienceMember& member = g_BattleWork->m_Audience->m_Members[no];
    x = member.m_Position.get_x();
    y = member.m_Position.get_y();
    z = member.m_Position.get_z();
    as::Context::current()->done();
}

// Where member `no` is.
static math::Vec3 GetPosition(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Position;
}

// The x position of member `no`.
static f32 GetPosX(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Position.get_x();
}

// The y position of member `no`.
static f32 GetPosY(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Position.get_y();
}

// The z position of member `no`.
static f32 GetPosZ(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Position.get_z();
}

// Sets the seat position of member `no`.
static void SetHomePosition(s32 no, f32 x, f32 y, f32 z) {
    g_BattleWork->m_Audience->m_Members[no].m_HomePosition = math::Vec3(x, y, z);
    as::Context::current()->done();
}

// The seat position of member `no`.
static void GetHomePosition(s32 no, f32& x, f32& y, f32& z) {
    AudienceMember& member = g_BattleWork->m_Audience->m_Members[no];
    x = member.m_HomePosition.get_x();
    y = member.m_HomePosition.get_y();
    z = member.m_HomePosition.get_z();
    as::Context::current()->done();
}

// Sets how far member `no` is drawn from its position.
static void SetOffsetPosition(s32 no, f32 x, f32 y, f32 z) {
    g_BattleWork->m_Audience->m_Members[no].m_OffsetPosition = math::Vec3(x, y, z);
    as::Context::current()->done();
}

// Sets how far member `no` is drawn from its position.
static void SetOffsetPosition(s32 no, const math::Vec3& pos) {
    g_BattleWork->m_Audience->m_Members[no].m_OffsetPosition = pos;
    as::Context::current()->done();
}

// How far member `no` is drawn from its position.
static void GetOffsetPosition(s32 no, f32& x, f32& y, f32& z) {
    AudienceMember& member = g_BattleWork->m_Audience->m_Members[no];
    x = member.m_OffsetPosition.get_x();
    y = member.m_OffsetPosition.get_y();
    z = member.m_OffsetPosition.get_z();
    as::Context::current()->done();
}

// How far member `no` is drawn from its position.
static math::Vec3 GetOffsetPosition(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_OffsetPosition;
}

// Sets the second offset of member `no`, kept beside the first.
static void Set_OffsetPosition(s32 no, f32 x, f32 y, f32 z) {
    g_BattleWork->m_Audience->m_Members[no].m_SubOffsetPosition = math::Vec3(x, y, z);
    as::Context::current()->done();
}

// Sets the second offset of member `no`, kept beside the first.
static void Set_OffsetPosition(s32 no, const math::Vec3& pos) {
    g_BattleWork->m_Audience->m_Members[no].m_SubOffsetPosition = pos;
    as::Context::current()->done();
}

// The second offset of member `no`.
static void Get_OffsetPosition(s32 no, f32& x, f32& y, f32& z) {
    AudienceMember& member = g_BattleWork->m_Audience->m_Members[no];
    x = member.m_SubOffsetPosition.get_x();
    y = member.m_SubOffsetPosition.get_y();
    z = member.m_SubOffsetPosition.get_z();
    as::Context::current()->done();
}

// The second offset of member `no`.
static math::Vec3 Get_OffsetPosition(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_SubOffsetPosition;
}

// Sets the rotation of member `no`.
static void SetRotate(s32 no, f32 x, f32 y, f32 z) {
    g_BattleWork->m_Audience->m_Members[no].m_Rotate = math::Vec3(x, y, z);
    as::Context::current()->done();
}

// Sets the rotation of member `no` about the y axis.
static void SetRotY(s32 no, f32 y) {
    math::Vec3& v = g_BattleWork->m_Audience->m_Members[no].m_Rotate;
    v = math::Vec3(v.get_x(), y, v.get_z());
    as::Context::current()->done();
}

// Sets the rotation of member `no`.
static void SetRotate(s32 no, const math::Vec3& rot) {
    g_BattleWork->m_Audience->m_Members[no].m_Rotate = rot;
    as::Context::current()->done();
}

// Turns member `no` further by the given angles.
static void AddRotate(s32 no, f32 x, f32 y, f32 z) {
    AudienceMember& member = g_BattleWork->m_Audience->m_Members[no];
    member.m_Rotate = math::Vec3(member.m_Rotate.get_x() + x, member.m_Rotate.get_y() + y, member.m_Rotate.get_z() + z);
    as::Context::current()->done();
}

// The rotation of member `no`.
static void GetRotate(s32 no, f32& x, f32& y, f32& z) {
    AudienceMember& member = g_BattleWork->m_Audience->m_Members[no];
    x = member.m_Rotate.get_x();
    y = member.m_Rotate.get_y();
    z = member.m_Rotate.get_z();
    as::Context::current()->done();
}

// The rotation of member `no`.
static math::Vec3 GetRotate(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Rotate;
}

// Sets the point that member `no` turns about, as an offset.
static void SetRotateOffset(s32 no, f32 x, f32 y, f32 z) {
    g_BattleWork->m_Audience->m_Members[no].m_RotateOffset = math::Vec3(x, y, z);
    as::Context::current()->done();
}

// Meant to move the point that member `no` turns about, but adds to the member's rotation angles
// instead of the old offset.
static void AddRotateOffset(s32 no, f32 x, f32 y, f32 z) {
    AudienceMember& member = g_BattleWork->m_Audience->m_Members[no];
    member.m_RotateOffset = math::Vec3(member.m_Rotate.get_x() + x, member.m_Rotate.get_y() + y, member.m_Rotate.get_z() + z);
    as::Context::current()->done();
}

// The point that member `no` turns about, as an offset.
static void GetRotateOffset(s32 no, f32& x, f32& y, f32& z) {
    AudienceMember& member = g_BattleWork->m_Audience->m_Members[no];
    x = member.m_RotateOffset.get_x();
    y = member.m_RotateOffset.get_y();
    z = member.m_RotateOffset.get_z();
    as::Context::current()->done();
}

// Sets the direction member `no` faces.
static void SetDir(s32 no, f32 dir) {
    g_BattleWork->m_Audience->m_Members[no].m_Dir = dir;
    as::Context::current()->done();
}

// The direction member `no` faces.
static f32 GetDir(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Dir;
}

// Sets how fast member `no` falls.
static void SetGravity(s32 no, f32 gravity) {
    g_BattleWork->m_Audience->m_Members[no].m_Gravity = gravity;
    as::Context::current()->done();
}

// The gravity of member `no`.
static f32 GetGravity(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Gravity;
}

// Sets how far member `no` is slanted.
static void SetSkew(s32 no, f32 x, f32 y, f32 z) {
    g_BattleWork->m_Audience->m_Members[no].m_Skew = math::Vec3(x, y, z);
    as::Context::current()->done();
}

// Sets how far member `no` is slanted.
static void SetSkew(s32 no, const math::Vec3& skew) {
    g_BattleWork->m_Audience->m_Members[no].m_Skew = skew;
    as::Context::current()->done();
}

// How far member `no` is slanted.
static void GetSkew(s32 no, f32& x, f32& y, f32& z) {
    AudienceMember& member = g_BattleWork->m_Audience->m_Members[no];
    x = member.m_Skew.get_x();
    y = member.m_Skew.get_y();
    z = member.m_Skew.get_z();
    as::Context::current()->done();
}

// How far member `no` is slanted.
static math::Vec3 GetSkew(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Skew;
}

// Sets how far member `no` is stretched.
static void SetStretch(s32 no, f32 x, f32 y, f32 z) {
    g_BattleWork->m_Audience->m_Members[no].m_Stretch = math::Vec3(x, y, z);
    as::Context::current()->done();
}

// Sets how far member `no` is stretched.
static void SetStretch(s32 no, const math::Vec3& vec) {
    g_BattleWork->m_Audience->m_Members[no].m_Stretch = vec;
    as::Context::current()->done();
}

// How far member `no` is stretched.
static void GetStretch(s32 no, f32& x, f32& y, f32& z) {
    AudienceMember& member = g_BattleWork->m_Audience->m_Members[no];
    x = member.m_Stretch.get_x();
    y = member.m_Stretch.get_y();
    z = member.m_Stretch.get_z();
    as::Context::current()->done();
}

// How far member `no` is stretched.
static math::Vec3 GetStretch(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Stretch;
}

// Sets the movement of member `no` per step.
static void SetMove(s32 no, f32 x, f32 y, f32 z) {
    g_BattleWork->m_Audience->m_Members[no].m_Move = math::Vec3(x, y, z);
    as::Context::current()->done();
}

// Sets the upward movement of member `no` per step.
static void SetMoveY(s32 no, f32 y) {
    g_BattleWork->m_Audience->m_Members[no].m_Move.set_y(y);
    as::Context::current()->done();
}

// Sets the movement of member `no` per step.
static void SetMove(s32 no, const math::Vec3& move) {
    g_BattleWork->m_Audience->m_Members[no].m_Move = move;
    as::Context::current()->done();
}

// The movement of member `no` per step.
static void GetMove(s32 no, f32& x, f32& y, f32& z) {
    AudienceMember& member = g_BattleWork->m_Audience->m_Members[no];
    x = member.m_Move.get_x();
    y = member.m_Move.get_y();
    z = member.m_Move.get_z();
    as::Context::current()->done();
}

// The movement of member `no` per step.
static math::Vec3 GetMove(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Move;
}

// The sideways movement of member `no` per step.
static f32 GetMoveX(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Move.get_x();
}

// The upward movement of member `no` per step.
static f32 GetMoveY(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Move.get_y();
}

// Sets the second movement of member `no`, kept beside the first.
static void Set_Move(s32 no, f32 x, f32 y, f32 z) {
    g_BattleWork->m_Audience->m_Members[no].m_SubMove = math::Vec3(x, y, z);
    as::Context::current()->done();
}

// Sets the upward part of the second movement of member `no`.
static void Set_MoveY(s32 no, f32 y) {
    g_BattleWork->m_Audience->m_Members[no].m_SubMove.set_y(y);
    as::Context::current()->done();
}

// Sets the second movement of member `no`, kept beside the first.
static void Set_Move(s32 no, const math::Vec3& move) {
    g_BattleWork->m_Audience->m_Members[no].m_SubMove = move;
    as::Context::current()->done();
}

// The second movement of member `no`.
static void Get_Move(s32 no, f32& x, f32& y, f32& z) {
    AudienceMember& member = g_BattleWork->m_Audience->m_Members[no];
    x = member.m_SubMove.get_x();
    y = member.m_SubMove.get_y();
    z = member.m_SubMove.get_z();
    as::Context::current()->done();
}

// The second movement of member `no`.
static math::Vec3 Get_Move(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_SubMove;
}

// Sets the frame count of member `no`'s texture animation.
static void SetPolyAnimCount(s32 no, f32 count) {
    g_BattleWork->m_Audience->m_Members[no].m_PolyAnimCount = count;
    as::Context::current()->done();
}

// The frame count of member `no`'s texture animation.
static f32 GetPolyAnimCount(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_PolyAnimCount;
}

// Lets the animations of member `no` play their sounds.
static void EnableSoundSignal(s32 no) {
    g_BattleWork->m_Audience->m_Members[no].m_SoundSignal = true;
    as::Context::current()->done();
}

// Keeps the animations of member `no` from playing their sounds.
static void DisableSoundSignal(s32 no) {
    g_BattleWork->m_Audience->m_Members[no].m_SoundSignal = false;
    as::Context::current()->done();
}


// Makes the audience celebrate, with a cheer.
static void Joy() {
    AudienceWork* audience = g_BattleWork->m_Audience;
    audience->joy(100, 0, 0, 0);
    audience->soundCheer();
    as::Context::current()->done();
}


// Makes the audience celebrate as it does in the star power tutorial, with a cheer.
static void JoySacLecture() {
    AudienceWork* audience = g_BattleWork->m_Audience;
    audience->joy(70, 30, 0, 2);
    audience->soundCheer();
    as::Context::current()->done();
}

// Adds `num` members to the audience.
static void AddNum(s32 num) {
    g_BattleWork->m_Audience->addNum(num);
    as::Context::current()->done();
}


// Takes `num` members out of the audience.
static void SubNum(s32 num) {
    g_BattleWork->m_Audience->addNum(-num);
    as::Context::current()->done();
}

// Raises the number of members the audience grows towards, by `num`, `ex_num` of them extra.
static void AddTargetNum(f32 num, f32 ex_num) {
    g_BattleWork->m_Audience->addTargetNum(num, ex_num);
    as::Context::current()->done();
}


// Makes the audience cheer at the end of a battle.
static void JoyEnding() {
    g_BattleWork->m_Audience->joyEnding(3);
    as::Context::current()->done();
}



// Lets member `no` pick a target on the player's side.
static void DetectTargetPlayer(s32 no) {
    unit::BTLUNIT* target = g_BattleWork->m_Audience->findTargetPlayer(0);
    g_BattleWork->m_Audience->m_Members[no].m_Target = target;
    as::Context::current()->done();
}


// Lets member `no` pick a target on the enemy side.
static void DetectTargetEnemy(s32 no) {
    unit::BTLUNIT* target = g_BattleWork->m_Audience->findTargetEnemy();
    g_BattleWork->m_Audience->m_Members[no].m_Target = target;
    as::Context::current()->done();
}


// The member that the Piranha Plant at seat `no` would eat.
static s32 DetectPakkunEatTarget(s32 no) {
    as::Context::current()->done();
    return g_BattleWork->m_Audience->detectPakkunEatTarget(no);
}

// Changes what member `no` is doing.
static void ChangeStatus(s32 no, s32 status) {
    g_BattleWork->m_Audience->changeStatus(no, status);
    as::Context::current()->done();
}

// What member `no` is doing.
static s32 GetStatus(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Status;
}

// What kind of character member `no` is.
static s32 GetKind(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Kind;
}

// The timer of what member `no` is doing.
static f32 GetCount(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Count;
}

// Sets the timer of what member `no` is doing.
static void SetCount(s32 no, f32 count) {
    g_BattleWork->m_Audience->m_Members[no].m_Count = count;
    as::Context::current()->done();
}

// The other member that member `no` is dealing with.
static s32 GetTargetAud(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_TargetAud;
}

// Sets the other member that member `no` is dealing with.
static void SetTargetAud(s32 no, s32 target) {
    g_BattleWork->m_Audience->m_Members[no].m_TargetAud = target;
    as::Context::current()->done();
}

// Sets for how many turns member `no` sleeps.
static void SetSleepTurn(s32 no, s32 turn) {
    g_BattleWork->m_Audience->m_Members[no].m_SleepTurn = turn;
    as::Context::current()->done();
}

// Sets for how many turns member `no` stays in its shell.
static void SetShellTurn(s32 no, s32 turn) {
    g_BattleWork->m_Audience->m_Members[no].m_ShellTurn = turn;
    as::Context::current()->done();
}

// The seat a Piranha Plant member is after.
static s32 GetPakkunDstNo(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_PakkunDstNo;
}

// Sets the seat a Piranha Plant member is after.
static void SetPakkunDstNo(s32 no, s32 target) {
    g_BattleWork->m_Audience->m_Members[no].m_PakkunDstNo = target;
    as::Context::current()->done();
}

// The number of members the audience grows or shrinks towards.
static f32 GetAudienceTargetNum() {
    as::Context::current()->done();
    return g_BattleWork->m_Audience->m_TargetNum;
}

// Raises the number of members the audience grows or shrinks towards.
static void AddAudienceTargetNum(f32 num) {
    g_BattleWork->m_Audience->m_TargetNum += num;
    as::Context::current()->done();
}

// The extra part of the audience's target number.
static f32 GetAudienceTargetExtraNum() {
    as::Context::current()->done();
    return g_BattleWork->m_Audience->m_TargetExtraNum;
}

// The base number of the audience, which its gains and losses are worked out from.
static f32 GetAudienceBaseNum() {
    as::Context::current()->done();
    return g_BattleWork->m_Audience->m_BaseNum;
}

// How many members the audience has now.
static s32 GetAudienceNum() {
    as::Context::current()->done();
    return g_BattleWork->m_Audience->m_Num;
}

// How many members the audience can have now.
static s32 GetAudienceMax() {
    as::Context::current()->done();
    return g_BattleWork->m_Audience->m_Max;
}


// How many seats the audience has in all.
static s32 GetBattleAudienceBaseNum() {
    as::Context::current()->done();
    return AUDIENCE_MAX;
}

// Sets the frame value that member `no`'s script keeps for itself.
static void SetWorkFrame(s32 no, f32 frame) {
    g_BattleWork->m_Audience->m_Members[no].m_WorkFrame = frame;
    as::Context::current()->done();
}

// The frame value that member `no`'s script keeps for itself.
static f32 GetWorkFrame(s32 no) {
    as::Context::current()->done();
    return g_BattleWork->m_Audience->m_Members[no].m_WorkFrame;
}

// Sets the counter that member `no`'s script keeps for itself.
static void SetWorkCount(s32 no, f32 count) {
    g_BattleWork->m_Audience->m_Members[no].m_WorkCount = count;
    as::Context::current()->done();
}

// The counter that member `no`'s script keeps for itself.
static f32 GetWorkCount(s32 no) {
    as::Context::current()->done();
    return g_BattleWork->m_Audience->m_Members[no].m_WorkCount;
}

// Whether the audience celebrates a level-up.
static bool IsLevelUpFever() {
    as::Context::current()->done();
    return g_BattleWork->m_Audience->m_LevelUpFever;
}


// A member that is there and not hidden or crossed out.
static bool IsExist(s32 no) {
    as::Context::current()->done();
    u32 flags = g_BattleWork->m_Audience->m_Members[no].m_Flags;
    return (flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_YAKUTATAZU | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) ==
           BATTLE_AUDIENCE_FLAG_ENABLE;
}


// The same, and not under event control.
static bool GetSysCtrl(s32 no) {
    as::Context::current()->done();
    u32 flags = g_BattleWork->m_Audience->m_Members[no].m_Flags;
    return (flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_YAKUTATAZU | BATTLE_AUDIENCE_FLAG_EVTCTRL |
                     BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) == BATTLE_AUDIENCE_FLAG_ENABLE;
}

// Which of the audience's items member `no` holds.
static s32 GetItemOnIndex(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_ItemOnIndex;
}

// Sets which of the audience's items member `no` holds.
static void SetItemOnIndex(s32 no, s32 index) {
    g_BattleWork->m_Audience->m_Members[no].m_ItemOnIndex = index;
    as::Context::current()->done();
}

// The step that member `no` has reached in what it is doing.
static s32 GetSeq(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Members[no].m_Seq;
}

// Hides member `no` whenever it is outside the picture.
static void EnableOutOfScreenCtrl(s32 no) {
    g_BattleWork->m_Audience->m_Members[no].m_OutOfScreenCtrl = true;
    as::Context::current()->done();
}

// No longer hides member `no` when it is outside the picture.
static void DisableOutOfScreenCtrl(s32 no) {
    g_BattleWork->m_Audience->m_Members[no].m_OutOfScreenCtrl = false;
    as::Context::current()->done();
}


// Clears the flags of audience item `index`, which frees it.
static void ResetItemFlag(s32 index) {
    g_BattleWork->m_Audience->m_Items[index].m_Flags = 0;
    as::Context::current()->done();
}


// Whether any of the flags `flag` of audience item `index` is set.
static bool CheckItemFlag(s32 index, s32 flag) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return (audience->m_Items[index].m_Flags & flag) != 0;
}


// Sets flags of audience item `index`.
static void OnItemFlag(s32 index, s32 flag) {
    g_BattleWork->m_Audience->m_Items[index].m_Flags |= flag;
    as::Context::current()->done();
}


// Clears flags of audience item `index`.
static void OffItemFlag(s32 index, s32 flag) {
    g_BattleWork->m_Audience->m_Items[index].m_Flags &= ~flag;
    as::Context::current()->done();
}


// The timer of audience item `index`.
static f32 GetItemCount(s32 index) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Items[index].m_Count;
}


// Sets the timer of audience item `index`.
static void SetItemCount(s32 index, f32 count) {
    g_BattleWork->m_Audience->m_Items[index].m_Count = count;
    as::Context::current()->done();
}


// The item id of audience item `index`.
static as::string GetItemNo(s32 index) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Items[index].m_ItemNo;
}


// The step that audience item `index` has reached.
static s32 GetItemSeq(s32 index) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    as::Context::current()->done();
    return audience->m_Items[index].m_Seq;
}

// Sets the moving speed of member `no`.
static void SetMoveSpeed(s32 no, f32 spd) {
    g_BattleWork->m_Audience->m_Members[no].m_MoveSpeed = spd;
    as::Context::current()->done();
}

// Sets the jump speed of member `no`.
static void SetJumpSpeed(s32 no, f32 spd) {
    g_BattleWork->m_Audience->m_Members[no].m_JumpSpeed = spd;
    as::Context::current()->done();
}

// Sets how fast member `no` speeds up while falling.
static void SetFallAccel(s32 no, f32 spd) {
    g_BattleWork->m_Audience->m_Members[no].m_FallAccel = spd;
    as::Context::current()->done();
}

// The member's model, or null while it has none.
static inline wld::base::Model* GetMemberModel(AudienceMember* member) {
    return member->m_Model.get();
}

// Seats a member that is there (and not the empty second seat of a large one): its back-facing
// wait animation, and the animation timers cleared.
// Takes the seat, not the member: the timers' loop then becomes a memset at base + no * 0x340 + 0x4a4
// (one stp), as in main.
static inline void SetSeatedPose(s32 no) {
    AudienceMember* member = &g_BattleWork->m_Audience->m_Members[no];
    if ((member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) ==
        BATTLE_AUDIENCE_FLAG_ENABLE) {
        const char* anim = member->m_Anims[AUDIENCE_POSE_WAIT_BACK];
        wld::base::Model* model;
        if (anim != nullptr && (model = GetMemberModel(member)) != nullptr) {
            // The pose's address is taken before the call (main keeps it in a callee-saved register).
            s32& anime = member->m_Anime;
            model->changeAnime(anim, 0, 0);
            anime = AUDIENCE_POSE_WAIT_BACK;
        }
        member->m_Timer = 0.0f;
        for (s32 k = 0; k < 4; k++) {
            member->m_AnimeWork[k] = 0.0f;
        }
    }
}

// Gives member `no` the item `item` to hold, up to `max` at once. Returns whether it worked.
// 0x7100765a60
static bool ItemOn(s32 no, const as::string& item, s32 max) {
    bool result = g_BattleWork->m_Audience->itemOn(no, item.c_str(), max, false);
    as::Context::current()->done();
    return result;
}

// Lets the audience react to unit `id` using Appeal.
// 0x7100766d70
static void Appeal(s32 id) {
    unit::BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        g_BattleWork->m_Audience->caseAppeal(unit);
    }
    as::Context::current()->done();
}

// Plays the voice of kind `type` of member `no`.
// 0x7100767050
static snd::VoiceHandle SoundPlay(s32 no, s32 type) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    snd::VoiceHandle handle = audience->playMemberVoice(no, type, 0.0f);
    as::Context::current()->done();
    return handle;
}

// Plays the voice of kind `type` of member `no` after `wait`.
// 0x7100767130
static snd::VoiceHandle SoundPlay(s32 no, s32 type, f32 wait) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    snd::VoiceHandle handle = audience->playMemberVoice(no, type, wait);
    as::Context::current()->done();
    return handle;
}

// Plays the sound `name` at the member, without the stage's suffix.
// 0x7100767210
static snd::VoiceHandle SoundPlay(s32 no, const as::string& name) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    snd::VoiceHandle handle = audience->playSound(&audience->m_Members[no], name.c_str(), 0.0f);
    as::Context::current()->done();
    return handle;
}

// Plays the sound `name` at member `no` after `wait`.
// 0x7100767350
static snd::VoiceHandle SoundPlay(s32 no, const as::string& name, f32 wait) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    snd::VoiceHandle handle = audience->playSound(&audience->m_Members[no], name.c_str(), wait);
    as::Context::current()->done();
    return handle;
}

// Plays the voice `name` at the member with the stage's suffix.
// 0x71007674a0
static snd::VoiceHandle SoundPlayAddAttr(s32 no, const as::string& name) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    snd::VoiceHandle handle = audience->playMemberVoice(no, name.c_str(), 0.0f);
    as::Context::current()->done();
    return handle;
}

// Stops the sound of the audience coming in.
// 0x7100767670
static void SoundEnterStop() {
    StopEnterVoice();
    as::Context::current()->done();
}

// Stops the bingo voices.
// 0x7100767db0
static void SoundBingoStop() {
    g_BattleWork->m_Audience->soundBingoStop();
    as::Context::current()->done();
}

// Stops the fever sound.
// 0x7100767f90
static void SoundFeverStop() {
    g_BattleWork->m_Audience->soundFeverStop();
    as::Context::current()->done();
}

// Fades the fever loop's slot to `volume` over `fade`.
// 0x71007680c0
static void SoundFeverSilent(f32 volume, f32 fade) {
    snd::slot::SetVolume("SE_Voice_Audience_Fever", volume, fade);
    as::Context::current()->done();
}

// True when the attacking member holds no item or a piece of trash.
// 0x7100768ab0
static s32 CheckItemType() {
    AudienceWork* audience = g_BattleWork->m_Audience;
    s32 index = audience->m_Members[audience->m_AttackAudienceNo].m_ItemOnIndex;
    const char* item = index < 0 ? "ITEM_NULL" : audience->m_Items[index].m_ItemNo;
    bool result;
    if (strcmp(item, "ITEM_NULL") == 0) {
        result = true;
    } else {
        result = wld::fld::data::GetItemData(item)->kind == wld::fld::item::ITEM_KIND_TRASH;
    }
    as::Context::current()->done();
    return result;
}

// Takes the present away and returns what it was.
// 0x7100768c10
static as::string _delete_present_item() {
    AudienceWork* audience = g_BattleWork->m_Audience;
    const char* item = audience->m_PresentItem;
    audience->m_PresentItem = "ITEM_NULL";
    as::Context::current()->done();
    return as::string(item);
}

// Gives the present to its target: into the pouch for the player's side, else as the unit's
// item when it has none.
// 0x7100769260
static as::string _get_present_item() {
    AudienceWork* audience = g_BattleWork->m_Audience;
    const char* item = audience->m_PresentItem;
    unit::BTLUNIT* target = g_BattleWork->m_Units[static_cast<u32>(audience->m_PresentTargetId)];
    if (target->m_Belong == unit::BTL_BELONG_PLAYER) {
        pouch::g_PouchData->getItem(item);
    } else if (target->m_PossessionItem == "ITEM_NULL") {
        target->m_PossessionItem = item;
    }
    as::Context::current()->done();
    return as::string(item);
}

// Seats a member of kind `kind` at seat `no`.
// 0x7100769f90
static void Entry(s32 no, s32 kind) {
    if (g_BattleWork->m_Audience->entry(no, kind, 0)) {
        SetSeatedPose(no);
    }
    as::Context::current()->done();
}

// Seats a member as Entry does, waiting until its model is there; it starts below the stage.
// 0x710076a140
static void EntryAndWait(s32 no, s32 kind) {
    as::Context* context = as::Context::current();
    s32& step = context->m_NativeWork.refInt();
    if (as::Context::current()->isFirstCall()) {
        step = 0;
    }
    if (step == 0) {
        if (!g_BattleWork->m_Audience->entry(no, kind, 0)) {
            as::Context::current()->done();
            return;
        }
        step = 1;
    } else if (step != 1) {
        as::Context::current()->wait();
        return;
    }
    g_BattleWork->m_Audience->m_Members[no].m_Position = math::Vec3(0.0f, -200.0f, 0.0f);
    AudienceMember* member = &g_BattleWork->m_Audience->m_Members[no];
    wld::base::Model* model = GetMemberModel(member);
    if (model == nullptr) {
        as::Context::current()->wait();
        return;
    }
    if ((member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) ==
        BATTLE_AUDIENCE_FLAG_ENABLE) {
        const char* anim = member->m_Anims[AUDIENCE_POSE_WAIT_BACK];
        if (anim != nullptr) {
            s32& anime = member->m_Anime;
            model->changeAnime(anim, 0, 0);
            anime = AUDIENCE_POSE_WAIT_BACK;
        }
        member->m_Timer = 0.0f;
        for (s32 k = 0; k < 4; k++) {
            member->m_AnimeWork[k] = 0.0f;
        }
    }
    as::Context::current()->done();
}

// Seats a member of kind `kind` at seat `no`, taking out whoever sits there.
// 0x710076a6b0
static void EntryForce(s32 no, s32 kind) {
    g_BattleWork->m_Audience->removeMember(no);
    if (g_BattleWork->m_Audience->entry(no, kind, 0)) {
        SetSeatedPose(no);
    }
    as::Context::current()->done();
}

// The same, the member coming in from the side.
// 0x710076a890
static void EntryForcEnter(s32 no, s32 kind) {
    g_BattleWork->m_Audience->removeMember(no);
    g_BattleWork->m_Audience->entry(no, kind, AUDIENCE_STATUS_ENTER_SIDE);
    as::Context::current()->done();
}


// The member status of SmallJumpAll's jump (not among the script's constants).
static const s32 AUDIENCE_STATUS_SMALL_JUMP = 7;
// The seats in a row of the audience.
static const s32 AUDIENCE_ROW_SEATS = 20;
// The guest member who carries the partner (PartyCarryOut, PartyCarryIn): the last guest.
static const s32 AUDIENCE_CARRY_MEMBER = AUDIENCE_MAX + AUDIENCE_GUEST_MAX - 1;

// Plays the animation `pose` (an AUDIENCE_POSE_*) on the member, again only when `force`.
// 0x710076e260
static void SetAnimPose(s32 no, s32 pose, bool force) {
    AudienceMember* member = &g_BattleWork->m_Audience->m_Members[no];
    if ((member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) ==
        BATTLE_AUDIENCE_FLAG_ENABLE) {
        const char* anim = member->m_Anims[pose];
        wld::base::Model* model;
        if (anim != nullptr && (model = GetMemberModel(member)) != nullptr) {
            if (member->m_Anime != pose || force) {
                model->changeAnime(anim, 0, 0);
            }
            member->m_Anime = pose;
        }
        member->m_Timer = 0.0f;
        for (s32 k = 0; k < 4; k++) {
            member->m_AnimeWork[k] = 0.0f;
        }
    }
    as::Context::current()->done();
}

// Plays the animation called `name` on the member (none of its kind's).
// 0x710076e400
static void SetAnimPose(s32 no, const as::string& name) {
    AudienceMember* member = &g_BattleWork->m_Audience->m_Members[no];
    const char* anim = name.c_str();
    if ((member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) ==
        BATTLE_AUDIENCE_FLAG_ENABLE) {
        wld::base::Model* model;
        if (anim != nullptr && (model = GetMemberModel(member)) != nullptr) {
            model->changeAnime(anim, 0, 0);
            member->m_Anime = -1;
        }
        member->m_Timer = 0.0f;
        for (s32 k = 0; k < 4; k++) {
            member->m_AnimeWork[k] = 0.0f;
        }
    }
    as::Context::current()->done();
}

// True once the member's animation has played out and its timer has run down.
// 0x710076e580
static bool IsAnimEnd(s32 no) {
    as::Context::current()->done();
    AudienceMember* member = &g_BattleWork->m_Audience->m_Members[no];
    wld::base::Model* model = GetMemberModel(member);
    if (model != nullptr) {
        gfx::anim::Anim* anim = model->getObj()->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr && !anim->isEnd()) {
            return false;
        }
    }
    return !(member->m_Timer > 0.0f);
}

// Lets member `no` cast a flat shadow.
// 0x710076ea30
static void EnableCastPeraShadow(s32 no) {
    wld::base::Model* model = GetMemberModel(&g_BattleWork->m_Audience->m_Members[no]);
    gfx::PeraShadowComponent* component = gfx::FindComponent<gfx::PeraShadowComponent>(model->getObj());
    if (component != nullptr) {
        component->m_CastShadow = true;
    }
    as::Context::current()->done();
}

// Keeps member `no` from casting a flat shadow.
// 0x710076eb80
static void DisableCastPeraShadow(s32 no) {
    wld::base::Model* model = GetMemberModel(&g_BattleWork->m_Audience->m_Members[no]);
    gfx::PeraShadowComponent* component = gfx::FindComponent<gfx::PeraShadowComponent>(model->getObj());
    if (component != nullptr) {
        component->m_CastShadow = false;
    }
    as::Context::current()->done();
}

// Moves the extra audience count by `num` (kept within 1000 either way), and keeps the target
// count within 0 and the audience's maximum.
// 0x710076fa30
static void NumUpDownInEvent(f32 num) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    f32 target = audience->m_TargetNum;
    f32 extra = audience->m_TargetExtraNum + num;
    audience->m_TargetExtraNum = extra;
    if (target < 0.0f) {
        target = 0.0f;
        audience->m_TargetNum = 0.0f;
    }
    if (target > static_cast<f32>(audience->m_Max)) {
        audience->m_TargetNum = static_cast<f32>(audience->m_Max);
    }
    if (extra < -1000.0f) {
        audience->m_TargetExtraNum = -1000.0f;
    } else if (extra > 1000.0f) {
        audience->m_TargetExtraNum = 1000.0f;
    }
    as::Context::current()->done();
}

// The cheer after an act (the ending cheer of kind 2 unless a stylish move succeeded, else of
// kind 3 unless one was missed), which gives the act's star power (m_UpDownPP, at most 800)
// unless Mario has no star power yet.
// 0x710076fb50
static void ActCheer() {
    AudienceWork* audience = g_BattleWork->m_Audience;
    u32 flags = audience->m_BaseFlags;
    s32 kind;
    if (!(flags & BATTLE_AUDIENCEBASE_FLAG_ACROBAT_GOOD)) {
        kind = 2;
    } else if (!(flags & BATTLE_AUDIENCEBASE_FLAG_ACROBAT_BAD)) {
        kind = 3;
    } else {
        kind = 0;
    }
    if (kind != 0) {
        s32 pp = audience->m_UpDownPP;
        if (pp > 800) {
            pp = 800;
            audience->m_UpDownPP = 800;
        }
        if (pp >= 1) {
            if (pouch::g_PouchData->maxAp == 0) {
                pp = 0;
                audience->m_UpDownPP = 0;
            } else {
                audience->m_BaseFlags = flags | BATTLE_AUDIENCEBASE_FLAG_APSRC_APPEAR_TRG;
            }
            audience->m_CheerPP = pp;
            audience->joyEnding(kind);
            if (audience->m_UpDownPP != 0) {
                g_BattleWork->m_StatusWindowAPRecovery = true;
                g_BattleWork->updateStatusWindow();
            }
        }
    }
    as::Context::current()->done();
}

// Wakes each sleeping member with a chance of `rate` in a hundred; the fever loop is played
// again when one woke.
// 0x71007700d0
static void RefleshSleepNaturalAll(s32 rate) {
    s32 woken = 0;
    AudienceMember* member = g_BattleWork->m_Audience->m_Members;
    for (s32 i = 0; i < AUDIENCE_MAX; i++, member++) {
        if ((member->m_Flags & BATTLE_AUDIENCE_FLAG_ENABLE) && member->m_Status == AUDIENCE_STATUS_SLEEP &&
            member->m_Seq == 1) {
            if (math::Randi(99) < rate) {
                woken++;
                member->m_Seq = 2;
            }
        }
    }
    // Written as the negation of "none woke or no fever voice": `woken > 0` tests `cmp #0; b.le`.
    if (!(woken <= 0 || !g_BattleWork->m_Audience->m_Sound->m_FeverVoice.isValid())) {
        g_BattleWork->m_Audience->soundFever(true);
    }
    as::Context::current()->done();
}

// The members free to react: there, not crossed out, not under event control and not the
// empty second seat of a large one.
static inline bool IsFreeMember(const AudienceMember* member) {
    return (member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_YAKUTATAZU |
                               BATTLE_AUDIENCE_FLAG_EVTCTRL | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) ==
           BATTLE_AUDIENCE_FLAG_ENABLE;
}

// Puts each free member that waits or cheers to sleep with a chance of `rate` in a hundred.
// 0x7100770270
static void AbnormalNaturalAll(s32 rate) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        AudienceMember* member = &g_BattleWork->m_Audience->m_Members[i];
        u32 status = audience->m_Members[i].m_Status;
        if (IsFreeMember(member)) {
            bool ok = false;
            if (status <= AUDIENCE_STATUS_WAIT_JUMP) {
                ok = true;
            } else {
                switch (status) {
                case AUDIENCE_STATUS_JOY_RAISE_ARM:
                case AUDIENCE_STATUS_JOY_JUMP:
                case AUDIENCE_STATUS_JOY_JUMP2:
                case AUDIENCE_STATUS_ITEMON:
                    ok = true;
                    break;
                }
            }
            if (ok && math::Randi(99) < rate) {
                g_BattleWork->m_Audience->changeStatus(i, AUDIENCE_STATUS_SLEEP);
            }
        }
    }
    as::Context::current()->done();
}

// Every free member that waits gives a small jump (status 7).
// 0x7100770420
static void SmallJumpAll() {
    AudienceWork* audience = g_BattleWork->m_Audience;
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        AudienceMember* member = &g_BattleWork->m_Audience->m_Members[i];
        if (IsFreeMember(member) && static_cast<u32>(audience->m_Members[i].m_Status) <= AUDIENCE_STATUS_WAIT_JUMP) {
            g_BattleWork->m_Audience->changeStatus(i, AUDIENCE_STATUS_SMALL_JUMP);
        }
    }
    as::Context::current()->done();
}

// Lets member `no` pick a target on the player's side, by the stricter search. Returns whether
// there is one.
// 0x71007707e0
static bool DetectTargetPlayerEx(s32 no) {
    g_BattleWork->m_Audience->m_Members[no].m_Target = g_BattleWork->m_Audience->findTargetPlayerEx(0);
    as::Context::current()->done();
    return g_BattleWork->m_Audience->m_Members[no].m_Target != nullptr;
}

// Lets member `no` pick a target on the enemy side, by the stricter search. Returns whether there
// is one.
// 0x71007708e0
static bool DetectTargetEnemyEx(s32 no) {
    // FAKE: main passes whatever w1 holds; findTargetEnemyEx ignores its argument.
    s32 unset;
    g_BattleWork->m_Audience->m_Members[no].m_Target = g_BattleWork->m_Audience->findTargetEnemyEx(unset);
    as::Context::current()->done();
    return g_BattleWork->m_Audience->m_Members[no].m_Target != nullptr;
}

// The body of `unit` as the battle's unit table has it (null when the index is not a unit).
static inline unit::UNITPARTS* GetTableBodyParts(unit::BTLUNIT* unit) {
    s32 unitId = unit->m_Id;
    s32 id = -1;
    for (unit::UNITPARTS* p = unit->m_Parts; p != nullptr; p = p->m_Next) {
        if (p->m_Attribute & unit::PARTSATTR_Body) {
            id = p->getId();
            break;
        }
    }
    unit::BTLUNIT* entry = g_BattleWork->getUnit(unitId);
    return entry != nullptr ? entry->getParts(id) : nullptr;
}

// Where the member's target is hit: its body's position plus the hit offsets scaled by its
// size, mirrored by its side's facing (the GameCube release's BtlUnit_GetHitPos).
// 0x71007709e0
static void GetTargetHitPosition(s32 no, f32& x, f32& y, f32& z) {
    unit::BTLUNIT* target = g_BattleWork->m_Audience->m_Members[no].m_Target;
    unit::UNITPARTS* parts = GetTableBodyParts(target);
    s32 face = g_BattleWork->m_Alliances[target->m_Belong].m_FaceDirection;
    if (!(parts->m_Attribute & unit::PARTSATTR_Independence)) {
        unit::BTLUNIT* owner = parts->m_Unit;
        // Both points are read in full before the sums (main loads the owner's position and the
        // offset first, then stores each sum), and the face is converted at each use.
        f32 qx = owner->m_Position.get_x();
        f32 qy = owner->m_Position.get_y();
        f32 qz = owner->m_Position.get_z();
        f32 ox = parts->m_OffsetPos.get_x();
        f32 oy = parts->m_OffsetPos.get_y();
        f32 oz = parts->m_OffsetPos.get_z();
        x = qx + ox * static_cast<f32>(owner->m_FaceDirection);
        y = qy + oy;
        z = qz + oz;
    } else {
        x = parts->m_Position.get_x();
        y = parts->m_Position.get_y();
        z = parts->m_Position.get_z();
    }
    x += parts->m_HitBaseOffset.get_x() * target->m_StatusMg * static_cast<f32>(face);
    y += parts->m_HitBaseOffset.get_y() * target->m_StatusMg;
    z += parts->m_HitBaseOffset.get_z() * target->m_StatusMg;
    x += parts->m_HitOffset.get_x() * target->m_StatusMg * static_cast<f32>(face);
    y += parts->m_HitOffset.get_y() * target->m_StatusMg;
    z += parts->m_HitOffset.get_z() * target->m_StatusMg;
    as::Context::current()->done();
}

// The turns and power of the status `type` (a STATUS_*) of the member's target.
// 0x7100770c40
static void GetTargetStatus(s32 no, s32 type, s32& turn, s32& power) {
    g_BattleWork->m_Audience->m_Members[no].m_Target->getStatus(type, &turn, &power);
    as::Context::current()->done();
}

// Whether the target of member `no` is hidden in the shadows (Vivian's Veil).
// 0x7100770d10
static bool CheckTargetShadowGuard(s32 no) {
    unit::BTLUNIT* target = g_BattleWork->m_Audience->m_Members[no].m_Target;
    as::Context::current()->done();
    return target->isShadowGuard();
}

// Whether the status `status` lets a member be made to escape: not while it escapes, sleeps,
// sings, burns or is out of its seat already.
static inline bool CanChangeToEscape(u32 status) {
    switch (status) {
    case AUDIENCE_STATUS_ESCAPE:
    case AUDIENCE_STATUS_ESCAPE_SIDE:
    case AUDIENCE_STATUS_DAMAGE_ESCAPE:
    case AUDIENCE_STATUS_SLEEP:
    case AUDIENCE_STATUS_TRANS_EVT:
    case AUDIENCE_STATUS_INTRUDE:
    case AUDIENCE_STATUS_SHELL:
    case AUDIENCE_STATUS_IGNITE:
    case AUDIENCE_STATUS_OUT_STAGE:
    case AUDIENCE_STATUS_NO_GRAVITY:
    case AUDIENCE_STATUS_AUDBALL:
        return false;
    default:
        return true;
    }
}

// The members that may escape: there, free and not BATTLE_AUDIENCE_FLAG_NO_ESCAPE, unless the
// audience has no bad events.
static inline bool IsEscapableMember(const AudienceWork* audience, const AudienceMember* member) {
    return !(audience->m_BaseFlags & BATTLE_AUDIENCEBASE_FLAG_NO_BAD_EVENT) &&
           (member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_YAKUTATAZU |
                               BATTLE_AUDIENCE_FLAG_EVTCTRL | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED |
                               BATTLE_AUDIENCE_FLAG_NO_ESCAPE)) == BATTLE_AUDIENCE_FLAG_ENABLE;
}

// Whether member `no` can be made to run away now.
// 0x71007720d0
static bool IsEscapeChangeOK(s32 no) {
    as::Context::current()->done();
    AudienceWork* audience = g_BattleWork->m_Audience;
    AudienceMember* member = &audience->m_Members[no];
    if (!IsEscapableMember(audience, member)) {
        return false;
    }
    return CanChangeToEscape(member->m_Status);
}

// BUG: true when the item in the first slot is *not* trash, the opposite of the name.
// 0x7100772ad0
static bool CheckThrowItemIsTrash() {
    s32 kind = wld::fld::data::GetItemData(g_BattleWork->m_Audience->m_Items[0].m_ItemNo)->kind;
    as::Context::current()->done();
    return kind != wld::fld::item::ITEM_KIND_TRASH;
}

// The seat `off_x` columns right of and `off_y` rows in front of seat `no` (20 a row), or -1
// off the audience.
// 0x7100772cb0
static s32 GetAudienceNoFromOffset(s32 no, s32 off_x, s32 off_y) {
    as::Context::current()->done();
    if (static_cast<u32>(no % AUDIENCE_ROW_SEATS + off_x) >= AUDIENCE_ROW_SEATS) {
        return -1;
    }
    u32 seat = off_y * -AUDIENCE_ROW_SEATS + (off_x + no);
    if (seat >= AUDIENCE_MAX) {
        return -1;
    }
    return seat;
}

// Every Puni that may escape runs off to the side, each taking one from the extra count.
// 0x7100772ea0
static void PuniAllEscape() {
    AudienceWork* audience = g_BattleWork->m_Audience;
    s32 escaped = 0;
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        AudienceMember* member = &audience->m_Members[i];
        if (IsEscapableMember(audience, member) && CanChangeToEscape(member->m_Status) &&
            member->m_Kind == AUDIENCE_KIND_PUNI) {
            audience->changeStatus(i, AUDIENCE_STATUS_ESCAPE_SIDE);
            escaped++;
            audience->m_TargetExtraNum = audience->m_TargetExtraNum - 1.0f;
        }
    }
    if (escaped > 0) {
        audience->m_BaseFlags |= AUDIENCE_BASE_FLAG_PUNI_ALL_ESCAPE;
    }
    as::Context::current()->done();
}

// The Toad in the audience carries the partner off the stage, and back on.
// 0x7100773c50
static void PartyCarryOut() {
    g_BattleWork->m_Audience->runMemberEvent(AUDIENCE_CARRY_MEMBER, true, "black_heiho",
                                             "btl_audience_kinopio_party_carry_out");
    as::Context::current()->done();
}

// Has a black Shy Guy of the audience carry the partner back in.
// 0x7100773d30
static void PartyCarryIn() {
    g_BattleWork->m_Audience->runMemberEvent(AUDIENCE_CARRY_MEMBER, true, "black_heiho",
                                             "btl_audience_kinopio_party_carry_in");
    as::Context::current()->done();
}

// The parts of the voice of Mario's and the partner's attacks on the audience by their level
// (0x7100ee01b8).
static const char* s_PartyLvSuffix[] = {"_Party_Lv1", "_Party_Lv2", "_Party_Lv3"};

// The audience member `no` is hit by an attack of `type` (1 none, 2 Mario's jump, 3 his hammer,
// 4 the partner's; others the plain damage voice): the hit effect at the attacked spot, the
// member's damage voice and the vibration with the attack's level, and the attacked member is
// marked BATTLE_AUDIENCE_FLAG_ATTACKED.
// 0x7100765c40
static void AttackAudience(s32 no, s32 type) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    s32 attackNo = audience->m_AttackAudienceNo;
    f32 x = audience->m_AttackAudienceX;
    f32 y = audience->m_AttackAudienceY + 32.0f;
    f32 z = audience->m_AttackAudienceZ;
    math::Vec3 pos(x, y, z);
    std::string voice(audience->m_Members[no].m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_Damage]);
    std::string vib("VIB_BTL_MAR_Attack");
    pouch::PouchData* save;
    switch (type) {
    case 1:
        break;
    case 2:
        effect::Entry(g_BattleWork->m_EffectManager, "hit", "Eff_CMN_BTL_Hit_Hanyou",
                      pos * wld::btl::ui::g_DispScale, 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
        save = pouch::g_PouchData;
        if (save->checkItem("ITEM_KEY_BELLOWS")) {
            save->bootsLv = 3;
            voice.append("_Jump_Lv3");
            vib.append("_Jump_Lv3");
        } else if (save->checkItem("ITEM_KEY_BOOTS_LV2")) {
            save->bootsLv = 2;
            voice.append("_Jump_Lv2");
            vib.append("_Jump_Lv2");
        } else {
            s32 lv1 = save->checkItem("ITEM_KEY_BOOTS_LV1");
            save->bootsLv = lv1 != 0;
            if (lv1 != 0) {
                voice.append("_Jump_Lv1");
                vib.append("_Jump_Lv1");
            }
        }
        g_BattleWork->m_Audience->playSound(&g_BattleWork->m_Audience->m_Members[no], voice.c_str(), 0.0f);
        g_BattleWork->m_Audience->playSound(&g_BattleWork->m_Audience->m_Members[no], vib.c_str(), 0.0f);
        break;
    case 3:
        effect::Entry(g_BattleWork->m_EffectManager, "hit", "Eff_CMN_BTL_Hit_Hanyou",
                      pos * wld::btl::ui::g_DispScale, 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
        save = pouch::g_PouchData;
        if (save->checkItem("ITEM_KEY_HAMMER_LV3")) {
            save->hammerLv = 3;
            voice.append("_Hammer_Lv3");
            vib.append("_Hammer_Lv3");
        } else if (save->checkItem("ITEM_KEY_KAITEN_HAMMER")) {
            save->hammerLv = 2;
            voice.append("_Hammer_Lv2");
            vib.append("_Hammer_Lv2");
        } else {
            s32 lv1 = save->checkItem("ITEM_KEY_HAMMER_LV1");
            save->hammerLv = lv1 != 0;
            if (lv1 != 0) {
                voice.append("_Hammer_Lv1");
                vib.append("_Hammer_Lv1");
            }
        }
        g_BattleWork->m_Audience->playSound(&g_BattleWork->m_Audience->m_Members[no], voice.c_str(), 0.0f);
        g_BattleWork->m_Audience->playSound(&g_BattleWork->m_Audience->m_Members[no], vib.c_str(), 0.0f);
        break;
    case 4: {
        effect::Entry(g_BattleWork->m_EffectManager, "hit", "Eff_CMN_BTL_Hit_Hanyou",
                      pos * wld::btl::ui::g_DispScale, 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
        s32 partyId = g_BattleWork->getPartyId(g_BattleWork->getParty()->m_Kind);
        u64 lv = pouch::g_PouchData->party[partyId].lv;
        // FAKE: keeps the sign-extended level (the optimiser makes it a zero extension after the test)
        FAKE_VALUE(lv);
        if (lv < sizeof(s_PartyLvSuffix) / sizeof(s_PartyLvSuffix[0])) {
            voice.append(s_PartyLvSuffix[lv]);
            vib.append(s_PartyLvSuffix[lv]);
        }
        g_BattleWork->m_Audience->playSound(&g_BattleWork->m_Audience->m_Members[no], voice.c_str(), 0.0f);
        g_BattleWork->m_Audience->playSound(&g_BattleWork->m_Audience->m_Members[no], vib.c_str(), 0.0f);
        break;
    }
    default:
        effect::Entry(g_BattleWork->m_EffectManager, "hit", "Eff_CMN_BTL_Hit_Hanyou",
                      pos * wld::btl::ui::g_DispScale, 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
        g_BattleWork->m_Audience->playMemberVoice(no, AUDIENCE_SOUND_TYPE_Damage, 0.0f);
        break;
    }
    g_BattleWork->m_Audience->m_Members[attackNo].m_Flags |= BATTLE_AUDIENCE_FLAG_ATTACKED;
    as::Context::current()->done();
}

// Counts the action command's result `result` (-1 a failure) in the battle's record and tells
// the action command of the weapon `weapon`.
// 0x7100766310
static void DeclareACResult(const as::string& weapon, s32 result) {
    data::WEAPON* data = data::GetWeapon(weapon.c_str());
    BattleWork* work = g_BattleWork;
    s32 success;
    // Both counters stop at 200; the increment is shared by the two branches.
    s32* count;
    if (result != -1) {
        success = 1;
        count = &work->m_SuccessCountAC;
        if (static_cast<u32>(*count) < 200) {
        } else {
            goto done;
        }
    } else {
        success = 0;
        count = &work->m_FailedCountAC;
        if (static_cast<u32>(*count) >= 200) {
            goto done;
        }
    }
    (*count)++;
done:
    work->m_SacFrankliACResult = success;
    BattleActionCommandDeclareACResult(work->m_AC, data, result);
    as::Context::current()->done();
}

// The members that react to a stylish move: free, waiting and holding no item.
static inline s32 CountAcrobatAudience(AudienceWork* audience) {
    s32 count = 0;
    s64 i = 0;
    AudienceMember* member = audience->m_Members;
    while (i < AUDIENCE_MAX) {
        bool counted = false;
        if (IsFreeMember(member) && member->m_ItemOnIndex == -1) {
            counted = static_cast<u32>(member->m_Status) <= AUDIENCE_STATUS_WAIT_JUMP;
        }
        count += counted;
        member++;
        i++;
    }
    return count;
}

// A stylish move of the weapon `weapon` by the script's unit succeeded: the AP report takes the
// weapon's stylish values, the waiting audience cheers, and the stylish mark is shown by the
// unit, offset by (x, y, z).
// FAKE: always_inline, so that it is inlined at every use, as in main.
static inline __attribute__((always_inline)) void DeclareAcrobat(const as::string& weapon, const math::Vec3* offset) {
    as::Context* ctx = as::Context::current();
    data::WEAPON* data = data::g_WeaponTable.Find(weapon.c_str());
    unit::BTLUNIT* unit = g_BattleWork->getUnit(ctx->m_BattleUnitId);
    if (unit == nullptr) {
        return;
    }
    math::Vec3 pos;
    pos = unit->m_Position;
    AudienceApInfoReport* report = &g_BattleWork->m_Audience->m_ApInfoReport;
    report->m_AcrobatRate = data->m_AcrobatRate;
    report->m_AcrobatBonus = data->m_AcrobatBonus;
    report->m_Count = data->m_AcrobatCount;
    AudienceWork* audience = g_BattleWork->m_Audience;
    if (CountAcrobatAudience(audience) != 0) {
        audience->joy(0, 100, 0, 1);
        audience->soundCheer();
    }
    audience->m_ActReactionNum = audience->m_ActReactionNum < 5 ? audience->m_ActReactionNum + 1 : 5;
    audience->m_BaseFlags |= BATTLE_AUDIENCEBASE_FLAG_ACROBAT_GOOD;
    pos.set_y(pos.get_y() + static_cast<f32>(unit->m_Height));
    pos.set_x(pos.get_x() + static_cast<f32>(unit->m_Width / 2));
    if (offset != nullptr) {
        pos = *offset + pos;
    }
    if (pos.get_x() > 150.0f) {
        pos.set_x(150.0f);
    }
    wld::btl::ui::UIAC* uiAC = g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIAC>();
    uiAC->showSuccess(9, pos.get_x(), pos.get_y(), pos.get_z());
}

// Tells the audience that a stylish move of the attack `weapon` succeeded.
// 0x7100766490
static void DeclareAcrobatSuccess(const as::string& weapon) {
    DeclareAcrobat(weapon, nullptr);
    as::Context::current()->done();
}

// Tells the audience that a stylish move of the attack `weapon` succeeded, with its effect shown at
// an offset from the unit.
// 0x7100766770
static void DeclareAcrobatSuccessOffset(const as::string& weapon, f32 x, f32 y, f32 z) {
    as::Context* ctx = as::Context::current();
    data::WEAPON* data = data::g_WeaponTable.Find(weapon.c_str());
    unit::BTLUNIT* unit = g_BattleWork->getUnit(ctx->m_BattleUnitId);
    if (unit != nullptr) {
        typedef f32 v2f32 __attribute__((vector_size(8)));
        union V2Bits {
            v2f32 v;
            u64 u;
        };
        V2Bits zv = {{z, 0.0f}};
        // FAKE: the annotation hides `zv.u` from the optimiser.
        zv.u = __builtin_annotation(zv.u, "fake");
        math::Vec3 pos;
        pos = unit->m_Position;
        AudienceApInfoReport* report = &g_BattleWork->m_Audience->m_ApInfoReport;
        report->m_AcrobatRate = data->m_AcrobatRate;
        report->m_AcrobatBonus = data->m_AcrobatBonus;
        report->m_Count = data->m_AcrobatCount;
        AudienceWork* audience = g_BattleWork->m_Audience;
        s32 cnt = CountAcrobatAudience(audience);
        V2Bits xy = {{x, y}};
        // FAKE: the annotation hides `xy.u` from the optimiser.
        xy.u = __builtin_annotation(xy.u, "fake");
        math::Vec3 offset;
        offset._v = __builtin_shufflevector(xy.v, zv.v, 0, 1, 2, 3);
        if (cnt != 0) {
            audience->joy(0, 100, 0, 1);
            audience->soundCheer();
        }
        audience->m_ActReactionNum = audience->m_ActReactionNum < 5 ? audience->m_ActReactionNum + 1 : 5;
        audience->m_BaseFlags |= BATTLE_AUDIENCEBASE_FLAG_ACROBAT_GOOD;
        pos.set_y(pos.get_y() + static_cast<f32>(unit->m_Height));
        pos.set_x(pos.get_x() + static_cast<f32>(unit->m_Width / 2));
        pos = offset + pos;
        if (pos.get_x() > 150.0f) {
            pos.set_x(150.0f);
        }
        wld::btl::ui::UIAC* uiAC = g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIAC>();
        uiAC->showSuccess(9, pos.get_x(), pos.get_y(), pos.get_z());
    }
    as::Context::current()->done();
}

// A stylish move of the script's unit was missed: the waiting audience boos.
// 0x7100766a80
static void DeclareAcrobatMiss(const as::string& weapon) {
    s32 unitId = as::Context::running()->m_BattleUnitId;
    if (g_BattleWork->getUnit(unitId) != nullptr) {
        AudienceWork* audience = g_BattleWork->m_Audience;
        if (CountAcrobatAudience(audience) != 0) {
            audience->joy(100, 0, 0, 0);
        }
        audience->m_BaseFlags |= BATTLE_AUDIENCEBASE_FLAG_ACROBAT_BAD;
    }
    as::Context::current()->done();
}

// The field clock's step this frame.
static inline f32 FrameStep() {
    return pouch::g_PouchData->fieldTimeStep;
}

// A jump of the member to (x, y, z) in `frame` frames starting up at `speed`, the gravity worked
// out to land there.
// 0x710076ecd0
static void JumpPositionFirstSp(s32 no, f32 x, f32 y, f32 z, f32 frame, f32 speed) {
    AudienceWork* aud = g_BattleWork->m_Audience;
    as::Manager* mgr = as::g_Manager;
    AudienceMember* member = &aud->m_Members[no];
    if (mgr->getCurrentContext()->isFirstCall()) {
        f32 fs = frame * speed;
        member->m_MoveEndX = x;
        member->m_MoveEndY = y;
        member->m_MoveEndZ = z;
        member->m_WorkCount = frame;
        member->m_WorkFrame = frame;
        f32 vx = (x - member->m_Position.get_x()) / frame;
        f32 rise = (y - member->m_Position.get_y()) - fs;
        f32 vz = (z - member->m_Position.get_z()) / frame;
        member->m_MoveDelta = math::Vec3(vx, speed, vz);
        member->m_MoveGravity = (rise + rise) / (frame * frame);
    }
    f32 step = FrameStep();
    f32 count;
    if (step > 0.0f) {
        do {
            f32 t = std::fmin(step, 1.0f);
            math::Vec3 pos = member->m_Position;
            math::Vec3 delta = member->m_MoveDelta;
            f32 dx = t * delta.get_x();
            f32 dy = t * delta.get_y();
            f32 dz = t * delta.get_z();
            delta.set_y(delta.get_y() + t * member->m_MoveGravity);
            f32 nx = pos.get_x() + dx;
            f32 ny = pos.get_y() + dy;
            f32 nz = pos.get_z() + dz;
            member->m_MoveDelta._v = delta._v;
            g_BattleWork->m_Audience->m_Members[no].m_Position = math::Vec3(nx, ny, nz);
            count = member->m_WorkCount - t;
            member->m_WorkCount = count;
            if (count <= 0.0f) {
                break;
            }
            step -= t;
        } while (step > 0.0f);
    } else {
        count = member->m_WorkCount;
    }
    if (count <= 0.0f) {
        AudienceMember& target = g_BattleWork->m_Audience->m_Members[no];
        target.m_Position = math::Vec3(member->m_MoveEndX, member->m_MoveEndY, member->m_MoveEndZ);
        as::Context::current()->done();
        return;
    }
    as::Context::running()->wait();
}

// A jump of the member to (x, y, z) in `frame` frames under the gravity `g`, the first speed
// worked out to land there.
// 0x710076f9f0
static void JumpPositionGravity(s32 no, f32 x, f32 y, f32 z, f32 frame, f32 g) {
    // Main reads as::g_Manager after the audience and before indexing the member (the
    // Context::current() inline), so the manager is read here first.
    AudienceWork* aud = g_BattleWork->m_Audience;
    as::Manager* mgr = as::g_Manager;
    AudienceMember* member = &aud->m_Members[no];
    if (mgr->getCurrentContext()->isFirstCall()) {
        f32 dx = x - member->m_Position.get_x();
        f32 dy = y - member->m_Position.get_y();
        f32 vy = dy / frame + g * -0.5f * frame;
        math::Vec3 delta;
        delta.set_x(dx / frame);
        f32 dz = z - member->m_Position.get_z();
        delta.set_y(vy);
        delta.set_z(dz / frame);
        member->m_MoveEndX = x;
        member->m_MoveEndY = y;
        member->m_MoveEndZ = z;
        member->m_MoveGravity = g;
        member->m_WorkCount = frame;
        member->m_MoveDelta = delta;
        member->m_WorkFrame = frame;
    }
    f32 step = FrameStep();
    f32 count;
    if (step > 0.0f) {
        do {
            // The step is capped by a test of the frame count, not of the step (as main has it).
            f32 t = frame < 1.0f ? step : 1.0f;
            math::Vec3 pos = member->m_Position;
            math::Vec3 delta = member->m_MoveDelta;
            f32 dx = t * delta.get_x();
            f32 dy = t * delta.get_y();
            f32 dz = t * delta.get_z();
            delta.set_y(delta.get_y() + t * member->m_MoveGravity);
            f32 nx = pos.get_x() + dx;
            f32 ny = pos.get_y() + dy;
            f32 nz = pos.get_z() + dz;
            // The whole vector is stored back (Vec3's operator= would clear w), after the adds.
            member->m_MoveDelta._v = delta._v;
            g_BattleWork->m_Audience->m_Members[no].m_Position = math::Vec3(nx, ny, nz);
            count = member->m_WorkCount - t;
            member->m_WorkCount = count;
            if (count <= 0.0f) {
                break;
            }
            step -= t;
        } while (step > 0.0f);
    } else {
        count = member->m_WorkCount;
    }
    if (count <= 0.0f) {
        AudienceMember& target = g_BattleWork->m_Audience->m_Members[no];
        target.m_Position = math::Vec3(member->m_MoveEndX, member->m_MoveEndY, member->m_MoveEndZ);
        as::Context::current()->done();
        return;
    }
    as::Context::current()->wait();
}

// Turns the member right (90) or left (270) for a move by `dx`.
static inline void FaceMoveX(AudienceMember* member, f32 dx) {
    if (dx > 0.0f) {
        member->m_Dir = 90.0f;
    } else if (dx < 0.0f) {
        member->m_Dir = 270.0f;
    }
}

// Moves the member to (x, y, z) over `frame` frames with the interpolation `type`.
// 0x710076fd20
static void MovePositionFrame(s32 no, f32 x, f32 y, f32 z, s32 type, f32 frame) {
    AudienceMember* member = &g_BattleWork->m_Audience->m_Members[no];
    if (as::Context::running()->isFirstCall()) {
        math::Vec3 pos = member->m_Position;
        member->m_MoveEndX = x;
        member->m_MoveEndY = y;
        member->m_MoveEndZ = z;
        member->m_MoveStartX = pos.get_x();
        member->m_MoveStartY = pos.get_y();
        member->m_MoveStartZ = pos.get_z();
        member->m_MoveType = type;
        member->m_WorkCount = frame;
        member->m_WorkFrame = frame;
    }
    FaceMoveX(member, member->m_MoveEndX - member->m_MoveStartX);
    f32 px = IntplValue(member->m_MoveStartX, member->m_MoveEndX, member->m_MoveType,
                        static_cast<s32>(member->m_WorkFrame - member->m_WorkCount),
                        static_cast<s32>(member->m_WorkFrame), false);
    s32 typeY = member->m_MoveType;
    f32 py = IntplValue(member->m_MoveStartY, member->m_MoveEndY, typeY,
                        static_cast<s32>(member->m_WorkFrame - member->m_WorkCount),
                        static_cast<s32>(member->m_WorkFrame), false);
    s32 typeZ = member->m_MoveType;
    f32 pz = IntplValue(member->m_MoveStartZ, member->m_MoveEndZ, typeZ,
                        static_cast<s32>(member->m_WorkFrame - member->m_WorkCount),
                        static_cast<s32>(member->m_WorkFrame), false);
    g_BattleWork->m_Audience->m_Members[no].m_Position = math::Vec3(px, py, pz);
    member->m_WorkCount -= FrameStep();
    if (!(member->m_WorkCount <= 0.0f)) {
        as::Context::current()->wait();
        return;
    }
    g_BattleWork->m_Audience->m_Members[no].m_Position = math::Vec3(member->m_MoveEndX, member->m_MoveEndY, member->m_MoveEndZ);
    as::Context::current()->done();
}

// Moves the member to (x, y, z) at `speed` a frame.
// 0x7100770060
static void MovePositionSpeed(s32 no, f32 x, f32 y, f32 z, f32 speed) {
    // The manager is read before the member is indexed, as main has it (as JumpPositionGravity).
    AudienceWork* aud = g_BattleWork->m_Audience;
    as::Manager* mgr = as::g_Manager;
    AudienceMember* member = &aud->m_Members[no];
    if (mgr->getCurrentContext()->isFirstCall()) {
        member->m_MoveEndX = x;
        member->m_MoveEndY = y;
        member->m_MoveEndZ = z;
        f32 dx = x - member->m_Position.get_x();
        f32 dy = y - member->m_Position.get_y();
        f32 dz = z - member->m_Position.get_z();
        f32 distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        f32 frames = static_cast<f32>(static_cast<s32>(distance / speed));
        // x is worked out before the delta is read (main's ldr q comes after it).
        f32 vx = dx != 0.0f ? (dx / distance) * speed : 0.0f;
        math::Vec3 delta = member->m_MoveDelta;
        delta.set_x(vx);
        delta.set_y(dy != 0.0f ? (dy / distance) * speed : 0.0f);
        if (dz != 0.0f) {
            delta.set_z((dz / distance) * speed);
        } else {
            delta.set_z(0.0f);
        }
        // Stored whole; Vec3's operator= would rebuild the lanes.
        member->m_MoveDelta._v = delta._v;
        member->m_WorkCount = frames;
        member->m_WorkFrame = frames;
    }
    FaceMoveX(member, member->m_MoveDelta.get_x());
    f32 step = FrameStep();
    while (step > 0.0f) {
        f32 t = std::fmin(step, 1.0f);
        math::Vec3 delta = member->m_MoveDelta;
        math::Vec3 pos = member->m_Position;
        // Updated lane by lane on the copy: a Vec3 built from the sums lets VectorCombine
        // split the position load into three scalar loads; main keeps the ldr q.
        pos.set_x(pos.get_x() + t * delta.get_x());
        pos.set_y(pos.get_y() + t * delta.get_y());
        pos.set_z(pos.get_z() + t * delta.get_z());
        g_BattleWork->m_Audience->m_Members[no].m_Position = pos;
        f32 count = member->m_WorkCount;
        if (count > 0.0f) {
            count -= t;
            member->m_WorkCount = count;
            if (count < 0.0f) {
                member->m_WorkCount = 0.0f;
                break;
            }
        } else if (count < 0.0f) {
            count += t;
            member->m_WorkCount = count;
            if (count > 0.0f) {
                member->m_WorkCount = 0.0f;
                break;
            }
        }
        step -= t;
    }
    if (member->m_WorkCount != 0.0f) {
        as::Context::current()->wait();
        return;
    }
    AudienceMember& target = g_BattleWork->m_Audience->m_Members[no];
    target.m_Position = math::Vec3(member->m_MoveEndX, member->m_MoveEndY, member->m_MoveEndZ);
    as::Context::current()->done();
}

// Sets up a move of the member from where it is to (ex, ey, ez): the direction, the length, the
// facing.
static inline f32 StartMemberMove(AudienceMember* member, f32 ex, f32 ey, f32 ez) {
    // The copy lane by lane (what operator= does): main's pre-RA order of the lane-3 zero.
    math::Vec3 pos(member->m_Position);
    member->m_MoveTrack.m_Position.set_x(pos.get_x());
    member->m_MoveTrack.m_Position.set_y(pos.get_y());
    member->m_MoveTrack.m_Position.set_z(pos.get_z());
    member->m_MoveTrack.m_Target = math::Vec3(ex, ey, ez);
    f32 dx = ex - pos.get_x();
    f32 dz = ez - pos.get_z();
    member->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
    return std::sqrt(dx * dx + dz * dz);
}

// The member jumps to (ex, ey, ez) in `count` frames (0: at its move speed) under its fall
// acceleration.
// 0x7100774a70
static void JumpPosition(s32 no, f32 ex, f32 ey, f32 ez, f32 count) {
    AudienceMember* member = &g_BattleWork->m_Audience->m_Members[no];
    if (as::Context::running()->isFirstCall()) {
        member->m_MoveMode = unit::MOVEMODE_MOVE;
        if (count != 0.0f) {
            member->m_MoveFrame = count;
        }
        math::Vec3 pos = member->m_Position;
        member->m_MoveTrack.m_Start = pos;
        member->m_MoveTrack.m_Position = pos;
        member->m_MoveTrack.m_Target = math::Vec3(ex, ey, ez);
        f32 dx = ex - pos.get_x();
        f32 dz = ez - pos.get_z();
        member->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
        f32 distance = std::sqrt(dx * dx + dz * dz);
        f32& rest = member->m_MoveDistance;
        if (dx >= 0.0f) {
            member->m_MoveDirection = 1;
        } else if (dx < 0.0f) {
            member->m_MoveDirection = -1;
        }
        f32 frame = member->m_MoveFrame;
        f32 speed;
        f32 moved;
        if (!(frame != 0.0f)) {
            speed = member->m_MoveSpeed;
            frame = distance / speed;
            member->m_MoveFrame = frame;
            moved = speed * frame;
        } else {
            speed = distance / frame;
            moved = frame * speed;
            member->m_MoveSpeed = speed;
        }
        rest = distance - moved;
        if (frame == 0.0f) {
            as::Context::current()->done();
            return;
        }
        member->m_JumpSpeed = (ey - pos.get_y()) / frame + frame * member->m_FallAccel * 0.5f;
        member->m_MoveSpeed = speed + rest / frame;
    }
    f32 step = FrameStep();
    math::Vec3& mpos = member->m_MoveTrack.m_Position;
    if (step > 0.0f) {
        f32 frame;
        do {
            f32 t = std::fmin(step, 1.0f);
            f32 speedY = member->m_JumpSpeed;
            f32 y = mpos.get_y() + speedY * t;
            mpos.set_y(y);
            speedY -= t * member->m_FallAccel;
            member->m_JumpSpeed = speedY;
            if (speedY < 0.0f && y < member->m_MoveTrack.m_Target.get_y()) {
                mpos.set_y(member->m_MoveTrack.m_Target.get_y());
            }
            f32 x = mpos.get_x();
            f32 z = mpos.get_z();
            MovePos(t * member->m_MoveSpeed, member->m_MoveAngle, &x, &z);
            mpos.set_x(x);
            mpos.set_z(z);
            frame = member->m_MoveFrame - t;
            member->m_MoveFrame = frame;
            if (frame <= 0.0f) {
                break;
            }
            step -= t;
        } while (step > 0.0f);
    }
    member->m_Position = mpos;
    if (!(member->m_MoveFrame <= 0.0f)) {
        as::Context::running()->wait();
        return;
    }
    member->m_Position = member->m_MoveTrack.m_Target;
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

// The member's jump goes on from where it is until it lands: on the audience's area beyond the
// stage's depth, else on the floor.
// 0x7100774680
static void JumpContinue(s32 no) {
    AudienceMember* member = &g_BattleWork->m_Audience->m_Members[no];
    if (as::Context::running()->isFirstCall()) {
        member->m_MoveMode = unit::MOVEMODE_MOVE;
        member->m_MoveTrack.m_Position = member->m_Position;
    }
    f32 step = FrameStep();
    // The height is read from the position kept from the last step (ranks the jump speed's load
    // first in the step).
    math::Vec3 pos = member->m_MoveTrack.m_Position;
    while (step > 0.0f) {
        while (true) {
            f32 t = std::fmin(step, 1.0f);
            f32 speedY = member->m_JumpSpeed;
            member->m_MoveTrack.m_Position.set_y(pos.get_y() + speedY * t);
            member->m_JumpSpeed = speedY - t * member->m_FallAccel;
            f32 x = member->m_MoveTrack.m_Position.get_x();
            f32 z = member->m_MoveTrack.m_Position.get_z();
            MovePos(t * member->m_MoveSpeed, member->m_MoveAngle, &x, &z);
            member->m_MoveTrack.m_Position.set_x(x);
            member->m_MoveTrack.m_Position.set_z(z);
            StageData* stage = g_BattleWork->m_StageData;
            f32 floor = stage->m_Depth >= z ? 0.0f : stage->m_AudienceAreaHeight;
            if (member->m_MoveTrack.m_Position.get_y() < floor) {
                member->m_MoveTrack.m_Position.set_y(floor);
                // FAKE: copied as a vector and z set again; operator= is rebuilt from the scalars
                member->m_Position._v = member->m_MoveTrack.m_Position._v;
                member->m_Position.set_z(z);
                as::Context::current()->end(as::NATIVE_SUSPEND);
                return;
            }
            pos = member->m_MoveTrack.m_Position;
            step -= t;
            if (!(step > 0.0f)) {
                break;
            }
        }
    }
    member->m_Position = member->m_MoveTrack.m_Position;
    as::Context::running()->wait();
}

// The member walks to (ex, ey, ez) in `count` frames (0: at its move speed).
// 0x7100774ed0
static void MovePosition(s32 no, f32 ex, f32 ey, f32 ez, f32 count) {
    AudienceMember* member = &g_BattleWork->m_Audience->m_Members[no];
    if (as::Context::running()->isFirstCall()) {
        member->m_MoveFrame = count;
        member->m_MoveMode = unit::MOVEMODE_MOVE;
        // StartMemberMove written out: with its own dx beside this one, the two values get
        // split registers and a copy around sqrtf's cold call; one dx stays in s8.
        math::Vec3 pos = member->m_Position;
        member->m_MoveTrack.m_Position = pos;
        member->m_MoveTrack.m_Target = math::Vec3(ex, ey, ez);
        f32 dx = ex - pos.get_x();
        f32 dz = ez - pos.get_z();
        member->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
        f32 distance = std::sqrt(dx * dx + dz * dz);
        member->m_MoveDistance = distance;
        if (dx > 0.0f) {
            member->m_MoveDirection = 1;
        } else if (dx < 0.0f) {
            member->m_MoveDirection = -1;
        }
        if (member->m_MoveFrame != 0.0f) {
            member->m_MoveSpeed = distance / member->m_MoveFrame;
        } else {
            f32 speed = member->m_MoveSpeed;
            f32 frame = distance / speed;
            frame = frame != 0.0f ? frame : 1.0f;
            member->m_MoveFrame = frame;
            member->m_MoveSpeed = speed + (distance - speed * frame) / frame;
        }
    }
    f32 step = FrameStep();
    if (step > 0.0f) {
        do {
            f32 t = std::fmin(step, 1.0f);
            f32 x = member->m_MoveTrack.m_Position.get_x();
            f32 z = member->m_MoveTrack.m_Position.get_z();
            MovePos(t * member->m_MoveSpeed, member->m_MoveAngle, &x, &z);
            math::Vec3 pos = member->m_MoveTrack.m_Position;
            member->m_MoveFrame -= t;
            bool more = !(member->m_MoveFrame <= 0.0f);
            if (more) {
                step -= t;
            }
            pos.set_x(x);
            pos.set_z(z);
            member->m_MoveTrack.m_Position = pos;
            if (!more) {
                break;
            }
        } while (step > 0.0f);
    }
    member->m_Position = member->m_MoveTrack.m_Position;
    if (member->m_MoveFrame <= 0.0f) {
        member->m_Position = member->m_MoveTrack.m_Target;
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    as::Context::current()->wait();
}

// The battle's system unit (UNITKIND_NPC_SYSTEM), which the audience's attacks come from.
static inline unit::BTLUNIT* FindSystemUnit() {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && unit->m_Kind == "UNITKIND_NPC_SYSTEM") {
            return unit;
        }
    }
    return nullptr;
}

// The entry `index` of the unit's data table, an integer 0 for none.
static inline unit::UnitWork DataWork(unit::BTLUNIT* unit, s32 index) {
    const data::BATTLEDATA* entry = unit->m_DataTable;
    if (entry != nullptr) {
        for (; entry->m_Index != 0; entry++) {
            if (entry->m_Index == index) {
                return entry->m_Data;
            }
        }
    }
    return unit::UnitWork();
}

// The present hits its target with the present's weapon; when that knocks out Mario or the
// partner, the enemies not kept from acting run their reaction event, and the audience boos.
// 0x7100768d00
static void _damage(const as::string& se) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    unit::BTLUNIT* target = g_BattleWork->m_Units[static_cast<u32>(audience->m_PresentTargetId)];
    unit::UNITPARTS* body = target->findBodyParts();
    data::WEAPON* weapon = &audience->m_PresentWeapon;
    ACWork* ac = g_BattleWork->m_AC;
    ac->m_ResultACDefence = 0;
    ac->m_GuardInputCount = 0;
    ac->m_GuardInputTime = 0;
    memset(&ac->m_GuardInput, 0, sizeof(ac->m_GuardInput));
    s32 result = BattleCheckDamage(FindSystemUnit(), target, body, weapon, 0x100);
    if (result == 0x13 && (target->m_KindId == unit::KIND_ID_MARIO || target->m_KindId == unit::KIND_ID_PARTY)) {
        // `power` outlives the loop body and `turn` ends before `data`, so main gives `turn` and
        // `data` one stack slot ([sp]) and `power` its own ([x29, #-4]).
        s32 power;
        for (s32 i = 0; i < UNIT_MAX; i++) {
            unit::BTLUNIT* enemy = g_BattleWork->m_Units[i];
            if (enemy == nullptr || enemy->m_KindId != 1) {
                continue;
            }
            // A reaction that is already running is left alone.
            {
                s32 turn;
                enemy->getStatus(0x1b, &turn, &power);
                if (turn != 0) {
                    continue;
                }
            }
            as::Context* attack = as::ContextHandle(enemy->m_AttackEventContext.get()).get();
            if (attack != nullptr && attack->m_State == as::Context::STATE_RUNNING) {
                continue;
            }
            as::Context* damage = as::ContextHandle(enemy->m_DamageEventContext.get()).get();
            if (damage != nullptr && damage->m_State == as::Context::STATE_RUNNING) {
                continue;
            }
            unit::UnitWork data = unit::FindUnitData(enemy, 0x3e);
            if (data.getInt() == 0) {
                continue;
            }
            wld::res::ResHandle& script = enemy->m_ScriptRes;
            s64 reaction = data.getEventFunc();
            as::ContextHandle handle = unit::RunUnitEvent(script, enemy->m_UnitData->m_ScriptName,
                                                          enemy->m_Id, "enemy_reaction_event",
                                                          reinterpret_cast<const char*>(reaction), 0);
            if (handle.get() != nullptr) {
                handle.get()->m_BattleUnitId = enemy->m_Id;
                enemy->m_AttackEventContext = handle;
            }
            g_BattleWork->m_BattleFlags |= 0x20000000;
        }
        g_BattleWork->m_Audience->soundBooing();
    }
    as::Context::current()->done();
}

// Shows the "got the item" message for the present and waits SYS_MSG_AUD_GET_ITEM_DISP_FRAME
// frames of the battle data, or until the message is closed.
// 0x71007693c0
static void _get_item_announce() {
    as::Context* context = as::Context::current();
    f32& timer = context->m_NativeWorks[0].refFloat();
    if (as::Context::current()->isFirstCall()) {
        const data::ParamData* param = static_cast<const data::ParamData*>(
            data::g_ParamDataRes.getAs<wld::res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
        data::g_ParamDataRes.getAs<wld::res::ResElf>()->getSymbol("wld::btl::data::s_DataNum");
        while (param->m_Name == nullptr || std::strcmp(param->m_Name, "SYS_MSG_AUD_GET_ITEM_DISP_FRAME") != 0) {
            param++;
        }
        f32 frame = param->m_Value;
        timer = frame;
        // The announcement in window 1: the item's label under "btl_msg_get_item".
        wld::btl::ui::Manager::Work& work = g_BattleWork->m_UIManager->m_Works[1];
        work.m_Place.m_Window = 1;
        work.m_Place.m_X = 0;
        work.m_Place.m_Y = 60;
        for (s32 i = 0; i < 4; i++) {
            work.m_Values[i].m_Type = unit::UNITWORK_INT;
            work.m_Values[i].m_Value = 0;
        }
        memset(work.m_Text, 0, sizeof(work.m_Text) + sizeof(f32) * 3);
        work.m_Frames = frame;
        strcpy(work.m_Text, "btl_msg_get_item");
        const char* label = wld::fld::data::GetItemData(g_BattleWork->m_Audience->m_PresentItem)->labelName;
        work.m_Values[0].m_Type = unit::UNITWORK_STRING;
        work.m_Values[0].m_Value = reinterpret_cast<s64>(label);
        g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIMessage>()->announce();
        as::Context::current()->wait();
        return;
    }
    if (timer > 0.0f) {
        timer -= FrameStep();
    }
    if (timer <= 0.0f || g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIMessage>()->m_Explains[1].m_State == 0) {
        as::Context::current()->done();
        return;
    }
    as::Context::current()->wait();
}

// Waits until the other announcements (the action command help, "Command_Explain_Out") are
// gone.
// 0x7100769780
static void _wait_other_announce() {
    if (as::Context::running()->isFirstCall()) {
        for (s32 i = 0; i < wld::btl::ui::MESSAGE_EXPLAIN_MAX; i++) {
            g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIMessage>()->closeExplain(i);
            g_BattleWork->m_UIManager->m_Works[i].m_Frames = 0.0f;
        }
    }
    wld::btl::ui::UIMessage* message = g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIMessage>();
    bool waiting = false;
    for (s32 i = 0; i < wld::btl::ui::MESSAGE_EXPLAIN_MAX; i++) {
        if (message->m_Explains[i].m_State != wld::btl::ui::UIMessage::EXPLAIN_STATE_CLOSED) {
            waiting = true;
            break;
        }
    }
    as::Context* ctx = as::Context::current();
    if (waiting) {
        ctx->wait();
    } else {
        ctx->done();
    }
}

// The weapon `weapon` of the battle's system unit hits the member's target's body (the Boo's
// see-through attack on the audience); `se` is not used.
// 0x7100770ea0
static void CheckDamageTeresaTrans(s32 no, as::string weapon, as::string se) {
    unit::BTLUNIT* target = g_BattleWork->m_Audience->m_Members[no].m_Target;
    unit::UNITPARTS* body = GetTableBodyParts(target);
    unit::BTLUNIT* system = FindSystemUnit();
    BattleCheckDamage(system, target, body, data::GetWeapon(weapon.c_str()), 0x100);
    as::Context::current()->done();
}

// The Piranha Plant `no` moves into the seat it ate its way to (m_PakkunDstNo): whoever sat
// there is taken out, the plant's position, shape and moves are copied over, and its own seat
// is cleared.
// 0x71007711d0
static void MovePakkunToTarget(s32 no) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    AudienceMember* member = &audience->m_Members[no];
    s32 dstNo = member->m_PakkunDstNo;
    audience->removeMember(dstNo);
    AudienceMember* dst = &audience->m_Members[dstNo];
    *dst = *member;
    member->clear();
    as::Context::current()->done();
}

// The member falls to (ex, ey, ez) in `count` frames (0: at its move speed), the fall
// acceleration worked out to land there.
// 0x7100774980
static void FallPosition(s32 no, f32 ex, f32 ey, f32 ez, f32 count) {
    AudienceMember* member = &g_BattleWork->m_Audience->m_Members[no];
    as::Context* context = as::Context::running();
    if (context->isFirstCall()) {
        member->m_MoveMode = unit::MOVEMODE_MOVE;
        member->m_MoveFrame = count;
        f32 startY = member->m_Position.get_y();
        f32 dx = ex - member->m_Position.get_x();
        f32 distance = StartMemberMove(member, ex, ey, ez);
        member->m_MoveDistance = distance;
        if (dx >= 0.0f) {
            member->m_MoveDirection = 1;
        } else if (dx < 0.0f) {
            member->m_MoveDirection = -1;
        }
        f32 dy = ey - startY;
        // The zero-frame case first, as `!(frame != 0)`: the `frame = 1` block then ends in a
        // branch when the post-RA scheduler runs, so its `mov w9` comes before the `fmov s2`.
        if (!(member->m_MoveFrame != 0.0f)) {
            if (member->m_MoveSpeed == 0.0f) {
                member->m_MoveSpeed = 1.0f;
            }
            member->m_MoveFrame = distance / member->m_MoveSpeed;
            if (member->m_MoveFrame == 0.0f) {
                member->m_MoveFrame = 1.0f;
            }
        } else {
            member->m_MoveSpeed = distance / member->m_MoveFrame;
        }
        member->m_JumpSpeed = 0.0f;
        member->m_FallAccel = (dy / member->m_MoveFrame) / (member->m_MoveFrame * -0.5f);
    }
    f32 step = FrameStep();
    math::Vec3& position = member->m_MoveTrack.m_Position;
    while (step > 0.0f) {
        f32 t = std::fmin(step, 1.0f);
        f32 speedY = member->m_JumpSpeed;
        member->m_JumpSpeed = speedY - t * member->m_FallAccel;
        position.set_y(position.get_y() + speedY * t);
        f32 x = position.get_x();
        f32 z = position.get_z();
        // As in main, the step on the plane is not scaled by the frame's time.
        MovePos(member->m_MoveSpeed, member->m_MoveAngle, &x, &z);
        member->m_MoveFrame -= t;
        position.set_x(x);
        position.set_z(z);
        if (member->m_MoveFrame <= 0.0f) {
            break;
        }
        step -= t;
    }
    member->m_Position = position;
    if (!(member->m_MoveFrame <= 0.0f)) {
        as::Context::running()->wait();
        return;
    }
    member->m_Position = member->m_MoveTrack.m_Target;
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

// The phase of the dive's arch (degrees, 0 to 180) for `rest` units still to go; a zero distance
// counts as 1.
static inline f32 DivePhase(AudienceMember* member, f32 rest) {
    if (member->m_MoveDistance == 0.0f) {
        member->m_MoveDistance = 1.0f;
    }
    return (1.0f - rest / member->m_MoveDistance) * 180.0f;
}

// The member dives to (ex, ey, ez) in `count` frames along the curve `type` of IntplSub, `mode`
// and `linetype` choosing the arch.
// 0x7100775380
static void DivePosition(s32 no, f32 ex, f32 ey, f32 ez, f32 count, s32 mode, s32 type, s32 linetype) {
    AudienceMember* member = &g_BattleWork->m_Audience->m_Members[no];
    s32 curve = type >= 100 ? type - 100 : type;
    if (as::Context::running()->isFirstCall()) {
        math::Vec3 pos = member->m_Position;
        member->m_MoveMode = unit::MOVEMODE_MOVE;
        member->m_MoveFrame = count;
        f32 px = pos.get_x();
        f32 py = pos.get_y();
        f32 pz = pos.get_z();
        member->m_MoveTrack.m_Start = pos;
        member->m_MoveTrack.m_Position = pos;
        member->m_MoveTrack.m_Target = math::Vec3(ex, ey, ez);
        f32 dx = px - ex;
        f32 dy = py - ey;
        f32 dz = pz - ez;
        f32 distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        member->m_MoveDistance = distance;
        f32 frame = member->m_MoveFrame;
        if (frame == 0.0f) {
            frame = distance / member->m_MoveSpeed;
            member->m_MoveFrame = frame;
        } else {
            member->m_MoveSpeed = distance / frame;
        }
        if (frame == 0.0f) {
            as::Context::current()->done();
            return;
        }
        member->m_DiveDepth = 0.0f;
        member->m_MoveAngle = 0.0f;
        if (ex - pos.get_x() > 0.0f) {
            member->m_MoveDirection = 1;
        } else if (ex - pos.get_x() < 0.0f) {
            member->m_MoveDirection = -1;
        }
    }
    f32 step = FrameStep();
    while (step > 0.0f) {
        const math::Vec3& start = member->m_MoveTrack.m_Start;
        member->m_MoveTrack.m_Position.set_x(IntplSub(curve, start.get_x(), member->m_MoveTrack.m_Target.get_x(),
                                              static_cast<s32>(member->m_DiveDepth), static_cast<s32>(member->m_MoveFrame)));
        member->m_MoveTrack.m_Position.set_y(IntplSub(curve, start.get_y(), member->m_MoveTrack.m_Target.get_y(),
                                              static_cast<s32>(member->m_DiveDepth), static_cast<s32>(member->m_MoveFrame)));
        member->m_MoveTrack.m_Position.set_z(IntplSub(curve, start.get_z(), member->m_MoveTrack.m_Target.get_z(),
                                              static_cast<s32>(member->m_DiveDepth), static_cast<s32>(member->m_MoveFrame)));
        math::Vec3 curPos = member->m_MoveTrack.m_Position;
        f32 height = static_cast<f32>(mode);
        f32 depth = static_cast<f32>(-mode);
        if (type >= 100) {
            StageData* stage = g_BattleWork->m_StageData;
            f32 floor = stage->m_Depth >= curPos.get_z() ? 0.0f : stage->m_AudienceAreaHeight;
            if (curPos.get_y() < floor) {
                member->m_DiveDepth = member->m_MoveFrame;
                member->m_MoveTrack.m_Target = math::Vec3(curPos.get_x(), floor, curPos.get_z());
            }
        }
        f32 t = std::fmin(step, 1.0f);
        member->m_DiveDepth += t;
        if (member->m_DiveDepth > member->m_MoveFrame) {
            member->m_Position = member->m_MoveTrack.m_Target;
            as::Context::current()->done();
            return;
        }
        const math::Vec3& target = member->m_MoveTrack.m_Target;
        f32 rx = target.get_x() - curPos.get_x();
        f32 ry = target.get_y() - curPos.get_y();
        f32 rz = target.get_z() - curPos.get_z();
        f32 rest = std::sqrt(rz * rz + (rx * rx + ry * ry));
        if (linetype != 0) {
            math::Vec3 line = target - start;
            bool front;
            if (line.get_x() > 0.0f) {
                front = true;
            } else if (line.get_x() < 0.0f) {
                front = false;
            } else {
                front = !(target.get_y() - start.get_y() < 0.0f);
            }
            if (rest == 0.0f) {
                rest = 1.0f;
            }
            f32 wave = math::SinDeg(DivePhase(member, rest));
            f32 ay = std::fabs(line.get_y()) < 0.0001 ? 0.0001f : line.get_y();
            f32 ax = std::fabs(line.get_x()) < 0.0001 ? 0.0001f : line.get_x();
            f32 angle = wld::Atan2(ax, ay) * 360.0f / 6.2831855f;
            if (!front) {
                angle += 180.0f;
            }
            f32 waveY = wave * math::SinDeg(angle);
            f32 waveX = wave * math::CosDeg(angle + 180.0f);
            f32 offsetX = 0.0f;
            f32 offsetY = 0.0f;
            if (mode != 0) {
                offsetX = waveX * height;
                offsetY = waveY * height;
            }
            step -= t;
            math::Vec3 p = member->m_MoveTrack.m_Position;
            member->m_Position = math::Vec3(p.get_x() + offsetX, p.get_y() + offsetY, p.get_z());
        } else {
            if (rest == 0.0f) {
                rest = 1.0f;
            }
            f32 wave = math::SinDeg(DivePhase(member, rest));
            if (mode == 0) {
                wave = 0.0f;
            }
            f32 offsetY = mode < 0 ? depth * -wave : wave;
            if (mode >= 1) {
                offsetY = offsetY * height;
            }
            step -= t;
            math::Vec3 p = member->m_MoveTrack.m_Position;
            p.set_y(p.get_y() + offsetY);
            member->m_Position = p;
        }
    }
    as::Context::running()->wait();
}

static as::RegisterNamespace s_Namespace("btl::audience");
static as::RegisterGlobalProperty s_BTLAUDIENCEATTACKTYPE_NORMAL("btl::audience", "const as_s32 BTLAUDIENCEATTACKTYPE_NORMAL", &wld::btl::audience::BTLAUDIENCEATTACKTYPE_NORMAL);
static as::RegisterGlobalProperty s_BTLAUDIENCEATTACKTYPE_CLAUDA_KISS("btl::audience", "const as_s32 BTLAUDIENCEATTACKTYPE_CLAUDA_KISS", &wld::btl::audience::BTLAUDIENCEATTACKTYPE_CLAUDA_KISS);
static as::RegisterGlobalProperty s_BTLAUDIENCEATTACKTYPE_MARIO_JUMP("btl::audience", "const as_s32 BTLAUDIENCEATTACKTYPE_MARIO_JUMP", &wld::btl::audience::BTLAUDIENCEATTACKTYPE_MARIO_JUMP);
static as::RegisterGlobalProperty s_BTLAUDIENCEATTACKTYPE_MARIO_HAMMER("btl::audience", "const as_s32 BTLAUDIENCEATTACKTYPE_MARIO_HAMMER", &wld::btl::audience::BTLAUDIENCEATTACKTYPE_MARIO_HAMMER);
static as::RegisterGlobalProperty s_BTLAUDIENCEATTACKTYPE_PARTY("btl::audience", "const as_s32 BTLAUDIENCEATTACKTYPE_PARTY", &wld::btl::audience::BTLAUDIENCEATTACKTYPE_PARTY);
static as::RegisterGlobalProperty s_AUDIENCE_ITEMTYPE_DAMAGE("btl::audience", "const as_s32 AUDIENCE_ITEMTYPE_DAMAGE", &wld::btl::audience::AUDIENCE_ITEMTYPE_DAMAGE);
static as::RegisterGlobalProperty s_AUDIENCE_ITEMTYPE_GET("btl::audience", "const as_s32 AUDIENCE_ITEMTYPE_GET", &wld::btl::audience::AUDIENCE_ITEMTYPE_GET);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_KINOPIO("btl::audience", "const as_s32 AUDIENCE_KIND_KINOPIO", &wld::btl::audience::AUDIENCE_KIND_KINOPIO);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_KINOPIO_M("btl::audience", "const as_s32 AUDIENCE_KIND_KINOPIO_M", &wld::btl::audience::AUDIENCE_KIND_KINOPIO_M);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_KINOPIO_L("btl::audience", "const as_s32 AUDIENCE_KIND_KINOPIO_L", &wld::btl::audience::AUDIENCE_KIND_KINOPIO_L);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_DAISAN("btl::audience", "const as_s32 AUDIENCE_KIND_DAISAN", &wld::btl::audience::AUDIENCE_KIND_DAISAN);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_TERESA("btl::audience", "const as_s32 AUDIENCE_KIND_TERESA", &wld::btl::audience::AUDIENCE_KIND_TERESA);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_HAMMER_BROS("btl::audience", "const as_s32 AUDIENCE_KIND_HAMMER_BROS", &wld::btl::audience::AUDIENCE_KIND_HAMMER_BROS);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_HONENOKO("btl::audience", "const as_s32 AUDIENCE_KIND_HONENOKO", &wld::btl::audience::AUDIENCE_KIND_HONENOKO);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_HEIHO("btl::audience", "const as_s32 AUDIENCE_KIND_HEIHO", &wld::btl::audience::AUDIENCE_KIND_HEIHO);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_PANSY("btl::audience", "const as_s32 AUDIENCE_KIND_PANSY", &wld::btl::audience::AUDIENCE_KIND_PANSY);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_PUNI("btl::audience", "const as_s32 AUDIENCE_KIND_PUNI", &wld::btl::audience::AUDIENCE_KIND_PUNI);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_NOKONOKO("btl::audience", "const as_s32 AUDIENCE_KIND_NOKONOKO", &wld::btl::audience::AUDIENCE_KIND_NOKONOKO);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_HEAVY_BOMB("btl::audience", "const as_s32 AUDIENCE_KIND_HEAVY_BOMB", &wld::btl::audience::AUDIENCE_KIND_HEAVY_BOMB);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_KURIBOO("btl::audience", "const as_s32 AUDIENCE_KIND_KURIBOO", &wld::btl::audience::AUDIENCE_KIND_KURIBOO);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_PAKKUN("btl::audience", "const as_s32 AUDIENCE_KIND_PAKKUN", &wld::btl::audience::AUDIENCE_KIND_PAKKUN);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_LUIGI("btl::audience", "const as_s32 AUDIENCE_KIND_LUIGI", &wld::btl::audience::AUDIENCE_KIND_LUIGI);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_BLACK_HEIHO_PLAYER("btl::audience", "const as_s32 AUDIENCE_KIND_BLACK_HEIHO_PLAYER", &wld::btl::audience::AUDIENCE_KIND_BLACK_HEIHO_PLAYER);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_BLACK_HEIHO_PLAYER2("btl::audience", "const as_s32 AUDIENCE_KIND_BLACK_HEIHO_PLAYER2", &wld::btl::audience::AUDIENCE_KIND_BLACK_HEIHO_PLAYER2);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_BLACK_HEIHO_ENEMY("btl::audience", "const as_s32 AUDIENCE_KIND_BLACK_HEIHO_ENEMY", &wld::btl::audience::AUDIENCE_KIND_BLACK_HEIHO_ENEMY);
static as::RegisterGlobalProperty s_AUDIENCE_KIND_BLACK_HEIHO_ENEMY2("btl::audience", "const as_s32 AUDIENCE_KIND_BLACK_HEIHO_ENEMY2", &wld::btl::audience::AUDIENCE_KIND_BLACK_HEIHO_ENEMY2);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCE_FLAG_ENABLE("btl::audience", "as_s32 BATTLE_AUDIENCE_FLAG_ENABLE", &wld::btl::audience::BATTLE_AUDIENCE_FLAG_ENABLE);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCE_FLAG_YAKUTATAZU("btl::audience", "as_s32 BATTLE_AUDIENCE_FLAG_YAKUTATAZU", &wld::btl::audience::BATTLE_AUDIENCE_FLAG_YAKUTATAZU);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCE_FLAG_DRAW("btl::audience", "as_s32 BATTLE_AUDIENCE_FLAG_DRAW", &wld::btl::audience::BATTLE_AUDIENCE_FLAG_DRAW);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCE_FLAG_ITEMTHROW("btl::audience", "as_s32 BATTLE_AUDIENCE_FLAG_ITEMTHROW", &wld::btl::audience::BATTLE_AUDIENCE_FLAG_ITEMTHROW);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCE_FLAG_EVTCTRL("btl::audience", "as_s32 BATTLE_AUDIENCE_FLAG_EVTCTRL", &wld::btl::audience::BATTLE_AUDIENCE_FLAG_EVTCTRL);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCE_FLAG_ATTACKED_SOON("btl::audience", "as_s32 BATTLE_AUDIENCE_FLAG_ATTACKED_SOON", &wld::btl::audience::BATTLE_AUDIENCE_FLAG_ATTACKED_SOON);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCE_FLAG_ATTACKED("btl::audience", "as_s32 BATTLE_AUDIENCE_FLAG_ATTACKED", &wld::btl::audience::BATTLE_AUDIENCE_FLAG_ATTACKED);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCE_FLAG_L_SIZE("btl::audience", "as_s32 BATTLE_AUDIENCE_FLAG_L_SIZE", &wld::btl::audience::BATTLE_AUDIENCE_FLAG_L_SIZE);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED("btl::audience", "as_s32 BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED", &wld::btl::audience::BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCE_FLAG_NO_ESCAPE("btl::audience", "as_s32 BATTLE_AUDIENCE_FLAG_NO_ESCAPE", &wld::btl::audience::BATTLE_AUDIENCE_FLAG_NO_ESCAPE);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_TURNEND_TRG("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_TURNEND_TRG", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_TURNEND_TRG);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_APSRC_APPEAR_TRG("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_APSRC_APPEAR_TRG", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_APSRC_APPEAR_TRG);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_BOOING_TRG("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_BOOING_TRG", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_BOOING_TRG);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_PHASE_TRG("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_PHASE_TRG", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_PHASE_TRG);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_ATTACK_AC_GOOD("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_ATTACK_AC_GOOD", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_ATTACK_AC_GOOD);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_ATTACK_AC_BAD("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_ATTACK_AC_BAD", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_ATTACK_AC_BAD);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_GUARD_AC_GOOD("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_GUARD_AC_GOOD", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_GUARD_AC_GOOD);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_GUARD_AC_BAD("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_GUARD_AC_BAD", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_GUARD_AC_BAD);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_ACROBAT_GOOD("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_ACROBAT_GOOD", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_ACROBAT_GOOD);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_ACROBAT_BAD("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_ACROBAT_BAD", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_ACROBAT_BAD);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_DAMAGE("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_DAMAGE", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_DAMAGE);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_NO_DAMAGE("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_NO_DAMAGE", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_NO_DAMAGE);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_KILL_ENEMY("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_KILL_ENEMY", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_KILL_ENEMY);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_NOISE_ON("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_NOISE_ON", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_NOISE_ON);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_NO_BAD_EVENT("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_NO_BAD_EVENT", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_NO_BAD_EVENT);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_PUNI_ALL_ESCAPE_TRG("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_PUNI_ALL_ESCAPE_TRG", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_PUNI_ALL_ESCAPE_TRG);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_COMMAND_ON_PRE("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_COMMAND_ON_PRE", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_COMMAND_ON_PRE);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_NO_DRAW("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_NO_DRAW", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_NO_DRAW);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_SAC_LECTURE("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_SAC_LECTURE", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_SAC_LECTURE);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_AUDIENCE_LECTURE("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_AUDIENCE_LECTURE", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_AUDIENCE_LECTURE);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBAES_FLAG_APSRC_STOP_TRG("btl::audience", "as_s32 BATTLE_AUDIENCEBAES_FLAG_APSRC_STOP_TRG", &wld::btl::audience::BATTLE_AUDIENCEBAES_FLAG_APSRC_STOP_TRG);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_NO_DRAW_RIN_COMMAND("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_NO_DRAW_RIN_COMMAND", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_NO_DRAW_RIN_COMMAND);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEBASE_FLAG_COMMAND_CANCEL("btl::audience", "as_s32 BATTLE_AUDIENCEBASE_FLAG_COMMAND_CANCEL", &wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_COMMAND_CANCEL);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEITEM_FLAG_ENABLE("btl::audience", "as_s32 BATTLE_AUDIENCEITEM_FLAG_ENABLE", &wld::btl::audience::BATTLE_AUDIENCEITEM_FLAG_ENABLE);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEITEM_FLAG_DRAW("btl::audience", "as_s32 BATTLE_AUDIENCEITEM_FLAG_DRAW", &wld::btl::audience::BATTLE_AUDIENCEITEM_FLAG_DRAW);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCEITEM_FLAG_MISS("btl::audience", "as_s32 BATTLE_AUDIENCEITEM_FLAG_MISS", &wld::btl::audience::BATTLE_AUDIENCEITEM_FLAG_MISS);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_WAIT_FRONT("btl::audience", "const as_s32 AUDIENCE_POSE_WAIT_FRONT", &wld::btl::audience::AUDIENCE_POSE_WAIT_FRONT);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_WAIT_BACK("btl::audience", "const as_s32 AUDIENCE_POSE_WAIT_BACK", &wld::btl::audience::AUDIENCE_POSE_WAIT_BACK);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_JUMP_FRONT("btl::audience", "const as_s32 AUDIENCE_POSE_JUMP_FRONT", &wld::btl::audience::AUDIENCE_POSE_JUMP_FRONT);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_JUMP_BACK("btl::audience", "const as_s32 AUDIENCE_POSE_JUMP_BACK", &wld::btl::audience::AUDIENCE_POSE_JUMP_BACK);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_RAISE_BACK("btl::audience", "const as_s32 AUDIENCE_POSE_RAISE_BACK", &wld::btl::audience::AUDIENCE_POSE_RAISE_BACK);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_ITEMON_BACK("btl::audience", "const as_s32 AUDIENCE_POSE_ITEMON_BACK", &wld::btl::audience::AUDIENCE_POSE_ITEMON_BACK);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_ITEMTHROW_BACK("btl::audience", "const as_s32 AUDIENCE_POSE_ITEMTHROW_BACK", &wld::btl::audience::AUDIENCE_POSE_ITEMTHROW_BACK);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_RUN_FRONT("btl::audience", "const as_s32 AUDIENCE_POSE_RUN_FRONT", &wld::btl::audience::AUDIENCE_POSE_RUN_FRONT);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_TUMBLE_FRONT("btl::audience", "const as_s32 AUDIENCE_POSE_TUMBLE_FRONT", &wld::btl::audience::AUDIENCE_POSE_TUMBLE_FRONT);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_DAMAGE_FRONT("btl::audience", "const as_s32 AUDIENCE_POSE_DAMAGE_FRONT", &wld::btl::audience::AUDIENCE_POSE_DAMAGE_FRONT);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_SLEEP_FRONT("btl::audience", "const as_s32 AUDIENCE_POSE_SLEEP_FRONT", &wld::btl::audience::AUDIENCE_POSE_SLEEP_FRONT);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_SLEEP_BACK("btl::audience", "const as_s32 AUDIENCE_POSE_SLEEP_BACK", &wld::btl::audience::AUDIENCE_POSE_SLEEP_BACK);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_CONFUSE_FRONT("btl::audience", "const as_s32 AUDIENCE_POSE_CONFUSE_FRONT", &wld::btl::audience::AUDIENCE_POSE_CONFUSE_FRONT);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_CONFUSE_BACK("btl::audience", "const as_s32 AUDIENCE_POSE_CONFUSE_BACK", &wld::btl::audience::AUDIENCE_POSE_CONFUSE_BACK);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_SING_FRONT("btl::audience", "const as_s32 AUDIENCE_POSE_SING_FRONT", &wld::btl::audience::AUDIENCE_POSE_SING_FRONT);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_SHELL_BACK("btl::audience", "const as_s32 AUDIENCE_POSE_SHELL_BACK", &wld::btl::audience::AUDIENCE_POSE_SHELL_BACK);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_IGNITE_FRONT("btl::audience", "const as_s32 AUDIENCE_POSE_IGNITE_FRONT", &wld::btl::audience::AUDIENCE_POSE_IGNITE_FRONT);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_IGNITE_BACK("btl::audience", "const as_s32 AUDIENCE_POSE_IGNITE_BACK", &wld::btl::audience::AUDIENCE_POSE_IGNITE_BACK);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_EAT_FRONT("btl::audience", "const as_s32 AUDIENCE_POSE_EAT_FRONT", &wld::btl::audience::AUDIENCE_POSE_EAT_FRONT);
static as::RegisterGlobalProperty s_AUDIENCE_POSE_WAIT_BACK_SKEW("btl::audience", "const as_s32 AUDIENCE_POSE_WAIT_BACK_SKEW", &wld::btl::audience::AUDIENCE_POSE_WAIT_BACK_SKEW);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_WAIT("btl::audience", "const as_s32 AUDIENCE_STATUS_WAIT", &wld::btl::audience::AUDIENCE_STATUS_WAIT);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_WAIT_HURIMUKI("btl::audience", "const as_s32 AUDIENCE_STATUS_WAIT_HURIMUKI", &wld::btl::audience::AUDIENCE_STATUS_WAIT_HURIMUKI);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_WAIT_KUBI_KATAMUKE("btl::audience", "const as_s32 AUDIENCE_STATUS_WAIT_KUBI_KATAMUKE", &wld::btl::audience::AUDIENCE_STATUS_WAIT_KUBI_KATAMUKE);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_WAIT_JUMP("btl::audience", "const as_s32 AUDIENCE_STATUS_WAIT_JUMP", &wld::btl::audience::AUDIENCE_STATUS_WAIT_JUMP);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_JOY_RAISE_ARM("btl::audience", "const as_s32 AUDIENCE_STATUS_JOY_RAISE_ARM", &wld::btl::audience::AUDIENCE_STATUS_JOY_RAISE_ARM);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_JOY_JUMP("btl::audience", "const as_s32 AUDIENCE_STATUS_JOY_JUMP", &wld::btl::audience::AUDIENCE_STATUS_JOY_JUMP);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_JOY_JUMP2("btl::audience", "const as_s32 AUDIENCE_STATUS_JOY_JUMP2", &wld::btl::audience::AUDIENCE_STATUS_JOY_JUMP2);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_ITEMON("btl::audience", "const as_s32 AUDIENCE_STATUS_ITEMON", &wld::btl::audience::AUDIENCE_STATUS_ITEMON);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_ITEMTHROW("btl::audience", "const as_s32 AUDIENCE_STATUS_ITEMTHROW", &wld::btl::audience::AUDIENCE_STATUS_ITEMTHROW);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_BOOING("btl::audience", "const as_s32 AUDIENCE_STATUS_BOOING", &wld::btl::audience::AUDIENCE_STATUS_BOOING);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_DAMAGE("btl::audience", "const as_s32 AUDIENCE_STATUS_DAMAGE", &wld::btl::audience::AUDIENCE_STATUS_DAMAGE);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_ENTER("btl::audience", "const as_s32 AUDIENCE_STATUS_ENTER", &wld::btl::audience::AUDIENCE_STATUS_ENTER);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_ENTER_SIDE("btl::audience", "const as_s32 AUDIENCE_STATUS_ENTER_SIDE", &wld::btl::audience::AUDIENCE_STATUS_ENTER_SIDE);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_ESCAPE("btl::audience", "const as_s32 AUDIENCE_STATUS_ESCAPE", &wld::btl::audience::AUDIENCE_STATUS_ESCAPE);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_ESCAPE_SIDE("btl::audience", "const as_s32 AUDIENCE_STATUS_ESCAPE_SIDE", &wld::btl::audience::AUDIENCE_STATUS_ESCAPE_SIDE);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_DAMAGE_ESCAPE("btl::audience", "const as_s32 AUDIENCE_STATUS_DAMAGE_ESCAPE", &wld::btl::audience::AUDIENCE_STATUS_DAMAGE_ESCAPE);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_SLEEP("btl::audience", "const as_s32 AUDIENCE_STATUS_SLEEP", &wld::btl::audience::AUDIENCE_STATUS_SLEEP);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_TRANS_EVT("btl::audience", "const as_s32 AUDIENCE_STATUS_TRANS_EVT", &wld::btl::audience::AUDIENCE_STATUS_TRANS_EVT);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_INTRUDE("btl::audience", "const as_s32 AUDIENCE_STATUS_INTRUDE", &wld::btl::audience::AUDIENCE_STATUS_INTRUDE);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_SING("btl::audience", "const as_s32 AUDIENCE_STATUS_SING", &wld::btl::audience::AUDIENCE_STATUS_SING);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_SHELL("btl::audience", "const as_s32 AUDIENCE_STATUS_SHELL", &wld::btl::audience::AUDIENCE_STATUS_SHELL);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_IGNITE("btl::audience", "const as_s32 AUDIENCE_STATUS_IGNITE", &wld::btl::audience::AUDIENCE_STATUS_IGNITE);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_FIRE("btl::audience", "const as_s32 AUDIENCE_STATUS_FIRE", &wld::btl::audience::AUDIENCE_STATUS_FIRE);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_EAT("btl::audience", "const as_s32 AUDIENCE_STATUS_EAT", &wld::btl::audience::AUDIENCE_STATUS_EAT);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_OUT_STAGE("btl::audience", "const as_s32 AUDIENCE_STATUS_OUT_STAGE", &wld::btl::audience::AUDIENCE_STATUS_OUT_STAGE);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_EVENT("btl::audience", "const as_s32 AUDIENCE_STATUS_EVENT", &wld::btl::audience::AUDIENCE_STATUS_EVENT);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_NOZZLE_RETURN("btl::audience", "const as_s32 AUDIENCE_STATUS_NOZZLE_RETURN", &wld::btl::audience::AUDIENCE_STATUS_NOZZLE_RETURN);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_NO_GRAVITY("btl::audience", "const as_s32 AUDIENCE_STATUS_NO_GRAVITY", &wld::btl::audience::AUDIENCE_STATUS_NO_GRAVITY);
static as::RegisterGlobalProperty s_AUDIENCE_STATUS_AUDBALL("btl::audience", "const as_s32 AUDIENCE_STATUS_AUDBALL", &wld::btl::audience::AUDIENCE_STATUS_AUDBALL);
static as::RegisterGlobalProperty s_AUDIENCE_SOUND_TYPE_In("btl::audience", "const as_s32 AUDIENCE_SOUND_TYPE_In", &wld::btl::audience::AUDIENCE_SOUND_TYPE_In);
static as::RegisterGlobalProperty s_AUDIENCE_SOUND_TYPE_Out("btl::audience", "const as_s32 AUDIENCE_SOUND_TYPE_Out", &wld::btl::audience::AUDIENCE_SOUND_TYPE_Out);
static as::RegisterGlobalProperty s_AUDIENCE_SOUND_TYPE_Cheers("btl::audience", "const as_s32 AUDIENCE_SOUND_TYPE_Cheers", &wld::btl::audience::AUDIENCE_SOUND_TYPE_Cheers);
static as::RegisterGlobalProperty s_AUDIENCE_SOUND_TYPE_GreatCheers("btl::audience", "const as_s32 AUDIENCE_SOUND_TYPE_GreatCheers", &wld::btl::audience::AUDIENCE_SOUND_TYPE_GreatCheers);
static as::RegisterGlobalProperty s_AUDIENCE_SOUND_TYPE_Bingo_In("btl::audience", "const as_s32 AUDIENCE_SOUND_TYPE_Bingo_In", &wld::btl::audience::AUDIENCE_SOUND_TYPE_Bingo_In);
static as::RegisterGlobalProperty s_AUDIENCE_SOUND_TYPE_Bingo_Out("btl::audience", "const as_s32 AUDIENCE_SOUND_TYPE_Bingo_Out", &wld::btl::audience::AUDIENCE_SOUND_TYPE_Bingo_Out);
static as::RegisterGlobalProperty s_AUDIENCE_SOUND_TYPE_Hit_Out("btl::audience", "const as_s32 AUDIENCE_SOUND_TYPE_Hit_Out", &wld::btl::audience::AUDIENCE_SOUND_TYPE_Hit_Out);
static as::RegisterGlobalProperty s_AUDIENCE_SOUND_TYPE_Booing("btl::audience", "const as_s32 AUDIENCE_SOUND_TYPE_Booing", &wld::btl::audience::AUDIENCE_SOUND_TYPE_Booing);
static as::RegisterGlobalProperty s_AUDIENCE_SOUND_TYPE_Noisy("btl::audience", "const as_s32 AUDIENCE_SOUND_TYPE_Noisy", &wld::btl::audience::AUDIENCE_SOUND_TYPE_Noisy);
static as::RegisterGlobalProperty s_AUDIENCE_SOUND_TYPE_Surprise("btl::audience", "const as_s32 AUDIENCE_SOUND_TYPE_Surprise", &wld::btl::audience::AUDIENCE_SOUND_TYPE_Surprise);
static as::RegisterGlobalProperty s_AUDIENCE_SOUND_TYPE_Damage("btl::audience", "const as_s32 AUDIENCE_SOUND_TYPE_Damage", &wld::btl::audience::AUDIENCE_SOUND_TYPE_Damage);
static as::RegisterGlobalProperty s_AUDIENCE_SOUND_TYPE_Fever("btl::audience", "const as_s32 AUDIENCE_SOUND_TYPE_Fever", &wld::btl::audience::AUDIENCE_SOUND_TYPE_Fever);
static as::RegisterGlobalProperty s_AUDIENCE_SOUND_TYPE_Special("btl::audience", "const as_s32 AUDIENCE_SOUND_TYPE_Special", &wld::btl::audience::AUDIENCE_SOUND_TYPE_Special);
static as::RegisterGlobalProperty s_BATTLE_AUDIENCE_BASE_NUM("btl::audience", "as_s32 BATTLE_AUDIENCE_BASE_NUM", &wld::btl::audience::BATTLE_AUDIENCE_BASE_NUM);
static as::RegisterGlobalFunction s_ItemOn("btl::audience", asFUNCTION(ItemOn), "bool ItemOn(as_s32 no, const string& item_no, as_s32 max)");
static as::RegisterGlobalFunction s_GetAttackAudienceInfo("btl::audience", asFUNCTION(GetAttackAudienceInfo), "void GetAttackAudienceInfo(as_s32& no, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_AttackAudience("btl::audience", asFUNCTION(AttackAudience), "void AttackAudience(as_s32 no, as_s32 type)");
static as::RegisterGlobalFunction s_DeclareACResult("btl::audience", asFUNCTION(DeclareACResult), "void DeclareACResult(const string& weapon, as_s32 prize_lv)");
static as::RegisterGlobalFunction s_DeclareAcrobatSuccess("btl::audience", asFUNCTION(DeclareAcrobatSuccess), "void DeclareAcrobatSuccess(const string& weapon)");
static as::RegisterGlobalFunction s_DeclareAcrobatSuccessOffset("btl::audience", asFUNCTION(DeclareAcrobatSuccessOffset), "void DeclareAcrobatSuccessOffset(const string& weapon, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_DeclareAcrobatMiss("btl::audience", asFUNCTION(DeclareAcrobatMiss), "void DeclareAcrobatMiss(const string& weapon)");
static as::RegisterGlobalFunction s_AcrobatNoTry("btl::audience", asFUNCTION(AcrobatNoTry), "void AcrobatNoTry()");
static as::RegisterGlobalFunction s_RecoveryAP("btl::audience", asFUNCTION(RecoveryAP), "void RecoveryAP()");
static as::RegisterGlobalFunction s_Appeal("btl::audience", asFUNCTION(Appeal), "void Appeal(as_s32 id)");
static as::RegisterGlobalFunction s_FallObjectAudience("btl::audience", asFUNCTION(FallObjectAudience), "void FallObjectAudience(as_s32 no, as_s32 type)");
static as::RegisterGlobalFunction s_FallObjectStage("btl::audience", asFUNCTION(FallObjectStage), "void FallObjectStage()");
static as::RegisterGlobalFunction s_SoundPlay("btl::audience", asFUNCTIONPR(SoundPlay, (s32, s32), snd::VoiceHandle), "snd::VoiceHandle SoundPlay(as_s32 aNo, as_s32 kind)");
static as::RegisterGlobalFunction s_SoundPlay2("btl::audience", asFUNCTIONPR(SoundPlay, (s32, s32, f32), snd::VoiceHandle), "snd::VoiceHandle SoundPlay(as_s32 aNo, as_s32 kind, as_f32 dly)");
static as::RegisterGlobalFunction s_SoundPlay3("btl::audience", asFUNCTIONPR(SoundPlay, (s32, const as::string&), snd::VoiceHandle), "snd::VoiceHandle SoundPlay(as_s32 aNo, const string& se)");
static as::RegisterGlobalFunction s_SoundPlay4("btl::audience", asFUNCTIONPR(SoundPlay, (s32, const as::string&, f32), snd::VoiceHandle), "snd::VoiceHandle SoundPlay(as_s32 aNo, const string& se, as_f32 dly)");
static as::RegisterGlobalFunction s_SoundPlayAddAttr("btl::audience", asFUNCTION(SoundPlayAddAttr), "snd::VoiceHandle SoundPlayAddAttr(as_s32 aNo, const string& se)");
static as::RegisterGlobalFunction s_SoundEnter("btl::audience", asFUNCTION(SoundEnter), "void SoundEnter()");
static as::RegisterGlobalFunction s_SoundEnterStop("btl::audience", asFUNCTION(SoundEnterStop), "void SoundEnterStop()");
static as::RegisterGlobalFunction s_SoundCheer("btl::audience", asFUNCTIONPR(SoundCheer, (s32, s32), void), "void SoundCheer(as_s32 play_frame, as_s32 fade_frame)");
static as::RegisterGlobalFunction s_SoundCheer2("btl::audience", asFUNCTIONPR(SoundCheer, (), void), "void SoundCheer()");
static as::RegisterGlobalFunction s_SoundBooing("btl::audience", asFUNCTION(SoundBooing), "void SoundBooing()");
static as::RegisterGlobalFunction s_SoundEscape("btl::audience", asFUNCTION(SoundEscape), "void SoundEscape()");
static as::RegisterGlobalFunction s_SoundSurprise("btl::audience", asFUNCTION(SoundSurprise), "void SoundSurprise()");
static as::RegisterGlobalFunction s_SoundBingoOut("btl::audience", asFUNCTION(SoundBingoOut), "void SoundBingoOut(as_s32 num)");
static as::RegisterGlobalFunction s_SoundSleep("btl::audience", asFUNCTION(SoundSleep), "void SoundSleep(as_s32 no)");
static as::RegisterGlobalFunction s_SoundZZZ("btl::audience", asFUNCTION(SoundZZZ), "void SoundZZZ(as_s32 no)");
static as::RegisterGlobalFunction s_SoundBingoStop("btl::audience", asFUNCTION(SoundBingoStop), "void SoundBingoStop()");
static as::RegisterGlobalFunction s_SoundFever("btl::audience", asFUNCTION(SoundFever), "void SoundFever()");
static as::RegisterGlobalFunction s_SoundFeverStop("btl::audience", asFUNCTION(SoundFeverStop), "void SoundFeverStop()");
static as::RegisterGlobalFunction s_SoundFeverSilent("btl::audience", asFUNCTION(SoundFeverSilent), "void SoundFeverSilent(as_f32 rate, as_f32 fade)");
static as::RegisterGlobalFunction s_SoundCheers("btl::audience", asFUNCTION(SoundCheers), "void SoundCheers()");
static as::RegisterGlobalFunction s_SoundGreatCheers("btl::audience", asFUNCTION(SoundGreatCheers), "void SoundGreatCheers()");
static as::RegisterGlobalFunction s_SoundGreatCheersEx("btl::audience", asFUNCTION(SoundGreatCheersEx), "void SoundGreatCheersEx()");
static as::RegisterGlobalFunction s_SoundSpecial("btl::audience", asFUNCTIONPR(SoundSpecial, (s32, s32), void), "void SoundSpecial(as_s32 play_frame, as_s32 fade_frame)");
static as::RegisterGlobalFunction s_SoundSpecial2("btl::audience", asFUNCTIONPR(SoundSpecial, (), void), "void SoundSpecial()");
static as::RegisterGlobalFunction s_SoundCrisis("btl::audience", asFUNCTION(SoundCrisis), "void SoundCrisis()");
static as::RegisterGlobalFunction s_SoundNoizeStopFade("btl::audience", asFUNCTION(SoundNoizeStopFade), "void SoundNoizeStopFade(as_f32 fade)");
static as::RegisterGlobalFunction s_CaseEscape("btl::audience", asFUNCTION(CaseEscape), "void CaseEscape()");
static as::RegisterGlobalFunction s_CaseEscapeGood("btl::audience", asFUNCTION(CaseEscapeGood), "void CaseEscapeGood()");
static as::RegisterGlobalFunction s_CaseEscapeBad("btl::audience", asFUNCTION(CaseEscapeBad), "void CaseEscapeBad()");
static as::RegisterGlobalFunction s_CaseHaikeiSet("btl::audience", asFUNCTION(CaseHaikeiSet), "void CaseHaikeiSet()");
static as::RegisterGlobalFunction s_CheckItemType("btl::audience", asFUNCTION(CheckItemType), "as_s32 CheckItemType()");
static as::RegisterGlobalFunction s__delete_present_item("btl::audience", asFUNCTION(_delete_present_item), "string _delete_present_item()");
static as::RegisterGlobalFunction s__damage("btl::audience", asFUNCTION(_damage), "void _damage(const string& item_id)");
static as::RegisterGlobalFunction s__get_present_target_id("btl::audience", asFUNCTION(_get_present_target_id), "as_s32 _get_present_target_id()");
static as::RegisterGlobalFunction s__get_present_item("btl::audience", asFUNCTION(_get_present_item), "string _get_present_item()");
static as::RegisterGlobalFunction s__get_item_announce("btl::audience", asFUNCTION(_get_item_announce), "void _get_item_announce()");
static as::RegisterGlobalFunction s__wait_other_announce("btl::audience", asFUNCTION(_wait_other_announce), "void _wait_other_announce()");
static as::RegisterGlobalFunction s_Entry("btl::audience", asFUNCTION(Entry), "void Entry(as_s32 no, as_s32 kind)");
static as::RegisterGlobalFunction s_EntryAndWait("btl::audience", asFUNCTION(EntryAndWait), "void EntryAndWait(as_s32 no, as_s32 kind)");
static as::RegisterGlobalFunction s_Delete("btl::audience", asFUNCTION(Delete), "void Delete(as_s32 no)");
static as::RegisterGlobalFunction s_Remove("btl::audience", asFUNCTION(Remove), "void Remove(as_s32 no)");
static as::RegisterGlobalFunction s_EntryForce("btl::audience", asFUNCTION(EntryForce), "void EntryForce(as_s32 no, as_s32 kind)");
static as::RegisterGlobalFunction s_EntryForcEnter("btl::audience", asFUNCTION(EntryForcEnter), "void EntryForcEnter(as_s32 no, as_s32 kind)");
static as::RegisterGlobalFunction s_CheckFlag("btl::audience", asFUNCTION(CheckFlag), "bool CheckFlag(as_s32 no, as_s32 flag)");
static as::RegisterGlobalFunction s_OnFlag("btl::audience", asFUNCTION(OnFlag), "void OnFlag(as_s32 no, as_s32 flag)");
static as::RegisterGlobalFunction s_OffFlag("btl::audience", asFUNCTION(OffFlag), "void OffFlag(as_s32 no, as_s32 flag)");
static as::RegisterGlobalFunction s_SetFlag("btl::audience", asFUNCTION(SetFlag), "void SetFlag(as_s32 no, as_s32 flag)");
static as::RegisterGlobalFunction s_OnFlagAll("btl::audience", asFUNCTION(OnFlagAll), "void OnFlagAll(as_s32 flag)");
static as::RegisterGlobalFunction s_OffFlagAll("btl::audience", asFUNCTION(OffFlagAll), "void OffFlagAll(as_s32 flag)");
static as::RegisterGlobalFunction s_CheckBaseFlag("btl::audience", asFUNCTION(CheckBaseFlag), "bool CheckBaseFlag(as_s32 flag)");
static as::RegisterGlobalFunction s_OnBaseFlag("btl::audience", asFUNCTION(OnBaseFlag), "void OnBaseFlag(as_s32 flag)");
static as::RegisterGlobalFunction s_OffBaseFlag("btl::audience", asFUNCTION(OffBaseFlag), "void OffBaseFlag(as_s32 flag)");
static as::RegisterGlobalFunction s_SetUpDownPP("btl::audience", asFUNCTION(SetUpDownPP), "void SetUpDownPP(as_s32 num)");
static as::RegisterGlobalFunction s_GetParam("btl::audience", asFUNCTION(GetParam), "as_f32 GetParam(as_s32 no, as_s32 index)");
static as::RegisterGlobalFunction s_SetParam("btl::audience", asFUNCTION(SetParam), "void SetParam(as_s32 no, as_s32 index, as_f32 val)");
static as::RegisterGlobalFunction s_SetPosition("btl::audience", asFUNCTION(SetPosition), "void SetPosition(as_s32 no, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetPosX("btl::audience", asFUNCTION(SetPosX), "void SetPosX(as_s32 no, as_f32 x)");
static as::RegisterGlobalFunction s_SetPosY("btl::audience", asFUNCTION(SetPosY), "void SetPosY(as_s32 no, as_f32 y)");
static as::RegisterGlobalFunction s_SetPosZ("btl::audience", asFUNCTION(SetPosZ), "void SetPosZ(as_s32 no, as_f32 z)");
static as::RegisterGlobalFunction s_GetPosition("btl::audience", asFUNCTIONPR(GetPosition, (s32, f32&, f32&, f32&), void), "void GetPosition(as_s32 no, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_GetPosition2("btl::audience", asFUNCTIONPR(GetPosition, (s32), math::Vec3), "math::Vec3 GetPosition(as_s32 no)");
static as::RegisterGlobalFunction s_GetPosX("btl::audience", asFUNCTION(GetPosX), "as_f32 GetPosX(as_s32 no)");
static as::RegisterGlobalFunction s_GetPosY("btl::audience", asFUNCTION(GetPosY), "as_f32 GetPosY(as_s32 no)");
static as::RegisterGlobalFunction s_GetPosZ("btl::audience", asFUNCTION(GetPosZ), "as_f32 GetPosZ(as_s32 no)");
static as::RegisterGlobalFunction s_SetHomePosition("btl::audience", asFUNCTION(SetHomePosition), "void SetHomePosition(as_s32 no, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetHomePosition("btl::audience", asFUNCTION(GetHomePosition), "void GetHomePosition(as_s32 no, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetOffsetPosition("btl::audience", asFUNCTIONPR(SetOffsetPosition, (s32, f32, f32, f32), void), "void SetOffsetPosition(as_s32 no, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetOffsetPosition2("btl::audience", asFUNCTIONPR(SetOffsetPosition, (s32, const math::Vec3&), void), "void SetOffsetPosition(as_s32 no, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetOffsetPosition("btl::audience", asFUNCTIONPR(GetOffsetPosition, (s32, f32&, f32&, f32&), void), "void GetOffsetPosition(as_s32 no, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_GetOffsetPosition2("btl::audience", asFUNCTIONPR(GetOffsetPosition, (s32), math::Vec3), "math::Vec3 GetOffsetPosition(as_s32 no)");
static as::RegisterGlobalFunction s_Set_OffsetPosition("btl::audience", asFUNCTIONPR(Set_OffsetPosition, (s32, f32, f32, f32), void), "void Set_OffsetPosition(as_s32 no, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_Set_OffsetPosition2("btl::audience", asFUNCTIONPR(Set_OffsetPosition, (s32, const math::Vec3&), void), "void Set_OffsetPosition(as_s32 no, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_Get_OffsetPosition("btl::audience", asFUNCTIONPR(Get_OffsetPosition, (s32, f32&, f32&, f32&), void), "void Get_OffsetPosition(as_s32 no, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_Get_OffsetPosition2("btl::audience", asFUNCTIONPR(Get_OffsetPosition, (s32), math::Vec3), "math::Vec3 Get_OffsetPosition(as_s32 no)");
static as::RegisterGlobalFunction s_SetRotate("btl::audience", asFUNCTIONPR(SetRotate, (s32, f32, f32, f32), void), "void SetRotate(as_s32 no, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetRotY("btl::audience", asFUNCTION(SetRotY), "void SetRotY(as_s32 no, as_f32 y)");
static as::RegisterGlobalFunction s_SetRotate2("btl::audience", asFUNCTIONPR(SetRotate, (s32, const math::Vec3&), void), "void SetRotate(as_s32 no, const math::Vec3& rot)");
static as::RegisterGlobalFunction s_AddRotate("btl::audience", asFUNCTION(AddRotate), "void AddRotate(as_s32 no, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetRotate("btl::audience", asFUNCTIONPR(GetRotate, (s32, f32&, f32&, f32&), void), "void GetRotate(as_s32 no, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_GetRotate2("btl::audience", asFUNCTIONPR(GetRotate, (s32), math::Vec3), "math::Vec3 GetRotate(as_s32 no)");
static as::RegisterGlobalFunction s_SetRotateOffset("btl::audience", asFUNCTION(SetRotateOffset), "void SetRotateOffset(as_s32 no, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_AddRotateOffset("btl::audience", asFUNCTION(AddRotateOffset), "void AddRotateOffset(as_s32 no, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetRotateOffset("btl::audience", asFUNCTION(GetRotateOffset), "void GetRotateOffset(as_s32 no, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetDir("btl::audience", asFUNCTION(SetDir), "void SetDir(as_s32 no, as_f32 dir)");
static as::RegisterGlobalFunction s_GetDir("btl::audience", asFUNCTION(GetDir), "as_f32 GetDir(as_s32 no)");
static as::RegisterGlobalFunction s_SetGravity("btl::audience", asFUNCTION(SetGravity), "void SetGravity(as_s32 no, as_f32 gravity)");
static as::RegisterGlobalFunction s_GetGravity("btl::audience", asFUNCTION(GetGravity), "as_f32 GetGravity(as_s32 no)");
static as::RegisterGlobalFunction s_SetSkew("btl::audience", asFUNCTIONPR(SetSkew, (s32, f32, f32, f32), void), "void SetSkew(as_s32 no, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetSkew2("btl::audience", asFUNCTIONPR(SetSkew, (s32, const math::Vec3&), void), "void SetSkew(as_s32 no, const math::Vec3& skew)");
static as::RegisterGlobalFunction s_GetSkew("btl::audience", asFUNCTIONPR(GetSkew, (s32, f32&, f32&, f32&), void), "void GetSkew(as_s32 no, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_GetSkew2("btl::audience", asFUNCTIONPR(GetSkew, (s32), math::Vec3), "math::Vec3 GetSkew(as_s32 no)");
static as::RegisterGlobalFunction s_SetStretch("btl::audience", asFUNCTIONPR(SetStretch, (s32, f32, f32, f32), void), "void SetStretch(as_s32 no, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetStretch2("btl::audience", asFUNCTIONPR(SetStretch, (s32, const math::Vec3&), void), "void SetStretch(as_s32 no, const math::Vec3& vec)");
static as::RegisterGlobalFunction s_GetStretch("btl::audience", asFUNCTIONPR(GetStretch, (s32, f32&, f32&, f32&), void), "void GetStretch(as_s32 no, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_GetStretch2("btl::audience", asFUNCTIONPR(GetStretch, (s32), math::Vec3), "math::Vec3 GetStretch(as_s32 no)");
static as::RegisterGlobalFunction s_SetMove("btl::audience", asFUNCTIONPR(SetMove, (s32, f32, f32, f32), void), "void SetMove(as_s32 no, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetMoveY("btl::audience", asFUNCTION(SetMoveY), "void SetMoveY(as_s32 no, as_f32 y)");
static as::RegisterGlobalFunction s_SetMove2("btl::audience", asFUNCTIONPR(SetMove, (s32, const math::Vec3&), void), "void SetMove(as_s32 no, const math::Vec3& move)");
static as::RegisterGlobalFunction s_GetMove("btl::audience", asFUNCTIONPR(GetMove, (s32, f32&, f32&, f32&), void), "void GetMove(as_s32 no, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_GetMove2("btl::audience", asFUNCTIONPR(GetMove, (s32), math::Vec3), "math::Vec3 GetMove(as_s32 no)");
static as::RegisterGlobalFunction s_GetMoveX("btl::audience", asFUNCTION(GetMoveX), "as_f32 GetMoveX(as_s32 no)");
static as::RegisterGlobalFunction s_GetMoveY("btl::audience", asFUNCTION(GetMoveY), "as_f32 GetMoveY(as_s32 no)");
static as::RegisterGlobalFunction s_Set_Move("btl::audience", asFUNCTIONPR(Set_Move, (s32, f32, f32, f32), void), "void Set_Move(as_s32 no, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_Set_MoveY("btl::audience", asFUNCTION(Set_MoveY), "void Set_MoveY(as_s32 no, as_f32 y)");
static as::RegisterGlobalFunction s_Set_Move2("btl::audience", asFUNCTIONPR(Set_Move, (s32, const math::Vec3&), void), "void Set_Move(as_s32 no, const math::Vec3& move)");
static as::RegisterGlobalFunction s_Get_Move("btl::audience", asFUNCTIONPR(Get_Move, (s32, f32&, f32&, f32&), void), "void Get_Move(as_s32 no, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_Get_Move2("btl::audience", asFUNCTIONPR(Get_Move, (s32), math::Vec3), "math::Vec3 Get_Move(as_s32 no)");
static as::RegisterGlobalFunction s_SetAnimPose("btl::audience", asFUNCTIONPR(SetAnimPose, (s32, s32, bool), void), "void SetAnimPose(as_s32 no, as_s32 pose_no, bool force)");
static as::RegisterGlobalFunction s_SetAnimPose2("btl::audience", asFUNCTIONPR(SetAnimPose, (s32, const as::string&), void), "void SetAnimPose(as_s32 no, const string& anime)");
static as::RegisterGlobalFunction s_IsAnimEnd("btl::audience", asFUNCTION(IsAnimEnd), "bool IsAnimEnd(as_s32 no)");
static as::RegisterGlobalFunction s_SetPolyAnimCount("btl::audience", asFUNCTION(SetPolyAnimCount), "void SetPolyAnimCount(as_s32 no, as_f32 count)");
static as::RegisterGlobalFunction s_GetPolyAnimCount("btl::audience", asFUNCTION(GetPolyAnimCount), "as_f32 GetPolyAnimCount(as_s32 no)");
static as::RegisterGlobalFunction s_EnableSoundSignal("btl::audience", asFUNCTION(EnableSoundSignal), "void EnableSoundSignal(as_s32 no)");
static as::RegisterGlobalFunction s_DisableSoundSignal("btl::audience", asFUNCTION(DisableSoundSignal), "void DisableSoundSignal(as_s32 no)");
static as::RegisterGlobalFunction s_EnableCastPeraShadow("btl::audience", asFUNCTION(EnableCastPeraShadow), "void EnableCastPeraShadow(as_s32 no)");
static as::RegisterGlobalFunction s_DisableCastPeraShadow("btl::audience", asFUNCTION(DisableCastPeraShadow), "void DisableCastPeraShadow(as_s32 no)");
static as::RegisterGlobalFunction s_JumpPositionFirstSp("btl::audience", asFUNCTION(JumpPositionFirstSp), "void JumpPositionFirstSp(as_s32 no, as_f32 x, as_f32 y, as_f32 z, as_f32 frame, as_f32 speed)");
static as::RegisterGlobalFunction s_JumpPositionGravity("btl::audience", asFUNCTION(JumpPositionGravity), "void JumpPositionGravity(as_s32 no, as_f32 x, as_f32 y, as_f32 z, as_f32 frame, as_f32 g)");
static as::RegisterGlobalFunction s_MovePositionFrame("btl::audience", asFUNCTION(MovePositionFrame), "void MovePositionFrame(as_s32 no, as_f32 x, as_f32 y, as_f32 z, as_s32 type, as_f32 frame)");
static as::RegisterGlobalFunction s_MovePositionSpeed("btl::audience", asFUNCTION(MovePositionSpeed), "void MovePositionSpeed(as_s32 no, as_f32 x, as_f32 y, as_f32 z, as_f32 speed)");
static as::RegisterGlobalFunction s_NumUpDownInEvent("btl::audience", asFUNCTION(NumUpDownInEvent), "void NumUpDownInEvent(as_f32 updown)");
static as::RegisterGlobalFunction s_ActCheer("btl::audience", asFUNCTION(ActCheer), "void ActCheer()");
static as::RegisterGlobalFunction s_Joy("btl::audience", asFUNCTION(Joy), "void Joy()");
static as::RegisterGlobalFunction s_JoySacLecture("btl::audience", asFUNCTION(JoySacLecture), "void JoySacLecture()");
static as::RegisterGlobalFunction s_AddNum("btl::audience", asFUNCTION(AddNum), "void AddNum(as_s32 num)");
static as::RegisterGlobalFunction s_SubNum("btl::audience", asFUNCTION(SubNum), "void SubNum(as_s32 num)");
static as::RegisterGlobalFunction s_AddTargetNum("btl::audience", asFUNCTION(AddTargetNum), "void AddTargetNum(as_f32 num, as_f32 ex_num)");
static as::RegisterGlobalFunction s_RefleshSleepNaturalAll("btl::audience", asFUNCTION(RefleshSleepNaturalAll), "void RefleshSleepNaturalAll(as_s32 sleep)");
static as::RegisterGlobalFunction s_AbnormalNaturalAll("btl::audience", asFUNCTION(AbnormalNaturalAll), "void AbnormalNaturalAll(as_s32 sleep)");
static as::RegisterGlobalFunction s_SmallJumpAll("btl::audience", asFUNCTION(SmallJumpAll), "void SmallJumpAll()");
static as::RegisterGlobalFunction s_JoyEnding("btl::audience", asFUNCTION(JoyEnding), "void JoyEnding()");
static as::RegisterGlobalFunction s_DetectTargetPlayer("btl::audience", asFUNCTION(DetectTargetPlayer), "void DetectTargetPlayer(as_s32 no)");
static as::RegisterGlobalFunction s_DetectTargetEnemy("btl::audience", asFUNCTION(DetectTargetEnemy), "void DetectTargetEnemy(as_s32 no)");
static as::RegisterGlobalFunction s_DetectTargetPlayerEx("btl::audience", asFUNCTION(DetectTargetPlayerEx), "bool DetectTargetPlayerEx(as_s32 no)");
static as::RegisterGlobalFunction s_DetectTargetEnemyEx("btl::audience", asFUNCTION(DetectTargetEnemyEx), "bool DetectTargetEnemyEx(as_s32 no)");
static as::RegisterGlobalFunction s_GetTargetHitPosition("btl::audience", asFUNCTION(GetTargetHitPosition), "void GetTargetHitPosition(as_s32 no, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_GetTargetStatus("btl::audience", asFUNCTION(GetTargetStatus), "void GetTargetStatus(as_s32 no, as_s32 kind, as_s32& turn, as_s32& power)");
static as::RegisterGlobalFunction s_CheckTargetShadowGuard("btl::audience", asFUNCTION(CheckTargetShadowGuard), "bool CheckTargetShadowGuard(as_s32 no)");
static as::RegisterGlobalFunction s_CheckDamageTeresaTrans("btl::audience", asFUNCTION(CheckDamageTeresaTrans), "void CheckDamageTeresaTrans(as_s32 no, string weapon, string se)");
static as::RegisterGlobalFunction s_DetectPakkunEatTarget("btl::audience", asFUNCTION(DetectPakkunEatTarget), "as_s32 DetectPakkunEatTarget(as_s32 no)");
static as::RegisterGlobalFunction s_MovePakkunToTarget("btl::audience", asFUNCTION(MovePakkunToTarget), "void MovePakkunToTarget(as_s32 no)");
static as::RegisterGlobalFunction s_ChangeStatus("btl::audience", asFUNCTION(ChangeStatus), "void ChangeStatus(as_s32 no, as_s32 status)");
static as::RegisterGlobalFunction s_GetStatus("btl::audience", asFUNCTION(GetStatus), "as_s32 GetStatus(as_s32 no)");
static as::RegisterGlobalFunction s_GetKind("btl::audience", asFUNCTION(GetKind), "as_s32 GetKind(as_s32 no)");
static as::RegisterGlobalFunction s_GetCount("btl::audience", asFUNCTION(GetCount), "float GetCount(as_s32 no)");
static as::RegisterGlobalFunction s_SetCount("btl::audience", asFUNCTION(SetCount), "void SetCount(as_s32 no, as_f32 count)");
static as::RegisterGlobalFunction s_GetTargetAud("btl::audience", asFUNCTION(GetTargetAud), "as_s32 GetTargetAud(as_s32 no)");
static as::RegisterGlobalFunction s_SetTargetAud("btl::audience", asFUNCTION(SetTargetAud), "void SetTargetAud(as_s32 no, as_s32 target)");
static as::RegisterGlobalFunction s_SetSleepTurn("btl::audience", asFUNCTION(SetSleepTurn), "void SetSleepTurn(as_s32 no, as_s32 turn)");
static as::RegisterGlobalFunction s_SetShellTurn("btl::audience", asFUNCTION(SetShellTurn), "void SetShellTurn(as_s32 no, as_s32 turn)");
static as::RegisterGlobalFunction s_GetPakkunDstNo("btl::audience", asFUNCTION(GetPakkunDstNo), "as_s32 GetPakkunDstNo(as_s32 no)");
static as::RegisterGlobalFunction s_SetPakkunDstNo("btl::audience", asFUNCTION(SetPakkunDstNo), "void SetPakkunDstNo(as_s32 no, as_s32 target)");
static as::RegisterGlobalFunction s_IsEscapeChangeOK("btl::audience", asFUNCTION(IsEscapeChangeOK), "bool IsEscapeChangeOK(as_s32 no)");
static as::RegisterGlobalFunction s_GetAudienceTargetNum("btl::audience", asFUNCTION(GetAudienceTargetNum), "as_f32 GetAudienceTargetNum()");
static as::RegisterGlobalFunction s_AddAudienceTargetNum("btl::audience", asFUNCTION(AddAudienceTargetNum), "void AddAudienceTargetNum(as_f32 num)");
static as::RegisterGlobalFunction s_GetAudienceTargetExtraNum("btl::audience", asFUNCTION(GetAudienceTargetExtraNum), "as_f32 GetAudienceTargetExtraNum()");
static as::RegisterGlobalFunction s_GetAudienceBaseNum("btl::audience", asFUNCTION(GetAudienceBaseNum), "as_f32 GetAudienceBaseNum()");
static as::RegisterGlobalFunction s_GetAudienceNum("btl::audience", asFUNCTION(GetAudienceNum), "as_s32 GetAudienceNum()");
static as::RegisterGlobalFunction s_GetAudienceMax("btl::audience", asFUNCTION(GetAudienceMax), "as_s32 GetAudienceMax()");
static as::RegisterGlobalFunction s_GetBattleAudienceBaseNum("btl::audience", asFUNCTION(GetBattleAudienceBaseNum), "as_s32 GetBattleAudienceBaseNum()");
static as::RegisterGlobalFunction s_SetWorkFrame("btl::audience", asFUNCTION(SetWorkFrame), "void SetWorkFrame(int no, float frame)");
static as::RegisterGlobalFunction s_GetWorkFrame("btl::audience", asFUNCTION(GetWorkFrame), "as_f32 GetWorkFrame(int no)");
static as::RegisterGlobalFunction s_SetWorkCount("btl::audience", asFUNCTION(SetWorkCount), "void SetWorkCount(int no, float count)");
static as::RegisterGlobalFunction s_GetWorkCount("btl::audience", asFUNCTION(GetWorkCount), "as_f32 GetWorkCount(int no)");
static as::RegisterGlobalFunction s_CheckThrowItemIsTrash("btl::audience", asFUNCTION(CheckThrowItemIsTrash), "bool CheckThrowItemIsTrash()");
static as::RegisterGlobalFunction s_IsLevelUpFever("btl::audience", asFUNCTION(IsLevelUpFever), "bool IsLevelUpFever()");
static as::RegisterGlobalFunction s_GetAudienceNoFromOffset("btl::audience", asFUNCTION(GetAudienceNoFromOffset), "as_s32 GetAudienceNoFromOffset(as_s32 no, as_s32 off_x, as_s32 off_y)");
static as::RegisterGlobalFunction s_IsExist("btl::audience", asFUNCTION(IsExist), "bool IsExist(as_s32 no)");
static as::RegisterGlobalFunction s_PuniAllEscape("btl::audience", asFUNCTION(PuniAllEscape), "void PuniAllEscape()");
static as::RegisterGlobalFunction s_GetSysCtrl("btl::audience", asFUNCTION(GetSysCtrl), "bool GetSysCtrl(as_s32 no)");
static as::RegisterGlobalFunction s_GetItemOnIndex("btl::audience", asFUNCTION(GetItemOnIndex), "as_s32 GetItemOnIndex(as_s32 no)");
static as::RegisterGlobalFunction s_SetItemOnIndex("btl::audience", asFUNCTION(SetItemOnIndex), "void SetItemOnIndex(as_s32 no, as_s32 index)");
static as::RegisterGlobalFunction s_GetSeq("btl::audience", asFUNCTION(GetSeq), "as_s32 GetSeq(as_s32 no)");
static as::RegisterGlobalFunction s_EnableOutOfScreenCtrl("btl::audience", asFUNCTION(EnableOutOfScreenCtrl), "void EnableOutOfScreenCtrl(as_s32 no)");
static as::RegisterGlobalFunction s_DisableOutOfScreenCtrl("btl::audience", asFUNCTION(DisableOutOfScreenCtrl), "void DisableOutOfScreenCtrl(as_s32 no)");
static as::RegisterGlobalFunction s_ResetItemFlag("btl::audience", asFUNCTION(ResetItemFlag), "void ResetItemFlag(as_s32 index)");
static as::RegisterGlobalFunction s_CheckItemFlag("btl::audience", asFUNCTION(CheckItemFlag), "bool CheckItemFlag(as_s32 index, as_s32 flag)");
static as::RegisterGlobalFunction s_OnItemFlag("btl::audience", asFUNCTION(OnItemFlag), "void OnItemFlag(as_s32 index, as_s32 flag)");
static as::RegisterGlobalFunction s_OffItemFlag("btl::audience", asFUNCTION(OffItemFlag), "void OffItemFlag(as_s32 index, as_s32 flag)");
static as::RegisterGlobalFunction s_GetItemCount("btl::audience", asFUNCTION(GetItemCount), "as_f32 GetItemCount(as_s32 index)");
static as::RegisterGlobalFunction s_SetItemCount("btl::audience", asFUNCTION(SetItemCount), "void SetItemCount(as_s32 index, as_f32 count)");
static as::RegisterGlobalFunction s_GetItemNo("btl::audience", asFUNCTION(GetItemNo), "string GetItemNo(as_s32 index)");
static as::RegisterGlobalFunction s_GetItemSeq("btl::audience", asFUNCTION(GetItemSeq), "as_s32 GetItemSeq(as_s32 index)");
static as::RegisterGlobalFunction s_PartyCarryOut("btl::audience", asFUNCTION(PartyCarryOut), "void PartyCarryOut()");
static as::RegisterGlobalFunction s_PartyCarryIn("btl::audience", asFUNCTION(PartyCarryIn), "void PartyCarryIn()");
static as::RegisterGlobalFunction s_SetMoveSpeed("btl::audience", asFUNCTION(SetMoveSpeed), "void SetMoveSpeed(as_s32 no, as_f32 spd)");
static as::RegisterGlobalFunction s_SetJumpSpeed("btl::audience", asFUNCTION(SetJumpSpeed), "void SetJumpSpeed(as_s32 no, as_f32 spd)");
static as::RegisterGlobalFunction s_SetFallAccel("btl::audience", asFUNCTION(SetFallAccel), "void SetFallAccel(as_s32 no, as_f32 spd)");
static as::RegisterGlobalFunction s_JumpPosition("btl::audience", asFUNCTION(JumpPosition), "void JumpPosition(as_s32 no, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_JumpContinue("btl::audience", asFUNCTION(JumpContinue), "void JumpContinue(as_s32 no)");
static as::RegisterGlobalFunction s_FallPosition("btl::audience", asFUNCTION(FallPosition), "void FallPosition(as_s32 no, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_MovePosition("btl::audience", asFUNCTION(MovePosition), "void MovePosition(as_s32 no, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count)");
static as::RegisterGlobalFunction s_DivePosition("btl::audience", asFUNCTION(DivePosition), "void DivePosition(as_s32 no, as_f32 ex, as_f32 ey, as_f32 ez, as_f32 count, as_s32 mode, as_s32 type, as_s32 linetype)");
