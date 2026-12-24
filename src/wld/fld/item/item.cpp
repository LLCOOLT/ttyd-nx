// An item on the field: wld::fld::item::Item.

#include "wld/fld/item/item.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "as/context.h"
#include "as/manager.h"
#include "collision/hit/shape_obj_manager.h"
#include "collision/object/obj_root.h"
#include "dbg/mobj_key.h"
#include "eft/effect.h"
#include "eft/emitter.h"
#include "eft/manager.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/badgeshop.h"
#include "script/game.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "wld/fld/data.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/chr_views.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/item/state.h"
#include "wld/fld/item/state_inline.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/manager.h"
#include "math/math.h"
#include "math/random.h"
#include "nn/gfx/gfx_Texture.h"
#include "fs/gfx_file.h"
#include "snd/manager.h"
#include "ui/hud/hud.h"
#include "wld/res/res.h"
#include "wld/res/res_script.h"
#include "gfx/anim/anim_set.h"
#include "gfx/camera.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"

namespace ui {
namespace hud {
s32 IconGetIndex(const char* name, bool is3d);
}  // namespace hud
}  // namespace ui

namespace wld {
namespace chr {
void SetupItemAfterReflection(Chr* chr);
}  // namespace chr

namespace fld {
namespace item {

namespace {

// What an item's shape collides with.
const u32 ITEM_COLLIDE_MASK = collision::hit::SHAPE_GROUP_PLAYER | collision::hit::SHAPE_GROUP_HAMMER |
                              collision::hit::SHAPE_GROUP_HAMMER_RANGE;

/** The field's clock runs (the frame is not paused). */
inline bool IsFieldTimeRunning() {
    return sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate > 0.0f;
}

/** The way the model of `chr` turns (chr::PeraType_*). */
inline s32 GetPeraType(const chr::Chr* chr) {
    return chr->m_Direction.m_PeraType;
}

/** GetItemType for the kind `kind`. */
inline s32 GetKindType(s32 kind) {
    switch (kind) {
    case ITEM_KIND_KEY_NORMAL:
    case ITEM_KIND_KEY_KEY:
    case ITEM_KIND_KEY_STAGE:
    case ITEM_KIND_KEY_STARSTONE:
        return ITEM_TYPE_KEY_ITEM;
    case ITEM_KIND_USE_NORMAL:
    case ITEM_KIND_USE_ATTACK:
    case ITEM_KIND_USE_DEFENCE:
    case ITEM_KIND_USE_SUPPORT:
    case ITEM_KIND_USE_RECOVERY:
    case ITEM_KIND_USE_OTHER:
    case ITEM_KIND_USE_COOK:
        return ITEM_TYPE_POUCH;
    case ITEM_KIND_TRASH:
        return ITEM_TYPE_TRASH;
    case ITEM_KIND_BADGE_JUMP:
    case ITEM_KIND_BADGE_HAMMER:
    case ITEM_KIND_BADGE_COMMAND:
    case ITEM_KIND_BADGE_PARAM:
    case ITEM_KIND_BADGE_STATUS:
    case ITEM_KIND_BADGE_OTHER:
        return ITEM_TYPE_BADGE;
    case ITEM_KIND_IMMEDIATELY:
        return ITEM_TYPE_IMMEDIATELY;
    case ITEM_KIND_ICON:
        return ITEM_TYPE_ICON;
    default:
        return ITEM_TYPE_NONE;
    }
}

/** Whether the items of kind `kind` never vanish: the important things and the badges. */
inline bool IsKeptKind(s32 kind) {
    switch (kind) {
    case ITEM_KIND_KEY_NORMAL:
    case ITEM_KIND_KEY_KEY:
    case ITEM_KIND_KEY_STAGE:
    case ITEM_KIND_KEY_STARSTONE:
    case ITEM_KIND_BADGE_JUMP:
    case ITEM_KIND_BADGE_HAMMER:
    case ITEM_KIND_BADGE_COMMAND:
    case ITEM_KIND_BADGE_PARAM:
    case ITEM_KIND_BADGE_STATUS:
    case ITEM_KIND_BADGE_OTHER:
        return true;
    default:
        return false;
    }
}

/** The entry `name` of the character module's jump table, or null. */
inline const chr::JumpData* FindJumpData(const char* name) {
    const chr::JumpData* data = static_cast<const chr::JumpData*>(
        g_Wld->m_ChrData.getAs<res::ResElf>()->getSymbol("wld::chr::s_jumpData"));
    if (data != nullptr) {
        for (; data->name != nullptr; data++) {
            if (std::strcmp(data->name, name) == 0) {
                return data;
            }
        }
    }
    return nullptr;
}

/** Starts the jump `data` from its first frame. */
inline void StartJump(Item* item, const chr::JumpData* data) {
    item->m_Jump.data = data;
    std::memcpy(item->m_Jump.params, data->params, sizeof(item->m_Jump.params));
    item->m_Jump.falling = false;
    item->m_Jump.started = false;
    item->m_Jump.step = 0;
}

/** The table the octant arctangent below scales by. */
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern "C" __attribute__((visibility("hidden"))) const f32 g_AtanOctantTable[];

/**
 * The direction (degrees, 0 along -Z, 90 along +X) of the vector (dx, dz) on the XZ plane, by
 * the octant approximation of the field.
 */
inline f32 AngleXZ(f32 dx, f32 dz) {
    f32 ax = std::fabs(dx);
    f32 az = std::fabs(dz);
    if (ax > az) {
        f32 angle = (az / ax) * 45.0f;
        f32 t = angle + angle;
        s32 index = t >= 0.0f ? static_cast<s32>(t + 0.5f) : -static_cast<s32>(0.5f - t);
        angle *= g_AtanOctantTable[index];
        if (dx >= 0.0f) {
            if (dz >= 0.0f) {
                return 90.0f + angle;
            }
            return 90.0f - angle;
        }
        if (dz >= 0.0f) {
            return 270.0f - angle;
        }
        return 270.0f + angle;
    }
    if (dz == 0.0f) {
        return 0.0f;
    }
    f32 angle = (ax / az) * 45.0f;
    f32 t = angle + angle;
    s32 index = t >= 0.0f ? static_cast<s32>(t + 0.5f) : -static_cast<s32>(0.5f - t);
    angle *= g_AtanOctantTable[index];
    if (dz >= 0.0f) {
        if (dx >= 0.0f) {
            return 180.0f - angle;
        }
        return 180.0f + angle;
    }
    if (dx >= 0.0f) {
        return angle;
    }
    return 360.0f - angle;
}

/** The name of an item's context: the item's name and `suffix`. */
inline as::string ContextName(const char* name, const char* suffix) {
    char buf[256];
    std::sprintf(buf, "%s_%s", name, suffix);
    return as::string(buf);
}

/** The loaded script called `name`, or an empty handle. */
// FAKE: the body of as::Manager::findScript, written out for Item::setup.
inline as::ScriptHandle FindScript(as::Manager* manager, const char* name) {
    if (name != nullptr && name[0] != '\0') {
        manager->m_ScriptMutex.Lock();
        for (as::Script* script = manager->m_Scripts; script != nullptr; script = script->m_Next) {
            if (script->m_BuildState >= 0 && strcmp(script->m_Name, name) == 0) {
                manager->m_ScriptMutex.Unlock();
                return as::ScriptHandle(script);
            }
        }
        manager->m_ScriptMutex.Unlock();
    }
    return as::ScriptHandle();
}

/** The declaration "void <name>(void)", or an empty text without a name. */
inline std::string VoidFuncDecl(const char* name) {
    char buf[256];
    if (name == nullptr) {
        return std::string(buf, 0);
    }
    std::sprintf(buf, "void %s(void)", name);
    return std::string(buf, std::strlen(buf));
}

}  // namespace

Item::Item(Manager* manager)
    : ItemBase(GetOwner(manager), nullptr),
      m_StateManager(new ItemStateManager(this)),
      m_Data(nullptr),
      m_Dispos(nullptr),
      m_Mobj(nullptr),
      m_ItemFlags(ITEM_FLG_FALL_RANDOM | ITEM_FLG_ADD_POUCH | ITEM_FLG_DISP_UI | ITEM_FLG_EFFECT),
      m_EntryStarted(false),
      reserved_f45(false),
      m_ItemGetFlagTaken(false),
      m_EntryStopped(false),
      reserved_f48(0),
      m_EntryWaitFrames(0),
      reserved_f50(0.0f),
      m_EntryVector(math::Vec3::Zero()),
      m_EntrySpeed(0.0f),
      m_FallStartY(0.0f),
      m_JumpGravity(1.0f),
      m_Type(ITEM_TYPE_ICON),
      m_TypeHandler(nullptr),
      m_FromType(FROM_TYPE_DEFAULT),
      m_VanishType(VANISH_TYPE_NONE),
      m_GetEventType(GET_EVENT_NONE),
      m_GetItem(false),
      reserved_fbd(false),
      m_Undisplayed(false),
      m_NoGetCounter(0),
      m_VanishFrames(0.0f),
      m_BoundSE(""),
      m_GettableEffect(""),
      m_FirstInvisible(false),
      m_CheckWaitFall(false) {
    setWorkCount(0x10);
    m_UseWorkCount = true;
}

Item::~Item() {
    // A badge thrown by an enemy and not picked up can be found in the badge shop later.
    if (!m_GetItem && m_FromType == FROM_TYPE_ENEMY &&
        static_cast<u32>(m_Data->kind - ITEM_KIND_BADGE_JUMP) < 6) {
        badgeshop::ThrowIncByName(m_Data->id);
    }
}

void Item::update() {
    if (!m_UpdateEnabled) {
        return;
    }
    m_DistanceHidden = false;
    if (m_Dispos != nullptr && m_DistanceHideLength > 0.0f) {
        const math::Vec3& camPos =
            static_cast<const math::Vec3&>(m_ModelLoads.m_Model.get()->m_Scene->m_Camera->m_View->m_Eye);
        f32 distSq = (camPos - m_Position).LengthSquared();
        if (std::isnan(distSq)) {
            distSq = 0.0f;
        }
        if (m_DistanceHideLength * m_DistanceHideLength < distSq) {
            m_DistanceHidden = true;
        }
    }
    if (IsFieldTimeRunning()) {
        m_EntryStopped = false;
    }
    Chr::update();
    if (IsFieldTimeRunning() && m_NoGetCounter > 0 && !m_ItemGetFlagTaken &&
        sys::GetActiveSystemFlags() == 0) {
        if (--m_NoGetCounter == 0) {
            m_StatusFlags &= ~chr::STATUS_NO_TOUCH;
        }
    }
    m_StateManager->update();
}

void Item::updateBefore() {
    if (m_UpdateEnabled) {
        Chr::updateBefore();
    }
}

/** Notes that an item is no longer on display (without ITEM_FLG_NO_GET; never the books), then moves it. */
void Item::updateMove() {
    if (!m_UpdateEnabled) {
        return;
    }
    if (!m_Undisplayed) {
        if (!(m_ItemFlags & ITEM_FLG_NO_GET) && std::strncmp(getId(), "O_BOOK", 6) != 0) {
            m_Undisplayed = true;
        }
    } else if (m_ItemFlags & ITEM_FLG_NO_GET) {
        m_Undisplayed = false;
    }
    if (m_UpdateEnabled) {
        Chr::updateMove();
    }
}

/** Keeps Mario out of the item where asked, then the character's collision step and the state's. */
void Item::updateHit() {
    if (!m_UpdateEnabled) {
        return;
    }
    if (m_CorrectOverlapPlayer && player::GetMario()->m_Pera->m_Type != chr::PERA_BACKGROUND) {
        correctOverlap(player::GetMario(), 0.4f, 0.8f, false, false, false);
    }
    if (m_UpdateEnabled) {
        Chr::updateHit();
    }
    m_StateManager->postCollision();
}

void Item::onUpdateBegin() {}

const char* Item::getId() {
    return m_Data->id;
}

/** Shows the item and lets it be touched. */
void Item::show() {
    m_Visible = true;
    m_HitShape->m_Enabled = true;
    setCheckToHitMap(true);
    m_FirstInvisible = false;
}

/** Hides the item and takes it out of the collision. */
void Item::hide() {
    m_Visible = false;
    m_HitShape->m_Enabled = false;
    setCheckToHitMap(false);
}

void Item::changeState(ItemStateId id) {
    m_StateManager->change(id);
}

/**
 * Kills the item's stay effect and enters the effect `name` at the origin in its place, for the set-up of a
 * battle's item and for the script.
 */
void EnterStayEffect(Item* item, const char* name) {
    if (item->m_StayEffect.isValid()) {
        eft::g_Manager->killEffect(item->m_StayEffect.m_Effect);
    }
    item->m_StayEffect = item->entryEffect(name, math::Vec3Static::Zero());
}

void Item::setup(const SetupParam* param) {
    m_AttributeFlags |= 1 << 6;  // Unknown: what the bit is
    m_ReactionFlags |=
        collision::hit::HIT_PLACE_FLAG_FOOT | collision::hit::HIT_PLACE_FLAG_HEAD | collision::hit::HIT_PLACE_FLAG_FRONT |
        collision::hit::HIT_PLACE_FLAG_BACK | collision::hit::HIT_PLACE_FLAG_STAMP | collision::hit::HIT_PLACE_FLAG_KNOCKUP |
        collision::hit::HIT_PLACE_FLAG_BUTTON | collision::hit::HIT_PLACE_FLAG_BUTTON_FRONT |
        collision::hit::HIT_PLACE_FLAG_HAMMER | collision::hit::HIT_PLACE_FLAG_HAMMER_IMPACT_RANGE |
        collision::hit::HIT_PLACE_FLAG_HAMMER_SHAKE_RANGE | collision::hit::HIT_PLACE_FLAG_HIPATTACK |
        collision::hit::HIT_PLACE_FLAG_JABARAJUMP_HEAD | 0x30;  // two places without a HIT_PLACE_* name
    std::strcpy(m_Name, param->name);
    setPos(param->pos.get_x(), param->pos.get_y(), param->pos.get_z());
    m_Direction.setPeraType(chr::PeraType_NoFlip);
    m_MoveSpeed = param->moveSpeed;
    m_JumpGravity = param->speed;
    // FAKE: memcpy: the float is copied as a word.
    std::memcpy(&reserved_f50, &param->reserved_68, sizeof(reserved_f50));
    if (m_GroundInfo == nullptr) {
        auto* groundInfo = static_cast<chr::GroundInfo*>(mem::g_Manager->Alloc(0xa0, 0x10, 0));
        std::memset(groundInfo, 0, 0xa0);
        m_GroundInfo = groundInfo;
    }
    if (m_HitObj != nullptr) {
        mem::g_Manager->Free(m_HitObj);
        m_HitObj = nullptr;
    }
    setupHitObj();
    m_HitObjMode = 3;
    m_HitCheckFlags |= chr::CHECK_FLG_PLAYER_BODY | chr::CHECK_FLG_HAMMER | chr::CHECK_FLG_HAMMER_IMPACT_RANGE |
                       chr::CHECK_FLG_HAMMER_SHAKE_RANGE;
    m_SystemFlag = sys::SYSTEM_FLAG_MENU;
    m_CorrectOverlapPlayer = true;

    m_Data = GetData(param->itemId);
    if (m_Data == nullptr) {
        m_Data = GetData("IC_COIN");
    }
    m_Mobj = param->mobj;

    const data::ModelSet* modelData = data::FindModelItem(m_Data->model);
    m_ModelLoads.setup(modelData, true, nullptr, false,
                       nullptr);
    std::string modelName(m_Name);
    const char* buildName = modelName.c_str();
    m_ModelLoads.m_Set->build(m_ModelLoads.m_Model.get(), buildName, 0);
    gfx::models::DefaultObj* model = m_ModelLoads.m_Model->getCurrentObj();

    if (m_Data->icon != nullptr) {
        s32 index = ui::hud::IconGetIndex(m_Data->icon, true);
        if (index >= 0) {
            nn::gfx::ResTextureFile* texFile =
                nn::gfx::ResTextureFile::ResCast(g_Icon3dFile->getData());
            const nn::gfx::ResTexture* texture = texFile->GetResTexture(index);
            nn::g3d::TextureRef ref;
            ref.pTextureView = texture->GetTextureView();
            ref.descriptorSlot = texture->GetUserDescriptorSlot();
            s32 count = static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetMaterialCount();
            for (s32 i = 0; i < count; i++) {
                nn::g3d::MaterialObj* material = static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetMaterial(i);
                if (std::strcmp(material->GetResource()->GetName(), "Mt_Item") == 0) {
                    material->SetTexture(0, ref);
                    break;
                }
            }
            chr::SetupItemAfterReflection(this);
        }
    }

    const DisposData* dispos = static_cast<const DisposData*>(param->dispos);
    if (dispos == nullptr) {
        if (model->m_StencilShadows.size() == 0) {
            model->m_CastStencilShadow = false;
            model->m_CastShadow = true;
        } else {
            model->m_CastShadow = false;
            model->m_CastStencilShadow = true;
            for (auto& shadow : model->m_StencilShadows) {
                shadow.m_Length = 2.0f;
            }
            for (auto& shadow : model->m_StencilShadows) {
                shadow.m_InvertsLength = true;
            }
        }
    } else if (!dispos->noShadow) {
        if (model->m_StencilShadows.size() == 0) {
            model->m_CastStencilShadow = false;
            model->m_CastShadow = true;
        } else {
            model->m_CastShadow = false;
            model->m_CastStencilShadow = true;
            f32 len = dispos->stencilLength;
            if (len != 0.0f) {
                for (auto& shadow : model->m_StencilShadows) {
                    shadow.m_Length = std::min(std::max(len, 0.5f), 1000.0f);
                }
            } else {
                for (auto& shadow : model->m_StencilShadows) {
                    shadow.m_Length = 2.0f;
                }
                for (auto& shadow : model->m_StencilShadows) {
                    shadow.m_InvertsLength = true;
                }
            }
            f32 darkness = dispos->stencilDarkness;
            if (darkness >= 0.0f) {
                for (auto& shadow : model->m_StencilShadows) {
                    shadow.m_Darkness = std::min(std::max(darkness, 0.0f), 1.0f);
                }
            }
        }
    } else {
        model->m_CastShadow = false;
        model->m_CastStencilShadow = false;
        m_FollowFlags |= 0x14;  // Unknown: what these flags are; nothing in the game reads them
    }

    m_FollowFlags |= 2;  // Unknown, as above
    if (m_Data->kind == ITEM_KIND_IMMEDIATELY) {
        m_GetEventType = GET_EVENT_NONE;
        if (model != nullptr) {
            model->m_CastStencilShadow = false;
            model->m_CastShadow = false;
        }
        m_HitShape->m_Enabled = false;
        setCheckToHitMap(false);
    } else {
        m_GetEventType = GET_EVENT_RUN;
    }

    m_Type = GetKindType(m_Data->kind);
    m_TypeHandler = g_Manager->getAction(m_Type);
    f32 dir = param->dir;
    m_Dir = dir;
    m_FirstDir = dir;
    m_FromType = param->fromType;
    m_VanishType = IsKeptKind(m_Data->kind) ? VANISH_TYPE_NONE : param->vanishType;
    m_GetItem = false;
    reserved_fbd = false;
    const char* getEvent = m_Data->getEvent;
    m_GetEventName.assign(getEvent != nullptr ? getEvent : "");
    if (getEvent != nullptr) {
        m_GetEventType = GET_EVENT_RUN;
    }
    m_Dispos = param->dispos;

    if (param->outSideControl) {
        m_StateManager->change(ITEM_STATE_WAIT_ORDER);
        hide();
    } else if (param->noEntry != 0) {
        m_EntryWaitFrames = param->noEntry;
        m_StateManager->change(ITEM_STATE_ENTRY_WAIT);
    } else if (param->noTypeSetup) {
        m_StateManager->change(ITEM_STATE_WAIT);
        m_StatusFlags &= ~chr::STATUS_NO_TOUCH;
    } else {
        m_TypeHandler->onEntry(this);
        if (m_GetEventName.empty() && m_Data->getEvent == nullptr && GetItemType(m_Data) == ITEM_TYPE_IMMEDIATELY) {
            m_GetEventType = GET_EVENT_NONE;
        } else {
            m_GetEventType = GET_EVENT_RUN;
        }
    }

    if (param->noRelateEffect) {
        m_ItemFlags |= ITEM_FLG_NO_RELATE_EFFECT;
    }

    m_HitShapeKind = collision::hit::SHAPE_KIND_AABB;
    m_HitObject = GetHitObject(g_Wld->m_ShapeObjManager->m_Ctrls[collision::hit::SHAPE_KIND_AABB]);
    m_HitObject->setupShape(m_HitShape, this);
    refreshHitShape();

    {
        collision::object::ObjRoot* hitShape = m_HitShape;
        for (auto& entry : hitShape->m_Shapes) {
            collision::hit::ShapeObj* part = entry.get();
            part->SetGroupMarked(collision::hit::SHAPE_GROUP_ITEM);
        }
        hitShape->m_Group = collision::hit::SHAPE_GROUP_ITEM;
    }
    {
        collision::object::ObjRoot* hitShape = m_HitShape;
        for (auto& entry : hitShape->m_Shapes) {
            collision::hit::ShapeObj* part = entry.get();
            part->SetCollideMask(ITEM_COLLIDE_MASK);
        }
        hitShape->m_CollideMask = ITEM_COLLIDE_MASK;
    }

    m_Weight = static_cast<f32>(modelData->m_Weight);
    m_HitCorrect = modelData->m_HitCorrect;
    f32 hitWidth = modelData->m_HitWidth;
    f32 hitHeight = modelData->m_HitHeight;
    f32 hitDepth = modelData->m_HitDepth;
    m_HitHeight = hitHeight;
    m_HitWidth = hitWidth;
    m_HitDepth = hitDepth;
    refreshHitShape();
    const bool noHit = hitWidth * hitHeight == 0.0f;
    m_StatusFlags = (m_StatusFlags & ~chr::STATUS_NO_HIT_SIZE) | (noHit ? chr::STATUS_NO_HIT_SIZE : 0u);

    m_HitOffsetPos = math::Vec3(modelData->m_HitOffset.x, modelData->m_HitOffset.y,
                                modelData->m_HitOffset.z);
    m_HitShapeKind = modelData->m_HitShapeKind;
    m_HitObject = GetHitObject(
        (m_HitShapeKind != collision::hit::SHAPE_KIND_NONE) ? g_Wld->m_ShapeObjManager->m_Ctrls[static_cast<u32>(m_HitShapeKind)]
                                                            : g_Wld->m_ShapeObjManager->m_NoShapeCtrl);
    m_HitObject->setupShape(m_HitShape, this);
    refreshHitShape();

    m_RenderWidth = modelData->m_RenderWidth;
    m_RenderHeight = modelData->m_RenderHeight;
    m_RenderDepth = modelData->m_RenderDepth;
    refreshHitShape();

    {
        collision::object::ObjRoot* hitShape = m_HitShape;
        hitShape->m_Name = std::string_view(param->name);
    }
    m_HitShape->FindShape(".")->m_BlocksMask = 0;

    if (!modelData->m_HasAccess) {
        collision::object::ObjRoot* root = m_HitShape;
        if (root->m_Shapes.RemoveShape("access")) {
            root->m_Changed = true;
        }
    } else {
        const chr::AccessShape* access = GetAccessShape(modelData);
        if (static_cast<u8>(modelData->m_AccessType) == 0) {
            chr::AccessShape accessShape;
            f32 size = m_HitWidth < m_HitDepth ? m_HitDepth : m_HitWidth;
            f32 r = size > 0.0f ? size + 1.5f : 0.0f;
            accessShape.size[0] = r;
            accessShape.size[1] = m_HitHeight;
            accessShape.size[2] = r;
            accessShape.offset[0] = m_HitOffsetPos.get_x();
            accessShape.offset[1] = m_HitOffsetPos.get_y();
            accessShape.offset[2] = m_HitOffsetPos.get_z();
            setupAccessShape(accessShape, false);
        } else {
            setupAccessShape(*access, false);
        }
    }

    if (m_Dispos != nullptr) {
        collision::object::ObjRoot* hitShape = m_HitShape;
        hitShape->m_Name = std::string_view(static_cast<const DisposData*>(m_Dispos)->name);
    }
    m_TypeHandler->onSetup(this);

    if (m_Dispos != nullptr) {
        const DisposData* disp = static_cast<const DisposData*>(m_Dispos);
        if (GetPeraType(this) == chr::PeraType_Nothing) {
            m_Rot.set_x(disp->rotX);
            m_Rot.set_y(disp->dir);
            m_Rot.set_z(disp->rotZ);
        }
        if (disp->firstInvisible) {
            m_FirstInvisible = true;
            hide();
            m_HitShape->m_Enabled = false;
            setCheckToHitMap(false);
        }
    }

    if (!m_SoundActor.isValid()) {
        m_SoundActor = snd::g_Manager->GetActorHandle(m_Name, 0, -1);
    }

    if (std::string_view(m_ModelLoads.m_AnimeNames[0].c_str()) != "取得" &&
        m_ModelLoads.hasAnime("静止", m_ModelLoads.m_ModelStyle, true)) {
        changeAnime("静止", 0, 0.0f, false, false);
        f32 endFrame = getAnimeEndFrame(0);
        std::uniform_int_distribution<s32> dist(0, static_cast<s32>(endFrame));
        f32 frame = static_cast<f32>(dist(math::g_RandomEngine));
        m_ModelLoads.m_Model->setAnimeFrame(frame, 0);
    }

    if (m_Data->initFunc != nullptr) {
        gmap::Gmap* gmap = fld::g_Manager->m_GmapManager->getGmap();
        as::ScriptHandle itemDefault = FindScript(as::g_Manager, "item_default");
        as::ContextHandle ctx;
        ctx = as::g_Manager->createNamedContext(
            ContextName(m_Name, "init").c_str(), itemDefault, VoidFuncDecl(m_Data->initFunc).c_str(), 0,
            RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
        if (ctx.get() != nullptr) {
            ctx.get()->m_Item = ItemHandle(this);
            ctx.get()->m_Gmap = gmap::GmapHandle(gmap);
            as::g_Manager->executeContext(ctx);
        }
    }

    if (m_Dispos != nullptr) {
        m_DistanceHideLength = static_cast<const DisposData*>(m_Dispos)->distanceHideLength;
    }

    if (m_Data->btlEffect != nullptr) {
        EnterStayEffect(this, m_Data->btlEffect);
    }

    if (m_Dispos != nullptr) {
        const DisposData* disp = static_cast<const DisposData*>(m_Dispos);
        if (disp->houseId != nullptr) {
            const std::string houseId(disp->houseId);
            m_HouseId = houseId;
        }
    }

    if (m_Data->boundSE != nullptr) {
        m_BoundSE.assign(m_Data->boundSE);
    }

    updateAttached();
    m_StateReady = true;
    m_UpdateEnabled = true;
}

void Item::runGetEvent(const char* name, bool async) {
    if (m_GetEvent.get() != nullptr) {
        return;
    }
    gmap::Gmap* gmap = fld::g_Manager->m_GmapManager->getGmap();
    show();
    if (async && !(m_ItemFlags & ITEM_FLG_NO_SYSTEM_FLAG)) {
        m_ItemGetFlagTaken = true;
        sys::SetSystemFlag(sys::SYSTEM_FLAG_ITEMGET, true);
    }
    m_GetEvent = as::g_Manager->createNamedContext(ContextName(m_Name, "get").c_str(),
                                                   gmap->m_ScriptRes.getAs<res::ResScript>()->getScript(),
                                                   VoidFuncDecl(name).c_str(),
                                                   0, RUN_CTRL_MENU, as::CONTEXT_MAIN_THREAD);
    if (m_GetEvent.get() != nullptr) {
        m_GetEvent.get()->m_Item = ItemHandle(this);
        as::g_Manager->executeContext(m_GetEvent);
    }
    changeState(ITEM_STATE_GET_ACTION);
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Item::runGetFuncForMobj() {
    if (m_GetFuncForMobjEvent.get() != nullptr) {
        return;
    }
    mobj::Mobj* mobj = static_cast<mobj::Mobj*>(m_Mobj);
    if (mobj == nullptr) {
        return;
    }
    m_GetFuncForMobjEvent = as::g_Manager->createNamedContext(
        ContextName(m_Name, "get_mobj").c_str(),
        as::ScriptHandle(static_cast<mobj::Mobj*>(m_Mobj)->m_Script.get()),
        VoidFuncDecl("item_get_func_mobj").c_str(), 0, RUN_CTRL_MENU, as::CONTEXT_MAIN_THREAD);
    if (m_GetFuncForMobjEvent.get() != nullptr) {
        m_GetFuncForMobjEvent.get()->m_Item = ItemHandle(this);
        m_GetFuncForMobjEvent.get()->m_Mobj = mobj::MobjHandle(static_cast<mobj::Mobj*>(m_Mobj));
        as::g_Manager->executeContext(m_GetFuncForMobjEvent);
    }
}

bool Item::getItem(bool useEffect, bool useSe) {
    m_TypeHandler->onGet(this);
    if (!(m_ItemFlags & ITEM_FLG_ADD_POUCH)) {
        m_GetItem = true;
    } else {
        m_GetItem = m_TypeHandler->canGet(m_Data, this);
    }
    if (useEffect && (m_ItemFlags & ITEM_FLG_EFFECT)) {
        // The things used at once and the icons (ITEM_TYPE_IMMEDIATELY, ITEM_TYPE_ICON) show the effect.
        playGetEffect(m_GetEventType != GET_EVENT_NONE && m_Type - 1u < 2, true);
    }
    if (useSe && (m_ItemFlags & ITEM_FLG_DISP_UI)) {
        if (m_GetItem) {
            if (IsFieldTimeRunning()) {
                m_TypeHandler->playGetSE(m_Data, true, 0, 0);
            }
        } else if (IsFieldTimeRunning() && sys::GetActiveSystemFlags() == 0) {
            m_TypeHandler->playGetSE(m_Data, false, 0, 0);
        }
    }
    if (!m_GetFlag.empty()) {
        pouch::g_Switch->setGswf(m_GetFlag.c_str(), true);
    }
    if (m_GetItem) {
        m_StatusFlags |= chr::STATUS_NO_TOUCH | chr::STATUS_NO_HIT_MAP;
        if (m_Dispos != nullptr) {
            dbg::mobj::g_CollectedManager->collect(static_cast<const dbg::mobj::CollectKey*>(m_Dispos));
        }
        m_HouseOut = true;
    }
    m_ItemFlags |= ITEM_FLG_GET_SEQUENCE;
    if (!m_GetEventName.empty()) {
        runGetEvent(m_GetEventName.c_str(), true);
    }
    // The get function runs in the map's script as "get_async".
    if (!m_GetFunc.empty()) {
        gmap::Gmap* gmap = fld::g_Manager->m_GmapManager->getGmap();
        as::ContextHandle ctx = as::g_Manager->createNamedContext(
            [&]() {
                char ctxName[256];
                std::sprintf(ctxName, "%s_%s", m_Name, "get_async");
                return as::string(ctxName);
            }()
                .c_str(),
            gmap->m_ScriptRes.getAs<res::ResScript>()->getScript(),
            VoidFuncDecl(m_GetFunc.c_str()).c_str(), 0, RUN_CTRL_MENU, as::CONTEXT_MAIN_THREAD);
        if (ctx.get() != nullptr) {
            ctx.get()->m_Item = ItemHandle(this);
            as::g_Manager->executeContext(ctx);
        }
    }
    return m_GetItem;
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Item::playGetEffect(bool useEffect, bool useSe) {
    if (useEffect) {
        player::Player* mario = player::GetMario();
        const char* effect = m_GettableEffect.empty() ? m_Data->getEffect : m_GettableEffect.c_str();
        f32 y = m_HitHeight * 0.5f;
        y += (mario != nullptr && mario->m_Pera->m_Type == chr::PERA_BACKGROUND) ? -1.5f : 0.0f;
        eft::Handle handle = entryEffect(effect, math::Vec3(0.0f, y, 0.0f));
        math::Vec3 rot = m_Rot;
        eft::Effect* eff = handle.m_Effect;
        for (u32 i = 0; i < eff->m_EmitterCount; i++) {
            eft::Emitter* emitter = eff->getEmitter(static_cast<s32>(i));
            if (emitter != nullptr) {
                // FAKE: the emitter keeps its angles as three floats, which these set one by one.
                gfx::SrtOrderVec3* srt = reinterpret_cast<gfx::SrtOrderVec3*>(emitter->m_Rotate);
                eft::SetOrderX(srt, rot.get_x());
                eft::SetOrderY(srt, rot.get_y());
                eft::SetOrderZ(srt, rot.get_z());
            }
        }
    }
    if (useSe) {
        playSE(m_Data->getSE, 1.0f, 0.0f);
    }
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) bool Item::getItemManual() {
    if (!(m_ItemFlags & ITEM_FLG_ADD_POUCH)) {
        m_GetItem = true;
    } else {
        m_GetItem = m_TypeHandler->canGet(m_Data, this);
    }
    if (!m_GetFlag.empty()) {
        pouch::g_Switch->setGswf(m_GetFlag.c_str(), true);
    }
    if (m_GetItem) {
        m_StatusFlags |= chr::STATUS_NO_TOUCH | chr::STATUS_NO_HIT_MAP;
        if (m_Dispos != nullptr) {
            dbg::mobj::g_CollectedManager->collect(static_cast<const dbg::mobj::CollectKey*>(m_Dispos));
        }
        m_HouseOut = true;
    }
    m_ItemFlags |= ITEM_FLG_GET_SEQUENCE;
    return m_GetItem;
}

void Item::setEntryJump() {
    const char* name = std::strcmp(pouch::g_PouchData->courseName.c_str(), "moo") == 0 ? "coin_entry_moon" : "coin_entry";
    StartJump(this, FindJumpData(name));
    m_Jump.scale = m_JumpGravity;
    m_StatusFlags = (m_StatusFlags & ~(chr::STATUS_GROUND | chr::STATUS_JUMP | chr::STATUS_FALL)) |
                    (chr::STATUS_JUMP | chr::STATUS_FALL);
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Item::moveForward() {
    if (!isVisible()) {
        return;
    }
    math::Vec3 start = m_Position;
    if (m_StatusFlags & chr::STATUS_FALL) {
        m_Position.set_y((&m_Jump)->calcHeight(start.get_y(), this, false, false));
    }
    math::Vec3 pos = m_Position;
    f32 rad = nn::util::DegreeToRadian(m_Dir);
    f32 s = nn::util::SinEst(rad);
    f32 c = nn::util::CosEst(rad);
    f32 dt = m_Owner->m_Clock->m_Frames * 0.5f;
    pos.set_x(pos.get_x() + dt * (s * m_MoveSpeed));
    pos.set_z(pos.get_z() + dt * (c * m_MoveSpeed));
    m_Position = pos;
    f32 remain = m_EntrySpeed;
    if (remain != 0.0f) {
        f32 next = remain * 0.75f;
        if (next < 0.5f) {
            next = 0.0f;
        }
        m_EntrySpeed = next;
        m_Position.set_x(m_Position.get_x() + (remain - next) * m_EntryVector.get_x());
        m_Position.set_z(m_Position.get_z() + (remain - next) * m_EntryVector.get_z());
    }
}

void Item::moveEscapeBound() {
    math::Vec3 start = m_Position;
    if (m_StatusFlags & chr::STATUS_FALL) {
        m_Position.set_y((&m_Jump)->calcHeight(start.get_y(), this, false, false));
    }
    math::Vec3 pos = m_Position;
    f32 dt = m_Owner->m_Clock->m_Frames * 0.5f;
    f32 rad = nn::util::DegreeToRadian(m_Dir);
    f32 z = pos.get_z();
    f32 s = nn::util::SinEst(rad);
    f32 c = nn::util::CosEst(rad);
    pos.set_x(pos.get_x() + dt * (m_MoveSpeed * s));
    pos.set_z(z + dt * (m_MoveSpeed * c));
    m_Position = pos;
}

void Item::setBoundJump() {
    const char* name = std::strcmp(pouch::g_PouchData->courseName.c_str(), "moo") == 0 ? "coin_one_moon" : "coin_one";
    StartJump(this, FindJumpData(name));
    m_MoveSpeed *= 0.75f;
    m_Rot = math::Vec3(0.0f, 0.0f, 0.0f);
    m_2ndRot = math::Vec3(0.0f, 0.0f, 0.0f);
}

void Item::setEscapeJump() {
    StartJump(this, FindJumpData("super_star_entry"));
    player::Player* mario = player::GetMario();
    math::Vec3 marioPos = mario->m_Position;
    f32 angle = AngleXZ(m_Position.get_x() - marioPos.get_x(), m_Position.get_z() - marioPos.get_z());
    m_Dir = 180.0f - angle;
}

// FAKE: noinline keeps the call in EscapeBound::postCollision, as in the game.
__attribute__((noinline)) void Item::setDirAwayFromPlayer() {
    player::Player* mario = player::GetMario();
    math::Vec3 marioPos = mario->m_Position;
    // BUG: setEscapeJump takes this angle from 180 degrees; without that the item goes towards Mario in z.
    m_Dir = AngleXZ(m_Position.get_x() - marioPos.get_x(), m_Position.get_z() - marioPos.get_z());
}

void Item::Vanish::update(Item* item) {
    if (!active) {
        return;
    }
    if (sys::GetActiveSystemFlags() != 0) {
        item->m_HouseOut = true;
        return;
    }
    if (IsFieldTimeRunning()) {
        timer.elapsed++;
    }
    if (timer.elapsed < timer.limit) {
        return;
    }
    if (timer.elapsed - timer.limit < blink.start) {
        // Blinking: shown at one frame of the period, hidden at another.
        if (blinkTimer.elapsed == blinkTimer.limit) {
            item->m_HouseOut = false;
        } else if (blinkTimer.elapsed == hideFrame) {
            item->m_HouseOut = true;
        }
    } else {
        item->hide();
        item->changeState(ITEM_STATE_ZOMBIE);
    }
    blinkTimer.elapsed = blinkTimer.elapsed + 1 < blink.interval ? blinkTimer.elapsed + 1 : 0;
}

/**
 * Writes the time left before the item vanishes ("sss:cc", or "---:--" once it is up) to `out`; whether it is
 * vanishing.
 */
bool GetVanishTime(const Item* item, std::string& out) {
    bool active = item->m_Vanish.active;
    s32 rem = item->m_Vanish.timer.limit + item->m_Vanish.blink.start - item->m_Vanish.timer.elapsed;
    char buf[256];
    if (rem > 0) {
        f32 ms = (rem * 2) * (1000.0f / 60.0f);
        std::sprintf(buf, "%3d:%02d", static_cast<s32>(ms / 1000.0f),
                     static_cast<s32>(fmodf(ms, 1000.0f) / 10.0f));
    } else {
        std::strcpy(buf, "---:--");
    }
    out = buf;
    return active;
}

void* Item::getChrType() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

void PlayBoundSE(Item* item) {
    if (!item->m_BoundSE.empty()) {
        item->playMaterialSE(item->m_BoundSE.c_str(), nullptr, 0, false, 1.0f, 0.0f);
    }
}

}  // namespace item
}  // namespace fld
}  // namespace wld
