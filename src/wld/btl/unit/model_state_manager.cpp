// The state machine of a unit's model (wld::btl::unit::ModelStateManager), and the members of
// wld::btl::unit::UNITPARTS that reach the part's model.

#include <string.h>

#include <memory>
#include <string>
#include <string_view>

#include "fs/elf_file.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "wld/base/model.h"
#include "wld/btl/battle.h"
#include "wld/btl/item/item.h"
#include "wld/btl/item/manager.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/unit/state.h"
#include "wld/chr/handle.h"
#include "wld/manager.h"
#include "wld/res/res.h"

namespace wld {
namespace btl {
namespace unit {

ModelStateManager::ModelStateManager(Model* model)
    : StateManager(model, MODEL_STATE_NUM), m_Model(model) {
    m_States[MODEL_STATE_IDLE] = std::make_unique<state::Idle>("Idle", MODEL_STATE_IDLE);
    m_States[MODEL_STATE_INIT] = std::make_unique<state::Init>("Init", MODEL_STATE_INIT);
    m_States[MODEL_STATE_MAIN] = std::make_unique<state::Main>("Main", MODEL_STATE_MAIN);
    change(MODEL_STATE_IDLE);
}

ModelStateManager::~ModelStateManager() {}

// FAKE: wld::Handle::get() with the handle's serial read into a local, as in the natives of
// src/script/btl/unit_2.cpp that reach a part's model (docs/FAKES.md).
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

// The locator called `name` on the current render object of the part's model, created if there
// is none yet; null without a model, a render object or such a bone.
static gfx::lct::Locator* FindLocator(UNITPARTS* p, const char* name) {
    if (Model* model = p->m_Model.get()) {
        if (wld::base::Model* base = GetObject(model->m_ModelLoads.m_Model)) {
            if (gfx::models::DefaultObj* obj = base->getCurrentObj()) {
                return obj->m_Locators->find(name);
            }
        }
    }
    return nullptr;
}

const char* UNITPARTS::getAnimeName() {
    if (Model* model = GetObject(m_Model)) {
        return model->m_ModelLoads.m_AnimeNames[0].c_str();
    }
    return "";
}

math::Vec3 UNITPARTS::getLocatorPos(const char* name) {
    math::Vec3 pos;
    if (gfx::lct::Locator* locator = FindLocator(this, name)) {
        pos = math::Vec3(locator->m_Translate->m_Vec);
    }
    return pos;
}

math::Vec3 UNITPARTS::getLocatorScale(const char* name) {
    math::Vec3 scale;
    if (gfx::lct::Locator* locator = FindLocator(this, name)) {
        scale = math::Vec3(locator->m_Scale->m_Vec);
    }
    return scale;
}

math::Vec3 UNITPARTS::getLocatorRotate(const char* name) {
    math::Vec3 rotate;
    if (gfx::lct::Locator* locator = FindLocator(this, name)) {
        rotate = math::Vec3(locator->m_Rotate->m_Vec);
    }
    return rotate;
}

namespace {

// The BattleWork::m_BattleFlags2 bit that shows a held item even when the unit cannot use it
// (GameCube TTYD's BATTLE_FLAG_FORCE_ITEM_ICONS).
const u32 BATTLE_FLAG2_FORCE_ITEM_ICONS = 0x20000;

// The statuses whose poses a unit plays, first found first (GameCube TTYD's _status_pose_table).
const s32 s_StatusPoseTable[] = {0x1b, 2, 9, 1, 4, 5, 3};
// The status of no pose (POSETYPE_NORMAL's).
const s32 STATUS_POSE_NONE = 0x21;

// Starts `pose` on the part with its unit's automatic blend if one is running: from the blend's
// frame and with bit 10 of the anime flags.
inline void ChangePoseBlended(UNITPARTS* p, const char* pose, bool loop) {
    BTLUNIT* unit = p->m_Unit;
    if (!unit->m_AnimeAutoBlendEnabled || unit->m_AnimeAutoBlendFirst) {
        ChangePose(p, pose, 0.0f, loop ? 0xb : 3, false);
        p->m_Unit->m_AnimeAutoBlendFirst = false;
    } else {
        ChangePose(p, pose, unit->m_AnimeAutoBlendFrame, loop ? 0x40b : 0x403, false);
    }
}

}  // namespace

// 0x71007a3660
const fld::data::ModelData* FindModelBattle(const char* id) {
    fs::ElfFile* file = g_Wld->m_ModelBattleData.getAs<res::ResElf>()->m_File;
    if (file == nullptr) {
        return nullptr;
    }
    auto it = file->m_Lookup.find(std::string_view(id, strlen(id)));
    if (it != file->m_Lookup.end() && it->second != nullptr) {
        return static_cast<const fld::data::ModelData*>(it->second);
    }
    const fld::data::ModelData* record =
        static_cast<const fld::data::ModelData*>(file->getSymbol("wld::fld::data::s_modelBattle"));
    if (record == nullptr) {
        return nullptr;
    }
    for (; record->id != nullptr; record++) {
        if (strcmp(record->id, id) == 0) {
            return record;
        }
    }
    return nullptr;
}

// 0x71007a370c
void DispEntAnime(BTLUNIT* unit) {
    for (UNITPARTS* p = unit->m_Parts; p != nullptr; p = p->m_Next) {
        const char* model = p->m_Data->m_ModelName;
        if (p->m_PoseTable == nullptr || model == nullptr) {
            p->m_Model = ModelHandle();
            continue;
        }
        strcpy(p->m_PoseName, SearchPoseTable(p->m_PoseTable, POSETYPE_NORMAL));
        if (Model* old = p->m_Model.get()) {
            old->attach();  // slot 2: hands the old model back to its owner
            p->m_Model = ModelHandle();
        }
        if (FindModelBattle(model) == nullptr) {
            continue;
        }
        p->m_Model = g_BattleWork->m_UnitModelManager->entry(nullptr, model);
        if (p->m_Data->m_BaseAlpha == 0) {
            continue;
        }
        // The blur entries' models: copies without a shadow.
        for (s32 i = 0; i < 5; i++) {
            if (Model* old = p->m_BlurModels[i].get()) {
                old->attach();  // slot 2: hands the old model back to its owner
                p->m_BlurModels[i] = ModelHandle();
            }
            p->m_BlurModels[i] = g_BattleWork->m_UnitModelManager->entry(nullptr, model);
            if (Model* copy = p->m_BlurModels[i].get()) {
                copy->m_ShadowDisabled = true;
            }
        }
    }
}

// 0x71007a3930
s32 GetStatusPoseType(BTLUNIT* unit) {
    if (unit->m_Attribute & UNITATTR_Corpse) {
        return 0x1b;
    }
    s32 turn;
    s32 power;
    for (s32 type : s_StatusPoseTable) {
        unit->getStatus(type, &turn, &power);
        if (turn != 0) {
            return type;
        }
    }
    return STATUS_POSE_NONE;
}

// 0x71007a3ca4
void BTLUNIT::disp() {
    // TODO: the unit's display frame (10.6 KB, after GameCube TTYD's btlDispMain loop body):
    // - the status effects and their icons (0x710071ca28, the statuses 0xb and 10, the stage's
    //   status display 0x71004bb5c0 and 0x710078c3b0);
    // - for each part: its pose (GetStatusPoseType, the pinch and danger poses, SearchPoseTable),
    //   the held item's model (Manager::entry of item ITEM_NULL is skipped), the animation
    //   speed for the fast and slow statuses (statuses 0x13, 0x14, 0x12, 7), the model's
    //   animation (Chr::changeAnime, base::Model::setAnimeFrame), its placement and turn (the
    //   float and gravity offsets, Chr::applyDir), the colours and the translucent and dodgy
    //   draw types through the pera models (0x7100a7fed0), and the motion blur
    //   (PartsBlurControl, then each blur model's pose, frame, shadow and colour);
    // - UnitItemDisp, then the shadows on or off (Model::enableShadow, disableShadow), and the
    //   unit's sound signal (0x71007218b0).
    UnitItemDisp(this);
}

// 0x71007a6650
void UnitItemDisp(BTLUNIT* unit) {
    const char* item = GetUsableItem(unit->m_PossessionItem.c_str());
    BattleWork* battle = g_BattleWork;
    if ((battle->m_BattleFlags2 & BATTLE_FLAG2_FORCE_ITEM_ICONS) && strcmp(item, "ITEM_NULL") == 0) {
        item = "ITEM_USE_KINOKO";
    }
    if (strcmp(item, "ITEM_NULL") == 0) {
        return;
    }
    if (unit->m_PossessionItemIcon.get() == nullptr) {
        // FIXME: m_ItemManager is declared a chr::Manager in BattleWork.
        item::Manager* manager = static_cast<item::Manager*>(battle->m_ItemManager);
        unit->m_PossessionItemIcon = manager->entry(0.0f, unit->m_UnitData->m_ScriptName, item);
    }
    // Over the body's model's "Lct_Float" locator when it has one, else over the unit's
    // position, plus the held item's offsets.
    math::Vec3 pos = unit->m_Position;
    UNITPARTS* body = unit->m_Parts;
    for (UNITPARTS* p = unit->m_Parts; p != nullptr; p = p->m_Next) {
        if (p->m_Attribute & PARTSATTR_Body) {
            body = p;
            break;
        }
    }
    if (body != nullptr) {
        Model* model = body->m_Model.get();
        if (model != nullptr && model->m_Placement != nullptr) {
            gfx::models::DefaultObj* obj = model->m_ModelLoads.m_Model.get()->getCurrentObj();
            obj->calcAnim();
            obj->m_SkipsAnim = true;
            pos = model->m_Placement->m_Position * (1.0f / ui::g_DispScale);
        }
    }
    pos = pos + unit->m_PositionItemBaseOffset + unit->m_PositionItemOffset;
    item::Item* icon = unit->m_PossessionItemIcon.get();
    icon->m_Position = pos * ui::g_DispScale;
    icon->onPosSet();
}

// 0x71007a6908
void UNITPARTS::changeGroup(const char* group) {
    Model* model = m_Model.get();
    if (model == nullptr || model->m_ModelLoads.m_Model.get() == nullptr || model->m_ModelLoads.m_MotionSource == nullptr) {
        return;
    }
    if (strcmp(model->m_ModelLoads.m_MotionName.c_str(), group) != 0) {
        model->m_ModelLoads.m_MotionName.assign(group);
        model->m_ModelLoads.reload();
    }
}

// 0x71007a69e8
void UNITPARTS::changePoseCh(s32 ch, const char* pose, bool force) {
    if (ch == 0) {
        ChangePose(this, pose, 0.0f, force ? 0xb : 3, false);
        return;
    }
    Model* model = m_Model.get();
    if (model == nullptr) {
        return;
    }
    if (strcmp(model->m_ModelLoads.m_AnimeNames[ch].c_str(), pose) == 0) {
        return;
    }
    model->changeAnime(pose, 0.0f, ch, false, false);
    model->m_ModelLoads.m_Model.get()->setAnimeFrame(0.0f, ch);
    gfx::models::DefaultObj* obj = model->m_ModelLoads.m_Model.get()->getCurrentObj();
    if (gfx::ModelAnim* anim = obj->m_AnimSet->m_Anims[ch]) {
        anim->m_Speed = 1.0f;
    }
}

// 0x71007a6b80
void UNITPARTS::deletePoseCh(s32 ch) {
    if (ch == 0) {
        return;
    }
    Model* model = m_Model.get();
    if (model == nullptr) {
        return;
    }
    std::string& anime = model->m_ModelLoads.m_AnimeNames[ch];
    if (anime.empty()) {
        return;
    }
    anime.assign("");
    model->m_ModelLoads.m_Model.get()->destroyAnime(ch);
}

// 0x71007a6c48
void UNITPARTS::changePoseAutoBlend(const char* pose, bool keepMotion) {
    if (pose == nullptr || pose[0] == '\0') {
        return;
    }
    m_Unit->m_AnimeAutoBlend = false;
    m_Unit->m_AnimeAutoBlendCount = 0;
    ChangePoseBlended(this, pose, keepMotion);
}

// 0x71007a6d78
void UNITPARTS::changeTalkPose(const char* pose, bool loop, bool immediate) {
    if (pose == nullptr || pose[0] == '\0') {
        return;
    }
    if (!immediate) {
        // A talk pose waits for the end of the current loop of the part's animation once.
        Model* model = m_Model.get();
        if (model != nullptr && model->m_StateReady &&
            (model->m_ModelLoads.m_Model.get() == nullptr || model->isAnimeLoopTiming(0))) {
            m_Unit->m_AnimeAutoBlendCount++;
            if (Model* again = m_Model.get()) {
                if (again->m_ModelLoads.m_Model.get() != nullptr) {
                    again->setAnimeFrame(0.0f, 0);
                }
            }
        }
        BTLUNIT* unit = m_Unit;
        if (unit->m_AnimeAutoBlendCount < 2) {
            unit->m_AnimeAutoBlend = true;
            strcpy(m_Unit->m_AnimeAutoBlendPoseName, pose);
            m_Unit->m_AnimeAutoBlendPose = m_Unit->m_AnimeAutoBlendPoseName;
            return;
        }
    }
    ChangePoseBlended(this, pose, loop);
    m_MotionFrame = -1.0f;
}

// 0x71007a6ff8
void SetFollowTarget(UNITPARTS* parts, UNITPARTS* target, const char* locator, bool keepRelative) {
    Model* model = parts->m_Model.get();
    if (model == nullptr) {
        return;
    }
    Model* followed = target->m_Model.get();
    if (followed == nullptr || model->m_ModelLoads.m_Model.get() == nullptr || followed->m_ModelLoads.m_Model.get() == nullptr) {
        return;
    }
    chr::FollowParam param = {};
    param.locator = locator;
    param.keepRelative = keepRelative;
    model->setFollow(chr::ChrHandle(followed), param);
}

// 0x71007a7178
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void ClearFollowTarget(UNITPARTS* parts) {
    Model* model = parts->m_Model.get();
    if (model == nullptr || model->m_ModelLoads.m_Model.get() == nullptr || model->m_Ride == nullptr) {
        return;
    }
    model->m_Ride->detach();
    model->m_FollowFlags &= ~0x4000000u;
    // TODO: the model's two bytes at 0xa1 (not mapped) are cleared.
    model->updateRide();
    model->m_StatusFlags &= ~0x1000000u;
}

// 0x71007a7250
void PartsBlurControl(UNITPARTS* parts, u32 flags, const math::Mtx43& mtx, f32 rotation) {
    for (s32 i = 4; i > 0; i--) {
        parts->m_BlurWork[i] = parts->m_BlurWork[i - 1];
    }
    UNITPARTS::BlurEntry& entry = parts->m_BlurWork[0];
    entry.flags = flags;
    entry.mtx = mtx;
    entry.alpha = 0.0f;
    entry.rotation = rotation;
    memcpy(entry.blurColor, parts->m_BlurColor, sizeof(entry.blurColor));
    if ((parts->m_BlurFlags & 1) && (parts->m_BlurWork[1].flags & 1)) {
        entry.flags = flags & ~1u;
    }
    Model* model = parts->m_Model.get();
    gfx::models::DefaultObj* obj = model->m_ModelLoads.m_Model.get()->getCurrentObj();
    gfx::ModelAnim* anim = obj->m_AnimSet->m_Anims[0];
    if (flags & 1) {
        // A drawn entry keeps the pose and the animation it was drawn with.
        entry.anime = model->m_ModelLoads.m_AnimeNames[0];
        entry.pose.assign(parts->m_PoseName);
        entry.frame = anim != nullptr && anim->m_FrameCtrl != nullptr ? anim->m_FrameCtrl->m_Frame : 0.0f;
        entry.anime2 = model->m_ModelLoads.m_AnimeNames[0];
        entry.pose2.assign(parts->m_PoseName);
    } else {
        entry.frame = anim != nullptr && anim->m_FrameCtrl != nullptr ? anim->m_FrameCtrl->m_Frame : 0.0f;
    }
    // Entries that did not move are not drawn.
    math::Vec3 pos0 = parts->m_BlurWork[0].mtx.get_axis_w();
    math::Vec3 pos1 = parts->m_BlurWork[1].mtx.get_axis_w();
    if ((pos0 - pos1).Length() < 0.1f) {
        parts->m_BlurWork[0].flags &= ~1u;
        parts->m_BlurWork[1].flags &= ~1u;
    }
    for (s32 i = 1; i < 4; i++) {
        math::Vec3 a = parts->m_BlurWork[i].mtx.get_axis_w();
        math::Vec3 b = parts->m_BlurWork[i + 1].mtx.get_axis_w();
        if ((a - b).Length() < 0.1f) {
            parts->m_BlurWork[i + 1].flags &= ~1u;
        }
    }
}

}  // namespace unit
}  // namespace btl
}  // namespace wld
