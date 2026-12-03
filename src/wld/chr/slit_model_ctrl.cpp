// wld::chr::SlitModelCtrl: the slit models of Mario and the partner and their reflection model.

#include "wld/chr/slit_model_ctrl.h"

#include <string.h>

#include "gfx/anim/anim_set.h"
#include "gfx/combine_albedo_scene.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/models/default_obj.h"
#include "gfx/reflection_obj.h"
#include "gfx/use_combine_albedo_component.h"
#include "wld/base/model.h"
#include "wld/fld/data.h"

namespace wld {
namespace chr {

// The name ModelLoads::changeAnime falls back to when a model has no animation.
static const char* const s_RestAnime = "静止";

// 0x7100f04540
const SlitModelCtrl::ModeParam SlitModelCtrl::s_ModeParams[] = {
    // FIXME: the item arrays at 0x7100f044a0, 0x7100f04500, 0x7100f04510 and 0x7100f04520 are
    // not traced.
    {nullptr, 0, "静止", 5.0f, 5.8f},
    {nullptr, 0, "ジャバラジャンプ構え", 4.25f, 4.25f},
    {nullptr, 0, "停止", 5.0f, 5.382f},
    {nullptr, 0, "停止", 5.0f, 5.382f},
};

// 0x7100a84dac
SlitModelCtrl::SlitModelCtrl()
    : m_Loads(nullptr), m_Loads2(nullptr), m_Loads3(nullptr), m_Mode(MODE_SLIT), m_NoBackModel(false),
      m_DotMode(false), m_AnimeChannels(1), m_Loads4(nullptr) {
    // The models are made on the scene that combines their albedo; without it they have none.
    gfx::CombineAlbedoScene* scene =
        gfx::g_Manager->m_Renderer->find<gfx::CombineAlbedoScene>("combineAlbedoScene");
    m_Loads.m_Scene = scene;
    if (scene == nullptr) {
        return;
    }
    Model* models[4] = {&m_Loads, &m_Loads2, &m_Loads3, &m_Loads4};
    for (Model* model : models) {
        base::Model* created = new base::Model(scene);
        scene->addUpdateObj(created);
        model->m_Model = gfx::Handle<base::Model>(created);
        model->m_Scene = scene;
    }
}

// 0x7100a85580
void SlitModelCtrl::initialize(const fld::data::ModelData* set, const char* name) {
    static const char* const s_Suffixes[3] = {"_slit_front", "_slit_back", "_slit_dot"};
    m_NoBackModel = false;
    m_DotMode = false;
    for (s32 i = 0; i < 3; i++) {
        Model& model = getSlitModel(i);
        // The files of the part: the front and back by their kind, the dot one by its name.
        bool found = false;
        for (u32 f = 0; f < set->m_FileCount && !found; f++) {
            const fld::data::ModelFile& file = set->m_Files[f];
            if (i == 2) {
                size_t length = strlen(file.m_Name);
                found = length > 3 && strcmp(file.m_Name + length - 4, "_Dot") == 0;
            } else {
                found = file.m_SlitPart == i + 1;
            }
        }
        if (found) {
            // FIXME: setup takes the filter $_0 (0x7100f06b90 vtable) that keeps the part's
            // files; the declared setup has no filter argument. FIXME: setup takes the chr view
            // of the set (chr::ModelData).
            model.setup(reinterpret_cast<const ModelData*>(set), true, nullptr, false, nullptr);
        } else {
            model.setup(reinterpret_cast<const ModelData*>(set), true, nullptr, false, nullptr);
        }
        model.m_ModelKind = 1;
        model.m_Set->build(model.m_Model.get(), name, 1);
        if (!found && i == 1) {
            m_NoBackModel = true;
        }
        model.m_Model.get()->disableSoundSignal(true, true);
        s32 style = i == 1 ? 1 : 0;
        if (model.m_ModelStyle != style) {
            model.m_ModelStyle = style;
            model.reload();
        }
        model.changeAnime(s_RestAnime, 0, false, 0);
        // The render object gets a CombineAlbedoComponent "<name><suffix>" drawn into a 215x250
        // texture of a 5 by 5.8 volume.
        base::Model* built = model.m_Model.get();
        gfx::models::DefaultObj* obj = built->getCurrentObj();
        if (obj == nullptr) {
            continue;
        }
        std::string albedoName = std::string(name) + s_Suffixes[i];
        // TODO: the render object's name is set to "<name>-<suffix>" (copied into its 0x40-byte
        // name at 0x20 with "<noname>" for none) before the component is made.
        gfx::CombineAlbedoComponent* component = new gfx::CombineAlbedoComponent();
        obj->m_Components[gfx::CombineAlbedoComponent::KIND] = component;
        gfx::CombineAlbedoCore::InitArg arg = {};
        arg.m_Name = albedoName.c_str();
        arg.m_Width = 215;
        arg.m_Height = 250;
        arg.m_Size = math::Vec2(5.0f, 5.8f);
        arg.m_Center = math::Vec2(0.0f, 2.9f);
        arg.m_MipCount = 1;
        component->setup(obj, nullptr, arg);
    }
    // The reflection model: every file, one component per render object, sharing the first one's
    // core.
    m_Loads4.setup(reinterpret_cast<const ModelData*>(set), true, nullptr, false, nullptr);
    m_Loads4.m_ModelKind = 1;
    m_Loads4.m_Set->build(m_Loads4.m_Model.get(), name, 1);
    base::Model* reflection = m_Loads4.m_Model.get();
    reflection->disableSoundSignal(true, true);
    gfx::CombineAlbedoComponent* first = nullptr;
    for (s32 i = 0; i < static_cast<s32>(reflection->m_Objs.size()); i++) {
        base::ModelUnit* unit = reflection->m_Objs[i];
        if (unit == nullptr) {
            continue;
        }
        gfx::models::DefaultObj* obj = unit->obj;
        std::string albedoName = std::string(name) + "_reflection";
        // TODO: as above, the object's name is set first ("_%s" format, 0x7100c6f7b2).
        gfx::CombineAlbedoComponent* component = new gfx::CombineAlbedoComponent();
        obj->m_Components[gfx::CombineAlbedoComponent::KIND] = component;
        gfx::CombineAlbedoCore::InitArg arg = {};
        arg.m_Name = albedoName.c_str();
        arg.m_Width = 215;
        arg.m_Height = 250;
        arg.m_Size = math::Vec2(5.0f, 5.8f);
        arg.m_Center = math::Vec2(0.0f, 2.9f);
        arg.m_MipCount = 4;
        arg.m_Flip = true;
        arg.m_FollowModel = true;
        component->setup(obj, first, arg);
        if (first == nullptr) {
            component->m_Core->m_IsDrawn = true;
            first = component;
        }
    }
    // TODO: the rest of 0x7100a85580 (from 0x7100a86090): m_ReflectionAlbedo takes the first
    // component and the reflection model's animation is set to rest.
    m_ReflectionAlbedo = first;
}

// 0x7100a86638
void SlitModelCtrl::setAnime(std::string_view name, bool restart) {
    // `restart` is not read.
    (void)restart;
    std::string anime(name.data(), name.size());
    // Neither the partner change nor the warps and pipes play on the slit models.
    if (name == "仲間チェンジ入る" || name == "仲間チェンジ出る" || name == "ワープ開始" ||
        name == "ワープ終了" || name == "横土管出る" || name == "縦土管出る") {
        return;
    }
    if (!m_DotMode) {
        const char* front = m_Loads.hasAnime(anime.c_str(), 0, m_NoBackModel) ? anime.c_str() : s_RestAnime;
        if (m_Loads.m_ModelStyle != 0) {
            m_Loads.m_ModelStyle = 0;
            m_Loads.reload();
        }
        m_Loads.changeAnime(front, 0, false, 0);
        if (!m_DotMode) {
            const char* back = m_Loads2.hasAnime(anime.c_str(), 1, m_NoBackModel) ? anime.c_str() : s_RestAnime;
            if (m_Loads2.m_ModelStyle != 1) {
                m_Loads2.m_ModelStyle = 1;
                m_Loads2.reload();
            }
            m_Loads2.changeAnime(back, 0, false, 0);
            if (!m_DotMode) {
                return;
            }
        }
    }
    const char* dot = m_Loads3.hasAnime(anime.c_str(), 0, m_NoBackModel) ? anime.c_str() : s_RestAnime;
    if (m_Loads3.m_ModelStyle != 0) {
        m_Loads3.m_ModelStyle = 0;
        m_Loads3.reload();
    }
    m_Loads3.changeAnime(dot, 0, false, 0);
}

// The combined albedo of every render object of `model` takes the mode's volume (inlined three
// times into setMode).
static inline void SetAlbedoVolume(SlitModelCtrl::Model& model, f32 width, f32 height) {
    base::Model* built = model.m_Model.get();
    for (s32 i = 0; i < static_cast<s32>(built->m_Objs.size()); i++) {
        base::ModelUnit* unit = built->m_Objs[i];
        if (unit == nullptr) {
            continue;
        }
        gfx::CombineAlbedoComponent* component = gfx::FindComponent<gfx::CombineAlbedoComponent>(unit->obj);
        if (component == nullptr) {
            continue;
        }
        gfx::CombineAlbedoCore* core = component->m_Core.get();
        core->m_Size = math::Vec2(width, height);
        core->m_Center = math::Vec2(0.0f, height * 0.5f);
    }
}

// 0x7100a86a78
void SlitModelCtrl::setMode(s32 mode) {
    if (m_Mode == mode) {
        return;
    }
    m_Mode = mode;
    const ModeParam& param = s_ModeParams[mode];
    setAnime(param.anime, false);
    SetAlbedoVolume(m_Loads, param.width, param.height);
    SetAlbedoVolume(m_Loads2, param.width, param.height);
    SetAlbedoVolume(m_Loads3, param.width, param.height);
}

// 0x7100a86d18
bool SlitModelCtrl::hasAnime(std::string_view name) {
    s32 prevMode = m_Mode;
    s32 mode;
    if (name == "Slit" || name == "SlitV" || name == "Slit_R" || name == "SlitV_R" || name == "Slit_Twist" ||
        name == "Slit_Twist_R") {
        mode = MODE_SLIT;
    } else if (name == "MAR_Bellows") {
        mode = MODE_BELLOWS;
    } else if (name == "PartyChange") {
        mode = MODE_PARTY_CHANGE;
    } else if (name == "PartyRoll" || name == "PartyRollV") {
        mode = MODE_PARTY_ROLL;
    } else {
        return false;
    }
    if (prevMode != mode) {
        setMode(mode);
    }
    return true;
}

// The combined albedo of `model` is drawn or not, the model shown with it, and its animation
// paused while hidden (inlined three times into setAnimeEnabled).
static inline void EnableModel(SlitModelCtrl::Model& model, bool enabled) {
    base::Model* built = model.m_Model.get();
    for (s32 i = 0; i < static_cast<s32>(built->m_Objs.size()); i++) {
        base::ModelUnit* unit = built->m_Objs[i];
        if (unit == nullptr) {
            continue;
        }
        gfx::CombineAlbedoComponent* component = gfx::FindComponent<gfx::CombineAlbedoComponent>(unit->obj);
        if (component != nullptr) {
            component->m_Core->m_IsDrawn = enabled;
        }
    }
    built->m_Visible = enabled;
    gfx::ModelAnim* anime = built->getObj()->m_AnimSet->m_Anims[0];
    if (anime != nullptr) {
        anime->m_IsPaused = !enabled;
    }
}

// 0x7100a86190
void SlitModelCtrl::setAnimeEnabled(bool enabled) {
    EnableModel(m_Loads, enabled);
    EnableModel(m_Loads2, enabled);
    EnableModel(m_Loads3, enabled);
}

// 0x7100a864a8
void SlitModelCtrl::useDotTexture(const ModelLoads& owner) {
    m_DotMode = true;
    // FIXME: owner's m_Model (0x90) is read as SlitModelCtrl::Model's; ModelLoads maps 0x18 bytes.
    const Model& loads = static_cast<const Model&>(owner);
    gfx::models::DefaultObj* obj = loads.m_Model.get()->getObj();
    gfx::UseCombineAlbedoComponent* component = gfx::FindComponent<gfx::UseCombineAlbedoComponent>(obj);
    if (component == nullptr) {
        return;
    }
    component->replaceName("_front", "_dot");
    component->replaceName("_back", "_dot");
}

// 0x7100a869a8
void SlitModelCtrl::replayAnime() {
    if (!m_DotMode) {
        m_Loads.changeAnime(m_Loads.m_AnimeNames[0].c_str(), 0, true, 0);
        if (!m_DotMode) {
            m_Loads2.changeAnime(m_Loads2.m_AnimeNames[0].c_str(), 0, true, 0);
            if (!m_DotMode) {
                m_Loads4.changeAnime(m_Loads4.m_AnimeNames[0].c_str(), 0, true, 0);
                return;
            }
        }
    }
    m_Loads3.changeAnime(m_Loads3.m_AnimeNames[0].c_str(), 0, true, 0);
    m_Loads4.changeAnime(m_Loads4.m_AnimeNames[0].c_str(), 0, true, 0);
}

// 0x7100a86f38
void SlitModelCtrl::update(const ModelLoads& owner, bool slitMode) {
    gfx::ReflectionObj* scene = gfx::g_Manager->m_Renderer->find<gfx::ReflectionObj>("ReflectionObj");
    bool reflects = scene != nullptr && scene->m_IsModelReflectionEnabled;
    // TODO: the reflection model's component of kind 8 (its +0x20 object's byte 0x118) takes
    // `reflects` too.
    m_ReflectionAlbedo->m_Core->m_IsDrawn = reflects;
    if (!reflects) {
        return;
    }
    const Model& loads = static_cast<const Model&>(owner);
    m_Loads4.setMotion(loads.m_MotionName.empty() ? nullptr : loads.m_MotionName.c_str(), true);
    // The reflection's style follows the owner's (the table at 0x7100d51ef8 for styles 0-5).
    static const s32 s_ReflectionStyles[6] = {0, 0, 0, 0, 0, 0};  // FIXME: values not read
    s32 style = loads.m_ModelStyle < 6 ? s_ReflectionStyles[loads.m_ModelStyle] : loads.m_ModelStyle;
    if (m_Loads4.m_ModelStyle != style) {
        m_Loads4.m_ModelStyle = style;
        m_Loads4.reload();
    }
    (void)slitMode;
    // TODO: the rest of 0x7100a86f38 (3.4 KB): for each of the m_AnimeChannels channels, the
    // owner's animation of that channel is looked up for its motion and style (findAnime) and
    // matched against the reflection table at 0x7100f068e0 (by model name, "MAR", ...); the
    // reflection model plays the match, or drops the channel's animation (destroyAnime) when the
    // owner plays none; then its frames and transform follow the owner's ("PeraChara" models).
}

}  // namespace chr
}  // namespace wld
