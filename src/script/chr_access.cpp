// The script namespace `chr`: where and how the player can access a character (the access box,
// its balloon, its direction type).

#include "as/context.h"
#include "as/register.h"
#include "math/vector.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/chr/hit_part.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

static const s32 AccessDirType_Around = 0;
static const s32 AccessDirType_FrontBack = 1;
static const s32 AccessDirType_Front = 2;
static const s32 AccessDirType_LeftHand = 4;
static const s32 AccessDirType_RightHand = 5;
static const s32 AccessDirType_Back = 3;
static const s32 AccessDirType_FrontBack_Tight = 6;
static const s32 AccessDirType_Front_Tight = 7;
static const s32 AccessDirType_Back_Tight = 8;
static const s32 AccessDirType_LeftHand_Tight = 9;
static const s32 AccessDirType_RightHand_Tight = 0xa;
static const s32 AccessDirType_Around_OmoteOK = 0xd;
static const s32 AccessDirType_FrontBack_OmoteOK = 0xe;
static const s32 AccessDirType_Front_OmoteOK = 0xf;
static const s32 AccessDirType_FrontLeftRight = 0xb;
static const s32 AccessDirType_NpcLike = 0xc;

/** Makes a character one that Mario can talk to or look at. */
static void CreateAccess(ChrHandle handle) {
    handle->createAccess();
    as::Context::current()->done();
}

/** Lets Mario access the character. */
static void EnableAccess(ChrHandle handle) {
    if (wld::chr::Access* access = handle->m_Access) {
        access->disabledTypes = 0;
    }
    as::Context::current()->done();
}

/** Keeps Mario from accessing the character. */
static void DisableAccess(ChrHandle handle) {
    if (wld::chr::Access* access = handle->m_Access) {
        access->disabledTypes = -1;
    }
    as::Context::current()->done();
}

/** Sets the balloon that shows when Mario can access the character, and what the access does. */
static void SetAccessBalloonType(ChrHandle handle, s32 balloonType, s32 actionType) {
    handle->setAccessBalloonType(balloonType, actionType);
    as::Context::current()->done();
}

/** Sets the height of the balloon as a share of the character's height. */
static void SetAccessBalloonOffsRate(ChrHandle handle, f32 rate) {
    handle->setAccessBalloonOffsRate(rate);
    as::Context::current()->done();
}

/** Sets how far above the character the balloon is. */
static void SetAccessBalloonOffsHeight(ChrHandle handle, f32 height) {
    handle->setAccessBalloonOffsHeight(height);
    as::Context::current()->done();
}

/** Sets the side the balloon is on. */
static void SetAccessBalloonDir(ChrHandle handle, s32 dir) {
    if (wld::chr::Access* access = handle->m_Access) {
        access->balloonDir = dir;
    }
    as::Context::current()->done();
}

/** Limits the access to directions within `range` of `dir`. */
static void SetAccessLimit(ChrHandle handle, f32 dir, f32 range) {
    handle->setAccessLimit(dir, range);
    as::Context::current()->done();
}

/** Sets how the direction of the access is taken. */
static void SetAccessDirType(ChrHandle handle, s32 type) {
    handle->m_AccessDirType = type;
    as::Context::current()->done();
}

/** Makes the reach of the access larger. */
static void SetAccessRangePlus(ChrHandle handle, f32 plus) {
    handle->m_AccessRangePlus = plus;
    as::Context::current()->done();
}

/** Turns the shape on that Mario must touch to access the character. */
static void EnableAccessRange(ChrHandle handle) {
    wld::chr::FindPart(handle.unchecked()->m_HitShape, "access")->m_Enabled = true;
    as::Context::current()->done();
}

/** Turns the shape off that Mario must touch to access the character. */
static void DisableAccessRange(ChrHandle handle) {
    wld::chr::FindPart(handle.unchecked()->m_HitShape, "access")->m_Enabled = false;
    as::Context::current()->done();
}

/** Where the access shape is, from the character. */
static math::Vec3 GetAccessOffsetPos(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_AccessOffsetPos;
}

/** The x of GetAccessOffsetPos. */
static f32 GetAccessOffsetPosX(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_AccessOffsetPos.get_x();
}

/** The y of GetAccessOffsetPos. */
static f32 GetAccessOffsetPosY(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_AccessOffsetPos.get_y();
}

/** The z of GetAccessOffsetPos. */
static f32 GetAccessOffsetPosZ(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_AccessOffsetPos.get_z();
}

/** Moves the access shape against the character. */
static void SetAccessOffsetPos(ChrHandle handle, math::Vec3 v) {
    Chr* chr = handle.operator->();
    chr->m_AccessOffsetPos = v;
    chr->refreshHitShape();
    as::Context::current()->done();
}

/** Sets the angle of the access. */
static void SetAccessAngle(ChrHandle handle, f32 angle) {
    handle->m_AccessAngle = angle;
    as::Context::current()->done();
}

/** The width of the access shape. */
static f32 GetAccessWidth(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_AccessSize.get_x();
}

/** The height of the access shape. */
static f32 GetAccessHeight(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_AccessSize.get_y();
}

/** The depth of the access shape. */
static f32 GetAccessDepth(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_AccessSize.get_z();
}

/** The size of the access shape. */
static math::Vec3 GetAccessSize(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_AccessSize;
}

/** Sets the size of the access shape. */
static void SetAccessSize(ChrHandle handle, math::Vec3 v) {
    Chr* chr = handle.operator->();
    chr->m_AccessSize = v;
    chr->m_AccessBaseSize = v;
    chr->refreshHitShape();
    as::Context::current()->done();
}

static as::RegisterGlobalProperty s_AccessDirType_Around("chr", "const as_s32 AccessDirType_Around", &AccessDirType_Around);
static as::RegisterGlobalProperty s_AccessDirType_FrontBack("chr", "const as_s32 AccessDirType_FrontBack", &AccessDirType_FrontBack);
static as::RegisterGlobalProperty s_AccessDirType_Front("chr", "const as_s32 AccessDirType_Front", &AccessDirType_Front);
static as::RegisterGlobalProperty s_AccessDirType_LeftHand("chr", "const as_s32 AccessDirType_LeftHand", &AccessDirType_LeftHand);
static as::RegisterGlobalProperty s_AccessDirType_RightHand("chr", "const as_s32 AccessDirType_RightHand", &AccessDirType_RightHand);
static as::RegisterGlobalProperty s_AccessDirType_Back("chr", "const as_s32 AccessDirType_Back", &AccessDirType_Back);
static as::RegisterGlobalProperty s_AccessDirType_FrontBack_Tight("chr", "const as_s32 AccessDirType_FrontBack_Tight", &AccessDirType_FrontBack_Tight);
static as::RegisterGlobalProperty s_AccessDirType_Front_Tight("chr", "const as_s32 AccessDirType_Front_Tight", &AccessDirType_Front_Tight);
static as::RegisterGlobalProperty s_AccessDirType_Back_Tight("chr", "const as_s32 AccessDirType_Back_Tight", &AccessDirType_Back_Tight);
static as::RegisterGlobalProperty s_AccessDirType_LeftHand_Tight("chr", "const as_s32 AccessDirType_LeftHand_Tight", &AccessDirType_LeftHand_Tight);
static as::RegisterGlobalProperty s_AccessDirType_RightHand_Tight("chr", "const as_s32 AccessDirType_RightHand_Tight", &AccessDirType_RightHand_Tight);
static as::RegisterGlobalProperty s_AccessDirType_Around_OmoteOK("chr", "const as_s32 AccessDirType_Around_OmoteOK", &AccessDirType_Around_OmoteOK);
static as::RegisterGlobalProperty s_AccessDirType_FrontBack_OmoteOK("chr", "const as_s32 AccessDirType_FrontBack_OmoteOK", &AccessDirType_FrontBack_OmoteOK);
static as::RegisterGlobalProperty s_AccessDirType_Front_OmoteOK("chr", "const as_s32 AccessDirType_Front_OmoteOK", &AccessDirType_Front_OmoteOK);
static as::RegisterGlobalProperty s_AccessDirType_FrontLeftRight("chr", "const as_s32 AccessDirType_FrontLeftRight", &AccessDirType_FrontLeftRight);
static as::RegisterGlobalProperty s_AccessDirType_NpcLike("chr", "const as_s32 AccessDirType_NpcLike", &AccessDirType_NpcLike);
static as::RegisterGlobalFunction s_CreateAccess("chr", asFUNCTION(CreateAccess), "void CreateAccess( Handle handle )");
static as::RegisterGlobalFunction s_EnableAccess("chr", asFUNCTION(EnableAccess), "void EnableAccess( Handle handle )");
static as::RegisterGlobalFunction s_DisableAccess("chr", asFUNCTION(DisableAccess), "void DisableAccess( Handle handle )");
static as::RegisterGlobalFunction s_SetAccessBalloonType("chr", asFUNCTION(SetAccessBalloonType), "void SetAccessBalloonType(Handle handle, s32 balloon_type, s32 action_type = chr::AccessType_Auto)");
static as::RegisterGlobalFunction s_SetAccessBalloonOffsRate("chr", asFUNCTION(SetAccessBalloonOffsRate), "void SetAccessBalloonOffsRate( Handle handle, float offs_rate )");
static as::RegisterGlobalFunction s_SetAccessBalloonOffsHeight("chr", asFUNCTION(SetAccessBalloonOffsHeight), "void SetAccessBalloonOffsHeight( Handle handle, float offs_height )");
static as::RegisterGlobalFunction s_SetAccessBalloonDir("chr", asFUNCTION(SetAccessBalloonDir), "void SetAccessBalloonDir(Handle handle, int balloon_dir)");
static as::RegisterGlobalFunction s_SetAccessLimit("chr", asFUNCTION(SetAccessLimit), "void SetAccessLimit(Handle handle, float dir, float range = 180.0f)");
static as::RegisterGlobalFunction s_SetAccessDirType("chr", asFUNCTION(SetAccessDirType), "void SetAccessDirType(Handle handle, int type)");
static as::RegisterGlobalFunction s_SetAccessRangePlus("chr", asFUNCTION(SetAccessRangePlus), "void SetAccessRangePlus( Handle handle, float plus_range )");
static as::RegisterGlobalFunction s_EnableAccessRange("chr", asFUNCTION(EnableAccessRange), "void EnableAccessRange( Handle handle )");
static as::RegisterGlobalFunction s_DisableAccessRange("chr", asFUNCTION(DisableAccessRange), "void DisableAccessRange( Handle handle )");
static as::RegisterGlobalFunction s_GetAccessOffsetPos("chr", asFUNCTION(GetAccessOffsetPos), "math::Vec3 GetAccessOffsetPos(Handle handle)");
static as::RegisterGlobalFunction s_GetAccessOffsetPosX("chr", asFUNCTION(GetAccessOffsetPosX), "as_f32 GetAccessOffsetPosX(Handle handle)");
static as::RegisterGlobalFunction s_GetAccessOffsetPosY("chr", asFUNCTION(GetAccessOffsetPosY), "as_f32 GetAccessOffsetPosY(Handle handle)");
static as::RegisterGlobalFunction s_GetAccessOffsetPosZ("chr", asFUNCTION(GetAccessOffsetPosZ), "as_f32 GetAccessOffsetPosZ(Handle handle)");
static as::RegisterGlobalFunction s_SetAccessOffsetPos("chr", asFUNCTION(SetAccessOffsetPos), "void SetAccessOffsetPos(Handle handle, math::Vec3 v)");
static as::RegisterGlobalFunction s_SetAccessAngle("chr", asFUNCTION(SetAccessAngle), "void SetAccessAngle(Handle handle, f32 angle_range)");
static as::RegisterGlobalFunction s_GetAccessWidth("chr", asFUNCTION(GetAccessWidth), "as_f32 GetAccessWidth(Handle handle)");
static as::RegisterGlobalFunction s_GetAccessHeight("chr", asFUNCTION(GetAccessHeight), "as_f32 GetAccessHeight(Handle handle)");
static as::RegisterGlobalFunction s_GetAccessDepth("chr", asFUNCTION(GetAccessDepth), "as_f32 GetAccessDepth(Handle handle)");
static as::RegisterGlobalFunction s_GetAccessSize("chr", asFUNCTION(GetAccessSize), "math::Vec3 GetAccessSize(Handle handle)");
static as::RegisterGlobalFunction s_SetAccessSize("chr", asFUNCTION(SetAccessSize), "void SetAccessSize(Handle handle, math::Vec3 v)");
