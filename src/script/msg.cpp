// The script namespace `msg`: message windows (msg::Message) and their handles.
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
#include "msg/handle.h"
#include "script/game.h"

#define HIDDEN __attribute__((visibility("hidden")))

// The script type msg::MessageHandle (0x7100610fa0, 0x7100610fc0; not decompiled yet).
HIDDEN void ConstructMessageHandle(msg::Handle<msg::Message>* self);
HIDDEN void DestructMessageHandle(msg::Handle<msg::Message>* self);

namespace msg {

// Script constants (registered by address).
const s32 TogeDir_Up = 0;
const s32 TogeDir_Down = 1;
const s32 TogeDir_Left = 2;
const s32 TogeDir_Right = 3;
const s32 TogeFix_Up = 0;
const s32 TogeFix_Down = 1;
const s32 TogeFix_Left = 2;
const s32 TogeFix_Right = 3;
const s32 TogeFix_MiddleLeft = 4;
const s32 TogeFix_MiddleRight = 5;
const s32 TogeFix_SideLeft = 8;
const s32 TogeFix_SideRight = 9;
const s32 TogeFix_Center = 6;
const s32 TogeFix_UpLeft = 10;
const s32 TogeFix_UpRight = 11;
const s32 TogeFix_UpMiddleLeft = 12;
const s32 TogeFix_UpMiddleRight = 13;

}  // namespace msg

namespace msg {
namespace x {

// Script constants (registered by address).
const s32 LEFT = -350;
const s32 CENTER = 0;
const s32 RIGHT = 350;

}  // namespace x
}  // namespace msg

namespace msg {
namespace y {

// Script constants (registered by address).
const s32 UP = 350;
const s32 CENTER = 0;
const s32 DOWN = -300;

}  // namespace y
}  // namespace msg

HIDDEN s32 Print(const as::string& label);

HIDDEN s32 Print(wld::chr::ChrHandle handle, const as::string& label);

HIDDEN s32 PrintHideToge(wld::chr::ChrHandle handle, const as::string& label);

HIDDEN s32 PrintPartyHelp(wld::chr::ChrHandle handle, const as::string& label);

HIDDEN msg::Handle<msg::Message> Create(wld::chr::ChrHandle chr, const as::string& label);

HIDDEN msg::Handle<msg::Message> Create(const as::string& label);

HIDDEN msg::Handle<msg::Message> CreateFade(const as::string& label);

HIDDEN msg::Handle<msg::Message> Create3D(const as::string& label);

HIDDEN void Add(msg::Handle<msg::Message> handle, const as::string& label);

HIDDEN math::Vec2 CalcWindowPos(math::Vec3 pos, const as::string& label);

HIDDEN math::Vec2 CalcWindowSize(const as::string& label);

HIDDEN math::Vec3 GetPos(msg::Handle<msg::Message> handle);

HIDDEN void SetCenteringY(msg::Handle<msg::Message> handle, bool flag);

HIDDEN void SetTarget(msg::Handle<msg::Message> handle, f32 x, f32 y, f32 z);

HIDDEN void SetTarget(msg::Handle<msg::Message> handle, const math::Vec3& pos);

HIDDEN void SetTargetOffset(msg::Handle<msg::Message> handle, const math::Vec3& offsetPos);

HIDDEN void SetPriority(msg::Handle<msg::Message> handle);

HIDDEN void SetPosIndex(msg::Handle<msg::Message> handle, s32 dex);

HIDDEN void SetPosAuto(msg::Handle<msg::Message> handle);

HIDDEN void SetPos(msg::Handle<msg::Message> handle, f32 x, f32 y, f32 z);

HIDDEN void SetPos(msg::Handle<msg::Message> handle, f32 x, f32 y);

HIDDEN void SetPos(msg::Handle<msg::Message> handle, math::Vec2& pos);

HIDDEN void SetPosZ(msg::Handle<msg::Message> handle, f32 z);

HIDDEN void SetValue(msg::Handle<msg::Message> handle, s32 no, s32 value);

HIDDEN void SetValue(msg::Handle<msg::Message> handle, s32 no, const as::string& label);

HIDDEN void SetSelectWaitFrame(msg::Handle<msg::Message> handle, s32 frame);

HIDDEN void SetSelectDefaultCursor(msg::Handle<msg::Message> handle, s32 cursorPos);

HIDDEN void SetSelectFilter(msg::Handle<msg::Message> handle, u32 flag);

HIDDEN void SetSelectFilter(msg::Handle<msg::Message> handle, bool b0, bool b1, bool b2, bool b3, bool b4, bool b5, bool b6, bool b7, bool b8, bool b9, bool b10, bool b11);

HIDDEN void SetScrollFrameNum(msg::Handle<msg::Message> handle, s32 frame);

HIDDEN void SetTogeFixLong(msg::Handle<msg::Message> handle, bool flag);

HIDDEN void SetToge4(msg::Handle<msg::Message> handle, bool flag);

HIDDEN void SetTogeDir(msg::Handle<msg::Message> handle, s32 dir);

HIDDEN void SetTogeFix(msg::Handle<msg::Message> handle, s32 dir);

HIDDEN void SetTogeFixRotate(msg::Handle<msg::Message> handle, s32 dir, f32 deg);

HIDDEN void ShowToge(msg::Handle<msg::Message> handle);

HIDDEN void HideToge(msg::Handle<msg::Message> handle);

HIDDEN void AutoToge(msg::Handle<msg::Message> handle, bool enable);

HIDDEN void SetFollow(msg::Handle<msg::Message> handle, bool flag);

HIDDEN void SetFollowOffset(msg::Handle<msg::Message> handle, const math::Vec3& offsetPos);

HIDDEN void SetFollowClamp(msg::Handle<msg::Message> handle, bool flag);

HIDDEN void SetBillboard(msg::Handle<msg::Message> handle);

HIDDEN void SetScale(msg::Handle<msg::Message> handle, const math::Vec3& scale);

HIDDEN void EnableFaceLeft(msg::Handle<msg::Message> handle);

HIDDEN void EnableFaceRight(msg::Handle<msg::Message> handle);

HIDDEN void SetFaceState(msg::Handle<msg::Message> handle, const as::string& state);

HIDDEN void SetVoice(msg::Handle<msg::Message> handle, const as::string& label);

HIDDEN void SetSmallVoice2DMode(msg::Handle<msg::Message> handle, bool flag);

HIDDEN void EnableSmallVoice(msg::Handle<msg::Message> handle);

HIDDEN void DisableVoice(msg::Handle<msg::Message> handle);

HIDDEN void EnableVoice(msg::Handle<msg::Message> handle);

HIDDEN void EnableSmallTalkAnime(msg::Handle<msg::Message> handle);

HIDDEN void SetOpenSE(msg::Handle<msg::Message> handle, const as::string& openSE);

HIDDEN void SetCloseSE(msg::Handle<msg::Message> handle, const as::string& closeSE);

HIDDEN void SetScrollSE(msg::Handle<msg::Message> handle, const as::string& scrollSE);

HIDDEN void SetPageLastSE(msg::Handle<msg::Message> handle, const as::string& pageLastSE);

HIDDEN s32 GetPageNum(const as::string& label);

HIDDEN void SetPage(msg::Handle<msg::Message> handle, s32 page);

HIDDEN void EnableHintMode(msg::Handle<msg::Message> handle);

HIDDEN void SetTextOnly(msg::Handle<msg::Message> handle);

HIDDEN void SetAutoHide(msg::Handle<msg::Message> handle, bool flag);

HIDDEN void Open(msg::Handle<msg::Message> handle);

HIDDEN s32 GetLifeTime(msg::Handle<msg::Message> handle);

HIDDEN void WaitLife(msg::Handle<msg::Message> handle);

HIDDEN void CloseAll();

HIDDEN void Close(msg::Handle<msg::Message> handle);

HIDDEN void SetChrAnime(msg::Handle<msg::Message> handle, const as::string& talkAnime, const as::string& stayAnime);

HIDDEN void CloseQuick(msg::Handle<msg::Message> handle);

HIDDEN bool IsValid(msg::Handle<msg::Message> handle);

HIDDEN bool IsOnceStop(msg::Handle<msg::Message> handle);

HIDDEN void Restart(msg::Handle<msg::Message> handle);

HIDDEN bool IsTextEnd(msg::Handle<msg::Message> handle);

HIDDEN bool IsFinish(msg::Handle<msg::Message> handle);

HIDDEN s32 WaitNoAnime(msg::Handle<msg::Message> handle);

HIDDEN s32 Wait(msg::Handle<msg::Message> handle, const as::string& talkAnime, const as::string& stayAnime);

HIDDEN s32 WaitMsec(msg::Handle<msg::Message> handle, f32 waitMsec, const as::string& talkAnime, const as::string& stayAnime);

HIDDEN s32 WaitScript(msg::Handle<msg::Message> handle, const as::string& talkScript, const as::string& stayScript);

HIDDEN void DisableKeyWait(msg::Handle<msg::Message> handle);

HIDDEN as::string GetSelectItem(msg::Handle<msg::Message> handle);

HIDDEN bool IsOpenWindow();

HIDDEN void SetReadFlag(const as::string& msgLabel);

HIDDEN bool GetReadFlag(const as::string& msgLabel);

HIDDEN void ClearReadFlag(const as::string& msgLabel);

HIDDEN void ClearSkipFlag(const as::string& msgLabel);

HIDDEN void SetNoSkip(msg::Handle<msg::Message> handle);

HIDDEN void Shake(msg::Handle<msg::Message> handle, s32 count, f32 ampX, f32 ampY);

HIDDEN void LoadMapSlot(const as::string& fileName);

HIDDEN as::string GetText(const as::string& label);

HIDDEN s32 GetTextCharNum(const as::string& label);

HIDDEN bool IsSpace(const as::string& label, s32 count);

HIDDEN void GetEvtCoin(s32 coinNum, wld::chr::ChrHandle chr);

HIDDEN void GetEvt(wld::fld::item::ItemHandle handle, bool quick, bool isFull, bool isTransparent);

HIDDEN void GetEvt(const as::string& baseMsg, const as::string& itemID, wld::chr::ChrHandle chr);

HIDDEN void GetEvt(const as::string& baseMsg, wld::fld::item::ItemHandle handle, wld::chr::ChrHandle chr);

HIDDEN void GetEvt(const as::string& msg, wld::chr::ChrHandle chr);

HIDDEN void GetEvt(const as::string& msg, const math::Vec3& pos);

HIDDEN void GetEvtFade(const as::string& msg, const math::Vec3& pos);

HIDDEN void GetEvt2(wld::fld::item::ItemHandle handle);

HIDDEN void GetEvt2(const as::string& msg);

HIDDEN void UseEvt(wld::fld::item::ItemHandle handle);

HIDDEN void UseEvt(const as::string& msg);

HIDDEN void UseEvt(const as::string& baseMsg, const as::string& itemMsg, const as::string& se, f32 offsetPosY);

HIDDEN void UseEvtSimple(wld::fld::item::ItemHandle handle);

HIDDEN void UseEvtSimple(const as::string& msg);

// The script API.
static as::RegisterObjectType s_MessageHandle("msg", "MessageHandle", sizeof(msg::Handle<msg::Message>), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_MessageHandle_construct("msg", "MessageHandle", asFUNCTION(ConstructMessageHandle), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_MessageHandle_destruct("msg", "MessageHandle", asFUNCTION(DestructMessageHandle), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_MessageHandle_opAssign("msg", "MessageHandle", asMETHOD(msg::Handle<msg::Message>, operator=), "MessageHandle &opAssign(const MessageHandle &)", asCALL_THISCALL);
static as::RegisterGlobalProperty s_TogeDir_Up("msg", "const as_s32 TogeDir_Up", &msg::TogeDir_Up);
static as::RegisterGlobalProperty s_TogeDir_Down("msg", "const as_s32 TogeDir_Down", &msg::TogeDir_Down);
static as::RegisterGlobalProperty s_TogeDir_Left("msg", "const as_s32 TogeDir_Left", &msg::TogeDir_Left);
static as::RegisterGlobalProperty s_TogeDir_Right("msg", "const as_s32 TogeDir_Right", &msg::TogeDir_Right);
static as::RegisterGlobalProperty s_TogeFix_Up("msg", "const as_s32 TogeFix_Up", &msg::TogeFix_Up);
static as::RegisterGlobalProperty s_TogeFix_Down("msg", "const as_s32 TogeFix_Down", &msg::TogeFix_Down);
static as::RegisterGlobalProperty s_TogeFix_Left("msg", "const as_s32 TogeFix_Left", &msg::TogeFix_Left);
static as::RegisterGlobalProperty s_TogeFix_Right("msg", "const as_s32 TogeFix_Right", &msg::TogeFix_Right);
static as::RegisterGlobalProperty s_TogeFix_MiddleLeft("msg", "const as_s32 TogeFix_MiddleLeft", &msg::TogeFix_MiddleLeft);
static as::RegisterGlobalProperty s_TogeFix_MiddleRight("msg", "const as_s32 TogeFix_MiddleRight", &msg::TogeFix_MiddleRight);
static as::RegisterGlobalProperty s_TogeFix_SideLeft("msg", "const as_s32 TogeFix_SideLeft", &msg::TogeFix_SideLeft);
static as::RegisterGlobalProperty s_TogeFix_SideRight("msg", "const as_s32 TogeFix_SideRight", &msg::TogeFix_SideRight);
static as::RegisterGlobalProperty s_TogeFix_Center("msg", "const as_s32 TogeFix_Center", &msg::TogeFix_Center);
static as::RegisterGlobalProperty s_TogeFix_UpLeft("msg", "const as_s32 TogeFix_UpLeft", &msg::TogeFix_UpLeft);
static as::RegisterGlobalProperty s_TogeFix_UpRight("msg", "const as_s32 TogeFix_UpRight", &msg::TogeFix_UpRight);
static as::RegisterGlobalProperty s_TogeFix_UpMiddleLeft("msg", "const as_s32 TogeFix_UpMiddleLeft", &msg::TogeFix_UpMiddleLeft);
static as::RegisterGlobalProperty s_TogeFix_UpMiddleRight("msg", "const as_s32 TogeFix_UpMiddleRight", &msg::TogeFix_UpMiddleRight);
static as::RegisterGlobalFunction s_Print("msg", asFUNCTIONPR(Print, (const as::string&), s32), "as_s32 Print(const string& label)");
static as::RegisterGlobalFunction s_Print2("msg", asFUNCTIONPR(Print, (wld::chr::ChrHandle, const as::string&), s32), "as_s32 Print(chr::Handle handle, const string& label)");
static as::RegisterGlobalFunction s_PrintHideToge("msg", asFUNCTION(PrintHideToge), "as_s32 PrintHideToge(chr::Handle handle, const string& label)");
static as::RegisterGlobalFunction s_PrintPartyHelp("msg", asFUNCTION(PrintPartyHelp), "as_s32 PrintPartyHelp(chr::Handle handle, const string& label)");
static as::RegisterGlobalFunction s_Create("msg", asFUNCTIONPR(Create, (wld::chr::ChrHandle, const as::string&), msg::Handle<msg::Message>), "MessageHandle Create(chr::Handle chr, const string& label)");
static as::RegisterGlobalFunction s_Create2("msg", asFUNCTIONPR(Create, (const as::string&), msg::Handle<msg::Message>), "MessageHandle Create(const string& label)");
static as::RegisterGlobalFunction s_CreateFade("msg", asFUNCTION(CreateFade), "MessageHandle CreateFade(const string& label)");
static as::RegisterGlobalFunction s_Create3D("msg", asFUNCTION(Create3D), "MessageHandle Create3D(const string& label)");
static as::RegisterGlobalFunction s_Add("msg", asFUNCTION(Add), "void Add(MessageHandle handle, const string& label)");
static as::RegisterGlobalFunction s_CalcWindowPos("msg", asFUNCTION(CalcWindowPos), "math::Vec2 CalcWindowPos(math::Vec3 pos, const string& label)");
static as::RegisterGlobalFunction s_CalcWindowSize("msg", asFUNCTION(CalcWindowSize), "math::Vec2 CalcWindowSize(const string& label)");
static as::RegisterGlobalFunction s_GetPos("msg", asFUNCTION(GetPos), "math::Vec3 GetPos(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetCenteringY("msg", asFUNCTION(SetCenteringY), "void SetCenteringY(MessageHandle handle, bool flag)");
static as::RegisterGlobalFunction s_SetTarget("msg", asFUNCTIONPR(SetTarget, (msg::Handle<msg::Message>, f32, f32, f32), void), "void SetTarget(MessageHandle handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetTarget2("msg", asFUNCTIONPR(SetTarget, (msg::Handle<msg::Message>, const math::Vec3&), void), "void SetTarget(MessageHandle handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetTargetOffset("msg", asFUNCTION(SetTargetOffset), "void SetTargetOffset(MessageHandle handle, const math::Vec3& offsetPos)");
static as::RegisterGlobalFunction s_SetPriority("msg", asFUNCTION(SetPriority), "void SetPriority(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetPosIndex("msg", asFUNCTION(SetPosIndex), "void SetPosIndex(MessageHandle handle, as_s32 index)");
static as::RegisterGlobalFunction s_SetPosAuto("msg", asFUNCTION(SetPosAuto), "void SetPosAuto(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetPos("msg", asFUNCTIONPR(SetPos, (msg::Handle<msg::Message>, f32, f32, f32), void), "void SetPos(MessageHandle handle, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetPos2("msg", asFUNCTIONPR(SetPos, (msg::Handle<msg::Message>, f32, f32), void), "void SetPos(MessageHandle handle, as_f32 x, as_f32 y)");
static as::RegisterGlobalFunction s_SetPos3("msg", asFUNCTIONPR(SetPos, (msg::Handle<msg::Message>, math::Vec2&), void), "void SetPos(MessageHandle handle, math::Vec2& pos)");
static as::RegisterGlobalFunction s_SetPosZ("msg", asFUNCTION(SetPosZ), "void SetPosZ(MessageHandle handle, as_f32 z)");
static as::RegisterGlobalFunction s_SetValue("msg", asFUNCTIONPR(SetValue, (msg::Handle<msg::Message>, s32, s32), void), "void SetValue(MessageHandle handle, as_s32 no, as_s32 value)");
static as::RegisterGlobalFunction s_SetValue2("msg", asFUNCTIONPR(SetValue, (msg::Handle<msg::Message>, s32, const as::string&), void), "void SetValue(MessageHandle handle, as_s32 no, const string& label)");
static as::RegisterGlobalFunction s_SetSelectWaitFrame("msg", asFUNCTION(SetSelectWaitFrame), "void SetSelectWaitFrame(MessageHandle handle, as_s32 frame)");
static as::RegisterGlobalFunction s_SetSelectDefaultCursor("msg", asFUNCTION(SetSelectDefaultCursor), "void SetSelectDefaultCursor(MessageHandle handle, as_s32 cursorPos)");
static as::RegisterGlobalFunction s_SetSelectFilter("msg", asFUNCTIONPR(SetSelectFilter, (msg::Handle<msg::Message>, u32), void), "void SetSelectFilter(MessageHandle handle, as_u32 flag)");
static as::RegisterGlobalFunction s_SetSelectFilter2("msg", asFUNCTIONPR(SetSelectFilter, (msg::Handle<msg::Message>, bool, bool, bool, bool, bool, bool, bool, bool, bool, bool, bool, bool), void), "void SetSelectFilter(MessageHandle handle, bool b0, bool b1=true, bool b2=true, bool b3=true, bool b4=true, bool b5=true, bool b6=true, bool b7=true, bool b8=true, bool b9=true, bool b10=true, bool b11=true)");
static as::RegisterGlobalFunction s_SetScrollFrameNum("msg", asFUNCTION(SetScrollFrameNum), "void SetScrollFrameNum(MessageHandle handle, int frame)");
static as::RegisterGlobalFunction s_SetTogeFixLong("msg", asFUNCTION(SetTogeFixLong), "void SetTogeFixLong(MessageHandle handle, bool flag)");
static as::RegisterGlobalFunction s_SetToge4("msg", asFUNCTION(SetToge4), "void SetToge4(MessageHandle handle, bool flag)");
static as::RegisterGlobalFunction s_SetTogeDir("msg", asFUNCTION(SetTogeDir), "void SetTogeDir(MessageHandle handle, as_s32 dir)");
static as::RegisterGlobalFunction s_SetTogeFix("msg", asFUNCTION(SetTogeFix), "void SetTogeFix(MessageHandle handle, as_s32 dir)");
static as::RegisterGlobalFunction s_SetTogeFixRotate("msg", asFUNCTION(SetTogeFixRotate), "void SetTogeFixRotate(MessageHandle handle, as_s32 dir, float deg)");
static as::RegisterGlobalFunction s_ShowToge("msg", asFUNCTION(ShowToge), "void ShowToge(MessageHandle handle)");
static as::RegisterGlobalFunction s_HideToge("msg", asFUNCTION(HideToge), "void HideToge(MessageHandle handle)");
static as::RegisterGlobalFunction s_AutoToge("msg", asFUNCTION(AutoToge), "void AutoToge(MessageHandle handle, bool enable)");
static as::RegisterGlobalFunction s_SetFollow("msg", asFUNCTION(SetFollow), "void SetFollow(MessageHandle handle, bool flag)");
static as::RegisterGlobalFunction s_SetFollowOffset("msg", asFUNCTION(SetFollowOffset), "void SetFollowOffset(MessageHandle handle, const math::Vec3& offsetPos=math::Vec3(0, 100, 0))");
static as::RegisterGlobalFunction s_SetFollowClamp("msg", asFUNCTION(SetFollowClamp), "void SetFollowClamp(MessageHandle handle, bool flag)");
static as::RegisterGlobalFunction s_SetBillboard("msg", asFUNCTION(SetBillboard), "void SetBillboard(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetScale("msg", asFUNCTION(SetScale), "void SetScale(MessageHandle handle, const math::Vec3& scale)");
static as::RegisterGlobalFunction s_EnableFaceLeft("msg", asFUNCTION(EnableFaceLeft), "void EnableFaceLeft(MessageHandle handle)");
static as::RegisterGlobalFunction s_EnableFaceRight("msg", asFUNCTION(EnableFaceRight), "void EnableFaceRight(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetFaceState("msg", asFUNCTION(SetFaceState), "void SetFaceState(MessageHandle handle, const string& state)");
static as::RegisterGlobalFunction s_SetVoice("msg", asFUNCTION(SetVoice), "void SetVoice(MessageHandle handle, const string& label=\"\")");
static as::RegisterGlobalFunction s_SetSmallVoice2DMode("msg", asFUNCTION(SetSmallVoice2DMode), "void SetSmallVoice2DMode(MessageHandle handle, bool flag)");
static as::RegisterGlobalFunction s_EnableSmallVoice("msg", asFUNCTION(EnableSmallVoice), "void EnableSmallVoice(MessageHandle handle)");
static as::RegisterGlobalFunction s_DisableVoice("msg", asFUNCTION(DisableVoice), "void DisableVoice(MessageHandle handle)");
static as::RegisterGlobalFunction s_EnableVoice("msg", asFUNCTION(EnableVoice), "void EnableVoice(MessageHandle handle)");
static as::RegisterGlobalFunction s_EnableSmallTalkAnime("msg", asFUNCTION(EnableSmallTalkAnime), "void EnableSmallTalkAnime(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetOpenSE("msg", asFUNCTION(SetOpenSE), "void SetOpenSE(MessageHandle handle, const string& openSE)");
static as::RegisterGlobalFunction s_SetCloseSE("msg", asFUNCTION(SetCloseSE), "void SetCloseSE(MessageHandle handle, const string& closeSE)");
static as::RegisterGlobalFunction s_SetScrollSE("msg", asFUNCTION(SetScrollSE), "void SetScrollSE(MessageHandle handle, const string& scrollSE)");
static as::RegisterGlobalFunction s_SetPageLastSE("msg", asFUNCTION(SetPageLastSE), "void SetPageLastSE(MessageHandle handle, const string& pageLastSE)");
static as::RegisterGlobalFunction s_GetPageNum("msg", asFUNCTION(GetPageNum), "int GetPageNum(const string& label)");
static as::RegisterGlobalFunction s_SetPage("msg", asFUNCTION(SetPage), "void SetPage(MessageHandle handle, int page)");
static as::RegisterGlobalFunction s_EnableHintMode("msg", asFUNCTION(EnableHintMode), "void EnableHintMode(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetTextOnly("msg", asFUNCTION(SetTextOnly), "void SetTextOnly(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetAutoHide("msg", asFUNCTION(SetAutoHide), "void SetAutoHide(MessageHandle handle, bool flag)");
static as::RegisterGlobalFunction s_Open("msg", asFUNCTION(Open), "void Open(MessageHandle handle)");
static as::RegisterGlobalFunction s_GetLifeTime("msg", asFUNCTION(GetLifeTime), "as_s32 GetLifeTime(MessageHandle handle)");
static as::RegisterGlobalFunction s_WaitLife("msg", asFUNCTION(WaitLife), "void WaitLife(MessageHandle handle)");
static as::RegisterGlobalFunction s_CloseAll("msg", asFUNCTION(CloseAll), "void CloseAll()");
static as::RegisterGlobalFunction s_Close("msg", asFUNCTION(Close), "void Close(MessageHandle handle)");
static as::RegisterGlobalFunction s_SetChrAnime("msg", asFUNCTION(SetChrAnime), "void SetChrAnime(MessageHandle handle, const string& talkAnime=\"会話\", const string& stayAnime=\"静止\")");
static as::RegisterGlobalFunction s_CloseQuick("msg", asFUNCTION(CloseQuick), "void CloseQuick(MessageHandle handle)");
static as::RegisterGlobalFunction s_IsValid("msg", asFUNCTION(IsValid), "bool IsValid(MessageHandle handle)");
static as::RegisterGlobalFunction s_IsOnceStop("msg", asFUNCTION(IsOnceStop), "bool IsOnceStop(MessageHandle handle)");
static as::RegisterGlobalFunction s_Restart("msg", asFUNCTION(Restart), "void Restart(MessageHandle handle)");
static as::RegisterGlobalFunction s_IsTextEnd("msg", asFUNCTION(IsTextEnd), "bool IsTextEnd(MessageHandle handle)");
static as::RegisterGlobalFunction s_IsFinish("msg", asFUNCTION(IsFinish), "bool IsFinish(MessageHandle handle)");
static as::RegisterGlobalFunction s_WaitNoAnime("msg", asFUNCTION(WaitNoAnime), "as_s32 WaitNoAnime(MessageHandle handle)");
static as::RegisterGlobalFunction s_Wait("msg", asFUNCTION(Wait), "as_s32 Wait(MessageHandle handle, const string& talkAnime=\"会話\", const string& stayAnime=\"静止\")");
static as::RegisterGlobalFunction s_WaitMsec("msg", asFUNCTION(WaitMsec), "as_s32 WaitMsec(MessageHandle handle, f32 wait_msec, const string& talkAnime=\"会話\", const string& stayAnime=\"静止\")");
static as::RegisterGlobalFunction s_WaitScript("msg", asFUNCTION(WaitScript), "as_s32 WaitScript(MessageHandle handle, const string& talkScript, const string& stayScript)");
static as::RegisterGlobalFunction s_DisableKeyWait("msg", asFUNCTION(DisableKeyWait), "void DisableKeyWait(MessageHandle handle)");
static as::RegisterGlobalFunction s_GetSelectItem("msg", asFUNCTION(GetSelectItem), "string GetSelectItem(MessageHandle handle)");
static as::RegisterGlobalFunction s_IsOpenWindow("msg", asFUNCTION(IsOpenWindow), "bool IsOpenWindow()");
static as::RegisterGlobalFunction s_SetReadFlag("msg", asFUNCTION(SetReadFlag), "void SetReadFlag(const string& msgLabel)");
static as::RegisterGlobalFunction s_GetReadFlag("msg", asFUNCTION(GetReadFlag), "bool GetReadFlag(const string& msgLabel)");
static as::RegisterGlobalFunction s_ClearReadFlag("msg", asFUNCTION(ClearReadFlag), "void ClearReadFlag(const string& msgLabel)");
static as::RegisterGlobalFunction s_ClearSkipFlag("msg", asFUNCTION(ClearSkipFlag), "void ClearSkipFlag(const string& msgLabel)");
static as::RegisterGlobalFunction s_SetNoSkip("msg", asFUNCTION(SetNoSkip), "void SetNoSkip(MessageHandle handle)");
static as::RegisterGlobalFunction s_Shake("msg", asFUNCTION(Shake), "void Shake(MessageHandle handle, int count, float ampX, float ampY)");
static as::RegisterGlobalFunction s_LoadMapSlot("msg", asFUNCTION(LoadMapSlot), "void LoadMapSlot(const string& fileName)");
static as::RegisterGlobalFunction s_GetText("msg", asFUNCTION(GetText), "string GetText(const string& label)");
static as::RegisterGlobalFunction s_GetTextCharNum("msg", asFUNCTION(GetTextCharNum), "int GetTextCharNum(const string& label)");
static as::RegisterGlobalFunction s_IsSpace("msg", asFUNCTION(IsSpace), "bool IsSpace(const string& label, int count)");
static as::RegisterGlobalFunction s_GetEvtCoin("msg", asFUNCTION(GetEvtCoin), "void GetEvtCoin(int coinNum, chr::Handle chr = chr::Handle())");
static as::RegisterGlobalFunction s_GetEvt("msg", asFUNCTIONPR(GetEvt, (wld::fld::item::ItemHandle, bool, bool, bool), void), "void GetEvt(item::Handle handle, bool quick=false, bool isFull=false, bool isTransparent=false)");
static as::RegisterGlobalFunction s_GetEvt2("msg", asFUNCTIONPR(GetEvt, (const as::string&, const as::string&, wld::chr::ChrHandle), void), "void GetEvt(const string& baseMsg, const string& itemID, chr::Handle chr = chr::Handle())");
static as::RegisterGlobalFunction s_GetEvt3("msg", asFUNCTIONPR(GetEvt, (const as::string&, wld::fld::item::ItemHandle, wld::chr::ChrHandle), void), "void GetEvt(const string& baseMsg, item::Handle handle, chr::Handle chr = chr::Handle())");
static as::RegisterGlobalFunction s_GetEvt4("msg", asFUNCTIONPR(GetEvt, (const as::string&, wld::chr::ChrHandle), void), "void GetEvt(const string& msg, chr::Handle chr = chr::Handle())");
static as::RegisterGlobalFunction s_GetEvt5("msg", asFUNCTIONPR(GetEvt, (const as::string&, const math::Vec3&), void), "void GetEvt(const string& msg, const math::Vec3 &pos)");
static as::RegisterGlobalFunction s_GetEvtFade("msg", asFUNCTION(GetEvtFade), "void GetEvtFade(const string& msg, const math::Vec3 &pos)");
static as::RegisterGlobalFunction s_GetEvt22("msg", asFUNCTIONPR(GetEvt2, (wld::fld::item::ItemHandle), void), "void GetEvt2(item::Handle handle)");
static as::RegisterGlobalFunction s_GetEvt23("msg", asFUNCTIONPR(GetEvt2, (const as::string&), void), "void GetEvt2(const string& msg)");
static as::RegisterGlobalFunction s_UseEvt("msg", asFUNCTIONPR(UseEvt, (wld::fld::item::ItemHandle), void), "void UseEvt(item::Handle handle)");
static as::RegisterGlobalFunction s_UseEvt2("msg", asFUNCTIONPR(UseEvt, (const as::string&), void), "void UseEvt(const string& msg)");
static as::RegisterGlobalFunction s_UseEvt3("msg", asFUNCTIONPR(UseEvt, (const as::string&, const as::string&, const as::string&, f32), void), "void UseEvt(const string& baseMsg, const string& itemMsg, const string& se=\"SE_SYS_Decide_Normal\", float offsetPosY=0)");
static as::RegisterGlobalFunction s_UseEvtSimple("msg", asFUNCTIONPR(UseEvtSimple, (wld::fld::item::ItemHandle), void), "void UseEvtSimple(item::Handle handle)");
static as::RegisterGlobalFunction s_UseEvtSimple2("msg", asFUNCTIONPR(UseEvtSimple, (const as::string&), void), "void UseEvtSimple(const string& msg)");
static as::RegisterGlobalProperty s_LEFT("msg::x", "int LEFT", &msg::x::LEFT);
static as::RegisterGlobalProperty s_CENTER("msg::x", "int CENTER", &msg::x::CENTER);
static as::RegisterGlobalProperty s_RIGHT("msg::x", "int RIGHT", &msg::x::RIGHT);
static as::RegisterGlobalProperty s_UP("msg::y", "int UP", &msg::y::UP);
static as::RegisterGlobalProperty s_CENTER2("msg::y", "int CENTER", &msg::y::CENTER);
static as::RegisterGlobalProperty s_DOWN("msg::y", "int DOWN", &msg::y::DOWN);
