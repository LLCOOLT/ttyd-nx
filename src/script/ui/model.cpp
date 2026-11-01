// The script namespaces `ui::model`, `ui::hud` and `ui::kpa`: HUD layouts and the HUD.
//
// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// data/lto_symbols.txt gives them stand-ins: the registration records take their addresses with
// adrp/add, as from this file.

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "math/vector.h"
#include "msg/manager.h"
#include "script/game.h"
#include "ui/hud/hud.h"
#include "ui/hud/items.h"
#include "ui/manager.h"
#include "util/color.h"

#define HIDDEN __attribute__((visibility("hidden")))

namespace ui {
namespace hud {

// Script constants (registered by address).
const s32 GOR2EKI = 0;
const s32 EKI2PIK = 1;
const s32 PIK2EKI = 2;
const s32 EKI2GOR = 3;
const s32 Ranperu_NoKey = 0;
const s32 Ranperu_HaveKey = 1;
const s32 Password = 2;
const s32 Ranking = 0;
const s32 Exhibition = 1;
const s32 UseItemResult_None = 0;
const s32 UseItemResult_Decide = 1;
const s32 UseItemResult_Cancel = 2;
const s32 UseItemResult_Menu = 3;

}  // namespace hud
}  // namespace ui

static bool IsCompleteMonosiri() {
    as::Context::current()->done();
    return ui::hud::IsCompleteMonosiri();
}

static bool IsCompleteBadge() {
    as::Context::current()->done();
    return ui::hud::IsCompleteBadge();
}

static bool IsCompleteCooking() {
    as::Context::current()->done();
    return ui::hud::IsCompleteCooking();
}

static void WinOpenEnable() {
    ui::hud::g_WinWork.openRequested = false;
    ui::hud::g_WinWork.flags &= ~ui::hud::WIN_OPEN_DISABLED;
    as::Context::current()->done();
}

static void WinOpenDisable() {
    ui::hud::g_WinWork.flags |= ui::hud::WIN_OPEN_DISABLED;
    as::Context::current()->done();
}

HIDDEN void WaitStatus();

HIDDEN bool WinCheck();

HIDDEN void StatusForceUpdate();

HIDDEN bool StatusCoinIsStabled();

HIDDEN void StatusCoinHold(bool flag);

HIDDEN void StatusForceOpen();

HIDDEN void StatusForceOff();

HIDDEN void StatusForceClose();

HIDDEN void StatusWinDispOn();

HIDDEN void StatusWinDispOff();

static bool StatusIsClose() {
    as::Context::current()->done();
    return (ui::hud::g_StatusFlags & (ui::hud::STATUS_CLOSING | ui::hud::STATUS_CLOSED)) != 0;
}

static void StatusOpenStatusOnly() {
    ui::hud::g_StatusFlags |= ui::hud::STATUS_STATUS_ONLY;
    as::Context::current()->done();
}

static void StatusFlash(bool mario, bool party, bool fp, bool sp) {
    ui::hud::StatusFlash(mario, party, fp, sp);
    as::Context::current()->done();
}

static void StatusFlashCoin() {
    ui::hud::StatusFlashCoin();
    as::Context::current()->done();
}

static void StatusFlashStarPoint() {
    ui::hud::StatusFlashStarPoint();
    as::Context::current()->done();
}

HIDDEN void StatusFlashWait();

static void StatusMonteOn(bool onlyLayout) {
    ui::g_Manager->m_Status->monteOn(true, onlyLayout);
    as::Context::current()->done();
}

HIDDEN void StatusMonteOff();

static s32 StatusMonteGetChanging() {
    s32 changing = ui::g_Manager->m_Status->m_MonteChanging;
    as::Context::current()->done();
    return changing;
}

static void StatusShineOn() {
    ui::g_Manager->m_Status->shineOn();
    as::Context::current()->done();
}

HIDDEN void StatusShineOff();

static void StatusStarPieceOn() {
    ui::g_Manager->m_Status->starPieceOn();
    as::Context::current()->done();
}

HIDDEN void StatusStarPieceOff();

static void StatusItemOn() {
    ui::g_Manager->m_Status->itemOn(0);
    as::Context::current()->done();
}

HIDDEN void StatusItemOff();

HIDDEN void StatusItemOn_yuu();

HIDDEN void StatusItemOff_yuu();

HIDDEN void ExplainSetItem(const as::string& itemId);

HIDDEN void ExplainIn();

static void ExplainOut() {
    ui::g_Manager->m_Explain->out(0);
    as::Context::current()->done();
}

static void ExplainEnableControl(bool enable) {
    ui::g_Manager->m_Explain->m_ControlEnabled = enable;
    as::Context::current()->done();
}

static void SkipOn() {
    ui::g_Manager->m_Skip->on();
    as::Context::current()->done();
}

HIDDEN void SkipOff();

HIDDEN void CreateSkip();

static void DestroySkip() {
    ui::Manager* manager = ui::g_Manager;
    ui::hud::Skip* skip = manager->m_Skip;
    if (skip != nullptr) {
        skip->m_Destroy = true;
        manager->m_Skip = nullptr;
    }
    as::Context::current()->done();
}

static void StartDemoIncomingMail() {
    ui::g_Manager->m_MailNotice->m_DemoMode = 1;
    as::Context::current()->done();
}

static void EndDemoIncomingMail() {
    ui::g_Manager->m_MailNotice->m_DemoMode = 0;
    as::Context::current()->done();
}

HIDDEN as::string GetCaptionCourseName();

static void OpenCaption() {
    ui::g_Manager->m_Caption->open(1, 0, false);
    as::Context::current()->done();
}

static void OpenCaptionEvent() {
    ui::g_Manager->m_Caption->open(1, 0, true);
    as::Context::current()->done();
}

HIDDEN void SetCaption(const as::string& msgLabel, const as::string& stayMsgLabel, bool overwrite, bool openRequest);

HIDDEN void SetCaption(const as::string& msgLabel, bool overwrite, bool openRequest);

static void CloseCaption() {
    ui::hud::Caption* caption = ui::g_Manager->m_Caption;
    if (caption->m_State < ui::hud::CAPTION_STATE_CLOSE) {
        caption->m_State = ui::hud::CAPTION_STATE_CLOSE;
    }
    as::Context::current()->done();
}

static void StopCaption(bool stop) {
    ui::g_Manager->m_Caption->m_Stopped = stop;
    as::Context::current()->done();
}

HIDDEN void OpenTelop(const as::string& msgLabel, s32 posIndex, s32 msec);

static s32 GetLectureWait() {
    as::Context::current()->done();
    return msg::g_Manager->m_LectureWait;
}

HIDDEN as::string ShowKeyboard();

HIDDEN void BeginKeyboard(s32 type);

HIDDEN as::string WaitKeyboard();

HIDDEN void EndKeyboard();

static void SetupToOffScreenKeyboard() {
    ui::g_Manager->m_Keyboard->setupToOffScreen();
    as::Context::current()->done();
}

HIDDEN void BeginTouRanking(s32 type);

HIDDEN s32 WaitTouRanking();

HIDDEN void EndTouRanking();

HIDDEN as::string GetAcMasterMessage(s32 dex);

HIDDEN bool IsAcMasterAllOpen();

HIDDEN void AcMasterSetFlag();

HIDDEN s32 GetAcMasterPictureIndex(s32 dex);

HIDDEN void OpenMap(const as::string& mapId);

HIDDEN void UseItemOpen(const as::string& itemId);

HIDDEN void UseItemWait();

static s32 UseItemGetResult() {
    as::Context::current()->done();
    return ui::g_Manager->m_UseItem->m_Result;
}

HIDDEN void UseItemClose();

HIDDEN void Create(u64& work, const as::string& modelID, bool priority);

HIDDEN u64 Create(const as::string& modelID, bool priority);

HIDDEN void CreateToEarlyScene(u64& work, const as::string& modelID);

HIDDEN void CreateToMonitorScene(u64& work, const as::string& modelID);

HIDDEN void CreateTo3DScene(u64& work, const as::string& modelID);

HIDDEN void CreateToOffScreenScene(u64& work, const as::string& modelID);

static bool IsDebugHideDemoBln() {
    as::Context::current()->done();
    return msg::g_Manager->m_DebugHideDemoBalloon;
}

HIDDEN void CreateToFadeScene(u64& work, const as::string& modelID);

HIDDEN void CreateToVirtualScene(u64& work, const as::string& modelID);

static void Show(u64& work) {
    reinterpret_cast<ui::hud::Model*>(work)->m_Visible = true;
    as::Context::current()->done();
}

static void Hide(u64& work) {
    reinterpret_cast<ui::hud::Model*>(work)->m_Visible = false;
    as::Context::current()->done();
}

HIDDEN void SetPos(u64& work, f32 x, f32 y, f32 z);

HIDDEN void SetPos(u64& work, math::Vec3& pos);

HIDDEN void SetPos(u64& work, const as::string& node, math::Vec3& pos);

HIDDEN void SetScale(u64& work, math::Vec3& scale);

HIDDEN void SetRot(u64& work, f32 x, f32 y, f32 z);

HIDDEN void SetRot(u64& work, math::Vec3& rotate);

HIDDEN void SetRot(u64& work, const as::string& node, math::Vec3& rotate);

HIDDEN void SetTextLineHeight(u64& work, const as::string& node, s32 height);

HIDDEN void SetTextCursor(u64& work, const as::string& node, f32 x, f32 y);

HIDDEN void SetTextDrawFlagLeft(u64& work, const as::string& node);

HIDDEN void SetText(u64& work, const as::string& node, const as::string& msgLabel);

HIDDEN void SetText(u64& work, const as::string& node, const as::string& msgLabel, s32 value);

HIDDEN void SetText(u64& work, const as::string& node, const as::string& msgLabel, s32 value1, s32 value2);

HIDDEN void SetText(u64& work, const as::string& node, const as::string& msgLabel, s32 value1, s32 value2, s32 value3);

HIDDEN void SetText(u64& work, const as::string& node, const as::string& msgLabel, const as::string& value1, s32 value2);

HIDDEN f32 SetBindTextChar(u64& work, const as::string& lct, const as::string& node, const as::string& msgLabel, s32 count, s32 value0);

HIDDEN void SetBindText(u64& work, const as::string& lct, const as::string& node, const as::string& msgLabel);

HIDDEN void SetBindText(u64& work, const as::string& lct, const as::string& node, const as::string& msgLabel, s32 value, s32 value1, s32 value2);

HIDDEN s32 CalcTextWidth(u64& work, const as::string& node, const as::string& msgLabel);

HIDDEN void ChangeAnime(u64& work, const as::string& anime, s32 dex, bool force);

HIDDEN void ChangeAnime(u64& work, const as::string& lct, const as::string& anime, s32 dex, bool force);

HIDDEN void SetAnimeSpeed(u64& work, f32 step, s32 dex);

HIDDEN void SetAnimeSpeed(u64& work, const as::string& lct, f32 step, s32 dex);

HIDDEN void SetAnimeFrame(u64& work, f32 frame, s32 dex);

HIDDEN void SetAnimeFrame(u64& work, const as::string& lct, f32 frame, s32 dex);

HIDDEN f32 GetAnimeFrameNum(u64& work, s32 dex);

HIDDEN f32 GetAnimeFrameNum(u64& work, const as::string& lct, s32 dex);

HIDDEN bool HasAnime(u64& work, const as::string& name);

HIDDEN void WaitAnimeEnd(u64& work, s32 dex);

HIDDEN void WaitAnimeEnd(u64& work, const as::string& lct, s32 dex);

HIDDEN void ChangeImage(u64& work, const as::string& label);

HIDDEN void ItemTextureReplace(u64& work, const as::string& itemId);

HIDDEN void Show(u64& work, const as::string& node);

HIDDEN void Hide(u64& work, const as::string& node);

HIDDEN void ChangeLayer(u64& work);

HIDDEN void SetupCoin(u64& work, s32 num);

HIDDEN void CreateLocator(u64& work, const as::string& node);

HIDDEN void CreateLocator(u64& work, const as::string& node, const as::string& lctNode);

HIDDEN math::Vec3 GetLocatorWorldPos(u64& work, const as::string& node);

HIDDEN math::Vec3 GetLocatorWorldPos(u64& work, const as::string& node, const as::string& lctNode);

HIDDEN void SetLocatorPos(u64& work, const as::string& node, const math::Vec3& pos);

HIDDEN void SetLocatorRotate(u64& work, const as::string& node, const math::Vec3& rot);

HIDDEN void SetBillboard(u64& work);

HIDDEN void Close(u64& work);

HIDDEN void ChangeLayer_Ldr(u64& work);

HIDDEN void ChangeLayer_AfterPP2D(u64& work);

HIDDEN void ChangeLayer_AfterPPLate(u64& work);

HIDDEN void ChangeLayer_Default(u64& work);

HIDDEN void SetBaseToChangeLayer(u64& work);

HIDDEN void MaskFromGfxFilter(u64& work);

HIDDEN void UnmaskFromGfxFilter_Node(u64& work, const as::string& nodeName);

HIDDEN void MaskFromAfterUI_Node(u64& work, const as::string& nodeName);

HIDDEN void ApplyGlowFilter(u64& work, const as::string& nodeName, bool apply);

HIDDEN void SetTargetMonitorID(u64& work, s32 targetMonitorId);

HIDDEN void OffScreenBindCaptureTex(u64& work, const as::string& node, s32 captureIndex, bool isBeforeTex);

HIDDEN void OffScreenSetVisible(u64& work, const as::string& node, bool isVisible);

HIDDEN void OffscreenChangeRenderType(u64& work, s32 renderType);

HIDDEN void OffscreenChangeDepthCompType(u64& work, s32 depthCompType);

HIDDEN void Offscreen_BlendCaptureTex(u64& work, f32 blendRate, bool isBeforeTex);

HIDDEN void Offscreen_EnableBlendToFrameBuffer(u64& work, bool enable);

HIDDEN void Offscreen_BlendPixelPattern(u64& work, s32 blendPixelPattern);

HIDDEN void Offscreen_NonBlendPixelAlphaType(u64& work, s32 nonBlendPixelAlphaType);

HIDDEN void OffscreenSetUVScale(u64& work, math::Vec2 mulUvScale);

HIDDEN void OffscreenSetModelScale(u64& work, math::Vec2 mulUvScale);

HIDDEN void OffscreenSetModelScaleZ(u64& work, f32 mulModelScaleZ);

HIDDEN void OffscreenSettingSize(u64& work, math::Vec2 offscreenSize);

HIDDEN void OffscreenClip(u64& work, math::Vec3 pos, math::Vec3 scale, bool isCalcEveryTime);

HIDDEN void OffscreenClip_AABB(u64& work, math::Vec3 aabbMax, math::Vec3 aabbMin, bool isCalcEveryTime);

HIDDEN void OffscreenClip_Translate(u64& work, math::Vec3 pos);

HIDDEN void VAT_Play(u64& work, f32 timeScale);

HIDDEN void VAT_ChangeAnime(u64& work, const as::string& animName);

HIDDEN void VAT_WaitAnimeEnd(u64& work);

HIDDEN void VAT_SetFrame(u64& work, f32 frame);

HIDDEN f32 VAT_CurFrame(u64& work);

HIDDEN f32 VAT_EndFrame(u64& work);

static void Show() {
    ui::g_Manager->m_KpaUI->show();
    as::Context::current()->done();
}

HIDDEN void Hide();

static void KeySettingHide() {
    ui::g_Manager->m_KpaUI->keySettingHide();
    as::Context::current()->done();
}

static void KeySettingGround() {
    ui::g_Manager->m_KpaUI->keySettingGround();
    as::Context::current()->done();
}

static void KeySettingSea() {
    ui::g_Manager->m_KpaUI->keySettingSea();
    as::Context::current()->done();
}

static void KeySettingPaper() {
    ui::g_Manager->m_KpaUI->keySettingPaper();
    as::Context::current()->done();
}

static void KeySettingRoll() {
    ui::g_Manager->m_KpaUI->keySettingRoll();
    as::Context::current()->done();
}

static void KeySettingPlane() {
    ui::g_Manager->m_KpaUI->keySettingPlane();
    as::Context::current()->done();
}

HIDDEN void SetScore(s32 score);

HIDDEN void SetCoin(s32 coin);

HIDDEN void SetAnimeSpeed(f32 speed);

HIDDEN void SetTime(s32 time);

HIDDEN void SetWorld(s32 world, s32 stage);

HIDDEN void DispLife(bool enable);

// The script API.
static as::RegisterNamespace s_Namespace("ui::hud");
static as::RegisterGlobalProperty s_GOR2EKI("ui::hud", "const as_s32 GOR2EKI", &ui::hud::GOR2EKI);
static as::RegisterGlobalProperty s_EKI2PIK("ui::hud", "const as_s32 EKI2PIK", &ui::hud::EKI2PIK);
static as::RegisterGlobalProperty s_PIK2EKI("ui::hud", "const as_s32 PIK2EKI", &ui::hud::PIK2EKI);
static as::RegisterGlobalProperty s_EKI2GOR("ui::hud", "const as_s32 EKI2GOR", &ui::hud::EKI2GOR);
static as::RegisterGlobalProperty s_Ranperu_NoKey("ui::hud", "const as_s32 Ranperu_NoKey", &ui::hud::Ranperu_NoKey);
static as::RegisterGlobalProperty s_Ranperu_HaveKey("ui::hud", "const as_s32 Ranperu_HaveKey", &ui::hud::Ranperu_HaveKey);
static as::RegisterGlobalProperty s_Password("ui::hud", "const as_s32 Password", &ui::hud::Password);
static as::RegisterGlobalProperty s_Ranking("ui::hud", "const as_s32 Ranking", &ui::hud::Ranking);
static as::RegisterGlobalProperty s_Exhibition("ui::hud", "const as_s32 Exhibition", &ui::hud::Exhibition);
static as::RegisterGlobalProperty s_UseItemResult_None("ui::hud", "const as_s32 UseItemResult_None", &ui::hud::UseItemResult_None);
static as::RegisterGlobalProperty s_UseItemResult_Decide("ui::hud", "const as_s32 UseItemResult_Decide", &ui::hud::UseItemResult_Decide);
static as::RegisterGlobalProperty s_UseItemResult_Cancel("ui::hud", "const as_s32 UseItemResult_Cancel", &ui::hud::UseItemResult_Cancel);
static as::RegisterGlobalProperty s_UseItemResult_Menu("ui::hud", "const as_s32 UseItemResult_Menu", &ui::hud::UseItemResult_Menu);
static as::RegisterGlobalFunction s_IsCompleteMonosiri("ui::hud", asFUNCTION(IsCompleteMonosiri), "bool IsCompleteMonosiri()");
static as::RegisterGlobalFunction s_IsCompleteBadge("ui::hud", asFUNCTION(IsCompleteBadge), "bool IsCompleteBadge()");
static as::RegisterGlobalFunction s_IsCompleteCooking("ui::hud", asFUNCTION(IsCompleteCooking), "bool IsCompleteCooking()");
static as::RegisterGlobalFunction s_WinOpenEnable("ui::hud", asFUNCTION(WinOpenEnable), "void WinOpenEnable()");
static as::RegisterGlobalFunction s_WinOpenDisable("ui::hud", asFUNCTION(WinOpenDisable), "void WinOpenDisable()");
static as::RegisterGlobalFunction s_WaitStatus("ui::hud", asFUNCTION(WaitStatus), "void WaitStatus()");
static as::RegisterGlobalFunction s_WinCheck("ui::hud", asFUNCTION(WinCheck), "bool WinCheck()");
static as::RegisterGlobalFunction s_StatusForceUpdate("ui::hud", asFUNCTION(StatusForceUpdate), "void StatusForceUpdate()");
static as::RegisterGlobalFunction s_StatusCoinIsStabled("ui::hud", asFUNCTION(StatusCoinIsStabled), "bool StatusCoinIsStabled()");
static as::RegisterGlobalFunction s_StatusCoinHold("ui::hud", asFUNCTION(StatusCoinHold), "void StatusCoinHold(bool flag)");
static as::RegisterGlobalFunction s_StatusForceOpen("ui::hud", asFUNCTION(StatusForceOpen), "void StatusForceOpen()");
static as::RegisterGlobalFunction s_StatusForceOff("ui::hud", asFUNCTION(StatusForceOff), "void StatusForceOff()");
static as::RegisterGlobalFunction s_StatusForceClose("ui::hud", asFUNCTION(StatusForceClose), "void StatusForceClose()");
static as::RegisterGlobalFunction s_StatusWinDispOn("ui::hud", asFUNCTION(StatusWinDispOn), "void StatusWinDispOn()");
static as::RegisterGlobalFunction s_StatusWinDispOff("ui::hud", asFUNCTION(StatusWinDispOff), "void StatusWinDispOff()");
static as::RegisterGlobalFunction s_StatusIsClose("ui::hud", asFUNCTION(StatusIsClose), "bool StatusIsClose()");
static as::RegisterGlobalFunction s_StatusOpenStatusOnly("ui::hud", asFUNCTION(StatusOpenStatusOnly), "void StatusOpenStatusOnly()");
static as::RegisterGlobalFunction s_StatusFlash("ui::hud", asFUNCTION(StatusFlash), "void StatusFlash(bool mario, bool party=false, bool fp=false, bool sp=false)");
static as::RegisterGlobalFunction s_StatusFlashCoin("ui::hud", asFUNCTION(StatusFlashCoin), "void StatusFlashCoin()");
static as::RegisterGlobalFunction s_StatusFlashStarPoint("ui::hud", asFUNCTION(StatusFlashStarPoint), "void StatusFlashStarPoint()");
static as::RegisterGlobalFunction s_StatusFlashWait("ui::hud", asFUNCTION(StatusFlashWait), "void StatusFlashWait()");
static as::RegisterGlobalFunction s_StatusMonteOn("ui::hud", asFUNCTION(StatusMonteOn), "void StatusMonteOn(bool onlyLayout=false)");
static as::RegisterGlobalFunction s_StatusMonteOff("ui::hud", asFUNCTION(StatusMonteOff), "void StatusMonteOff()");
static as::RegisterGlobalFunction s_StatusMonteGetChanging("ui::hud", asFUNCTION(StatusMonteGetChanging), "int StatusMonteGetChanging()");
static as::RegisterGlobalFunction s_StatusShineOn("ui::hud", asFUNCTION(StatusShineOn), "void StatusShineOn()");
static as::RegisterGlobalFunction s_StatusShineOff("ui::hud", asFUNCTION(StatusShineOff), "void StatusShineOff()");
static as::RegisterGlobalFunction s_StatusStarPieceOn("ui::hud", asFUNCTION(StatusStarPieceOn), "void StatusStarPieceOn()");
static as::RegisterGlobalFunction s_StatusStarPieceOff("ui::hud", asFUNCTION(StatusStarPieceOff), "void StatusStarPieceOff()");
static as::RegisterGlobalFunction s_StatusItemOn("ui::hud", asFUNCTION(StatusItemOn), "void StatusItemOn()");
static as::RegisterGlobalFunction s_StatusItemOff("ui::hud", asFUNCTION(StatusItemOff), "void StatusItemOff()");
static as::RegisterGlobalFunction s_StatusItemOn_yuu("ui::hud", asFUNCTION(StatusItemOn_yuu), "void StatusItemOn_yuu()");
static as::RegisterGlobalFunction s_StatusItemOff_yuu("ui::hud", asFUNCTION(StatusItemOff_yuu), "void StatusItemOff_yuu()");
static as::RegisterGlobalFunction s_ExplainSetItem("ui::hud", asFUNCTION(ExplainSetItem), "void ExplainSetItem(const as::string& item_id)");
static as::RegisterGlobalFunction s_ExplainIn("ui::hud", asFUNCTION(ExplainIn), "void ExplainIn()");
static as::RegisterGlobalFunction s_ExplainOut("ui::hud", asFUNCTION(ExplainOut), "void ExplainOut()");
static as::RegisterGlobalFunction s_ExplainEnableControl("ui::hud", asFUNCTION(ExplainEnableControl), "void ExplainEnableControl(bool enable)");
static as::RegisterGlobalFunction s_SkipOn("ui::hud", asFUNCTION(SkipOn), "void SkipOn()");
static as::RegisterGlobalFunction s_SkipOff("ui::hud", asFUNCTION(SkipOff), "void SkipOff()");
static as::RegisterGlobalFunction s_CreateSkip("ui::hud", asFUNCTION(CreateSkip), "void CreateSkip()");
static as::RegisterGlobalFunction s_DestroySkip("ui::hud", asFUNCTION(DestroySkip), "void DestroySkip()");
static as::RegisterGlobalFunction s_StartDemoIncomingMail("ui::hud", asFUNCTION(StartDemoIncomingMail), "void StartDemoIncomingMail()");
static as::RegisterGlobalFunction s_EndDemoIncomingMail("ui::hud", asFUNCTION(EndDemoIncomingMail), "void EndDemoIncomingMail()");
static as::RegisterGlobalFunction s_GetCaptionCourseName("ui::hud", asFUNCTION(GetCaptionCourseName), "const as::string GetCaptionCourseName()");
static as::RegisterGlobalFunction s_OpenCaption("ui::hud", asFUNCTION(OpenCaption), "void OpenCaption()");
static as::RegisterGlobalFunction s_OpenCaptionEvent("ui::hud", asFUNCTION(OpenCaptionEvent), "void OpenCaptionEvent()");
static as::RegisterGlobalFunction s_SetCaption("ui::hud", asFUNCTIONPR(SetCaption, (const as::string&, const as::string&, bool, bool), void), "void SetCaption(const as::string& msgLabel, const as::string& stayMsgLabel, bool overwrite=true, bool openRequest=true)");
static as::RegisterGlobalFunction s_SetCaption2("ui::hud", asFUNCTIONPR(SetCaption, (const as::string&, bool, bool), void), "void SetCaption(const as::string& msgLabel, bool overwrite=true, bool openRequest=true)");
static as::RegisterGlobalFunction s_CloseCaption("ui::hud", asFUNCTION(CloseCaption), "void CloseCaption()");
static as::RegisterGlobalFunction s_StopCaption("ui::hud", asFUNCTION(StopCaption), "void StopCaption(bool flag)");
static as::RegisterGlobalFunction s_OpenTelop("ui::hud", asFUNCTION(OpenTelop), "void OpenTelop(const as::string& msgLabel, int posIndex=3, int msec=4000)");
static as::RegisterGlobalFunction s_GetLectureWait("ui::hud", asFUNCTION(GetLectureWait), "int GetLectureWait()");
static as::RegisterGlobalFunction s_ShowKeyboard("ui::hud", asFUNCTION(ShowKeyboard), "string ShowKeyboard()");
static as::RegisterGlobalFunction s_BeginKeyboard("ui::hud", asFUNCTION(BeginKeyboard), "void BeginKeyboard(int type)");
static as::RegisterGlobalFunction s_WaitKeyboard("ui::hud", asFUNCTION(WaitKeyboard), "string WaitKeyboard()");
static as::RegisterGlobalFunction s_EndKeyboard("ui::hud", asFUNCTION(EndKeyboard), "void EndKeyboard()");
static as::RegisterGlobalFunction s_SetupToOffScreenKeyboard("ui::hud", asFUNCTION(SetupToOffScreenKeyboard), "void SetupToOffScreenKeyboard()");
static as::RegisterGlobalFunction s_BeginTouRanking("ui::hud", asFUNCTION(BeginTouRanking), "void BeginTouRanking(int type)");
static as::RegisterGlobalFunction s_WaitTouRanking("ui::hud", asFUNCTION(WaitTouRanking), "int WaitTouRanking()");
static as::RegisterGlobalFunction s_EndTouRanking("ui::hud", asFUNCTION(EndTouRanking), "void EndTouRanking()");
static as::RegisterGlobalFunction s_GetAcMasterMessage("ui::hud", asFUNCTION(GetAcMasterMessage), "as::string GetAcMasterMessage(int index)");
static as::RegisterGlobalFunction s_IsAcMasterAllOpen("ui::hud", asFUNCTION(IsAcMasterAllOpen), "bool IsAcMasterAllOpen()");
static as::RegisterGlobalFunction s_AcMasterSetFlag("ui::hud", asFUNCTION(AcMasterSetFlag), "void AcMasterSetFlag()");
static as::RegisterGlobalFunction s_GetAcMasterPictureIndex("ui::hud", asFUNCTION(GetAcMasterPictureIndex), "int GetAcMasterPictureIndex(int index)");
static as::RegisterGlobalFunction s_OpenMap("ui::hud", asFUNCTION(OpenMap), "void OpenMap(const as::string& mapId)");
static as::RegisterGlobalFunction s_UseItemOpen("ui::hud", asFUNCTION(UseItemOpen), "void UseItemOpen(const as::string& item_id)");
static as::RegisterGlobalFunction s_UseItemWait("ui::hud", asFUNCTION(UseItemWait), "void UseItemWait()");
static as::RegisterGlobalFunction s_UseItemGetResult("ui::hud", asFUNCTION(UseItemGetResult), "int UseItemGetResult()");
static as::RegisterGlobalFunction s_UseItemClose("ui::hud", asFUNCTION(UseItemClose), "void UseItemClose()");
static as::RegisterNamespace s_Namespace2("ui::model");
static as::RegisterGlobalFunction s_Create("ui::model", asFUNCTIONPR(Create, (u64&, const as::string&, bool), void), "void Create(as_u64& work, const as::string& modelID, bool priority=false)");
static as::RegisterGlobalFunction s_Create2("ui::model", asFUNCTIONPR(Create, (const as::string&, bool), u64), "as_u64 Create(const as::string& modelID, bool priority=false)");
static as::RegisterGlobalFunction s_CreateToEarlyScene("ui::model", asFUNCTION(CreateToEarlyScene), "void CreateToEarlyScene(as_u64& work, const as::string& modelID )");
static as::RegisterGlobalFunction s_CreateToMonitorScene("ui::model", asFUNCTION(CreateToMonitorScene), "void CreateToMonitorScene(as_u64& work, const as::string& modelID)");
static as::RegisterGlobalFunction s_CreateTo3DScene("ui::model", asFUNCTION(CreateTo3DScene), "void CreateTo3DScene(as_u64& work, const as::string& modelID)");
static as::RegisterGlobalFunction s_CreateToOffScreenScene("ui::model", asFUNCTION(CreateToOffScreenScene), "void CreateToOffScreenScene(as_u64& work, const as::string& modelID)");
static as::RegisterGlobalFunction s_IsDebugHideDemoBln("ui::model", asFUNCTION(IsDebugHideDemoBln), "bool IsDebugHideDemoBln()");
static as::RegisterGlobalFunction s_CreateToFadeScene("ui::model", asFUNCTION(CreateToFadeScene), "void CreateToFadeScene(as_u64& work, const as::string& modelID)");
static as::RegisterGlobalFunction s_CreateToVirtualScene("ui::model", asFUNCTION(CreateToVirtualScene), "void CreateToVirtualScene(as_u64& work, const as::string& modelID)");
static as::RegisterGlobalFunction s_Show("ui::model", asFUNCTIONPR(Show, (u64&), void), "void Show(as_u64& work)");
static as::RegisterGlobalFunction s_Hide("ui::model", asFUNCTIONPR(Hide, (u64&), void), "void Hide(as_u64& work)");
static as::RegisterGlobalFunction s_SetPos("ui::model", asFUNCTIONPR(SetPos, (u64&, f32, f32, f32), void), "void SetPos(as_u64& work, float x, float y, float z=0)");
static as::RegisterGlobalFunction s_SetPos2("ui::model", asFUNCTIONPR(SetPos, (u64&, math::Vec3&), void), "void SetPos(as_u64& work, math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetPos3("ui::model", asFUNCTIONPR(SetPos, (u64&, const as::string&, math::Vec3&), void), "void SetPos(as_u64& work, const as::string& node, math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetScale("ui::model", asFUNCTION(SetScale), "void SetScale(as_u64& work, math::Vec3& scale)");
static as::RegisterGlobalFunction s_SetRot("ui::model", asFUNCTIONPR(SetRot, (u64&, f32, f32, f32), void), "void SetRot(as_u64& work, float x, float y, float z)");
static as::RegisterGlobalFunction s_SetRot2("ui::model", asFUNCTIONPR(SetRot, (u64&, math::Vec3&), void), "void SetRot(as_u64& work, math::Vec3& rotate)");
static as::RegisterGlobalFunction s_SetRot3("ui::model", asFUNCTIONPR(SetRot, (u64&, const as::string&, math::Vec3&), void), "void SetRot(as_u64& work, const as::string& node, math::Vec3& rotate)");
static as::RegisterGlobalFunction s_SetTextLineHeight("ui::model", asFUNCTION(SetTextLineHeight), "void SetTextLineHeight(as_u64& work, const as::string& node, int height)");
static as::RegisterGlobalFunction s_SetTextCursor("ui::model", asFUNCTION(SetTextCursor), "void SetTextCursor(as_u64& work, const as::string& node, float x, float y)");
static as::RegisterGlobalFunction s_SetTextDrawFlagLeft("ui::model", asFUNCTION(SetTextDrawFlagLeft), "void SetTextDrawFlagLeft(as_u64& work, const as::string& node)");
static as::RegisterGlobalFunction s_SetText("ui::model", asFUNCTIONPR(SetText, (u64&, const as::string&, const as::string&), void), "void SetText(as_u64& work, const as::string& node, const as::string& msgLabel)");
static as::RegisterGlobalFunction s_SetText2("ui::model", asFUNCTIONPR(SetText, (u64&, const as::string&, const as::string&, s32), void), "void SetText(as_u64& work, const as::string& node, const as::string& msgLabel, int value)");
static as::RegisterGlobalFunction s_SetText3("ui::model", asFUNCTIONPR(SetText, (u64&, const as::string&, const as::string&, s32, s32), void), "void SetText(as_u64& work, const as::string& node, const as::string& msgLabel, int value1, int value2)");
static as::RegisterGlobalFunction s_SetText4("ui::model", asFUNCTIONPR(SetText, (u64&, const as::string&, const as::string&, s32, s32, s32), void), "void SetText(as_u64& work, const as::string& node, const as::string& msgLabel, int value1, int value2, int value3)");
static as::RegisterGlobalFunction s_SetText5("ui::model", asFUNCTIONPR(SetText, (u64&, const as::string&, const as::string&, const as::string&, s32), void), "void SetText(as_u64& work, const as::string& node, const as::string& msgLabel, const as::string& value1, int value2=0)");
static as::RegisterGlobalFunction s_SetBindTextChar("ui::model", asFUNCTION(SetBindTextChar), "float SetBindTextChar(as_u64& work, const as::string& lct, const as::string& node, const as::string& msgLabel, int count=0, int value0=0)");
static as::RegisterGlobalFunction s_SetBindText("ui::model", asFUNCTIONPR(SetBindText, (u64&, const as::string&, const as::string&, const as::string&), void), "void SetBindText(as_u64& work, const as::string& lct, const as::string& node, const as::string& msgLabel)");
static as::RegisterGlobalFunction s_SetBindText2("ui::model", asFUNCTIONPR(SetBindText, (u64&, const as::string&, const as::string&, const as::string&, s32, s32, s32), void), "void SetBindText(as_u64& work, const as::string& lct, const as::string& node, const as::string& msgLabel, int value, int value1=0, int value2=0)");
static as::RegisterGlobalFunction s_CalcTextWidth("ui::model", asFUNCTION(CalcTextWidth), "int CalcTextWidth(as_u64& work, const as::string& node, const as::string& msgLabel)");
static as::RegisterGlobalFunction s_ChangeAnime("ui::model", asFUNCTIONPR(ChangeAnime, (u64&, const as::string&, s32, bool), void), "void ChangeAnime(as_u64& work, const as::string& anime, int index=0, bool force=false)");
static as::RegisterGlobalFunction s_ChangeAnime2("ui::model", asFUNCTIONPR(ChangeAnime, (u64&, const as::string&, const as::string&, s32, bool), void), "void ChangeAnime(as_u64& work, const as::string& lct, const as::string& anime, int index=0, bool force=false)");
static as::RegisterGlobalFunction s_SetAnimeSpeed("ui::model", asFUNCTIONPR(SetAnimeSpeed, (u64&, f32, s32), void), "void SetAnimeSpeed(as_u64& work, float step, int index=0)");
static as::RegisterGlobalFunction s_SetAnimeSpeed2("ui::model", asFUNCTIONPR(SetAnimeSpeed, (u64&, const as::string&, f32, s32), void), "void SetAnimeSpeed(as_u64& work, const as::string& lct, float step, int index=0)");
static as::RegisterGlobalFunction s_SetAnimeFrame("ui::model", asFUNCTIONPR(SetAnimeFrame, (u64&, f32, s32), void), "void SetAnimeFrame(as_u64& work, float frame, int index=0)");
static as::RegisterGlobalFunction s_SetAnimeFrame2("ui::model", asFUNCTIONPR(SetAnimeFrame, (u64&, const as::string&, f32, s32), void), "void SetAnimeFrame(as_u64& work, const as::string& lct, float frame, int index=0)");
static as::RegisterGlobalFunction s_GetAnimeFrameNum("ui::model", asFUNCTIONPR(GetAnimeFrameNum, (u64&, s32), f32), "float GetAnimeFrameNum(as_u64& work, int index = 0)");
static as::RegisterGlobalFunction s_GetAnimeFrameNum2("ui::model", asFUNCTIONPR(GetAnimeFrameNum, (u64&, const as::string&, s32), f32), "float GetAnimeFrameNum(as_u64& work, const as::string& lct, int index = 0)");
static as::RegisterGlobalFunction s_HasAnime("ui::model", asFUNCTION(HasAnime), "bool HasAnime(as_u64& work, const as::string& name)");
static as::RegisterGlobalFunction s_WaitAnimeEnd("ui::model", asFUNCTIONPR(WaitAnimeEnd, (u64&, s32), void), "void WaitAnimeEnd(as_u64& work, int index = 0)");
static as::RegisterGlobalFunction s_WaitAnimeEnd2("ui::model", asFUNCTIONPR(WaitAnimeEnd, (u64&, const as::string&, s32), void), "void WaitAnimeEnd(as_u64& work, const as::string& lct, int index = 0)");
static as::RegisterGlobalFunction s_ChangeImage("ui::model", asFUNCTION(ChangeImage), "void ChangeImage(as_u64& work, const as::string& label)");
static as::RegisterGlobalFunction s_ItemTextureReplace("ui::model", asFUNCTION(ItemTextureReplace), "void ItemTextureReplace(as_u64& work, const as::string& item_id)");
static as::RegisterGlobalFunction s_Show2("ui::model", asFUNCTIONPR(Show, (u64&, const as::string&), void), "void Show(as_u64& work, const as::string& node)");
static as::RegisterGlobalFunction s_Hide2("ui::model", asFUNCTIONPR(Hide, (u64&, const as::string&), void), "void Hide(as_u64& work, const as::string& node)");
static as::RegisterGlobalFunction s_ChangeLayer("ui::model", asFUNCTION(ChangeLayer), "void ChangeLayer(as_u64& work)");
static as::RegisterGlobalFunction s_SetupCoin("ui::model", asFUNCTION(SetupCoin), "void SetupCoin(as_u64& work, int num)");
static as::RegisterGlobalFunction s_CreateLocator("ui::model", asFUNCTIONPR(CreateLocator, (u64&, const as::string&), void), "void CreateLocator(as_u64& work, const as::string& node)");
static as::RegisterGlobalFunction s_CreateLocator2("ui::model", asFUNCTIONPR(CreateLocator, (u64&, const as::string&, const as::string&), void), "void CreateLocator(as_u64& work, const as::string& node, const as::string& lctNode)");
static as::RegisterGlobalFunction s_GetLocatorWorldPos("ui::model", asFUNCTIONPR(GetLocatorWorldPos, (u64&, const as::string&), math::Vec3), "math::Vec3 GetLocatorWorldPos(as_u64& work, const as::string& node)");
static as::RegisterGlobalFunction s_GetLocatorWorldPos2("ui::model", asFUNCTIONPR(GetLocatorWorldPos, (u64&, const as::string&, const as::string&), math::Vec3), "math::Vec3 GetLocatorWorldPos(as_u64& work, const as::string& node, const as::string& lctNode)");
static as::RegisterGlobalFunction s_SetLocatorPos("ui::model", asFUNCTION(SetLocatorPos), "void SetLocatorPos(as_u64& work, const as::string& node, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetLocatorRotate("ui::model", asFUNCTION(SetLocatorRotate), "void SetLocatorRotate(as_u64& work, const as::string& node, const math::Vec3& rot)");
static as::RegisterGlobalFunction s_SetBillboard("ui::model", asFUNCTION(SetBillboard), "void SetBillboard(as_u64& work)");
static as::RegisterGlobalFunction s_Close("ui::model", asFUNCTION(Close), "void Close(as_u64& work)");
static as::RegisterGlobalFunction s_ChangeLayer_Ldr("ui::model", asFUNCTION(ChangeLayer_Ldr), "void ChangeLayer_Ldr( as_u64& work )");
static as::RegisterGlobalFunction s_ChangeLayer_AfterPP2D("ui::model", asFUNCTION(ChangeLayer_AfterPP2D), "void ChangeLayer_AfterPP2D( as_u64& work )");
static as::RegisterGlobalFunction s_ChangeLayer_AfterPPLate("ui::model", asFUNCTION(ChangeLayer_AfterPPLate), "void ChangeLayer_AfterPPLate( as_u64& work )");
static as::RegisterGlobalFunction s_ChangeLayer_Default("ui::model", asFUNCTION(ChangeLayer_Default), "void ChangeLayer_Default( as_u64& work )");
static as::RegisterGlobalFunction s_SetBaseToChangeLayer("ui::model", asFUNCTION(SetBaseToChangeLayer), "void SetBaseToChangeLayer( as_u64& work )");
static as::RegisterGlobalFunction s_MaskFromGfxFilter("ui::model", asFUNCTION(MaskFromGfxFilter), "void MaskFromGfxFilter(as_u64& work)");
static as::RegisterGlobalFunction s_UnmaskFromGfxFilter_Node("ui::model", asFUNCTION(UnmaskFromGfxFilter_Node), "void UnmaskFromGfxFilter_Node(as_u64& work, const ::string& node_name)");
static as::RegisterGlobalFunction s_MaskFromAfterUI_Node("ui::model", asFUNCTION(MaskFromAfterUI_Node), "void MaskFromAfterUI_Node(as_u64& work, const ::string& node_name)");
static as::RegisterGlobalFunction s_ApplyGlowFilter("ui::model", asFUNCTION(ApplyGlowFilter), "void ApplyGlowFilter(as_u64& work, const ::string& node_name, bool apply )");
static as::RegisterGlobalFunction s_SetTargetMonitorID("ui::model", asFUNCTION(SetTargetMonitorID), "void SetTargetMonitorID(as_u64& work, int targetMonitorId )");
static as::RegisterGlobalFunction s_OffScreenBindCaptureTex("ui::model", asFUNCTION(OffScreenBindCaptureTex), "void OffScreenBindCaptureTex(as_u64& work, const as::string& node, int captureIndex, bool isBeforeTex )");
static as::RegisterGlobalFunction s_OffScreenSetVisible("ui::model", asFUNCTION(OffScreenSetVisible), "void OffScreenSetVisible(as_u64& work, const as::string& node, bool isVisible )");
static as::RegisterGlobalFunction s_OffscreenChangeRenderType("ui::model", asFUNCTION(OffscreenChangeRenderType), "void OffscreenChangeRenderType( as_u64& work, int renderType )");
static as::RegisterGlobalFunction s_OffscreenChangeDepthCompType("ui::model", asFUNCTION(OffscreenChangeDepthCompType), "void OffscreenChangeDepthCompType(as_u64& work, int depthCompType )");
static as::RegisterGlobalFunction s_Offscreen_BlendCaptureTex("ui::model", asFUNCTION(Offscreen_BlendCaptureTex), "void Offscreen_BlendCaptureTex(as_u64& work, float blendRate, bool isBeforeTex)");
static as::RegisterGlobalFunction s_Offscreen_EnableBlendToFrameBuffer("ui::model", asFUNCTION(Offscreen_EnableBlendToFrameBuffer), "void Offscreen_EnableBlendToFrameBuffer(as_u64& work, bool enable )");
static as::RegisterGlobalFunction s_Offscreen_BlendPixelPattern("ui::model", asFUNCTION(Offscreen_BlendPixelPattern), "void Offscreen_BlendPixelPattern(as_u64& work, int blendPixelPattern )");
static as::RegisterGlobalFunction s_Offscreen_NonBlendPixelAlphaType("ui::model", asFUNCTION(Offscreen_NonBlendPixelAlphaType), "void Offscreen_NonBlendPixelAlphaType(as_u64& work, int nonBlendPixelAlphaType)");
static as::RegisterGlobalFunction s_OffscreenSetUVScale("ui::model", asFUNCTION(OffscreenSetUVScale), "void OffscreenSetUVScale( as_u64& work, math::Vec2 mulUvScale )");
static as::RegisterGlobalFunction s_OffscreenSetModelScale("ui::model", asFUNCTION(OffscreenSetModelScale), "void OffscreenSetModelScale( as_u64& work, math::Vec2 mulUvScale )");
static as::RegisterGlobalFunction s_OffscreenSetModelScaleZ("ui::model", asFUNCTION(OffscreenSetModelScaleZ), "void OffscreenSetModelScaleZ( as_u64& work, float mulModelScaleZ )");
static as::RegisterGlobalFunction s_OffscreenSettingSize("ui::model", asFUNCTION(OffscreenSettingSize), "void OffscreenSettingSize( as_u64& work, math::Vec2 offscreenSize )");
static as::RegisterGlobalFunction s_OffscreenClip("ui::model", asFUNCTION(OffscreenClip), "void OffscreenClip( as_u64& work, math::Vec3 pos, math::Vec3 scale, bool isCalcEveryTime = false )");
static as::RegisterGlobalFunction s_OffscreenClip_AABB("ui::model", asFUNCTION(OffscreenClip_AABB), "void OffscreenClip_AABB( as_u64& work, math::Vec3 aabbMax, math::Vec3 aabbMin, bool isCalcEveryTime = false )");
static as::RegisterGlobalFunction s_OffscreenClip_Translate("ui::model", asFUNCTION(OffscreenClip_Translate), "void OffscreenClip_Translate( as_u64& work, math::Vec3 pos )");
static as::RegisterGlobalFunction s_VAT_Play("ui::model", asFUNCTION(VAT_Play), "void VAT_Play( as_u64& work, float timeScale = 1.0f)");
static as::RegisterGlobalFunction s_VAT_ChangeAnime("ui::model", asFUNCTION(VAT_ChangeAnime), "void VAT_ChangeAnime( as_u64& work, const ::string& anim_name)");
static as::RegisterGlobalFunction s_VAT_WaitAnimeEnd("ui::model", asFUNCTION(VAT_WaitAnimeEnd), "void VAT_WaitAnimeEnd( as_u64& work )");
static as::RegisterGlobalFunction s_VAT_SetFrame("ui::model", asFUNCTION(VAT_SetFrame), "void VAT_SetFrame( as_u64& work, float frame )");
static as::RegisterGlobalFunction s_VAT_CurFrame("ui::model", asFUNCTION(VAT_CurFrame), "float VAT_CurFrame( as_u64& work )");
static as::RegisterGlobalFunction s_VAT_EndFrame("ui::model", asFUNCTION(VAT_EndFrame), "float VAT_EndFrame( as_u64& work )");
static as::RegisterNamespace s_Namespace3("ui::kpa");
static as::RegisterGlobalFunction s_Show3("ui::kpa", asFUNCTIONPR(Show, (), void), "void Show()");
static as::RegisterGlobalFunction s_Hide3("ui::kpa", asFUNCTIONPR(Hide, (), void), "void Hide()");
static as::RegisterGlobalFunction s_KeySettingHide("ui::kpa", asFUNCTION(KeySettingHide), "void KeySettingHide()");
static as::RegisterGlobalFunction s_KeySettingGround("ui::kpa", asFUNCTION(KeySettingGround), "void KeySettingGround()");
static as::RegisterGlobalFunction s_KeySettingSea("ui::kpa", asFUNCTION(KeySettingSea), "void KeySettingSea()");
static as::RegisterGlobalFunction s_KeySettingPaper("ui::kpa", asFUNCTION(KeySettingPaper), "void KeySettingPaper()");
static as::RegisterGlobalFunction s_KeySettingRoll("ui::kpa", asFUNCTION(KeySettingRoll), "void KeySettingRoll()");
static as::RegisterGlobalFunction s_KeySettingPlane("ui::kpa", asFUNCTION(KeySettingPlane), "void KeySettingPlane()");
static as::RegisterGlobalFunction s_SetScore("ui::kpa", asFUNCTION(SetScore), "void SetScore(int score)");
static as::RegisterGlobalFunction s_SetCoin("ui::kpa", asFUNCTION(SetCoin), "void SetCoin(int coin)");
static as::RegisterGlobalFunction s_SetAnimeSpeed3("ui::kpa", asFUNCTIONPR(SetAnimeSpeed, (f32), void), "void SetAnimeSpeed(float speed)");
static as::RegisterGlobalFunction s_SetTime("ui::kpa", asFUNCTION(SetTime), "void SetTime(int time)");
static as::RegisterGlobalFunction s_SetWorld("ui::kpa", asFUNCTION(SetWorld), "void SetWorld(int world, int stage)");
static as::RegisterGlobalFunction s_DispLife("ui::kpa", asFUNCTION(DispLife), "void DispLife(bool enable)");
