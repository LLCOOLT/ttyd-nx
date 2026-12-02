// wld::fld::npc::Npc: the setters the npc natives call (inlined into them at link time).

#include "wld/fld/npc/npc.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "as/manager.h"
#include "gfx/camera.h"
#include "pouch/switch.h"
#include "wld/fld/npc/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/res.h"
#include "wld/res/res_script.h"
#include "wld/system.h"

namespace wld {
namespace fld {
namespace npc {

void Npc::setEnemyItem(bool set) {
    m_IsEnemyItem = set;
}

void Npc::setDeleteOnEscaped(bool isDelete) {
    m_DeleteOnEscaped = isDelete;
}

void Npc::setDeleteOnDefeat(bool isDelete) {
    m_DeleteOnDefeat = isDelete;
}

void Npc::setNoAttentionTalking(bool noAttention) {
    m_NoAttentionTalking = noAttention;
}

void Npc::setDisableEventWait(bool disable) {
    m_DisableEventWait = disable;
}

void Npc::setUrouroMoving(bool flg) {
    m_UrouroMoving = flg;
}

void Npc::setTraceProwlEnd(bool inProwlEnd) {
    m_TraceProwlContinue = !inProwlEnd;
}

void Npc::pushActionPrev() {
    if (!m_PrevAnime.empty()) {
        return;
    }
    m_PrevAnime = m_ModelLoads.m_AnimeNames[0].c_str();
    m_PrevMotion = getMotionName();
    m_PrevDir = m_Dir;
}

// Keeps the current animation and motion ("静止"/"通常", standing/normal, when there is no
// animation) and the first direction.
// FAKE: noinline keeps the call in npc::PushActionFirst, as in the game; the two default
// branches are written out separately (see FAKES.md).
__attribute__((noinline)) void Npc::pushActionFirst() {
    const char* anime = m_ModelLoads.m_AnimeNames[0].c_str();
    if (anime == nullptr) {
        m_PrevAnime = "静止";
        m_PrevMotion = "通常";
    } else if (anime[0] == '\0') {
        m_PrevAnime = "静止";
        m_PrevMotion = "通常";
    } else {
        m_PrevAnime = anime;
        m_PrevMotion = getMotionName();
    }
    m_PrevDir = m_FirstDir;
}

// 0x7100409590
void Npc::popActionPrev(bool state, bool anime, bool dir, bool prevClear) {
    if (m_PrevAnime.empty()) {
        return;
    }
    if (state && !m_PrevMotion.empty()) {
        changeMotion(m_PrevMotion.c_str());
    }
    if (anime) {
        changeAnime(m_PrevAnime.c_str(), 0.0f, 0, false, false);
    }
    if (dir && m_Direction.isPeraEnd()) {
        m_Dir = m_PrevDir;
    }
    if (prevClear) {
        m_PrevAnime = "";
        m_PrevMotion = "";
        m_PrevDir = 0.0f;
    }
}

void Npc::periodActionPrevAnim(const char* except) {
    if (m_PrevAnime.empty()) {
        return;
    }
    if (except != nullptr && std::strcmp(m_ModelLoads.m_AnimeNames[0].c_str(), except) == 0) {
        return;
    }
    m_PrevAnime = m_ModelLoads.m_AnimeNames[0].c_str();
    m_PrevMotion = getMotionName();
}

// FAKE: noinline (docs/FAKES.md): main calls it out of line from ResetSwitch (script/npc).
__attribute__((noinline)) void Npc::resetSwitch() {
    // Every action type, and the number itself.
    for (s32 type = 0; type <= ACTION_TYPE_NUM; type++) {
        resetSwitch(type);
    }
}

// A flag of the NPC's pre-entry: prefix, prowl route, `suffix` ("_FLAG" while it may run,
// "_FIN_FLAG" once it ran).
static std::string PreEntryFlag(Npc* npc, const char* suffix) {
    std::string flag;
    flag += npc->m_StateManager.m_EntryFlagPrefix;
    flag += npc->m_Prowl;
    flag += suffix;
    return flag;
}

bool Npc::isPreEntry() {
    if (m_Prowl == nullptr) {
        return false;
    }
    return !pouch::g_Switch->getGswf(PreEntryFlag(this, "_FLAG").c_str());
}

void Npc::clearPreEntry() {
    if (m_Prowl != nullptr) {
        pouch::g_Switch->setGswf(PreEntryFlag(this, "_FIN_FLAG").c_str(), false);
    }
}

void Npc::setPreEntry() {
    if (m_Prowl != nullptr) {
        pouch::g_Switch->setGswf(PreEntryFlag(this, "_FIN_FLAG").c_str(), true);
    }
}

void Npc::changeState(NpcStateId id, bool force) {
    base::StateManager<Npc, NpcStateId>* states = m_StateMachine;
    base::State<Npc>* current = states->m_Current;
    if (force) {
        if (current == nullptr) {
            states->change(id);
            return;
        }
    } else if (current != nullptr && current->m_Id == NPC_STATE_DEAD) {
        return;
    }
    if (current != nullptr && current->m_Id != id) {
        m_PrevStateId = current->m_Id;
    }
    if (!force && !m_StateReady) {
        m_ReservedStateId = id;
        return;
    }
    states->change(id);
}

void Npc::changeStateExit(s32 reason) {
    m_ExitReason = reason;
    if (reason == EXIT_REASON_FIRST_ATTACK) {
        changeState(NPC_STATE_EXIT_BY_FIRST_ATTACK, false);
    } else if (reason == EXIT_REASON_DASH_ATTACK) {
        changeState(NPC_STATE_EXIT_BY_DASH_ATTACK, false);
    } else {
        changeState(NPC_STATE_EXIT, false);
    }
}

void Npc::exitChild() {
    for (Npc* child : m_Children) {
        child->m_ExitReason = 0;
        child->changeState(NPC_STATE_EXIT, false);
    }
}

}  // namespace npc
}  // namespace fld
}  // namespace wld

// Npc overrides of wld::chr::Chr.

namespace wld {
namespace fld {
namespace npc {

void* Npc::getDefaultParam() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

void Npc::onUpdateBegin() {}

void Npc::updateBefore() {
    if (m_UpdateEnabled) {
        Chr::updateBefore();
    }
}

void Npc::updateChildren() {
    if (m_UpdateEnabled) {
        Chr::updateChildren();
    }
}

const char* Npc::getId() {
    return m_Data->id;
}

void Npc::show() {
    m_Visible = true;
    m_HitShape->enabled = true;
    setCheckToHitMap(true);
    m_FindDisabled = false;
    m_ProwlDisabled = false;
}

void Npc::hide() {
    m_Visible = false;
    m_HitShape->enabled = false;
    setCheckToHitMap(false);
    m_FindDisabled = true;
    m_ProwlDisabled = true;
}

void* Npc::getKeyControl() {
    return m_Data->keyControl;
}

void Npc::setCheckToHitMapUpper(bool enable) {
    m_MapCheckFlags = (m_MapCheckFlags & ~MAP_CHECK_UPPER) | (enable ? MAP_CHECK_UPPER : 0);
}

void Npc::setCheckToHitMapLower(bool enable) {
    m_MapCheckFlags = (m_MapCheckFlags & ~MAP_CHECK_LOWER) | (enable ? MAP_CHECK_LOWER : 0);
}

void Npc::setCheckToHitMapSide(bool enable) {
    m_MapCheckFlags = (m_MapCheckFlags & ~MAP_CHECK_SIDE) | (enable ? MAP_CHECK_SIDE : 0);
}

bool Npc::isCheckToHitMapUpper() {
    if (m_HitMapDisabled) {
        return false;
    }
    chr::Ride* ride = m_Ride;
    if (ride != nullptr && ride->chr.get() != nullptr && !ride->keepHitMap) {
        return false;
    }
    return (m_MapCheckFlags & MAP_CHECK_UPPER) != 0;
}

bool Npc::isCheckToHitMapLower() {
    if (m_HitMapDisabled) {
        return false;
    }
    chr::Ride* ride = m_Ride;
    if (ride != nullptr && ride->chr.get() != nullptr && !ride->keepHitMap) {
        return false;
    }
    return (m_MapCheckFlags & MAP_CHECK_LOWER) != 0;
}

bool Npc::isCheckToHitMapSide() {
    if (m_HitMapDisabled || m_NoHitMapSide) {
        return false;
    }
    chr::Ride* ride = m_Ride;
    if (ride != nullptr && ride->chr.get() != nullptr && !ride->keepHitMap) {
        return false;
    }
    return (m_MapCheckFlags & MAP_CHECK_SIDE) != 0;
}

}  // namespace npc
}  // namespace fld
}  // namespace wld

// Npc drafts: construction, the per-frame overrides, the actions and the battle sets.

namespace wld {
namespace fld {
namespace npc {

namespace {

// The functions the action types fall back to ("npc_default_init" ..., 0x7100ecc5d8, three
// pointers per type: the slot's category, the default function and the script's suffix).
struct ActionTypeName {
    const char* category;
    const char* defaultFunc;
    const char* suffix;
};
extern const ActionTypeName s_ActionTypeNames[ACTION_TYPE_NUM];

// The scripts the NPCs share (npc_default.bin, 0x7102573808 / 0x710257381c).
extern res::ResHandle s_DefaultScript;

// Stops the action `type` if its script runs, keeping its context as the one stopped last.
inline void StopAction(chr::ActionScripts& scripts, s32 type) {
    chr::ScriptFunc& func = scripts.m_Funcs[type];
    as::Context* context = func.m_Context.get();
    if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
        scripts.m_Stopped = func.m_Context;
        as::g_Manager->stopContext(func.m_Context, true);
    }
    func.m_Context = as::ContextHandle();
    func.m_Started = false;
    scripts.m_RunFlags &= ~(1u << type);
}

}  // namespace

// Points `func` at "void <funcName>(void)" of `script` when the script has it, else at
// `defaultFuncName` of the shared default script; `name` keeps the name used.
// 0x710040a550
static void SetScriptFunc(chr::ScriptFunc* func, as::string& name, const char* funcName, const char* defaultFuncName,
                          const as::ScriptHandle& script) {
    if (funcName != nullptr) {
        char decl[0x100];
        std::sprintf(decl, "void %s(void)", funcName);
        if (as::g_Manager->findFunction(script.get(), std::string(decl).c_str(), nullptr, false) != nullptr) {
            name = funcName;
            func->set(funcName, name.c_str(), script, true, false, nullptr);
            return;
        }
    }
    if (defaultFuncName == nullptr) {
        return;
    }
    name = defaultFuncName;
    as::ScriptHandle defaultScript = s_DefaultScript.getAs<res::ResScript>()->m_Script;
    func->set(defaultFuncName, name.c_str(), defaultScript, true, false, nullptr);
}

// 0x7100401b68
Npc::Npc(Manager* manager) : Chr(reinterpret_cast<chr::Owner*>(manager), nullptr) {
    // TODO: the member initialisers (0x930 bytes of stores): the lists at 0xf20, the flags at
    // 0xf67-0xf73 (m_ReturnEnabled and 0xf6f-0xf70 set), the strings, m_ProwlInterval 1000,
    // the state machine (NpcStateManager, 0x710054c0f4) and the action scripts' table of
    // ACTION_TYPE_NUM functions.
    m_StateMachine = new NpcStateManager(this);
}

// 0x7100402498
Npc::~Npc() {
    // TODO: releases the battle set's strings, the action functions (0x1808 on), the children,
    // the state machine and the model's resources, then Chr's destructor.
    delete m_StateMachine;
}

// 0x7100402be4
void Npc::updateVisibility() {
    // TODO: 2124 bytes: Chr::updateVisibility, then the NPC's own hiding by distance and by
    // the camera (m_Visible against the dispos flags) and the child NPCs' visibility.
    Chr::updateVisibility();
}

// 0x7100403524
void Npc::updateMove() {
    // TODO: 1160 bytes: the free fall (updateFreeFall) unless disabled, the prowl and trace
    // movement, and Chr::updateMove.
    if (m_UpdateEnabled) {
        Chr::updateMove();
    }
}

// 0x71004039ac
void Npc::updateHit() {
    // TODO: 3024 bytes: Chr::updateHit, then the contact reactions (startReaction) with the
    // player, the partner and the hammer, the encounter check and the children's removal.
    Chr::updateHit();
}

// 0x710040461c
void Npc::entry(const EntryData* data) {
    // TODO: 10504 bytes (over the drafting limit). What it does, in order:
    // - copies the dispos record's id into m_Name and keeps the record (m_Data from the
    //   kind's "npc" table), the model ("_default.bin", "Main_Albedo"), the hit sizes and the
    //   "hammerhit" part;
    // - loads the NPC's script "contents:/script/wld/fld/npc/%s.bin" (or npc_default.bin)
    //   through res::Manager::load<ResScript> and keeps it at 0x22f8;
    // - points every action at its function (SetScriptFunc with "npc_init", "npc_main",
    //   "npc_entry", "npc_talk", "npc_exit", "npc_escaped", "npc_action", ...);
    // - sets the battle set (setBattleSetId, "wld::btl::data::btlgrp_tbl"), the prowl and trace
    //   areas, the "%s_damageFire" animation, and the map-specific cases ("mri_01", "tou_07",
    //   "bom", "T_チビヨッシー" / "YOSB");
    // - starts the state machine in NPC_STATE_DISPOS_PREPARE.
    (void)data;
}

// 0x7100407204
void Npc::selectBattleSet() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_BattleSetData'; did you mean 'm_BattleSetId'?).
}

// Finds `id` in the battle group table and applies it; a "/" id picks one of the listed sets.
static const btl::data::BattleGroupData* FindBattleGroup(const char* id) {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 's_BattleDataRes').
    return nullptr;
}

// 0x71004077d8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Npc::setBattleSetId(std::string battleSetId) {
    m_BattleSetId = battleSetId;
    const char* id = m_BattleSetId.c_str();
    if (id == nullptr) {
        return;
    }
    if (id[0] == '/') {
        selectBattleSet();
        return;
    }
    const btl::data::BattleGroupData* group = FindBattleGroup(id);
    if (group != nullptr) {
        setBattleGroup(group);
    }
}

// 0x71004078e8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Npc::setBattleSetIdDirect(std::string battleSetId) {
    // The same as setBattleSetId; a separate function in main.
    m_BattleSetId = battleSetId;
    const char* id = m_BattleSetId.c_str();
    if (id == nullptr) {
        return;
    }
    if (id[0] == '/') {
        selectBattleSet();
        return;
    }
    const btl::data::BattleGroupData* group = FindBattleGroup(id);
    if (group != nullptr) {
        setBattleGroup(group);
    }
}

// 0x71004079f8
void Npc::setBattleGroup(const btl::data::BattleGroupData* group) {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_BattleSetData'; did you mean 'm_BattleSetId'?).
}

// 0x7100408638
void Npc::beginEvent(s32 eventStateType) {
    if (isState(NPC_STATE_EVENT)) {
        return;
    }
    if (m_EventStateType != 0) {
        return;
    }
    m_EventStateType = eventStateType;
    m_StateMachine->m_Current->m_Locked = false;
    changeState(NPC_STATE_EVENT, false);
    if (eventStateType == 2) {
        // Stops the main action.
        chr::ScriptFunc& main = m_ActionScripts.m_Funcs[ACTION_TYPE_MAIN];
        as::Context* context = main.m_Context.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
            as::g_Manager->stopContext(main.m_Context, true);
        }
    } else if (eventStateType == 1) {
        pauseMainAction();
    }
}

// 0x7100408854
void Npc::endEvent() {
    if (m_EventStateType == 1) {
        // Back to the state before the event, and the main action goes on.
        changeState(static_cast<NpcStateId>(m_PrevStateId), false);
        resumeMainAction();
    } else {
        changeState(NPC_STATE_NORMAL, false);
        chr::ScriptFunc& main = m_ActionScripts.m_Funcs[ACTION_TYPE_MAIN];
        as::Context* context = main.m_Context.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
            as::g_Manager->stopContext(main.m_Context, true);
        }
    }
    m_EventStateType = 0;
}

// 0x7100408adc
void Npc::stopActionsForTalk() {
    StopAction(m_ActionScripts, ACTION_TYPE_INIT);
    StopAction(m_ActionScripts, ACTION_TYPE_ENTRY);
    StopAction(m_ActionScripts, ACTION_TYPE_REACTION);
    StopAction(m_ActionScripts, ACTION_TYPE_FIND);
    StopAction(m_ActionScripts, ACTION_TYPE_LOST);
}

// Runs "<name>_<suffix>" of the range action's owner (the object at 0x22e0) or the NPC's
// own range action function.
static void RunRangeAction(Npc* npc, const char* suffix) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_RangeActionOwner' in 'wld::fld::npc::Npc').
}

// 0x7100408eb0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Npc::runRangeActionEnter() {
    RunRangeAction(this, "rangeaction_enter");
}

// 0x7100409190
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Npc::runRangeActionLeave() {
    RunRangeAction(this, "rangeaction_leave");
}

// 0x7100409770
void Npc::getActionPrevInfo(bool* exists, std::string* info) {
    *exists = !m_PrevAnime.empty();
    if (m_PrevAnime.empty()) {
        return;
    }
    char dirText[0x20];
    std::sprintf(dirText, "%.1f", m_PrevDir);
    // The direction relative to the camera, in eighths: 上 右上 右 右下 下 左下 左 左上.
    static const char* const DIR_NAMES[9] = {"上", "右上", "右", "右下", "下", "左下", "左", "左上", "上"};
    f32 camDir = 0.0f;
    if (g_Wld != nullptr && g_Wld->m_GfxObj != nullptr) {
        gfx::Camera* camera = g_Wld->m_GfxObj->getCamera3d();
        if (camera != nullptr && camera->m_View != nullptr) {
            camDir = -camera->m_View->m_TwistDeg;  // TODO: the field at +0x44 of the view
        }
    }
    f32 rel = std::fmod(m_PrevDir - camDir + 22.5f, 360.0f);
    rel = std::fmod(rel + 360.0f, 360.0f);
    u32 index = static_cast<u32>((rel + 0.0f) / 45.0f);
    if (index > 7) {
        index = 8;
    }
    std::string text;
    if (!m_PrevMotion.empty()) {
        text = m_PrevMotion + ":";
    }
    text += m_PrevAnime + "(" + dirText + ":" + DIR_NAMES[index] + ")";
    *info = text;
}

// 0x710040a040
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
// optnone also keeps link-time optimisation from inferring that the cut body does nothing and deleting its calls.
__attribute__((noinline, optnone)) void Npc::resetSwitch(s32 actionType) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'scriptPrefix' in 'wld::fld::npc::NpcData').
}

// 0x710040a9c4
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Npc::setTalkEvent(const char* name, const as::ScriptHandle& script) {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_TalkParam').
}

// 0x710040aabc
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Npc::switchAll() {
    // The namespace of the "npc_init" function of the script running now, else the first
    // function's.
    // TODO: walks the current module's functions through the AngelScript engine (the
    // engine at +0x1120 of the script manager by context index, slots 0x150, 0x158); picks
    // the last global "npc_init" with a namespace.
    const char* nameSpace = nullptr;
    switchAll(nameSpace);
}

// 0x710040ac04
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Npc::switchAll(const char* nameSpace) {
    // TODO: 3144 bytes: for every action type, looks for "void <nameSpace><prefix><suffix>(void)"
    // in the NPC's script ("%s%s%s"); a missing one gets its default (switchDefault), a found
    // one is set by type (the talk, find and reaction types also set their flags).
    for (s32 type = 0; type < ACTION_TYPE_NUM; type++) {
        switchDefault(type);
    }
    (void)nameSpace;
}

// 0x710040b84c
void Npc::switchDefault(s32 type) {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_ActionNames').
}

// 0x710040ba5c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) bool Npc::startReaction(u32 flags, void* other) {
    // TODO: 1604 bytes: looks the reaction handlers up through the hit shape (0xaf0) by `flags`,
    // copies the matching handles (std::vector<chr::ChrHandle>), runs the reaction action
    // with them (std::function access$_1/$_2/$_3) and changes to NPC_STATE_REACTION
    // (changeStateExit for the exit kinds).
    (void)flags;
    (void)other;
    return false;
}

// 0x710040c0a0
void Npc::pauseMainAction() {
    as::Context* main = m_ActionScripts.m_Funcs[ACTION_TYPE_MAIN].m_Context.get();
    if (main != nullptr && main->m_State == as::Context::STATE_RUNNING) {
        main->m_PauseCount++;
    }
}

// 0x710040c0f4
void Npc::resumeMainAction() {
    as::Context* main = m_ActionScripts.m_Funcs[ACTION_TYPE_MAIN].m_Context.get();
    if (main != nullptr && main->m_State == as::Context::STATE_RUNNING && main->m_PauseCount != 0) {
        main->m_PauseCount--;
    }
}

// 0x710040c220
void Npc::forceRunPreEntry() {
    std::string flag = PreEntryFlag(this, "_FIN_FLAG");
    if (!isState(NPC_STATE_ENTRY_WAIT)) {
        return;
    }
    if (pouch::g_Switch->getGswf(flag.c_str())) {
        return;
    }
    pouch::g_Switch->setGswf(flag.c_str(), true);
    changeState(NPC_STATE_ENTRY, false);
    runAction(ACTION_TYPE_ENTRY);
}

// 0x710040c564
void Npc::nextProwlPoint() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'PROWL_POINT_COUNT'; did you mean 'PROWL_POINT_MAX'?).
}

// 0x710040ca74
void Npc::setSeparateHammerHit(bool enable) {
    // TODO: the hit part looked up by name (0x71008cb710 with the name at 0x7100c437f7) and the
    // reaction table at 0x7100ecc950 are not mapped.
    if (!m_SeparateHammerHit && enable) {
        // Splits the hammer's hit part off: mask 0x8000, kinds 0x10441 (0x18443 for an enemy).
    } else if (m_SeparateHammerHit && !enable) {
        // Joins it again: mask 2, kinds 0x11461 (0x19463), and drops the "hammerhit" part.
    }
    m_SeparateHammerHit = enable;
}

// 0x710040cbcc
void Npc::setHitSize(const math::Vec3& size) {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'm_HitSize'; did you mean 'm_HitShape'?).
}

// 0x710040ce1c
void Npc::addChild(Npc* child) {
    child->m_Parent = this;
    child->m_IsChild = true;
    m_Children.push_back(child);
}

// 0x710040cf54
void Npc::removeChild(Npc* child) {
    std::vector<Npc*>::iterator it = std::remove(m_Children.begin(), m_Children.end(), child);
    if (it == m_Children.end()) {
        return;
    }
    m_Children.erase(it, m_Children.end());
    m_Children.shrink_to_fit();
    child->m_Parent = nullptr;
}

}  // namespace npc
}  // namespace fld
}  // namespace wld
