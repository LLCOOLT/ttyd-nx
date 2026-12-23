// The model of a battle unit's part (wld::btl::unit::Model).

#include "wld/btl/unit/model.h"
#include "wld/manager.h"

#include <string.h>

#include <string>

#include "collision/hit/shape_obj_manager.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "gfx/model_translucent_renderer.h"
#include "gfx/tessellation_component.h"
#include "gfx/util/model.h"
#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "wld/base/model.h"
#include "wld/btl/stage.h"
#include "wld/cam/manager.h"
#include "wld/chr/color.h"
#include "wld/chr/handle.h"
#include "wld/chr/pera_model.h"
#include "wld/res/manager.h"
#include "snd/sound_signal.h"

// Kept (possibly original): instantiated here, the file that has the code in main.
template class wld::base::StateManager<wld::btl::unit::Model, wld::btl::unit::ModelStateId>;

namespace wld {
namespace chr {
gfx::models::DefaultObj* ForEachModelGetObj(base::Model* model);
}  // namespace chr
}  // namespace wld

namespace wld {
namespace btl {
namespace unit {

namespace {

// The current render object of the model's model (the callers know there is one).
inline gfx::models::DefaultObj* GetObj(Model* model) {
    return model->m_ModelLoads.m_Model.get()->getCurrentObj();
}

// The suffixes of a footstep's sound by the stage's ground, for a model under and over y -2.5
// (0x7100ee1a88, 0x7100ee1aa8).
const char* const s_FootstepSuffixLow[] = {
    "_AudienceGymnasium",
    "_AudienceSmallTheater",
    "_AudienceLargeTheater",
    "_AudienceOperaHouse",
};
const char* const s_FootstepSuffixHigh[] = {
    "_Gymnasium",
    "_SmallTheater",
    "_LargeTheater",
    "_OperaHouse",
};

}  // namespace

// Both are inlined at the link in BTLUNIT::disp (0x71007a4694), for the blur models.
void SetOpacity(Model* model, f32 opacity) {
    if (model->m_ModelLoads.m_Model.get() != nullptr) {
        model->m_ModelLoads.m_Model.get()->getObj()->setTranslucentOpacity(opacity);
    }
}

void SetBlendColor(Model* model, const math::Vec3& color) {
    if (model->m_ModelLoads.m_Model.get() != nullptr) {
        if (gfx::ModelTranslucentComponent* translucent = gfx::FindComponent<gfx::ModelTranslucentComponent>(
                model->m_ModelLoads.m_Model.get()->getObj())) {
            translucent->m_Ctrl->m_BlendColor = color;
        }
    }
}

// 0x71007a08d8
void Model::updateVisibility() {
    m_ForceDir = false;
    if (m_Ridden) {
        // A model ridden by another turns at once while the field camera forces its paper
        // models to update.
        cam::Manager* camera = m_ModelLoads.m_Model.get()->m_CamManager;
        applyDir(camera != nullptr ? camera->m_ForceUpdatePera : false, false);
        m_ForceDir = true;
        updateRide();
    }
    Chr::updateVisibility();
    m_StateManager.update();
    // The bones that are animated give their world positions to m_BoneWorldPos.
    math::Vec3* positions = *m_BoneWorldPos;
    for (s32 i = 0; i < m_BoneNum; i++) {
        nn::g3d::ModelObj* model = static_cast<nn::g3d::ModelObj*>(GetObj(this)->getG3dModel());
        if (model->IsBoneVisible(i)) {
            // The locator is not looked for past the end: every animated bone has one.
            const math::Vec3& pos = gfx::lct::FindLocator(GetObj(this)->m_Locators, i)->m_WorldPos;
            positions[i] = math::Vec3(pos.get_x(), pos.get_y(), pos.get_z());
        }
    }
}

// Plays the footstep the battle model's sound signal asked for: "<label><ground suffix>", else
// "<label>_Plain" (Model::updateBefore; inlined there at link time, after the
// caller's call to Chr::updateBefore was marked as a tail call).
void PlayFootstep(Model* chr) {
    wld::base::Model* model = chr->m_ModelLoads.m_Model.get();
    if (model != nullptr) {
        snd::SoundSignal* signal = static_cast<snd::SoundSignal*>(snd::Handle(model->m_SoundSignal).GetPtr());
        if (signal != nullptr && signal->m_LastFrame == 1) {
            f32 y = chr->m_Position.GetY();
            s32 set = pouch::g_PouchData->batStageSet;
            const char* suffix = (y < -2.5f ? s_FootstepSuffixLow : s_FootstepSuffixHigh)[set];
            char seName[0x100];
            strcpy(seName, signal->m_LastLabel);
            strcat(seName, suffix);
            if (snd::g_Manager->FindData(seName) == -1) {
                strcpy(seName, signal->m_LastLabel);
                strcat(seName, "_Plain");
            }
            snd::se::Play("FS", seName, snd::Handle(chr->m_SoundActor), snd::Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
            signal->m_LastFrame = 0;
            signal->m_LastLabel[0] = '\0';
            signal->m_LastName[0] = '\0';
        }
    }
}

// 0x71007a0a6c
void Model::updateBefore() {
    if (m_FootstepEnabled) {
        PlayFootstep(this);
    }
    Chr::updateBefore();
}

// 0x71007a0c1c
void Model::init(const char* name, const char* modelId) {
    strcpy(m_Name, name);
    m_ModelData = FindModelBattle(modelId);
    // Yoshi's model files of the "YOSB" body take the colour of the Yoshi's name the player
    // chose (the pouch's Yoshi colour, three names each: the body, "_Back" and "_Dot").
    if (strcmp(modelId, "c_yoshi") == 0) {
        s32 fileCount = static_cast<s32>(m_ModelData->m_FileCount);
        if (fileCount >= 1) {
            static const char* const s_YoshiModels[7][3] = {
                {"YOSB", "YOSB_Back", "YOSB_Dot"},
                {"YOSBR", "YOSBR_Back", "YOSBR_Dot"},
                {"YOSBB", "YOSBB_Back", "YOSBB_Dot"},
                {"YOSBO", "YOSBO_Back", "YOSBO_Dot"},
                {"YOSBP", "YOSBP_Back", "YOSBP_Dot"},
                {"YOSBBL", "YOSBBL_Back", "YOSBBL_Dot"},
                {"YOSBW", "YOSBW_Back", "YOSBW_Dot"},
            };
            const char* const* yoshi = s_YoshiModels[pouch::g_PouchData->party[pouch::PARTY_YOSHI].color];
            for (s32 i = 0; i < fileCount; i++) {
                fld::data::ModelFile& file = const_cast<fld::data::ModelFile&>(m_ModelData->m_Files[i]);
                if (strncmp(file.m_Name, "YOSB", 4) == 0) {
                    if (strstr(file.m_Name, "_Back") != nullptr) {
                        file.m_Name = yoshi[1];
                    } else if (strstr(file.m_Name, "_Dot") != nullptr) {
                        file.m_Name = yoshi[2];
                    } else {
                        file.m_Name = yoshi[0];
                    }
                }
            }
        }
    }
    // The load runs in the resource category 1.
    res::PushCategory(1);
    // FIXME: ModelCtrl::setup takes the chr view of the record (chr::ModelData).
    m_ModelLoads.setup(reinterpret_cast<const chr::ModelData*>(m_ModelData), false, nullptr, false,
                       nullptr);
    res::g_ResManager->popCategory();
    m_Direction.setPeraType(m_ModelData->m_Files->m_Kind == 1 ? 5 : 1);
    if (!m_SoundActor.isValid()) {
        m_SoundActor = snd::g_Manager->GetActorHandle(m_Name, 0, -1);
    }
    m_HitWidth = m_ModelData->m_HitWidth;
    m_HitHeight = m_ModelData->m_HitHeight;
    m_HitDepth = m_ModelData->m_HitDepth;
    m_RenderWidth = m_ModelData->m_RenderWidth;
    m_RenderHeight = m_ModelData->m_RenderHeight;
    m_RenderDepth = m_ModelData->m_RenderDepth;
    // FIXME: the shape is handed to the collision's shape manager as an object root.
    if (m_HitShape != nullptr) {
        g_Wld->m_ShapeObjManager->removeObj(reinterpret_cast<collision::object::ObjRoot*>(m_HitShape));
    }
    m_HitShape = nullptr;
    m_HitObject = nullptr;
    m_RotOrder = 3;
    hide();
    m_UpdateEnabled = true;
    m_StateManager.change(MODEL_STATE_INIT);
}

// 0x71007a0f78
void Model::setup() {
    m_ModelLoads.m_ModelKind = m_ModelData->m_Files->m_Kind == 0;
    // The name and the kind are read before the model.
    const char* name = m_Name;
    s32 kind = m_ModelLoads.m_ModelKind;
    m_ModelLoads.m_Set->build(m_ModelLoads.m_Model.get(), name, kind);
    if (strcmp(m_ModelData->id, "b_mario") == 0) {
        chr::color::SetBadgeColor(chr::ChrHandle(this));
        s32 goldCount = 0;
        const std::string* badges = pouch::g_PouchData->equipBadges;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (badges[i] == "ITEM_BADGE_SUPER_EMBLEM_GOLD") {
                goldCount++;
            }
        }
        chr::pera_model::SetEffectEnable(&m_ModelLoads, gfx::models::PeraChara::EFFECT_TYPE_GOLD, goldCount > 0);
    }
    // Every name is compared, also after one was found.
    const char* id = m_ModelData->id;
    bool charge = strcmp(id, "c_gonbaba_b") == 0;
    if (strcmp(id, "c_korutesu1") == 0) {
        charge = true;
    }
    if (strcmp(id, "c_honezuka") == 0) {
        charge = true;
    }
    if (strcmp(id, "c_hone") == 0) {
        charge = true;
    }
    if (strcmp(id, "c_hone2") == 0) {
        charge = true;
    }
    if (charge) {
        gfx::util::AddChargeComponent(m_ModelLoads.m_Model->getCurrentObj());
    }
    if (m_ModelData->m_Files->m_Kind == 0) {
        // FAKE: the getter as in setModelFadeModeToOriginalOpacity: it keeps the empty-list test
        // that main has.
        chr::ForEachModelGetObj(m_ModelLoads.m_Model.operator->())->addComponent<gfx::TessellationComponent>()->setup(
            chr::ForEachModelGetObj(m_ModelLoads.m_Model.operator->()));
    }
    if (m_ModelLoads.m_ModelKind == 1) {
        s32 count = m_ModelLoads.m_Model.get()->m_Objs.size();
        for (s32 i = 0; i < count; i++) {
            // FAKE: the out-of-line handle getter, inlined at the link: main looks the first
            // object's model up apart from the count's.
            base::Model* model = static_cast<base::Model*>(util::GetHandleObject(m_ModelLoads.m_Model));
            model->m_Objs[i]->obj->enablePeraShadow(true);
        }
    } else {
        id = m_ModelData->id;
        bool moamoa = strcmp(id, "c_g_moamoa_b") == 0;
        bool shadow = true;
        if (strcmp(id, "c_gesso2") == 0 || strcmp(id, "c_gesso3") == 0) {
            shadow = false;
        }
        if (!moamoa) {
            chr::EnablePeraShadow(this, shadow);
        }
    }
    if (m_ModelLoads.m_ModelKind == 1) {
        chr::SetupAfterReflection(this, "npc", 3, 0x80, 0);
    } else {
        chr::SetupAfterReflection(this, "other", 5, 0, 0);
    }
    gfx::lct::Manager* locators = GetObj(this)->m_Locators;
    if (gfx::lct::FindBoneIndex(locators->m_Skeleton, "Lct_Float") >= 0) {
        m_Placement = reinterpret_cast<ModelPlacement*>(GetObj(this)->m_Locators->find("Lct_Float"));
    }
    disableShadow();
    enableShadow();
    GetObj(this)->m_PlayerSilhouette = 0;
    m_ModelLoads.resizeCh(6);
    m_BlendCh = 5;
    m_ModelLoads.changeAnime("静止", 0, false, 0);
}

// 0x71007a165c
void Model::disableShadow() {
    if (!m_ShadowOn) {
        return;
    }
    if (base::Model* model = m_ModelLoads.m_Model.get()) {
        gfx::models::DefaultObj* obj = model->getCurrentObj();
        obj->m_CastShadow = false;
        if (gfx::PeraShadowComponent* shadow = gfx::FindComponent<gfx::PeraShadowComponent>(GetObj(this))) {
            shadow->m_CastShadow = false;
        }
        GetObj(this)->m_CastStencilShadow = false;
        GetObj(this)->m_CastOmniShadow = false;
        m_ShadowOn = false;
    }
}

// 0x71007a179c
void Model::enableShadow() {
    if (m_ShadowDisabled || m_ShadowOn) {
        return;
    }
    if (base::Model* model = m_ModelLoads.m_Model.get()) {
        gfx::models::DefaultObj* obj = model->getCurrentObj();
        obj->m_CastShadow = true;
        if (gfx::PeraShadowComponent* shadow = gfx::FindComponent<gfx::PeraShadowComponent>(GetObj(this))) {
            shadow->m_CastShadow = true;
        }
        GetObj(this)->m_CastStencilShadow = true;
        GetObj(this)->m_CastOmniShadow = true;
        m_ShadowOn = true;
    }
}

// 0x71007a18f0
void Model::setModelFadeModeToOriginalOpacity() {
    gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj();
    if (obj == nullptr) {
        return;
    }
    // The fade component (component id 6) is made the first time, bound to the model looked up again.
    auto it = obj->m_Components.find(gfx::ModelFadeComponent::KIND);
    if (it == obj->m_Components.end() || it->second == nullptr) {
        // FAKE: the model looked up again through chr.cpp's out-of-line getter: inlined only at the
        // link, it keeps the empty-list test that main has.
        obj->addComponent<gfx::ModelFadeComponent>()->attach(chr::ForEachModelGetObj(m_ModelLoads.m_Model.operator->()));
    }
    GetObj(this)->m_FadeType = 4;
}

// 0x71007a1bbc
void Model::setBakeFadeSrcTexture(const char* material, const char* texture) {
    base::Model* model = m_ModelLoads.m_Model.operator->();
    gfx::models::DefaultObj* obj = model->getCurrentObj();
    if (obj == nullptr) {
        return;
    }
    gfx::util::SetBakeFadeSrcTexture(obj, std::string(material), std::string(texture));
}

// 0x71007a1dac
void Model::setBakeFadeDstTexture(const char* material, const char* texture) {
    base::Model* model = m_ModelLoads.m_Model.operator->();
    gfx::models::DefaultObj* obj = model->getCurrentObj();
    if (obj == nullptr) {
        return;
    }
    gfx::util::SetBakeFadeDstTexture(obj, std::string(material), std::string(texture));
}

// 0x71007a1f9c
void Model::setDetailTexture(const char* material, const char* texture) {
    base::Model* model = m_ModelLoads.m_Model.operator->();
    gfx::models::DefaultObj* obj = model->getCurrentObj();
    if (obj == nullptr) {
        return;
    }
    gfx::util::SetDetailTexture(obj, std::string(material), std::string(texture));
}

// 0x71007a218c
void* Model::getDefaultParam() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

}  // namespace unit
}  // namespace btl
}  // namespace wld
