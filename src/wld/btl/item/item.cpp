// A battle item (wld::btl::item::Item).

#include <cstring>

#include "collision/hit/shape_obj_manager.h"
#include "gfx/lct/locator.h"
#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "snd/manager.h"
#include "wld/btl/battle.h"
#include "wld/manager.h"
#include "wld/btl/battle_set_data.h"
#include "wld/btl/item/item.h"
#include "wld/fld/data.h"
#include "wld/fld/item/data.h"
#include "wld/item/item_base.h"
#include "wld/res/manager.h"
#include "fs/gfx_file.h"
#include "nn/gfx/gfx_Texture.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "ui/hud/hud.h"

namespace ui {
namespace hud {
s32 IconGetIndex(const char* name, bool is3d);
}  // namespace hud
}  // namespace ui

// Kept (possibly original): instantiated here, the file that has the code in main.
template class wld::base::StateManager<wld::btl::item::Item, wld::btl::item::ItemStateId>;

namespace wld {
namespace chr {
// FAKE: invented helper of pera_calculator_have_back_model.cpp.
void BuildModelSet(ModelSet* set, base::Model* model, const char* name, s32 type);
gfx::models::DefaultObj* ForEachModelGetObj(base::Model* model);
}  // namespace chr

namespace btl {
namespace item {

namespace {

// Puts the model where it is not seen (the reflection of a hidden item), and has its locators
// recomputed if it moved.
inline void HideModel(gfx::models::DefaultObj* model) {
    auto* translate = model->m_Translate;
    translate->setX(0.0f);
    translate->setY(-1000.0f);
    translate->setZ(0.0f);
    if (!model->m_LocatorChanged && model->m_Srt->m_IsDirty) {
        model->m_LocatorChanged = true;
    }
}

}  // namespace

// 0x710079b040
void Item::updateVisibility() {
    if (m_UpdateEnabled) {
        Chr::updateVisibility();
    }
    m_StateManager.update();
}

// 0x710079b090
void Item::updateBefore() {
    if (m_UpdateEnabled) {
        Chr::updateBefore();
    }
    if (!isVisible()) {
        if (gfx::models::DefaultObj* model = m_ModelLoads.m_Model->getCurrentObj()) {
            HideModel(model);
        }
    }
}

// 0x710079bd38
void* Item::getDefaultParam() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

// 0x710079b1b4
void Item::setup(const char* name, const char* id, f32 time, f32 speed, f32 height) {
    std::strcpy(m_Name, name);
    m_Data = fld::item::GetData(id);

    // The model's files load into the battle's resources.
    res::PushCategory(1);
    const fld::item::ItemData* data = static_cast<const fld::item::ItemData*>(m_Data);
    const fld::data::ModelData* model = fld::data::FindModelItem(data->model);
    // FIXME: ModelCtrl::setup takes the chr view of the record (chr::ModelData).
    m_ModelLoads.setup(reinterpret_cast<const chr::ModelData*>(model), false, nullptr, true, nullptr);
    res::g_ResManager->popCategory();

    m_Direction.setPeraType(3);
    if (!m_SoundActor.isValid()) {
        m_SoundActor = snd::g_Manager->GetActorHandle(m_Name, 0, -1);
    }
    m_HitWidth = model->m_HitWidth;
    m_HitHeight = model->m_HitHeight;
    m_HitDepth = model->m_HitDepth;
    m_RenderWidth = model->m_RenderWidth;
    m_RenderHeight = model->m_RenderHeight;
    m_RenderDepth = model->m_RenderDepth;
    // A battle item has no hit object. FIXME: the shape is handed to the collision's shape manager
    // as an object root.
    if (m_HitShape != nullptr) {
        g_Wld->m_ShapeObjManager->removeObj(reinterpret_cast<collision::object::ObjRoot*>(m_HitShape));
    }
    m_HitShape = nullptr;
    m_HitObject = nullptr;
    m_RotOrder = 3;
    m_EntryFrame = time / 16.666666f;
    m_EntrySpeed = speed;
    m_EntryHeight = height;
    m_Count = 1;
    hide();
    m_UpdateEnabled = true;
    m_StateManager.change(ITEM_STATE_INIT);
}

// 0x710079b460
void Item::setupModel() {
    const fld::item::ItemData* data = static_cast<const fld::item::ItemData*>(m_Data);
    fld::data::FindModelItem(data->model);
    m_ModelLoads.m_ModelKind = 0;
    const char* name = m_Name;
    // FAKE: through the helper: its option temporary takes main's frame slot.
    chr::BuildModelSet(m_ModelLoads.m_Set.get(), m_ModelLoads.m_Model.get(), name, 0);
    gfx::models::DefaultObj* model = m_ModelLoads.m_Model->getCurrentObj();

    // The item's icon is the texture of the material "Mt_Item".
    if (static_cast<const fld::item::ItemData*>(m_Data)->icon != nullptr) {
        s32 index = ::ui::hud::IconGetIndex(static_cast<const fld::item::ItemData*>(m_Data)->icon, true);
        if (index >= 0) {
            nn::gfx::ResTextureFile* texFile = nn::gfx::ResTextureFile::ResCast(g_Icon3dFile->getData());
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
        }
    }

    data = static_cast<const fld::item::ItemData*>(m_Data);
    if (data->kind == 4) {
        // A star stone: its locator "Export" is shown, lowered, and the stone spins its highlight.
        gfx::lct::Locator* locator = m_ModelLoads.m_Model->getObj()->m_Locators->find("Export");
        locator->m_IsEnabled = true;
        locator->m_Translate->setY(-1.25f);
        m_ModelLoads.m_Model->getObj()->setFakeHighlightAnisoSpin("Mt_StarStone", 1.0f);
        data = static_cast<const fld::item::ItemData*>(m_Data);
    }
    if (std::strcmp(data->id, "ITEM_USE_COIN") == 0) {
        auto* setData = g_BattleWork->m_FieldBattleInfo->m_SetData;
        m_ModelLoads.m_Model->getObj()->setEmission("Mt_CoinA_Back", setData->m_BgSetAttack->m_CoinEmission);
        m_ModelLoads.m_Model->getObj()->setEmission("Mt_CoinA_Front", setData->m_BgSetAttack->m_CoinEmission);
        m_ModelLoads.m_Model->getObj()->setEmission("Mt_CoinB", setData->m_BgSetAttack->m_CoinEmission);
        m_ModelLoads.m_Model->getObj()->setEmission("Mt_Edge", setData->m_BgSetAttack->m_CoinEmission);
    }
    if (m_ModelLoads.m_Model.get() != nullptr) {
        m_ModelLoads.m_Model->getObj()->m_CastShadow = false;
        m_ModelLoads.m_Model->getObj()->m_CastStencilShadow = false;
        m_ModelLoads.m_Model->getObj()->m_CastOmniShadow = false;
    }
    m_ModelLoads.m_Model->getObj()->m_PlayerSilhouette = 0;
    m_ModelLoads.resizeCh(2);
    m_BlendCh = 1;
    m_ModelLoads.changeAnime("静止", 0, false, 0);
    if (gfx::models::DefaultObj* current = m_ModelLoads.m_Model->getCurrentObj()) {
        HideModel(current);
    }
    (void)model;
}

// The character's current model in fade type 4 (the fade keeps the model's own opacity), with its
// fade component (component id 6) made the first time, bound to the model looked up again.
// 0x710079c428
void SetOriginalOpacityFade(chr::Chr* chr) {
    if (chr->m_ModelLoads.m_Model.get() == nullptr) {
        return;
    }
    // The current model as getCurrentObj gives it, null when the model has no objects. Main keeps that
    // null arm though the find reads through it, and looks the model up again for the new component.
    base::Model* model = chr->m_ModelLoads.m_Model.operator->();
    gfx::models::DefaultObj* obj;
    if (model->m_Objs.empty()) {
        obj = nullptr;
        // FAKE: the null made opaque, so SimplifyCFG does not drop the arm as undefined (the find's
        // first load is in the join block).
        FAKE_VALUE(obj);
    } else {
        obj = model->m_Objs[model->m_CurrentObj]->obj;
    }
    auto it = obj->m_Components.find(gfx::ModelFadeComponent::KIND);
    if (it == obj->m_Components.end() || it->second == nullptr) {
        // FAKE: the model for attach through chr.cpp's out-of-line getter.
        chr->m_ModelLoads.m_Model->getCurrentObj()->addComponent<gfx::ModelFadeComponent>()->attach(
            chr::ForEachModelGetObj(chr->m_ModelLoads.m_Model.operator->()));
    }
    chr->m_ModelLoads.m_Model->getObj()->m_FadeType = 4;
}

}  // namespace item
}  // namespace btl
}  // namespace wld
