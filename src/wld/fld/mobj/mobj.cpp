// The field's map objects: wld::fld::mobj::Mobj (0x71004379d8-0x7100450200).

#include "wld/fld/mobj/mobj.h"

// For the drafts from 0x710043ffb0.
#include <cstdio>
#include <cstring>
#include <functional>
#include <new>
#include <random>
#include <sstream>
#include <string>

#include "as/context.h"
#include "as/manager.h"
#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "wld/fld/find_function.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/item/data.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
// For the drafts from 0x7100437ce0.
#include <memory>
#include <new>
#include <string_view>
#include "gfx/models/default_obj.h"
#include "wld/chr/handle.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/player/player.h"
#include "wld/res/manager.h"
#include "nn/os/os_Tick.h"
#include "snd/data/data.h"
#include "snd/snd.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_caption.h"
#include "wld/btl/unit/state.h"
#include "wld/res/res_script.h"

namespace wld {
namespace fld {
namespace mobj {

void Mobj::updateMove() {
    if (m_UpdateEnabled) {
        Chr::updateMove();
    }
}

void Mobj::updateHitAfter() {}

void Mobj::updateHit() {
    if (m_UpdateEnabled) {
        Chr::updateHit();
        if (!m_HitMapDisabled) {
            m_StateManager->postCollision();
        }
    }
}

void Mobj::onUpdateBegin() {}

void Mobj::show() {
    m_Visible = true;
    m_Hidden = false;
    m_HitShape->enabled = true;
    setCheckToHitMap(true);
}

void Mobj::hide() {
    m_Visible = false;
    m_Hidden = true;
    m_HitShape->enabled = false;
    setCheckToHitMap(false);
}

const char* Mobj::getId() {
    return m_Data->id;
}

void Mobj::onRemove() {}

void* Mobj::getDefaultParam() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

// ---- Drafts (0x7100437ce0-0x710043fd88): not built yet ----

// The camera of the scene `model` is drawn in, and its position. TODO: the model's scene (+0xe8),
// its camera (+0x5a0) and the camera's position (+0x208) are not mapped.
gfx::cam::Viewproj* GetSceneCamera(const base::Model* model);
const math::Vec3& GetSceneCameraPos(const base::Model* model);

// The handles, strings, script variables and the item locator list construct themselves; the
// rest starts cleared. TODO: the unmapped blocks at 0x1080 (a handle), 0x10b8-0x1108, 0x12d0,
// 0x1340 and 0x13b0 (each a word, two script handles, a flag and, for the first two, two
// strings) are zeroed in main too.
// FIXME: chr::Owner stands in for the character manager the constructor is given.
// 0x71004379d8
Mobj::Mobj(Manager* manager) : MobjBase(reinterpret_cast<chr::Owner*>(manager), nullptr) {
    m_ReactionHitPlace = -1;
    m_ReactionEndRequest = false;
    m_ItemDir = -1.0f;
    m_ItemDirRange = -1.0f;
    m_ItemSpd = -1.0f;
    m_Data = nullptr;
    m_NextData = nullptr;
    m_Dispos = nullptr;
    m_ItemCountGlobal = false;
    m_ItemSetFromData = false;
    m_ReactionPlayable = false;
    m_Hidden = false;
    m_StateManager = new MobjStateManager(this);
    m_StateId = MOBJ_STATE_WAIT;
    m_ReactionPermitted = true;
    m_KouraHitReaction = false;
    m_ReactionNoCheckPlayer = false;
    setWorkCount(0x10);
    m_UseWorkCount = true;
}

// 0x7100437ce0
Mobj::~Mobj() {
    if (m_Script.get() != nullptr) {
        res::g_Manager->release(res::ResHandle(m_ScriptRes.get()));
        m_ScriptRes.reset();
        m_Script.reset();
    }
    if (m_OwnScript.get() != nullptr) {
        as::g_Manager->releaseScript(m_OwnScript);
        m_OwnScript.reset();
    }
    as::Context* init = m_InitContext.get();
    if (init != nullptr && init->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->stopContext(m_InitContext, true);
    }
    m_InitContext.reset();
    as::Context* main = m_MainContext.get();
    if (main != nullptr && main->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->stopContext(m_MainContext, true);
    }
    m_MainContext.reset();
    as::Context* end = m_EndContext.get();
    if (end != nullptr && end->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->stopContext(m_EndContext, true);
    }
    m_EndContext.reset();
    // The members' destructors follow (m_ItemLctNames, the strings at 0x12b0-0x13a8, the action
    // scripts at 0x1080, the strings at 0x1000-0x1078).
}

// 0x7100438474
void Mobj::updateVisibility() {
    if (!m_UpdateEnabled) {
        return;
    }
    // A map object placed to follow another follows it once the other exists, unless it already
    // rides something.
    const char* followName = m_Dispos != nullptr ? m_Dispos->followName : nullptr;
    if (followName != nullptr && (m_Ride == nullptr || m_Ride->chr.get() == nullptr)) {
        chr::ChrHandle followed = chr::GetHandle(followName, chr::ChrHandle());
        if (followed.get() != nullptr) {
            chr::FollowParam param;
            param.locator = m_Dispos->followLocator;
            param.keepRelative = m_Dispos->followKeepRelative;
            param.ignoreVisible = false;
            param.ignoreHit = false;
            setFollow(followed, param);
        }
        if (!m_UpdateEnabled) {
            return;
        }
    }
    Chr::updateVisibility();
    player::GetMario();
    if (m_Access != nullptr) {
        // TODO: byte 0xd of the access takes byte 0xc (Access::flags_c is mapped as one u16).
    }
    m_ActionScripts.releaseEnded(1);
    MobjStateManager* states = m_StateManager;
    states->m_Changed = false;
    if (states->m_Current != nullptr) {
        states->m_Current->update(states->m_Owner);
    }
    m_DistanceHidden = false;
    if (m_Dispos == nullptr) {
        return;
    }
    // The distance from the camera hides the map object, and picks its level of detail.
    const math::Vec3& camPos = GetSceneCameraPos(m_ModelLoads.m_Model.get());
    if (m_DistanceHideLength > 0.0f) {
        f32 distSq = (camPos - m_Position).LengthSquared();
        if (m_DistanceHideLength * m_DistanceHideLength < distSq) {
            m_DistanceHidden = true;
        }
    }
    if (m_LOD1Dist > 0.0f || m_LOD2Dist > 0.0f) {
        f32 distSq = (camPos - m_Position).LengthSquared();
        gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getObj();
        if (m_LOD1Dist > 0.0f && m_LOD1Dist * m_LOD1Dist < distSq) {
            obj->m_LodRequest = 1;
        } else if (m_LOD2Dist > 0.0f && m_LOD2Dist * m_LOD2Dist < distSq) {
            obj->m_LodRequest = 2;
        } else {
            obj->m_LodRequest = 0;
        }
    }
    if (m_Dispos == nullptr || !m_Dispos->distErase || m_DisableUseDistErase) {
        return;
    }
    if (m_ModelLoads.m_Model->getObj()->m_FadeType == 3) {
        return;
    }
    // TODO (0x7100438720-0x7100438d00): the erase by the house the camera is in: the scene
    // camera's position, Mario, m_HouseId (or the house of the map object's isHouseOut test),
    // fld::col::Manager::isContainBoundingBox, the parent named m_DistEraseParent as a Mobj, and
    // the model fade toward shown or hidden.
}

// 0x7100438d00
void Mobj::updateBefore() {
    if (!m_UpdateEnabled) {
        return;
    }
    Chr::updateBefore();
    // Bit 0 of the draw flags: Mario stands on the map object.
    if (!(m_DrawFlags & 1)) {
        return;
    }
    player::Player* mario = player::g_Manager->find("mario");
    if (mario == nullptr) {
        return;
    }
    mario->m_StandMobj = Handle<chr::Chr>(this);
}

// 0x7100438e78
void Mobj::drawDebugInfo() {
    const MobjItemSet* sets;
    if (m_Dispos != nullptr && m_Dispos->itemSetId != nullptr) {
        sets = reinterpret_cast<const MobjItemSet*>(&m_Dispos->itemSetId);
    } else if (m_Data != nullptr && m_Data->itemSets[0].id != nullptr) {
        sets = m_Data->itemSets;
    } else {
        return;
    }
    const MobjItemSet* set = getItemSet(sets);
    if (set == nullptr) {
        return;
    }
    std::string text = std::string(m_Name) + "  [" + m_Data->id + "]";
    pouch::Switch* sw = pouch::g_Switch;
    s32 count;
    if (m_ItemCountGlobal) {
        const dbg::mobj::ObjectKey* dispos = m_Dispos;
        std::string countName;
        countName.append("Switch_");
        countName.append(dispos->mapId);
        countName.append("_");
        countName.append(dispos->disposId);
        countName.append("_ItemCount");
        count = sw->getGsw(countName.c_str());
    } else {
        const dbg::mobj::ObjectKey* dispos = m_Dispos;
        std::string countName;
        countName.append("Switch_");
        countName.append(dispos->mapId);
        countName.append("_");
        countName.append(dispos->disposId);
        countName.append("_ItemCount");
        count = sw->getLsw("COURCE", countName.c_str());
    }
    text.append("\r\n");
    text.append("[");
    text.append(set->id);
    text.append("] ");
    text.append(std::to_string(count).c_str());
    math::Vec3 pos = m_Position;
    math::Vec3 screen;
    m_ModelLoads.m_Model->m_Scene->m_Camera->calcScreenPos(&screen, pos);
}

// 0x71004392cc
void Mobj::init(const EntryParam& param) {
    // TODO (26 KB): the setup of a map object from its kind's record: the "las_06" doors and the
    // "_MM", "_MM2" and "_DM" model variants, the "jon_%02d" floors, the "access" part, the script
    // "contents:/script/wld/fld/mobj/%s.bin" and its "mobj_init", "mobj_main" and "mobj_action"
    // functions (chr::ScriptFunc::set), the item sets of "wld::fld::data::s_data", the model's
    // "reflection", "lod", "fade_apply_gi", "layerd_groupid" and "translucency_render_order"
    // options, the hit parts (HitShape::addPart) and the item locators:
    addItemLct("Lct_ItemL");
    addItemLct("Lct_ItemR");
    addItemLct("Lct_ItemC");
}

}  // namespace mobj
}  // namespace fld

namespace chr {

// 0x710043fb04
HitShape::Part* HitShape::addPart(std::string_view name, const PartDesc& desc, u32 group, u32 mask) {
    std::string partName(name);
    // FAKE: HitShape::Part and BoundingShape are one class mapped twice (see col/manager.h).
    std::unique_ptr<fld::col::BoundingShape> shape(new fld::col::BoundingShape());
    shape->m_Enabled = true;
    shape->m_Active = true;
    // The description is the part's shape (kind 0). TODO: m_Kind is the kind's static object
    // (GOT 0x7100f0cee0).
    new (&shape->m_Sphere) PartDesc(desc);
    shape->m_Type = 0;
    fld::col::BoundingShape& part = *reinterpret_cast<fld::col::BoundingShape*>(
        parts.emplace_back(reinterpret_cast<Part*>(shape.release())));
    sizeRead = true;
    part.m_Name.assign(partName.c_str());
    part.m_Owner = this;
    dirty = true;
    part.m_Group = group;
    if (part.m_Owner != nullptr) {
        part.m_Owner->dirty = true;
    }
    part.m_Mask = mask;
    return reinterpret_cast<Part*>(&part);
}

}  // namespace chr

namespace fld {
namespace mobj {

// 0x710043fd88
void Mobj::addItemLct(const char* name) {
    gfx::lct::Manager* locators = m_ModelLoads.m_Model->getObj()->m_Locators;
    s32 index = locators->findBoneIndex(name);
    const nn::g3d::SkeletonObj* skeleton = locators->m_Skeleton;
    if (index >= 0 && index < skeleton->GetBoneCount() && skeleton->GetWorldMtxArray() != nullptr) {
        m_ItemLctNames.emplace_back(name);
    }
}

// ---- Drafts (0x710043ffb0-0x7100444d60): not built yet ----

// The declaration of the script function `name`.
static std::string FunctionDecl(const char* name) {
    char decl[0x100];
    sprintf(decl, "void %s(void)", name);
    return decl;
}

// The name of the item set's count switch: "Switch_<map>_<dispos>_ItemCount".
static std::string ItemCountName(const dbg::mobj::ObjectKey* dispos) {
    std::string name;
    name.append("Switch_");
    name.append(dispos->mapId);
    name.append("_");
    name.append(dispos->disposId);
    name.append("_ItemCount");
    return name;
}

// An entry of "wld::fld::data::s_data" (0x60 bytes): an item set chosen by weight or by count.
struct ItemSetData {
    const char* id;
    u8 pad_8[0x10 - 0x8];
    struct Entry {
        const char* item;
        u32 weight;
    } entries[4];  // 0x10
    s32 entryNum;  // 0x50
    s32 mode;      // 0x54: positive to choose by weight
    s32 count;     // 0x58
    u8 pad_5c[0x60 - 0x5c];
};

// What an item set without a usable entry gives (0x7100ece3a8).
static const MobjItemSet s_DefaultItemSet = {"BL_IC_GET_1COIN", 0};

// 0x710043ffb0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) bool Mobj::canReact() {
    // TODO: three words not mapped yet: the byte at 0x5c of g_Manager->m_MobjManager (reactions
    // paused), the word at Chr 0x218 (the hit bits of the last frame, compared with 0x214) and
    // bit 1 of the word at 0xc of g_Manager->m_MaplinkManager (a map link is running).
    bool reactionsPaused = false;
    u32 lastHitBits = 0;
    bool linkRunning = false;
    bool hit = !reactionsPaused && ((m_DrawFlags ^ lastHitBits) & m_ReactionFlags) != 0;
    player::Player* mario = g_Manager->m_PlayerManager->find("mario");
    if (mario != nullptr && !m_ReactionNoCheckPlayer) {
        // TODO: Mario may set it off unless he is held (Player 0x1030), one of his two action
        // contexts (0x1038, 0x12a8) is in state 1, he has style bit 0x10 (0x1018 -> +4), he is
        // not on the ground (0x7100531780), or the pouch's HP is 0.
        bool playable = true;
        hit = hit && playable && pouch::g_PouchData->hp > 0;
    }
    return !linkRunning && hit;
}

// 0x7100440124
const MobjItemSet* Mobj::getItemSet(const MobjItemSet* sets) {
    std::string name = ItemCountName(m_Dispos);
    s32 count = m_ItemCountGlobal ? pouch::g_Switch->getGsw(name.c_str())
                                  : pouch::g_Switch->getLsw("COURCE", name.c_str());
    if (!m_ItemSetFromData) {
        if (sets[0].id == nullptr || count < sets[0].count) {
            return &sets[0];
        }
        if (sets[1].id == nullptr) {
            return &sets[0];
        }
        if (count < sets[0].count + sets[1].count) {
            return &sets[1];
        }
        if (sets[2].id != nullptr) {
            return &sets[2];
        }
        return &sets[1];
    }
    if (sets[0].id == nullptr) {
        return sets;
    }
    // TODO: the data module is the res::ResHandle at 0x1a8 of the object behind GOT 0x7100f0bf10.
    res::ResHandle* dataRes = nullptr;
    const ItemSetData* data = static_cast<const ItemSetData*>(
        dataRes->getAs<res::ResElf>()->getSymbol("wld::fld::data::s_data"));
    if (data == nullptr) {
        return &s_DefaultItemSet;
    }
    for (; data->id != nullptr; data++) {
        if (strcmp(data->id, sets[0].id) == 0) {
            break;
        }
    }
    if (data->id == nullptr) {
        return &s_DefaultItemSet;
    }
    // TODO: the entry chosen by weight when mode > 0 (the loop at +0x214 subtracts each entry's
    // weight); entry 0 otherwise.
    s32 index = 0;
    if (data->mode < 1 && data->count < 1) {
        return &s_DefaultItemSet;
    }
    const char* item = data->entries[index].item;
    if (item == nullptr) {
        return &s_DefaultItemSet;
    }
    const item::ItemData* itemData = item::GetData(item);
    if (itemData == nullptr || static_cast<u32>(itemData->kind - item::ITEM_KIND_KEY_NORMAL) > 3) {
        return &s_DefaultItemSet;
    }
    // An important thing is given once: once its get flag (0x7100559e70 names it) is set, the
    // coin is given instead.
    // TODO: 0x7100559e70 (not named yet) turns as::string(item) into the flag's name.
    std::string flag;
    if (pouch::g_Switch->getGswf(flag.c_str())) {
        return &s_DefaultItemSet;
    }
    return sets;
}

// 0x7100440484
void Mobj::incItemSetEntryCount() {
    std::string name = ItemCountName(m_Dispos);
    pouch::Switch* sw = pouch::g_Switch;
    if (m_ItemCountGlobal) {
        s32 count = sw->getGsw(name.c_str());
        sw->setGsw(name.c_str(), count < 99999 ? count + 1 : 99999);
    } else {
        s32 count = sw->getLsw("COURCE", name.c_str());
        sw->setLsw("COURCE", name.c_str(), count < 99999 ? count + 1 : 99999);
    }
}

// 0x71004405cc
void Mobj::resetItemSetEntryCount() {
    std::string name = ItemCountName(m_Dispos);
    if (m_ItemCountGlobal) {
        pouch::g_Switch->setGsw(name.c_str(), 0);
    } else {
        pouch::g_Switch->setLsw("COURCE", name.c_str(), 0);
    }
}

// Starts the context "<name>_<event>" for the script function `func` of `script`, gives it the
// map object and the map and runs it (inlined into each run function).
static inline void RunEvent(Mobj* mobj, as::ContextHandle* out, const as::ScriptHandle& script,
                            const char* func, const char* event) {
    std::string decl = FunctionDecl(func);
    char name[0x100];
    sprintf(name, "%s_%s", mobj->m_Name, event);
    as::ContextHandle context =
        as::g_Manager->createNamedContext(as::string(name).c_str(), script, decl.c_str(), 0, 0x10, 2);
    if (out != nullptr) {
        *out = context;
    }
    as::Context* ctx = context.get();
    if (ctx == nullptr) {
        return;
    }
    ctx->m_Mobj = GetHandle(mobj->m_Data->id, MobjHandle(mobj));
    if (gmap::Gmap* gmap = g_Manager->m_GmapManager->getGmap()) {
        ctx->m_Gmap = gmap::GmapHandle(gmap);
    }
    if (ctx->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->executeContext(ctx, false, std::function<void(as::Context*)>(), false);
    }
    as::g_Manager->executeInherited();
}

// The script a kind's function `decl` is looked up in when m_Script lacks it: the map's
// script, then the loaded script "mobj_default" (TODO: the walk at runMain +0x330 compares the
// loaded scripts' names with strcmp).
// Inlined into each run function.
static inline as::ScriptHandle FindEventScript(Mobj* mobj, const char* decl) {
    (void)mobj;
    if (gmap::Gmap* gmap = g_Manager->m_GmapManager->getGmap()) {
        as::ScriptHandle script = gmap->m_ScriptRes.getAs<res::ResScript>()->getScript();
        if (as::g_Manager->findFunction(script, decl) != nullptr) {
            return script;
        }
    }
    as::g_Manager->m_ScriptMutex.Lock();
    for (as::Script* s = as::g_Manager->m_Scripts; s != nullptr; s = s->m_Next) {
        if (s->m_BuildState >= 0 && strcmp(s->m_Name, "mobj_default") == 0) {
            as::g_Manager->m_ScriptMutex.Unlock();
            return as::ScriptHandle(s);
        }
    }
    as::g_Manager->m_ScriptMutex.Unlock();
    return as::ScriptHandle();
}

// 0x71004406d8
void Mobj::runAction() {
    // TODO: the 2 KB body is read only in outline: it stops m_EndContext (the action still
    // running), then runs the record's funcAction, else the kind's, else "action", keeping the
    // context in m_EndContext.
    as::g_Manager->stopContext(m_EndContext, false);
    m_EndContext.reset();
    const char* func = (m_Dispos != nullptr && m_Dispos->funcAction != nullptr) ? m_Dispos->funcAction
                                                                                : m_Data->funcAction;
    if (func == nullptr) {
        func = "action";
    }
    std::string decl = FunctionDecl(func);
    as::ScriptHandle script = m_Script;
    if (as::g_Manager->findFunction(script, decl.c_str()) == nullptr) {
        script = FindEventScript(this, decl.c_str());
    }
    RunEvent(this, &m_EndContext, script, func, "action");
}

// 0x7100440ed8
void Mobj::runInit() {
    const char* func = (m_Dispos != nullptr && m_Dispos->funcInit != nullptr) ? m_Dispos->funcInit
                                                                              : m_Data->funcInit;
    if (func == nullptr) {
        func = "init";
    }
    std::string decl = FunctionDecl(func);
    as::ScriptHandle script = m_Script;
    if (as::g_Manager->findFunction(script, decl.c_str()) == nullptr) {
        script = FindEventScript(this, decl.c_str());
    }
    RunEvent(this, nullptr, script, func, "init");
    if (m_Dispos == nullptr) {
        return;
    }
    if (m_Dispos->startAnime != nullptr &&
        m_ModelLoads.hasAnime(m_Dispos->startAnime, m_ModelLoads.m_ModelStyle, true)) {
        changeAnime(m_Dispos->startAnime, 0.0f, 0, false, false);
    }
    if (m_Dispos->startAnimeRandom) {
        s32 endFrame = 0;
        if (gfx::ModelAnim* anim = m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0]) {
            if (anim->m_FrameCtrl != nullptr) {
                endFrame = static_cast<s32>(anim->m_FrameCtrl->m_EndFrame);
            }
        }
        std::uniform_int_distribution<s32> dist(0, endFrame);
        m_ModelLoads.m_Model->setAnimeFrame(static_cast<f32>(dist(math::g_RandomEngine)), 0);
    }
}

// 0x71004415c0
void Mobj::runMain() {
    if (m_MainContext.get() != nullptr) {
        as::g_Manager->stopContext(m_MainContext, false);
    }
    m_MainContext.reset();
    const char* func = (m_Dispos != nullptr && m_Dispos->funcMain != nullptr) ? m_Dispos->funcMain
                                                                              : m_Data->funcMain;
    if (func == nullptr) {
        return;
    }
    std::string decl = FunctionDecl(func);
    as::ScriptHandle script = m_Script;
    if (as::g_Manager->findFunction(script, decl.c_str()) == nullptr) {
        script = FindEventScript(this, decl.c_str());
        if (as::g_Manager->findFunction(script, decl.c_str()) == nullptr) {
            return;
        }
    }
    RunEvent(this, &m_MainContext, script, func, "main");
}

// 0x7100441ca8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Mobj::directReaction(s32 hitPlace, bool direct) {
    // TODO: the 556-byte body: it sets the hit bits of `hitPlace` as if hit (the faker and
    // gullible Yoshi and Vivian unit kinds are compared for the partner's hit), then, when
    // `direct`, runs state::Wait::postCollision at once.
    (void)hitPlace;
    (void)direct;
}

// 0x7100441ed4
bool Mobj::isPlayer() {
    return m_HitCorrect == 1 && !(m_AttributeFlags & 0x80000);
}

// 0x7100441ef4
void Mobj::runExit() {
    if (m_Script.get() == nullptr) {
        return;
    }
    std::string decl = FunctionDecl("exit");
    if (as::g_Manager->findFunction(as::ScriptHandle(m_Script.get()), decl.c_str()) == nullptr) {
        return;
    }
    RunEvent(this, nullptr, m_Script, "exit", "exit");
}

// 0x71004422b0
math::Vec3 Mobj::getItemLct(s32 index) {
    if (m_ItemLctNames.empty()) {
        return m_Position;
    }
    const char* name = m_ItemLctNames.at(index).c_str();
    const nn::g3d::SkeletonObj* skeleton =
        static_cast<nn::g3d::ModelObj*>(m_ModelLoads.m_Model->getObj()->getG3dModel())->GetSkeleton();
    s32 bone = gfx::lct::FindBoneIndex(skeleton, name);
    if (bone < 0 || bone >= skeleton->GetBoneCount() || skeleton->GetWorldMtxArray() == nullptr) {
        return m_Position;
    }
    return math::Vec3(skeleton->GetWorldMtxArray()[static_cast<u32>(bone)]._m.val[3]);
}

// 0x71004423bc
void Mobj::onSetup() {}

// 0x71004423c0
void Mobj::releaseScripts() {
    if (as::Context* context = m_MainContext.get()) {
        context->m_HeldRunCtrl &= ~0x7fff;
    }
    if (as::Context* context = as::ContextHandle(m_SubContext.get()).get()) {
        context->m_HeldRunCtrl &= ~0x7fff;
    }
}

// 0x7100442464
void Mobj::holdScripts() {
    if (as::Context* context = m_MainContext.get()) {
        context->m_HeldRunCtrl |= 0x7fff;
    }
    if (as::Context* context = as::ContextHandle(m_SubContext.get()).get()) {
        context->m_HeldRunCtrl |= 0x7fff;
    }
}

// 0x710044250c
void Mobj::onActivate() {}

// 0x7100442510
void Mobj::onDeactivate() {}

// 0x7100444710
static bool HasFunction(const as::ScriptHandle& script, const char* name) {
    if (name == nullptr) {
        return false;
    }
    std::string decl = FunctionDecl(name);
    return as::g_Manager->findFunction(script.get(), decl.c_str(), nullptr, false) != nullptr;
}

// 0x7100442520
static void RunFirstFunction(const char* contextName, const char* name, const char* altName,
                             const char* fallback, as::ScriptHandle script) {
    const char* func = name;
    if (!HasFunction(as::ScriptHandle(script.get()), name)) {
        func = HasFunction(as::ScriptHandle(script.get()), altName) ? altName : fallback;
    }
    // TODO: 0x710050eb48 (not named yet) runs `func` of the script in a context named
    // `contextName` (arguments 1, 0, null after the handle).
    (void)contextName;
    (void)func;
}

// 0x7100442770
void Mobj::setMultimapTexture(const as::string& textureName) {
    // TODO: the 4.7 KB body. It builds the texture's name from `textureName` with the "_MM"
    // material suffix, finds it in the model's gfx::TextureLibrary (findTexture) and binds it to
    // every material of the model whose name carries the suffix.
    (void)textureName;
}

// 0x7100443a18
void Mobj::setMultimapTextureDirect(const as::string& materialName, const as::string& textureName) {
    nn::g3d::ModelObj* g3dModel =
        static_cast<nn::g3d::ModelObj*>(m_ModelLoads.m_Model->getObj()->getG3dModel());
    if (g3dModel == nullptr) {
        return;
    }
    nn::g3d::MaterialObj* material = g3dModel->FindMaterial(materialName.c_str());
    if (material == nullptr) {
        return;
    }
    const nn::g3d::ResMaterial* res = material->GetResource();
    for (s32 i = 0; i < res->GetTextureCount(); i++) {
        const char* name = res->GetTextureName(i);
        size_t len = strlen(name);
        const char* dot = strchr(name, '.');
        if (dot != nullptr) {
            const char* next;
            while ((next = strchr(dot + 1, '.')) != nullptr) {
                dot = next;
            }
            len = static_cast<size_t>(dot - name);
        }
        if (strncmp(&name[len - 3], "_MM", 3) == 0 &&
            textureName.compare(textureName.size() - 3, 3, "_MM") == 0) {
            std::stringstream ss;
            ss << textureName;
            nn::g3d::TextureRef ref =
                gfx::g_Manager->m_TextureLibrary->findTextureRef(4, ss.str(), std::string());
            if (ref.pTextureView != nullptr && ref.descriptorSlot.IsValid()) {
                material->SetTexture(i, ref);
            }
        }
    }
}

}  // namespace mobj
}  // namespace fld
}  // namespace wld

// ---- Drafts (0x7100444d60-0x710044fc80): the battle's own file ----
// From 0x7100444d60 the unit holds the battle system (wld::btl::BattleWork and its frame), not
// map objects: its static initialiser (0x710044fc80) builds the global BattleWork. Kept here
// until the unit is split; not built yet.

namespace wld {
namespace btl {

using unit::BTLUNIT;

// The battle's UI manager, owned (Initialize creates it, Finalize deletes it).
static ui::Manager* s_UIManager;  // 0x71025b2f60

// The battle's own pools (0x7102557bf8-0x7102557c38): a 0x68400-byte unit pool with its
// 0x80-byte index table, a 0xa0000-byte part pool with its 0x200-byte index table.
// TODO: these are util::FastAllocBase<unit::BTLUNIT, 0, u16>::Pool and
// FastAllocBase<unit::UNITPARTS, 0, u16>::Pool (collision/fast_alloc.h).

// 0x71004451b8
void Initialize() {
    // TODO: the 1.2 KB body. It (re)allocates the two pools above (0x68400 and 0xa0000 bytes,
    // the index tables filled with 0, 1, 2, ...), creates s_UIManager (0x71006a4e38, then
    // 0x71006a577c creates its objects), constructs the camera (new BattleCamera) and clears
    // the four field battle infos at 0x580 as onEnterField does ("UNITKIND_NULL",
    // BattleSetData::clear, "ITEM_KEY_RUBYSTAR" for the stolen item of the last one).
    g_BattleWork->m_UIManager = s_UIManager;
}

// 0x7100445650
void Update() {
    BattleWork* work = g_BattleWork;
    work->m_ModelSetupCount = 0;
    unit::g_FrameStartTick = nn::os::GetSystemTick();
    if (!work->m_Active) {
        // Only the UI runs while no battle is up.
        work->m_UIManager->update();
        for (auto& ui : work->m_UIManager->m_UIs) {
            if (ui != nullptr && ui->isEntried()) {
                ui->draw();
            }
        }
    } else if (!work->main()) {
        work->m_BattleFlags |= 0x4000000;
    }
}

// 0x71004456f4
bool BattleWork::main() {
    if (!m_Running) {
        // TODO: slots 2 and 3 of the four objects at 0x25a8, 0x25b0, 0x25a0, 0x2598 and slots 3
        // to 5 of the list at 0x25b8 around the UI's update, as below.
        m_UIManager->update();
        for (auto& ui : m_UIManager->m_UIs) {
            if (ui != nullptr && ui->isEntried()) {
                ui->draw();
            }
        }
        return true;
    }
    // The game speed of the battle (0x2560) goes to the global object behind GOT 0x7100f0bea0
    // (+0x64).
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && static_cast<s32>(unit->m_UnitFlags) < 0) {
            // TODO: 0x7100719f90 (unit, 0): the unit marked for deletion is deleted.
        }
    }
    // TODO: the sequence (0x7100450200 on the global at 0x7102557c50, then 0x71006ba418 on the
    // command work), the action command (m_AC: 0x7100450200 on +0xc4, 0x71007225c4, its
    // callbacks at +0x20 and +0x30), the stage (0x71006ed8f8), 0x7100722490,
    // m_Audience->main(), 0x7100792b70, the objects at 0x2598-0x25b8 and the UI, then
    // 0x71004508d0.
    m_Audience->main();
    m_UIManager->update();
    for (auto& ui : m_UIManager->m_UIs) {
        if (ui != nullptr && ui->isEntried()) {
            ui->draw();
        }
    }
    // TODO: false once the word at 0xc of the work (the sequence, not mapped) is 4.
    return true;
}

// 0x7100445acc
void Finalize() {
    s_UIManager->deleteUIs();
    delete s_UIManager;
    s_UIManager = nullptr;
    g_BattleWork->m_UIManager = nullptr;
    delete g_BattleWork->m_Camera;
    g_BattleWork->m_Camera = nullptr;
    // TODO: the two pools above are freed (their buffers and index tables) and their counts
    // cleared.
}

// 0x7100445ddc
template <>
ui::UICaption* ui::Manager::getUI<ui::UICaption>() {
    return DynamicCast<UICaption>(m_UIs[UI_INDEX_CAPTION].get());
}

// 0x7100445c40
void BattleWork::onEnterField() {
    s_UIManager->getUI<ui::UICaption>()->entry();
    // TODO: the four field battle infos at 0x580 (0x4d8 bytes each, FieldBattleInfo is not
    // mapped that far) are cleared: the word at +0, the kind string at +8 to "UNITKIND_NULL",
    // +0x20, +0x28, BattleSetData::clear at +0x30, the pointers at +0x488..+0x498, the strings
    // at +0x4a0 and +0x4b8, the words at +0x4d0 and +0x4d8; then the pouch's half-word at
    // 0x5038.
}

// 0x7100445edc
void OnExitField() {
    s_UIManager->getUI<ui::UICaption>()->release();
    // TODO: the pouch's pointer at 0x4b88 (not mapped) to the battle set kept for the field.
    BattleSetData* set = nullptr;
    if (set == nullptr) {
        return;
    }
    // The badges the partners held go back into the pouch's badge list.
    for (s32 i = 0; i < 8; i++) {
        std::string& item = set->m_PossessionItem[i];
        if (item == "ITEM_NULL") {
            continue;
        }
        const fld::item::ItemData* data = fld::item::GetData(item.c_str());
        if (data != nullptr &&
            static_cast<u32>(data->kind - fld::item::ITEM_KIND_BADGE_JUMP) < 6) {
            // TODO: 0x71009b7610 adds {-260000000, item} to the list at pouch 0x50c0.
            item.assign("ITEM_NULL");
        }
    }
}

// 0x7100446024
void BattleWork::init(FieldBattleInfo* info) {
    // TODO: the 13.7 KB body is read only in outline. It clears the work (m_Active, the unit
    // table, the alliances, the AC, the after reactions ...), keeps `info` in
    // m_FieldBattleInfo, allocates and constructs the command work (0x710079e3bc), the stage
    // data (0x710079d2fc), the AC work (0x71007a2fc0), the 0x7100f0... objects 0x71007a7d74,
    // 0x71007a8210, 0x71007a87d4 and 0x71007ad8bc, starts the UI (ui::Manager::entry),
    // constructs the audience in place (AudienceWork::AudienceWork), the 64 stage objects
    // (StageObject::StageObject, twice 32), the camera (BattleCamera::BattleCamera on
    // m_Camera), and names the stage set's scripts ("%s_%s" of the set's prefix).
    m_FieldBattleInfo = info;
    new (m_Audience) AudienceWork();
    new (m_Camera) BattleCamera();
}

// 0x71004495d4
AudienceWork::AudienceWork() {
    // TODO: the 2.1 KB body: every member cleared, the members constructed
    // (AudienceMember::AudienceMember for each seat), the Vec3 members set to
    // nn::util::Vector3f::ConstantZero, and the kind data tables reset.
}

// 0x7100449e14
void BattleWork::start() {
    // The first turn's set-up.
    // TODO: the words at 0xc (0) and 0x558 (0x1000000, the turn state) are not mapped, nor the
    // command work's counters at 0x1cc8-0x1d24 that are cleared here.
    m_Turn = 0;
    for (std::string& item : m_ReserveItems) {
        item.assign("ITEM_NULL");
    }
    m_BattleFlags = 0;
    // TODO: with bit 6 of byte 0x4b of the battle set (the AC master mode), BATTLE_FLAG_AC_MASTER
    // is set and the pouch is backed up (PouchData::operator= into 0x7102507c80); Mario's HP
    // and the partners' are filled up, his hammer state read from the field's Mario
    // (0x710050cfe4 on his 0x8a0 direction) and the party's equipment copied; then the units
    // and the stage are set up (0x71006cf60c, 0x71006e7f68, 0x71007923e8).
}

// 0x710044a508
void BattleWork::end() {
    // TODO: the 3.5 KB body: the units are deleted (0x7100719f90), the item and unit model
    // states left (wld::btl::item::state::Init, unit::state::Idle), the audience ends
    // (0x71006d294c), the stage ends (StageWork::end, 0x71006ef878), the stage's script is
    // stopped (as::Manager::stopScript), the pouch is restored from the backup when the AC
    // master mode ran (PouchData::operator=), and the battle set is copied back to the pouch
    // (the BattleSetData copy constructor and operator=); 0x71006a7a2c clears the UI's work.
    m_Active = false;
}

// 0x710044b284
bool UnitSetup() {
    // TODO: the 1.8 KB body. It resets the alliances (directions 2, 1, -1 ...), enters the
    // system unit and Mario (0x710071690c with the unit kinds at 0x7102557b90 and
    // 0x7102557b50, equipItems(3)), the partner of the field info's kind (TransPartyId,
    // placed at (-195, 0, 5)), then each unit of the battle set with its held and stolen items
    // ("ITEM_NULL" for none), and sets m_PoseStayFlags from Mario's badges
    // (ITEM_BADGE_QUICK_CHANGE 1, ITEM_BADGE_HP_MIERU 2, ITEM_BADGE_TIMING_OSHIEERU, ...).
    return true;
}

// 0x710044ba0c
BTLUNIT* GetParty() {
    return g_BattleWork->getParty();
}

// 0x710044ba5c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) BTLUNIT* BattleWork::changeParty() {
    // TODO: the kind chosen in the command menu (the std::string at 0x1d70 of m_Command).
    std::string kind;
    BTLUNIT* old = getParty();
    if (kind.find("UNITKIND_PARTY_") == std::string::npos) {
        return nullptr;
    }
    s32 oldId = old->m_Id;
    // TODO: 0x710071690c enters the unit of kind table entry TransPartyId(kind) (0x40 bytes
    // each, GOT 0x7100f0cfd8).
    BTLUNIT* party = nullptr;
    if (party != nullptr) {
        // The new partner acts in the old one's place.
        for (s32 i = 0; i < UNIT_MAX && m_UnitOrder[i] != -1; i++) {
        }
        s32 value;
        s32 turns;
        party->getStatus(10, &value, &turns);
        party->getStatus(11, &value, &turns);
        for (s32 i = 0; i < UNIT_MAX; i++) {
            if (m_UnitOrder[i] == oldId) {
                m_UnitOrder[i] = party->m_Id;
            } else if (m_UnitOrder[i] == party->m_Id) {
                m_UnitOrder[i] = oldId;
            }
        }
        party->equipItems(5, nullptr, true);
        party->m_HomePosition = old->m_HomePosition;
        party->m_Position = old->m_HomePosition;
        if (m_AttackUnitId == oldId) {
            m_AttackUnitId = party->m_Id;
        }
        // TODO: the words at 0x294-0x2a4 and 0x1724/0x1728 are copied from the old partner,
        // which is hidden (0x710071bb1c) and marked UNITFLAG_NoPartyCharactor.
        old->m_UnitFlags |= unit::UNITFLAG_NoPartyCharactor;
    }
    return party;
}

// 0x710044bd9c
s32 BattleWork::getPartyId(std::string kind) {
    if (kind == "UNITKIND_PARTY_CHRISTINE" || kind == "UNITKIND_ENEMY_LECTURE_CHRISTINE" ||
        kind == "UNITKIND_ENEMY_GULLIBLE_CHRISTINE" || kind == "UNITKIND_ENEMY_FAKER_CHRISTINE") {
        return 1;
    }
    if (kind == "UNITKIND_PARTY_NOKOTAROU" || kind == "UNITKIND_ENEMY_GULLIBLE_NOKOTAROU" ||
        kind == "UNITKIND_ENEMY_FAKER_NOKOTAROU") {
        return 2;
    }
    if (kind == "UNITKIND_PARTY_YOSHI" || kind == "UNITKIND_ENEMY_GULLIBLE_YOSHI" ||
        kind == "UNITKIND_ENEMY_FAKER_YOSHI") {
        return 4;
    }
    if (kind == "UNITKIND_PARTY_CLAUDA" || kind == "UNITKIND_ENEMY_GULLIBLE_CLAUDA" ||
        kind == "UNITKIND_ENEMY_FAKER_CLAUDA") {
        return 5;
    }
    if (kind == "UNITKIND_PARTY_VIVIAN" || kind == "UNITKIND_ENEMY_FAKER_VIVIAN") {
        return 6;
    }
    if (kind == "UNITKIND_PARTY_BARREL" || kind == "UNITKIND_ENEMY_FAKER_BARREL") {
        return 3;
    }
    if (kind == "UNITKIND_PARTY_CHUCHURINA" || kind == "UNITKIND_ENEMY_FAKER_CHUCHURINA") {
        return 7;
    }
    // UNITKIND_NULL is compared too, but every other name gives 0 as well.
    (void)(kind == "UNITKIND_NULL");
    return 0;
}

// 0x710044c130
std::string BattleWork::getPartyKind(s32 partyId) {
    switch (partyId) {
    case 1:
        return "UNITKIND_PARTY_CHRISTINE";
    case 2:
        return "UNITKIND_PARTY_NOKOTAROU";
    case 3:
        return "UNITKIND_PARTY_BARREL";
    case 4:
        return "UNITKIND_PARTY_YOSHI";
    case 5:
        return "UNITKIND_PARTY_CLAUDA";
    case 6:
        return "UNITKIND_PARTY_VIVIAN";
    case 7:
        return "UNITKIND_PARTY_CHUCHURINA";
    default:
        return "UNITKIND_NULL";
    }
}

// Takes the entry `index` out of m_AfterReactions, moving the later ones up.
static inline void RemoveAfterReaction(BattleWork* work, s32 unitId, s32 dataIndex) {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        AfterReaction& entry = work->m_AfterReactions[i];
        if (entry.m_UnitId != -1 && entry.m_UnitId == unitId && entry.m_DataIndex == dataIndex) {
            for (s32 j = i; j < UNIT_MAX - 1; j++) {
                work->m_AfterReactions[j] = work->m_AfterReactions[j + 1];
            }
            work->m_AfterReactions[UNIT_MAX - 1].m_UnitId = -1;
            work->m_AfterReactions[UNIT_MAX - 1].m_DataIndex = 0;
            i--;
        }
    }
}

// 0x710044c2cc
bool BattleWork::afterReactionMain() {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        AfterReaction& entry = m_AfterReactions[i];
        if (entry.m_UnitId == -1) {
            continue;
        }
        s32 unitId = entry.m_UnitId;
        s32 dataIndex = entry.m_DataIndex;
        BTLUNIT* unit = g_BattleWork->getUnit(unitId);
        if (unit == nullptr) {
            RemoveAfterReaction(g_BattleWork, unitId, dataIndex);
            i = -1;
            continue;
        }
        consumeReserveItems();
        RemoveAfterReaction(g_BattleWork, unitId, dataIndex);
        // TODO: the unit's data event `dataIndex` (getData) runs through
        // unit::RunUnitEvent with the stage script (0x71006bb524 checks the phase event and
        // 0x7100724990 the attack event first); true while it runs.
        return true;
    }
    return false;
}

// 0x710044c5b4
void BattleWork::consumeReserveItems() {
    for (std::string& item : m_ReserveItems) {
        if (item == "ITEM_NULL") {
            continue;
        }
        pouch::g_PouchData->removeItem(item.c_str());
    }
}

// 0x710044c78c
bool BattleWork::checkMajinai() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    // TODO: the pouch's charm work at 0x4768 (on), 0x4769 (the turns left, negative to draw
    // them), 0x476a (the effect drawn) is not mapped.
    bool on = false;
    if (!on) {
        return false;
    }
    // The turns until the charm works are drawn from "MAJINAI_TURN_BASE" and
    // "MAJINAI_TURN_RND" of wld::btl::data::s_Data; when they run out, an effect is drawn from
    // the MJEFF_*_RATE_NORMAL (or _EVENT) rates: power up, defence up, exp up, coin up (each
    // playing its audience sound and effect).
    // TODO: the rest of the 1.4 KB body.
    (void)pouch;
    return false;
}

// 0x710044ce8c
void BattleWork::drop(fld::npc::NpcHandle npc) {
    // TODO: the 3.7 KB body. The coins the battle drops ("MAJINAI_UP_COIN_RATE" when the charm
    // doubled them, ITEM_BADGE_COIN_COIN), the hearts and flowers of ITEM_BADGE_HEART_DERU and
    // ITEM_BADGE_FLOWER_DERU, and the item of the battle set ("dropitem") come out of `npc` by
    // the script function "btl_drop_coin" of the field's script (unit::RunEvent); the stored
    // coin of the field info is added to the pouch (ITEM_USE_COIN).
    (void)npc;
}

// 0x710044dd14
BattleCamera::BattleCamera() {
    // TODO: the 2.1 KB body: every member cleared, the Vec3 members set to
    // nn::util::Vector3f::ConstantZero (the function-local static at 0x710251c950).
}

// 0x710044ea78
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) AudienceMember::AudienceMember() {
    // TODO: the 2.4 KB body: m_Flags, m_Seq, m_StatusChanged, m_Count, m_Params, m_Status,
    // m_Kind cleared, m_ItemOnIndex -1, the pointers cleared and the Vec3 members set to
    // nn::util::Vector3f::ConstantZero.
    m_Flags = 0;
    m_Seq = 0;
    m_StatusChanged = false;
    m_Count = 0.0f;
    for (f32& param : m_Params) {
        param = 0.0f;
    }
    m_Status = 0;
    m_Kind = 0;
    m_ItemOnIndex = -1;
    m_KindData = nullptr;
}

// 0x710044cd10
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void BattleWork::updateStatusWindow() {
    fld::Manager* field = fld::g_Manager;
    // Something talks: a field event, an NPC's message (TODO: the vector at 0x78 of the NPC
    // manager, 0x20-byte entries), the field's 0x1cc flag or the pouch's 0x49a5.
    bool talking = field == nullptr || field->m_InBattle;
    if (!talking) {
        return;
    }
    f32 fade = snd::data::GetDefineData("SND_FADE_BATTLE_TALKING")->value.f;
    const snd::data::DefineData* volume = snd::data::GetDefineData("SND_VOLUME_BATTLE_TALKING_BGM");
    snd::slot::SetVolume("BGM", m_StatusWindowOn ? 1.0f : volume->value.f, fade);
    bool show = !m_StatusWindowEpilogue && !m_StatusWindowLecture &&
                (m_StatusWindowAPRecovery || (m_StatusWindowOn && m_StatusWindowSystem));
    if (m_BattleFlags & 0x200000) {
        return;
    }
    // TODO: the HUD's flag word at 0x7102604760: bits 0x11 and the pouch's 0x4860 decide; the
    // window is shown with (flags & 0xfdf0) | 5 and hidden with (flags & 0xfff0) | 10.
    (void)show;
}

// 0x710044e57c
StageObject::StageObject()
    : m_Id(0), m_Position(math::Vec3::Zero()), m_OffsetPosition(math::Vec3::Zero()),
      m_Rotation(math::Vec3::Zero()), m_Scale(1.0f, 1.0f, 1.0f), m_Shake(math::Vec3::Zero()),
      m_LastPosition(math::Vec3::Zero()), m_LastOffsetPosition(math::Vec3::Zero()),
      m_LastRotation(math::Vec3::Zero()), m_LastScale(1.0f, 1.0f, 1.0f),
      m_LastShake(math::Vec3::Zero()), m_FixData(nullptr), m_Flags(0), m_TurnDelay(0.0f),
      m_TurnCount(0.0f), pad_c8(), m_Shown(false) {}

}  // namespace btl
}  // namespace wld
