// The script namespace `gmap`: the field map (map objects, groups, materials, collision).
//
// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// data/lto_symbols.txt gives them stand-ins: the registration records take their addresses with
// adrp/add, as from this file.

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "math/vector.h"
#include "script/game.h"
#include "util/color.h"

#define HIDDEN __attribute__((visibility("hidden")))

namespace gmap {

// Script constants (registered by address).
const s32 LeftPull = 0;
const s32 LeftPush = 1;
const s32 RightPull = 2;
const s32 RightPush = 3;
const s32 CenterPull = 4;
const s32 CenterPush = 5;
const s32 LeftShutter = 6;
const s32 RightShutter = 7;
const s32 Auto = 8;
const s32 EntryArg_LinkID = 2;
const s32 EntryArg_Param1 = 3;
const s32 ExitArg_LinkID = 2;
const s32 ExitArg_Param1 = 3;
const s32 LinkType_Bero = 0;
const s32 LinkType_BeroBG = 1;
const s32 LinkType_BeroDoorBG = 2;
const s32 LinkType_Dokan = 3;
const s32 LinkType_DokanBG = 4;
const s32 LinkType_Door = 5;
const s32 LinkType_Goal = 6;
const s32 LinkType_Save = 7;
const s32 LinkType_Pitfall = 9;
const s32 LinkType_PitfallBG = 10;

}  // namespace gmap

HIDDEN wld::fld::gmap::GmapHandle Entry();

HIDDEN as::string GetMapId();

HIDDEN as::string GetCourseId();

HIDDEN void WaitInitializeEvent();

HIDDEN void WaitFieldMain();

HIDDEN void LoadSettings(as::string& id);

HIDDEN void ChangeAnime(const as::string& animeName, s32 idx);

HIDDEN void ChangeAnimeForce(const as::string& animeName, s32 idx);

HIDDEN void WaitAnimeEnd(s32 idx);

HIDDEN void DestroyAnime(s32 idx);

HIDDEN bool IsAnimeContinue(s32 idx);

HIDDEN void WaitAnimeNextLoop(s32 idx);

HIDDEN void SetAnimeFrame(f32 frame, s32 dex);

HIDDEN f32 GetAnimeFrame(s32 dex);

HIDDEN void SetAnimeSpeed(f32 frame, s32 dex);

HIDDEN f32 GetAnimeSpeed(s32 dex);

HIDDEN f32 GetTotalAnimeFrame(s32 dex);

HIDDEN as::string GetAnimeName(s32 dex);

HIDDEN void WaitAnimeFrame(f32 frame, s32 dex);

HIDDEN void SetAnimeStopSystemFlag(bool stop, s32 dex, s32 sysFlag);

HIDDEN math::Vec3 GetLctPos(const as::string& lctName);

HIDDEN bool IsLctVisible(const as::string& lctName, bool recursive);

HIDDEN void SetLctVisible(const as::string& lctName, bool visible);

HIDDEN void Exit(const as::string& id, bool disableNoAutoCinema, bool disablePushDeathGroupLog);

HIDDEN void ExitEvent(const as::string& id, bool disableNoAutoCinema, bool disablePushDeathGroupLog);

HIDDEN void DisablePushDeathGroupLog();

HIDDEN void LinkGetPos(const as::string& id, f32& x, f32& y, f32& z, bool checkGround);

HIDDEN bool LinkGetGoalPos(const as::string& id, f32& x, f32& y, f32& z, bool checkGround);

HIDDEN void LinkGetDirection(const as::string& id, f32& dir);

HIDDEN as::string LinkGetLocate(const as::string& id);

HIDDEN bool LinkCheckWalk(const as::string& id);

HIDDEN as::string LinkGetType(const as::string& id);

HIDDEN s32 LinkGetDoorType(const as::string& id);

HIDDEN bool LinkCheckDoorToDoor(const as::string& id);

HIDDEN bool LinkCheckDoorDown(const as::string& id);

HIDDEN as::string LinkGetMarioDir(const as::string& id);

HIDDEN void LinkGetDokanConfig(const as::string& id, as::string& lobj, as::string& anim, as::string& camera, s32& animIndex, bool& isReverse);

HIDDEN as::string LinkGetFuncEnterName(const as::string& id);

HIDDEN as::string LinkGetFuncExitName(const as::string& id);

HIDDEN as::string LinkGetFuncEnterNameDefault(const as::string& id);

HIDDEN as::string LinkGetFuncExitNameDefault(const as::string& id);

HIDDEN as::string LinkGetExitName();

HIDDEN as::string LinkGetNextName();

HIDDEN void LinkCancel(const as::string& id);

HIDDEN void LinkUncancel(const as::string& id);

HIDDEN void LinkExitCancel();

HIDDEN void LinkExitUncancel();

HIDDEN bool LinkCheckSameMap();

HIDDEN bool LinkCheckSameGroup();

HIDDEN as::string GetLastEnterNode();

HIDDEN as::string GetLastExitNode();

HIDDEN void DisableCourseCaption();

HIDDEN void EnableCourseCaption();

HIDDEN bool CheckCourseCaption();

HIDDEN as::string GetArriveID();

HIDDEN as::string LinkGetExitFadeOut(const as::string& linkId);

HIDDEN as::string LinkGetNextFadeIn(const as::string& linkId);

HIDDEN void LinkSetFade(const as::string& linkId, const as::string& exitFadeOut, const as::string& nextFadeIn);

HIDDEN bool IsEnterMapBG(const as::string& linkId);

HIDDEN void LinkSetNextName(const as::string& linkId, const as::string& nextMap);

HIDDEN as::string GetLastMapId();

HIDDEN as::string GetLastCourseId();

HIDDEN as::string GetLastStageId();

HIDDEN void SetIgnoreDokanName();

HIDDEN void SetDisableMeshCollision(const as::string& mesh, bool ignore, bool copyToChildren);

HIDDEN void EnableMeshCollision(const as::string& mesh, bool copyToChildren);

HIDDEN void DisableMeshCollision(const as::string& mesh, bool copyToChildren);

HIDDEN bool IsExistBoundingShape(const as::string& shapeName);

HIDDEN math::Vec3 GetBoundingShapePos(const as::string& shapeName);

HIDDEN math::Vec3 GetBoundingShapeSize(const as::string& shapeName);

HIDDEN bool IsContainBoundingBox(const as::string& boxName, const math::Vec3& pos);

HIDDEN bool IsContainBoundingBox(const as::string& boxName, const math::Vec3& pos, f32 expand);

HIDDEN bool SetBoundingShapePos(const as::string& boxName, const math::Vec3& pos);

HIDDEN bool AddBoundingBox(const as::string& boxName, const math::Vec3& center, const math::Vec3& bounds, const math::Mtx43& rotmtx);

HIDDEN void RemoveBoundingShape(const as::string& boxName);

HIDDEN void SetEnabledBoundingShape(const as::string& boxName, bool enabled);

HIDDEN void RoadCurveOff(as::string curveName);

HIDDEN void RoadCurveOn(as::string curveName);

HIDDEN void RoadCurveStartWithOnly(as::string curveNameStartWith);

HIDDEN void RoadCurveNotStartWithOnly(as::string curveNameStartWith);

HIDDEN void RoadCurveSetOffsetRotY_Deg(as::string curveName, f32 deg);

HIDDEN void RoadPlayModelOff(as::string curveName);

HIDDEN void RoadPlayModelOn(as::string curveName);

HIDDEN void HideNode(const as::string& name, bool copyToChildren);

HIDDEN void ShowNode(const as::string& name, bool copyToChildren);

HIDDEN bool IsHideNode(const as::string& name);

HIDDEN bool IsShowNode(const as::string& name);

HIDDEN void TranslateNode(const as::string& name, const math::Vec3& pos);

HIDDEN math::Vec3 GetWorldPosNode(const as::string& name);

HIDDEN math::Mtx43 GetWorldMtxNode(const as::string& name);

HIDDEN void ScaleNode(const as::string& name, const math::Vec3& scale);

HIDDEN void RotateNode(const as::string& name, const math::Vec3& rot);

HIDDEN as::string GetEntryBeroName();

HIDDEN bool IsSaveEntry();

static void KillAnimeSound(s32 idx) {
    as::Context::current()->done();
}

static void KillAnimeEffect(s32 idx) {
    as::Context::current()->done();
}

HIDDEN void SetBlendColor(s32 r, s32 g, s32 b, s32 a);

HIDDEN void SetBlendColor2(s32 r, s32 g, s32 b, s32 a);

HIDDEN void SetBoundingTypeDynamic();

HIDDEN void SetBoundingTypeDefault();

HIDDEN as::ScriptHandle GetScript();

HIDDEN void SelectSameLocateLink(const as::string& linkId);

// The script API.
static as::RegisterGlobalProperty s_LeftPull("gmap", "const as_s32 LeftPull", &gmap::LeftPull);
static as::RegisterGlobalProperty s_LeftPush("gmap", "const as_s32 LeftPush", &gmap::LeftPush);
static as::RegisterGlobalProperty s_RightPull("gmap", "const as_s32 RightPull", &gmap::RightPull);
static as::RegisterGlobalProperty s_RightPush("gmap", "const as_s32 RightPush", &gmap::RightPush);
static as::RegisterGlobalProperty s_CenterPull("gmap", "const as_s32 CenterPull", &gmap::CenterPull);
static as::RegisterGlobalProperty s_CenterPush("gmap", "const as_s32 CenterPush", &gmap::CenterPush);
static as::RegisterGlobalProperty s_LeftShutter("gmap", "const as_s32 LeftShutter", &gmap::LeftShutter);
static as::RegisterGlobalProperty s_RightShutter("gmap", "const as_s32 RightShutter", &gmap::RightShutter);
static as::RegisterGlobalProperty s_Auto("gmap", "const as_s32 Auto", &gmap::Auto);
static as::RegisterGlobalFunction s_Entry("gmap", asFUNCTION(Entry), "Handle Entry()");
static as::RegisterGlobalProperty s_EntryArg_LinkID("gmap", "const as_s32 EntryArg_LinkID", &gmap::EntryArg_LinkID);
static as::RegisterGlobalProperty s_EntryArg_Param1("gmap", "const as_s32 EntryArg_Param1", &gmap::EntryArg_Param1);
static as::RegisterGlobalProperty s_ExitArg_LinkID("gmap", "const as_s32 ExitArg_LinkID", &gmap::ExitArg_LinkID);
static as::RegisterGlobalProperty s_ExitArg_Param1("gmap", "const as_s32 ExitArg_Param1", &gmap::ExitArg_Param1);
static as::RegisterGlobalProperty s_LinkType_Bero("gmap", "const as_s32 LinkType_Bero", &gmap::LinkType_Bero);
static as::RegisterGlobalProperty s_LinkType_BeroBG("gmap", "const as_s32 LinkType_BeroBG", &gmap::LinkType_BeroBG);
static as::RegisterGlobalProperty s_LinkType_BeroDoorBG("gmap", "const as_s32 LinkType_BeroDoorBG", &gmap::LinkType_BeroDoorBG);
static as::RegisterGlobalProperty s_LinkType_Dokan("gmap", "const as_s32 LinkType_Dokan", &gmap::LinkType_Dokan);
static as::RegisterGlobalProperty s_LinkType_DokanBG("gmap", "const as_s32 LinkType_DokanBG", &gmap::LinkType_DokanBG);
static as::RegisterGlobalProperty s_LinkType_Door("gmap", "const as_s32 LinkType_Door", &gmap::LinkType_Door);
static as::RegisterGlobalProperty s_LinkType_Goal("gmap", "const as_s32 LinkType_Goal", &gmap::LinkType_Goal);
static as::RegisterGlobalProperty s_LinkType_Save("gmap", "const as_s32 LinkType_Save", &gmap::LinkType_Save);
static as::RegisterGlobalProperty s_LinkType_Pitfall("gmap", "const as_s32 LinkType_Pitfall", &gmap::LinkType_Pitfall);
static as::RegisterGlobalProperty s_LinkType_PitfallBG("gmap", "const as_s32 LinkType_PitfallBG", &gmap::LinkType_PitfallBG);
static as::RegisterGlobalFunction s_GetMapId("gmap", asFUNCTION(GetMapId), "string GetMapId(void)");
static as::RegisterGlobalFunction s_GetCourseId("gmap", asFUNCTION(GetCourseId), "string GetCourseId(void)");
static as::RegisterGlobalFunction s_WaitInitializeEvent("gmap", asFUNCTION(WaitInitializeEvent), "void WaitInitializeEvent(void)");
static as::RegisterGlobalFunction s_WaitFieldMain("gmap", asFUNCTION(WaitFieldMain), "void WaitFieldMain(void)");
static as::RegisterGlobalFunction s_LoadSettings("gmap", asFUNCTION(LoadSettings), "void LoadSettings(string& id)");
static as::RegisterGlobalFunction s_ChangeAnime("gmap", asFUNCTION(ChangeAnime), "void ChangeAnime( const string& anime_name, int idx = 0)");
static as::RegisterGlobalFunction s_ChangeAnimeForce("gmap", asFUNCTION(ChangeAnimeForce), "void ChangeAnimeForce( const string& anime_name, int idx = 0)");
static as::RegisterGlobalFunction s_WaitAnimeEnd("gmap", asFUNCTION(WaitAnimeEnd), "void WaitAnimeEnd( int idx = 0 )");
static as::RegisterGlobalFunction s_DestroyAnime("gmap", asFUNCTION(DestroyAnime), "void DestroyAnime( int idx = 0 )");
static as::RegisterGlobalFunction s_IsAnimeContinue("gmap", asFUNCTION(IsAnimeContinue), "bool IsAnimeContinue( int idx = 0 )");
static as::RegisterGlobalFunction s_WaitAnimeNextLoop("gmap", asFUNCTION(WaitAnimeNextLoop), "void WaitAnimeNextLoop( int idx = 0 )");
static as::RegisterGlobalFunction s_SetAnimeFrame("gmap", asFUNCTION(SetAnimeFrame), "void SetAnimeFrame( float frame, int index = 0 )");
static as::RegisterGlobalFunction s_GetAnimeFrame("gmap", asFUNCTION(GetAnimeFrame), "float GetAnimeFrame( int index = 0 )");
static as::RegisterGlobalFunction s_SetAnimeSpeed("gmap", asFUNCTION(SetAnimeSpeed), "void SetAnimeSpeed( float frame, int index = 0 )");
static as::RegisterGlobalFunction s_GetAnimeSpeed("gmap", asFUNCTION(GetAnimeSpeed), "float GetAnimeSpeed( int index = 0 )");
static as::RegisterGlobalFunction s_GetTotalAnimeFrame("gmap", asFUNCTION(GetTotalAnimeFrame), "float GetTotalAnimeFrame( int index = 0 )");
static as::RegisterGlobalFunction s_GetAnimeName("gmap", asFUNCTION(GetAnimeName), "string GetAnimeName( int index = 0 )");
static as::RegisterGlobalFunction s_WaitAnimeFrame("gmap", asFUNCTION(WaitAnimeFrame), "void WaitAnimeFrame( float frame, int index = 0 )");
static as::RegisterGlobalFunction s_SetAnimeStopSystemFlag("gmap", asFUNCTION(SetAnimeStopSystemFlag), "void SetAnimeStopSystemFlag(bool stop, s32 index=0, s32 sys_flag=-1)");
static as::RegisterGlobalFunction s_GetLctPos("gmap", asFUNCTION(GetLctPos), "math::Vec3 GetLctPos(const string& lct_name)");
static as::RegisterGlobalFunction s_IsLctVisible("gmap", asFUNCTION(IsLctVisible), "bool IsLctVisible(const string& lct_name, bool recursive)");
static as::RegisterGlobalFunction s_SetLctVisible("gmap", asFUNCTION(SetLctVisible), "void SetLctVisible(const string& lct_name, bool visible)");
static as::RegisterGlobalFunction s_Exit("gmap", asFUNCTION(Exit), "void Exit(const string& id, bool disable_no_auto_cinema = false, bool disable_push_death_group_log = false)");
static as::RegisterGlobalFunction s_ExitEvent("gmap", asFUNCTION(ExitEvent), "void ExitEvent(const string& id, bool disable_no_auto_cinema = false, bool disable_push_death_group_log = false)");
static as::RegisterGlobalFunction s_DisablePushDeathGroupLog("gmap", asFUNCTION(DisablePushDeathGroupLog), "void DisablePushDeathGroupLog()");
static as::RegisterGlobalFunction s_LinkGetPos("gmap", asFUNCTION(LinkGetPos), "void LinkGetPos(const string& id, float& x, float& y, float& z, bool check_ground = true)");
static as::RegisterGlobalFunction s_LinkGetGoalPos("gmap", asFUNCTION(LinkGetGoalPos), "bool LinkGetGoalPos(const string& id, float& x, float& y, float& z, bool check_ground = true)");
static as::RegisterGlobalFunction s_LinkGetDirection("gmap", asFUNCTION(LinkGetDirection), "void LinkGetDirection(const string& id, float& dir)");
static as::RegisterGlobalFunction s_LinkGetLocate("gmap", asFUNCTION(LinkGetLocate), "string LinkGetLocate(const string& id)");
static as::RegisterGlobalFunction s_LinkCheckWalk("gmap", asFUNCTION(LinkCheckWalk), "bool LinkCheckWalk(const string& id)");
static as::RegisterGlobalFunction s_LinkGetType("gmap", asFUNCTION(LinkGetType), "string LinkGetType(const string& id)");
static as::RegisterGlobalFunction s_LinkGetDoorType("gmap", asFUNCTION(LinkGetDoorType), "s32 LinkGetDoorType(const string& id)");
static as::RegisterGlobalFunction s_LinkCheckDoorToDoor("gmap", asFUNCTION(LinkCheckDoorToDoor), "bool LinkCheckDoorToDoor(const string& id)");
static as::RegisterGlobalFunction s_LinkCheckDoorDown("gmap", asFUNCTION(LinkCheckDoorDown), "bool LinkCheckDoorDown(const string& id)");
static as::RegisterGlobalFunction s_LinkGetMarioDir("gmap", asFUNCTION(LinkGetMarioDir), "string LinkGetMarioDir(const string& id)");
static as::RegisterGlobalFunction s_LinkGetDokanConfig("gmap", asFUNCTION(LinkGetDokanConfig), "void LinkGetDokanConfig(const string& id, string& lobj, string& anim, string& camera, int& anim_index, bool& is_reverse)");
static as::RegisterGlobalFunction s_LinkGetFuncEnterName("gmap", asFUNCTION(LinkGetFuncEnterName), "string LinkGetFuncEnterName(const string& id)");
static as::RegisterGlobalFunction s_LinkGetFuncExitName("gmap", asFUNCTION(LinkGetFuncExitName), "string LinkGetFuncExitName(const string& id)");
static as::RegisterGlobalFunction s_LinkGetFuncEnterNameDefault("gmap", asFUNCTION(LinkGetFuncEnterNameDefault), "string LinkGetFuncEnterNameDefault(const string& id)");
static as::RegisterGlobalFunction s_LinkGetFuncExitNameDefault("gmap", asFUNCTION(LinkGetFuncExitNameDefault), "string LinkGetFuncExitNameDefault(const string& id)");
static as::RegisterGlobalFunction s_LinkGetExitName("gmap", asFUNCTION(LinkGetExitName), "string LinkGetExitName(void)");
static as::RegisterGlobalFunction s_LinkGetNextName("gmap", asFUNCTION(LinkGetNextName), "string LinkGetNextName(void)");
static as::RegisterGlobalFunction s_LinkCancel("gmap", asFUNCTION(LinkCancel), "void LinkCancel(const string& id)");
static as::RegisterGlobalFunction s_LinkUncancel("gmap", asFUNCTION(LinkUncancel), "void LinkUncancel(const string& id)");
static as::RegisterGlobalFunction s_LinkExitCancel("gmap", asFUNCTION(LinkExitCancel), "void LinkExitCancel()");
static as::RegisterGlobalFunction s_LinkExitUncancel("gmap", asFUNCTION(LinkExitUncancel), "void LinkExitUncancel()");
static as::RegisterGlobalFunction s_LinkCheckSameMap("gmap", asFUNCTION(LinkCheckSameMap), "bool LinkCheckSameMap()");
static as::RegisterGlobalFunction s_LinkCheckSameGroup("gmap", asFUNCTION(LinkCheckSameGroup), "bool LinkCheckSameGroup()");
static as::RegisterGlobalFunction s_GetLastEnterNode("gmap", asFUNCTION(GetLastEnterNode), "string GetLastEnterNode()");
static as::RegisterGlobalFunction s_GetLastExitNode("gmap", asFUNCTION(GetLastExitNode), "string GetLastExitNode()");
static as::RegisterGlobalFunction s_DisableCourseCaption("gmap", asFUNCTION(DisableCourseCaption), "void DisableCourseCaption()");
static as::RegisterGlobalFunction s_EnableCourseCaption("gmap", asFUNCTION(EnableCourseCaption), "void EnableCourseCaption()");
static as::RegisterGlobalFunction s_CheckCourseCaption("gmap", asFUNCTION(CheckCourseCaption), "bool CheckCourseCaption()");
static as::RegisterGlobalFunction s_GetArriveID("gmap", asFUNCTION(GetArriveID), "string GetArriveID()");
static as::RegisterGlobalFunction s_LinkGetExitFadeOut("gmap", asFUNCTION(LinkGetExitFadeOut), "string LinkGetExitFadeOut(const string& link_id)");
static as::RegisterGlobalFunction s_LinkGetNextFadeIn("gmap", asFUNCTION(LinkGetNextFadeIn), "string LinkGetNextFadeIn(const string& link_id)");
static as::RegisterGlobalFunction s_LinkSetFade("gmap", asFUNCTION(LinkSetFade), "void LinkSetFade(const string& link_id, const string& exit_fade_out, const string& next_fade_in)");
static as::RegisterGlobalFunction s_IsEnterMapBG("gmap", asFUNCTION(IsEnterMapBG), "bool IsEnterMapBG(const string& link_id)");
static as::RegisterGlobalFunction s_LinkSetNextName("gmap", asFUNCTION(LinkSetNextName), "void LinkSetNextName(const string& link_id, const string& next_map)");
static as::RegisterGlobalFunction s_GetLastMapId("gmap", asFUNCTION(GetLastMapId), "string GetLastMapId()");
static as::RegisterGlobalFunction s_GetLastCourseId("gmap", asFUNCTION(GetLastCourseId), "string GetLastCourseId()");
static as::RegisterGlobalFunction s_GetLastStageId("gmap", asFUNCTION(GetLastStageId), "string GetLastStageId()");
static as::RegisterGlobalFunction s_SetIgnoreDokanName("gmap", asFUNCTION(SetIgnoreDokanName), "void SetIgnoreDokanName()");
static as::RegisterGlobalFunction s_SetDisableMeshCollision("gmap", asFUNCTION(SetDisableMeshCollision), "void SetDisableMeshCollision( const string& mesh, bool ignore, bool copyToChildren = true )");
static as::RegisterGlobalFunction s_EnableMeshCollision("gmap", asFUNCTION(EnableMeshCollision), "void EnableMeshCollision( const string& mesh, bool copyToChildren = true )");
static as::RegisterGlobalFunction s_DisableMeshCollision("gmap", asFUNCTION(DisableMeshCollision), "void DisableMeshCollision( const string& mesh, bool copyToChildren = true )");
static as::RegisterGlobalFunction s_IsExistBoundingShape("gmap", asFUNCTION(IsExistBoundingShape), "bool IsExistBoundingShape(const string& shape_name)");
static as::RegisterGlobalFunction s_GetBoundingShapePos("gmap", asFUNCTION(GetBoundingShapePos), "math::Vec3 GetBoundingShapePos(const string& shape_name)");
static as::RegisterGlobalFunction s_GetBoundingShapeSize("gmap", asFUNCTION(GetBoundingShapeSize), "math::Vec3 GetBoundingShapeSize(const string& shape_name)");
static as::RegisterGlobalFunction s_IsContainBoundingBox("gmap", asFUNCTIONPR(IsContainBoundingBox, (const as::string&, const math::Vec3&), bool), "bool IsContainBoundingBox(const string& box_name, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_IsContainBoundingBox2("gmap", asFUNCTIONPR(IsContainBoundingBox, (const as::string&, const math::Vec3&, f32), bool), "bool IsContainBoundingBox(const string& box_name, const math::Vec3& pos, float expand)");
static as::RegisterGlobalFunction s_SetBoundingShapePos("gmap", asFUNCTION(SetBoundingShapePos), "bool SetBoundingShapePos(const string& box_name, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_AddBoundingBox("gmap", asFUNCTION(AddBoundingBox), "bool AddBoundingBox(const string& box_name, const math::Vec3& center, const math::Vec3& bounds, const math::Mtx43& rotmtx)");
static as::RegisterGlobalFunction s_RemoveBoundingShape("gmap", asFUNCTION(RemoveBoundingShape), "void RemoveBoundingShape(const string& box_name)");
static as::RegisterGlobalFunction s_SetEnabledBoundingShape("gmap", asFUNCTION(SetEnabledBoundingShape), "void SetEnabledBoundingShape(const string& box_name, bool enabled)");
static as::RegisterGlobalFunction s_RoadCurveOff("gmap", asFUNCTION(RoadCurveOff), "void RoadCurveOff(string curveName)");
static as::RegisterGlobalFunction s_RoadCurveOn("gmap", asFUNCTION(RoadCurveOn), "void RoadCurveOn(string curveName)");
static as::RegisterGlobalFunction s_RoadCurveStartWithOnly("gmap", asFUNCTION(RoadCurveStartWithOnly), "void RoadCurveStartWithOnly(string curveNameStartWith)");
static as::RegisterGlobalFunction s_RoadCurveNotStartWithOnly("gmap", asFUNCTION(RoadCurveNotStartWithOnly), "void RoadCurveNotStartWithOnly(string curveNameStartWith)");
static as::RegisterGlobalFunction s_RoadCurveSetOffsetRotY_Deg("gmap", asFUNCTION(RoadCurveSetOffsetRotY_Deg), "void RoadCurveSetOffsetRotY_Deg(string curveName, float deg)");
static as::RegisterGlobalFunction s_RoadPlayModelOff("gmap", asFUNCTION(RoadPlayModelOff), "void RoadPlayModelOff(string curveName)");
static as::RegisterGlobalFunction s_RoadPlayModelOn("gmap", asFUNCTION(RoadPlayModelOn), "void RoadPlayModelOn(string curveName)");
static as::RegisterGlobalFunction s_HideNode("gmap", asFUNCTION(HideNode), "void HideNode(const string& name, bool copyToChildren=true)");
static as::RegisterGlobalFunction s_ShowNode("gmap", asFUNCTION(ShowNode), "void ShowNode(const string& name, bool copyToChildren=true)");
static as::RegisterGlobalFunction s_IsHideNode("gmap", asFUNCTION(IsHideNode), "bool IsHideNode(const string& name)");
static as::RegisterGlobalFunction s_IsShowNode("gmap", asFUNCTION(IsShowNode), "bool IsShowNode(const string& name)");
static as::RegisterGlobalFunction s_TranslateNode("gmap", asFUNCTION(TranslateNode), "void TranslateNode(const string& name, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetWorldPosNode("gmap", asFUNCTION(GetWorldPosNode), "math::Vec3 GetWorldPosNode(const string& name)");
static as::RegisterGlobalFunction s_GetWorldMtxNode("gmap", asFUNCTION(GetWorldMtxNode), "math::Mtx43 GetWorldMtxNode(const string& name)");
static as::RegisterGlobalFunction s_ScaleNode("gmap", asFUNCTION(ScaleNode), "void ScaleNode(const string& name, const math::Vec3& scale)");
static as::RegisterGlobalFunction s_RotateNode("gmap", asFUNCTION(RotateNode), "void RotateNode(const string& name, const math::Vec3& rot)");
static as::RegisterGlobalFunction s_GetEntryBeroName("gmap", asFUNCTION(GetEntryBeroName), "string GetEntryBeroName(void)");
static as::RegisterGlobalFunction s_IsSaveEntry("gmap", asFUNCTION(IsSaveEntry), "bool IsSaveEntry(void)");
static as::RegisterGlobalFunction s_KillAnimeSound("gmap", asFUNCTION(KillAnimeSound), "void KillAnimeSound(int idx=0)");
static as::RegisterGlobalFunction s_KillAnimeEffect("gmap", asFUNCTION(KillAnimeEffect), "void KillAnimeEffect(int idx=0)");
static as::RegisterGlobalFunction s_SetBlendColor("gmap", asFUNCTION(SetBlendColor), "void SetBlendColor(int r, int g, int b, int a)");
static as::RegisterGlobalFunction s_SetBlendColor2("gmap", asFUNCTION(SetBlendColor2), "void SetBlendColor2(int r, int g, int b, int a)");
static as::RegisterGlobalFunction s_SetBoundingTypeDynamic("gmap", asFUNCTION(SetBoundingTypeDynamic), "void SetBoundingTypeDynamic()");
static as::RegisterGlobalFunction s_SetBoundingTypeDefault("gmap", asFUNCTION(SetBoundingTypeDefault), "void SetBoundingTypeDefault()");
static as::RegisterGlobalFunction s_GetScript("gmap", asFUNCTION(GetScript), "as::ScriptHandle GetScript()");
static as::RegisterGlobalFunction s_SelectSameLocateLink("gmap", asFUNCTION(SelectSameLocateLink), "void SelectSameLocateLink(const as::string& link_id)");
