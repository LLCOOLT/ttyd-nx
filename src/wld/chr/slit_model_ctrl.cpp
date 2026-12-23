// wld::chr::SlitModelCtrl: the slit models of Mario and the partner and their reflection model.

#include "wld/chr/slit_model_ctrl.h"

#include <string.h>

#include <cstddef>
#include <cstring>

#include "gfx/anim/anim_set.h"
#include "gfx/combine_albedo_scene.h"
#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/model_reflection_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/pera_chara.h"
#include "gfx/reflection_obj.h"
#include "gfx/use_combine_albedo_component.h"
#include "wld/base/model.h"
#include "wld/fld/data.h"

// Instantiated in src/wld/fld/mobj/mobj.cpp, as in main.
// Kept (possibly original): instantiated in another file, as in main.
extern template class gfx::Handle<wld::base::Model>;

namespace wld {
namespace chr {

// The name ModelCtrl::changeAnime falls back to when a model has no animation.
static const char* const s_RestAnime = "静止";

// 0x7100f04540
// A std::array: indexing a plain array lets InstCombine fold update's test of backAlbedo to `mode == 1`.
const std::array<SlitModelCtrl::ModeParam, 4> SlitModelCtrl::s_ModeParams = {{
    // FIXME: the item arrays at 0x7100f044a0, 0x7100f04500, 0x7100f04510 and 0x7100f04520 are
    // not traced.
    {nullptr, 0, "静止", 5.0f, 5.8f},
    {nullptr, 0, "ジャバラジャンプ構え", 4.25f, 4.25f, true},
    {nullptr, 0, "停止", 5.0f, 5.382f},
    {nullptr, 0, "停止", 5.0f, 5.382f},
}};

// FAKE: `dst = gfx::Handle<base::Model>(created)` with the handle's serial, index and type copied as one
// 16-byte block and the object after it: main's null-handle constants come in the order that copy gives
// (HandleBase::operator= copies field by field).
static inline void SetModelHandle(gfx::Handle<base::Model>& dst, base::Model* created) {
    gfx::Handle<base::Model> handle(created);
    std::memcpy(&dst.m_Serial, &handle.m_Serial,
                offsetof(util::HandleBase, m_Object) - offsetof(util::HandleBase, m_Serial));
    dst.m_Object = handle.m_Object;
}

// Names a render object: at most 63 characters of `name`, "<noname>" for null.
static inline void SetObjName(gfx::models::DefaultObj* obj, const char* name) {
    nn::util::Strlcpy(obj->m_Name, name != nullptr ? name : "<noname>", static_cast<int>(sizeof(obj->m_Name)));
}

// FAKE: the count from the raw byte span (as in pera_calculator_no_flip_for_pera_dir_check.cpp), so
// the loop guard is main's `cmp x9, x13, lsl #29` against 0x100000000.
template <typename T>
static inline s32 RawCount(const std::vector<T>& v) {
    return static_cast<s32>((reinterpret_cast<uintptr_t>(v.data() + v.size()) -
                             reinterpret_cast<uintptr_t>(v.data())) /
                            sizeof(T));
}

// 0x7100a84dac
SlitModelCtrl::SlitModelCtrl()
    : m_Loads(nullptr), m_Loads2(nullptr), m_Loads3(nullptr), m_Mode(MODE_SLIT), m_NoBackModel(false),
      m_DotMode(false), m_AnimeChannels(1), m_Loads4(nullptr), m_ReflectionAlbedo(nullptr) {
    // The models are made on the scene that combines their albedo; without it they have none.
    // Written out per model: main stores the first model's scene before its scene test.
    gfx::CombineAlbedoScene* scene =
        gfx::g_Manager->m_Renderer->find<gfx::CombineAlbedoScene>("combineAlbedoScene");
    m_Loads.m_Scene = scene;
    if (scene != nullptr) {
        base::Model* created = new base::Model(scene);
        scene->addUpdateObj(created);
        SetModelHandle(m_Loads.m_Model, created);
    }
    m_Loads2.m_Scene = scene;
    if (scene != nullptr) {
        base::Model* created = new base::Model(scene);
        scene->addUpdateObj(created);
        SetModelHandle(m_Loads2.m_Model, created);
    }
    m_Loads3.m_Scene = scene;
    if (scene != nullptr) {
        base::Model* created = new base::Model(scene);
        scene->addUpdateObj(created);
        SetModelHandle(m_Loads3.m_Model, created);
    }
    m_Loads4.m_Scene = scene;
    if (scene != nullptr) {
        base::Model* created = new base::Model(scene);
        scene->addUpdateObj(created);
        SetModelHandle(m_Loads4.m_Model, created);
    }
}

// 0x7100a85580
void SlitModelCtrl::initialize(const fld::data::ModelData* set, const char* name) {
    m_NoBackModel = false;
    m_DotMode = false;
    for (s32 i = 0; i < 3; i++) {
        Model& model = (&m_Loads)[i];
        // The files of the part: the front and back by their kind, the dot one by its name.
        const fld::data::ModelFile* file = set->m_Files;
        const fld::data::ModelFile* end = file + set->m_FileCount;
        for (; file != end; file++) {
            if (i == 0) {
                if (file->m_SlitPart == 1) break;
            } else if (i == 1) {
                if (file->m_SlitPart == 2) break;
            } else if (i == 2) {
                size_t length = strlen(file->m_Name);
                if (length > 3 && memcmp(file->m_Name + length - 4, "_Dot", 4) == 0) break;
            }
        }
        bool found = file != end;
        if (!found) {
            model.setup(reinterpret_cast<const ModelData*>(set), true, nullptr, false, nullptr);
        } else {
            model.setup(reinterpret_cast<const ModelData*>(set), true, nullptr, false,
                        [i](const ModelData::Model& file) {
                            if (i == 0) {
                                return file.slitPart == 1;
                            }
                            if (i == 1) {
                                return file.slitPart == 2;
                            }
                            if (i == 2) {
                                size_t length = strlen(file.name);
                                if (length <= 3) {
                                    return false;
                                }
                                return memcmp(file.name + length - 4, "_Dot", 4) == 0;
                            }
                            return false;
                        });
        }
        model.m_ModelKind = 1;
        model.m_Set->build(model.m_Model.get(), name, 1);
        if (!(found || i != 1)) {
            m_NoBackModel = true;
        }
        s32 style = i == 1 ? 1 : 0;
        model.m_Model->disableSoundSignal(true, true);
        if (model.m_ModelStyle != style) {
            model.m_ModelStyle = style;
            model.reload();
        }
        model.changeAnime(s_RestAnime, 0, false, 0);
        // The render object gets a CombineAlbedoComponent "<name><suffix>" drawn into a 215x250
        // texture of a 5 by 5.8 volume.
        base::Model* built = model.m_Model.operator->();
        if (built->m_Objs.empty()) {
            continue;
        }
        base::ModelUnit* unit = built->m_Objs[built->m_CurrentObj];
        if (unit == nullptr) {
            continue;
        }
        std::string albedoName(name);
        albedoName += i == 0 ? "_slit_front" : i == 1 ? "_slit_back" : "_slit_dot";
        // The render object's name: the albedo name, "-" and its file's, "<noname>" for none.
        SetObjName(unit->obj, (albedoName + "-" + unit->obj->m_G3dFile->GetName()).c_str());
        gfx::models::DefaultObj* obj = unit->obj;
        gfx::CombineAlbedoComponent* component = new gfx::CombineAlbedoComponent();
        obj->m_Components.emplace(gfx::CombineAlbedoComponent::KIND, component);
        gfx::CombineAlbedoCore::InitArg arg = {};
        arg.m_Name = albedoName.c_str();
        arg.m_Width = 215;
        arg.m_Height = 250;
        arg.m_Size = math::Vec2(5.0f, 5.8f);
        arg.m_Center = math::Vec2(0.0f, 2.9f);
        component->setup(unit->obj, nullptr, arg);
    }
    // The reflection model: every file, one component per render object, sharing the first one's
    // core.
    m_Loads4.setup(reinterpret_cast<const ModelData*>(set), true, nullptr, false, nullptr);
    m_Loads4.m_ModelKind = 1;
    m_Loads4.m_Set->build(m_Loads4.m_Model.get(), name, 1);
    base::Model* reflection = static_cast<base::Model*>(::util::GetHandleObject(m_Loads4.m_Model));
    reflection->disableSoundSignal(true, true);
    gfx::CombineAlbedoComponent* first = nullptr;
    for (s64 i = 0; i < RawCount(reflection->m_Objs); i++) {
        // FAKE: as in SetAlbedoVolume, keeps main's separate `end - begin` at the loop head.
        uintptr_t begin = __builtin_annotation(reinterpret_cast<uintptr_t>(reflection->m_Objs.data()), "fake");
        uintptr_t end = reinterpret_cast<uintptr_t>(reflection->m_Objs.end().base());
        u64 count = static_cast<u64>(static_cast<s64>(end - begin) >> 3);
        base::ModelUnit* unit = static_cast<u64>(i) < count ? reflection->m_Objs[i] : nullptr;
        if (unit == nullptr) {
            continue;
        }
        std::string albedoName(name);
        albedoName += "_reflection_";
        albedoName += unit->obj->m_G3dFile->GetName();
        SetObjName(unit->obj, albedoName.c_str());
        gfx::models::DefaultObj* obj = unit->obj;
        gfx::CombineAlbedoComponent* component = new gfx::CombineAlbedoComponent();
        obj->m_Components.emplace(gfx::CombineAlbedoComponent::KIND, component);
        gfx::CombineAlbedoCore::InitArg arg = {};
        arg.m_Name = albedoName.c_str();
        arg.m_Width = 215;
        arg.m_Height = 250;
        arg.m_Size = math::Vec2(5.0f, 5.8f);
        arg.m_Center = math::Vec2(0.0f, 2.9f);
        arg.m_MipCount = 4;
        arg.m_FitBounds = true;
        arg.m_Flip = true;
        component->setup(unit->obj, first, arg);
        if (first == nullptr) {
            first = component;
        }
    }
    m_ReflectionAlbedo = first;
    reflection->m_CurrentObj = 0;
    if (m_Loads4.m_ModelStyle != 1) {
        m_Loads4.m_ModelStyle = 1;
        m_Loads4.reload();
    }
    m_Loads4.changeAnime(s_RestAnime, 0, false, 0);
    m_Loads4.resizeCh(2);
}

// 0x7100a86638
void SlitModelCtrl::setAnime(std::string_view name, bool restart) {
    // `restart` is not read.
    (void)restart;
    std::string anime(name.data(), name.size());
    const char* str = anime.c_str();
    // Neither the warps and pipes nor the partner change play on the slit models.
    if (name == "ワープ開始" || name == "ワープ終了" || name == "横土管出る" || name == "縦土管出る" ||
        name == "仲間チェンジ入る" || name == "仲間チェンジ出る") {
        return;
    }
    // The front and back play unless only the dot model draws (main reads m_DotMode again for
    // each model, and tests it against zero for the dot one).
    for (s32 i = 0; i < 3; i++) {
        if (i == 2 ? !m_DotMode : m_DotMode) {
            continue;
        }
        Model& model = getSlitModel(i);
        s32 side = i == 1 ? 1 : 0;
        const char* play = model.hasAnime(str, side, m_NoBackModel) ? str : s_RestAnime;
        if (model.m_ModelStyle != side) {
            model.m_ModelStyle = side;
            model.reload();
        }
        model.changeAnime(play, 0, false, 0);
    }
}

// The combined albedo of every render object of `model` takes the mode's volume (inlined three
// times into setMode).
static inline void SetAlbedoVolume(SlitModelCtrl::Model& model, f32 width, f32 height) {
    f32 half = height * 0.5f;  // main reads the mode's sizes and halves the height before the model
    base::Model* built = model.m_Model.get();
    for (s64 i = 0; i < RawCount(built->m_Objs); i++) {
        // FAKE: the annotation hides the value from the optimiser.
        uintptr_t begin = __builtin_annotation(reinterpret_cast<uintptr_t>(built->m_Objs.data()), "fake");
        uintptr_t end = reinterpret_cast<uintptr_t>(built->m_Objs.end().base());
        u64 count = static_cast<u64>(static_cast<s64>(end - begin) >> 3);
        base::ModelUnit* unit = static_cast<u64>(i) < count ? built->m_Objs[i] : nullptr;
        if (unit == nullptr) {
            continue;
        }
        gfx::CombineAlbedoComponent* component = gfx::FindComponent<gfx::CombineAlbedoComponent>(unit->obj);
        if (component == nullptr) {
            continue;
        }
        gfx::CombineAlbedoCore* core = component->m_Core.get();
        core->m_Size = math::Vec2(width, height);
        core->m_Center = math::Vec2(0.0f, half);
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
    s32 current = m_Mode;  // main reads the mode first, before the name tests
    s32 mode;
    if (name == "Slit" || name == "SlitV" || name == "Slit_R" || name == "SlitV_R" || name == "Slit_Twist") {
        mode = MODE_SLIT;
    } else if (name == "MAR_Bellows") {
        mode = MODE_BELLOWS;
    } else if (name == "PartyChange") {
        mode = MODE_PARTY_CHANGE;
    } else if (name == "PartyRoll" || name == "PartyRollV") {
        mode = MODE_PARTY_ROLL;
    } else if (name == "Slit_Twist_R") {
        // Tested last: main's last edge into the mode merge is a slit one, so the slit edges
        // share one "mode = 0" block before the shared mode test.
        mode = MODE_SLIT;
    } else {
        return false;
    }
    // Kept (possibly original): branch weight; main falls into setMode and branches to one shared mode test.
    if (__builtin_expect(current != mode, 1)) {
        setMode(mode);
    }
    return true;
}

// The combined albedo of `model` is drawn or not, the model shown with it, and its animation
// paused while hidden (inlined three times into setAnimeEnabled).
// FAKE: __builtin_annotation on slot.serial and enabled keeps main's repeated m_Model serial check
// + m_Objs load after the size test and the per-model m_Visible zext.
static inline __attribute__((always_inline)) base::Model* ResolveModelAgain(const gfx::Handle<base::Model>& handle) {
    ::util::HandleSlot& slot = ::util::g_HandleSlots[handle.m_Type][handle.m_Index];
    base::Model* object = reinterpret_cast<base::Model*>(slot.object);
    return __builtin_annotation(slot.serial, "fake") == handle.m_Serial ? object : nullptr;
}

// FAKE: always_inline, so that it is inlined at every use, as in main.
static inline __attribute__((always_inline)) void EnableModel(SlitModelCtrl::Model& model, bool enabled, bool paused) {
    for (s32 i = 0; i < static_cast<s32>(model.m_Model->m_Objs.size()); i++) {
        std::vector<base::ModelUnit*>& units = ResolveModelAgain(model.m_Model)->m_Objs;
        if (static_cast<size_t>(i) >= units.size()) {
            continue;
        }
        base::ModelUnit* unit = units[i];
        if (unit == nullptr) {
            continue;
        }
        gfx::CombineAlbedoComponent* component = gfx::FindComponent<gfx::CombineAlbedoComponent>(unit->obj);
        if (component != nullptr) {
            component->m_Core->m_IsDrawn = enabled;
        }
    }
    // FAKE: the annotation hides `enabled` from the optimiser.
    model.m_Model->m_Visible = __builtin_annotation(enabled, "fake");
    gfx::ModelAnim* anime = model.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    if (anime != nullptr) {
        anime->m_IsPaused = paused;
    }
}

// 0x7100a86190
void SlitModelCtrl::setAnimeEnabled(bool enabled) {
    bool paused = !enabled;
    EnableModel(m_Loads, enabled, paused);
    EnableModel(m_Loads2, enabled, paused);
    EnableModel(m_Loads3, enabled, paused);
}

// 0x7100a864a8
// replaceName with the names passed by value: the two string temporaries get no lifetime markers,
// so they keep stack slots of their own (useDotTexture's first call; main's frame 0x90).
static inline void ReplaceNameBy(gfx::UseCombineAlbedoComponent* component, std::string from, std::string to) {
    component->replaceName(from, to);
}

void SlitModelCtrl::useDotTexture(const ModelCtrl& owner) {
    m_DotMode = true;
    // FIXME: owner's m_Model (0x90) is read as SlitModelCtrl::Model's; ModelCtrl maps 0x18 bytes.
    const Model& loads = static_cast<const Model&>(owner);
    gfx::models::DefaultObj* obj = loads.m_Model.get()->getObj();
    gfx::UseCombineAlbedoComponent* component = gfx::FindComponent<gfx::UseCombineAlbedoComponent>(obj);
    if (component == nullptr) {
        return;
    }
    ReplaceNameBy(component, "_front", "_dot");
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

namespace {

struct ReflectionAnim {
    std::string_view anime;
    std::string_view model;
    std::string_view target;
};

struct ReflectionEntry {
    std::string_view model;
    const ReflectionAnim* anims;
    size_t count;
};

static const ReflectionAnim s_ReflMar[] = {
    {"N_JumpA1", "MAR_Back", "R_JumpA1"},       {"N_JumpA2", "MAR_Back", "R_JumpA2"},
    {"N_GazeA1", "MAR_Back", "N_GazeA1"},       {"N_GrabA1", "MAR_Back", "N_GrabA1"},
    {"N_KururinA1", "MAR_Back", "N_KururinA1"}, {"N_KururinA2", "MAR_Back", "N_KururinA2"},
    {"N_KururinA3", "MAR_Back", "N_KururinA3"}, {"N_GetonA1", "MAR_Back", "N_GetonA1"},
    {"N_GetonA2", "MAR_Back", "N_GetonA2"},     {"N_GetonA3", "MAR_Back", "N_GetonA3"},
    {"N_ItemB1", "MAR_Back", "N_ItemB1"},       {"N_ItemB2", "MAR_Back", "N_ItemB2"},
    {"N_ThinkB1", "MAR_Back", "N_ThinkB1"},     {"N_OpenBoxA1", "MAR_Back", "N_OpenBoxA1"},
    {"N_ItemA1", "MAR_Back", "N_ItemA1"},       {"N_ItemA2", "MAR_Back", "N_ItemA2"},
    {"N_BoundA1", "MAR_Back", "M_BoundA1"},     {"N_BoundB1", "MAR_Back", "M_BoundB1"},
    {"N_ReceiveMailA1", "MAR_Back", "M_ReceiveMailA1"},
    {"N_ReceiveMailA2", "MAR_Back", "M_ReceiveMailA2"},
    {"N_ReceiveMailA3", "MAR_Back", "M_ReceiveMailA3"},
    {"N_ReceiveMailA4", "MAR_Back", "M_ReceiveMailA4"},
    {"N_ReceiveMailA5", "MAR_Back", "M_ReceiveMailA5"},
    {"N_ReceiveMailA6", "MAR_Back", "M_ReceiveMailA6"},
    {"N_ReceiveMailA7", "MAR_Back", "M_ReceiveMailA7"},
    {"N_ShakeA1", "MAR_Back", "M_ShakeA1"},     {"N_NodB1", "MAR_Back", "M_ShakeA1"},
    {"N_YawnA1", "MAR_Back", "N_YawnA1"},       {"N_WindA1", "MAR_Back", "N_WindA1"},
    {"N_WindA2", "MAR_Back", "N_WindA2"},       {"N_WindA3", "MAR_Back", "N_WindA3"},
    {"N_GreetA1", "MAR_Back", "N_GreetA1"},     {"N_RefuseA1", "MAR_Back", "N_RefuseA1"},
    {"N_PanicB1", "MAR_Back", "N_PanicB1"},     {"N_GetupA1", "MAR_Back", "N_GetupA1"},
    {"N_RefuseB1", "MAR_Back", "N_RefuseB1"},   {"N_DownA1", "MAR_Back", "N_DownA1"},
    {"N_ThrowA1", "MAR_Back", "N_ThrowA1"},     {"N_ThrowA2", "MAR_Back", "N_ThrowA2"},
    {"N_ThrowA3", "MAR_Back", "N_ThrowA3"},     {"N_WalkB1", "MAR_Back", "N_WalkB2"},
};
static const ReflectionAnim s_ReflMarBack[] = {
    {"N_JumpA1", "MAR", "M_JumpA1"},
    {"N_JumpA2", "MAR", "M_JumpA1"},
};
static const ReflectionAnim s_ReflMarHammerR[] = {
    {"N_HammerA1", "MAR_HammerR", "M_HammerA1"}, {"N_HammerA2", "MAR_HammerR", "M_HammerA2"},
    {"N_HammerA3", "MAR_HammerR", "M_HammerA3"}, {"N_HammerA4", "MAR_HammerR", "M_HammerA4"},
    {"N_HammerB1", "MAR_HammerR", "M_HammerB1"}, {"N_HammerB2", "MAR_HammerR", "M_HammerB2"},
    {"N_HammerB3", "MAR_HammerR", "M_HammerB3"}, {"N_HammerB4", "MAR_HammerR", "M_HammerB4"},
    {"N_HammerC1", "MAR_HammerR", "M_HammerC1"}, {"N_HammerC2", "MAR_HammerR", "M_HammerC2"},
    {"N_HammerC3", "MAR_HammerR", "M_HammerC3"}, {"N_HammerC4", "MAR_HammerR", "M_HammerC4"},
    {"N_HammerD1", "MAR_HammerR", "M_HammerD1"}, {"N_HammerD2", "MAR_HammerR", "M_HammerD2"},
    {"N_HammerE1", "MAR_HammerR", "M_HammerE1"}, {"N_HammerE2", "MAR_HammerR", "M_HammerE2"},
    {"N_HammerE3", "MAR_HammerR", "M_HammerE3"}, {"N_HammerF1", "MAR_HammerR", "M_HammerF1"},
    {"N_HammerF2", "MAR_HammerR", "M_HammerF2"}, {"N_HammerF3", "MAR_HammerR", "M_HammerF3"},
    {"N_HammerG1", "MAR_HammerR", "M_HammerG1"}, {"N_HammerG2", "MAR_HammerR", "M_HammerG2"},
    {"N_HammerG3", "MAR_HammerR", "M_HammerG3"}, {"N_HammerH1", "MAR_HammerR", "M_HammerH1"},
    {"N_HammerH2", "MAR_HammerR", "M_HammerH2"}, {"N_HammerH3", "MAR_HammerR", "M_HammerH3"},
    {"N_HammerI1", "MAR_HammerR", "M_HammerI1"}, {"N_HammerI2", "MAR_HammerR", "M_HammerI2"},
    {"N_HammerI3", "MAR_HammerR", "M_HammerI3"}, {"N_HammerJ1", "MAR_HammerR", "M_HammerJ1"},
    {"N_HammerJ2", "MAR_HammerR", "M_HammerJ2"}, {"N_HammerJ3", "MAR_HammerR", "M_HammerJ3"},
    {"N_HammerK1", "MAR_HammerR", "M_HammerK1"}, {"N_HammerL1", "MAR_HammerR", "M_HammerL1"},
    {"N_HammerM1", "MAR_HammerR", "M_HammerM1"},
};
static const ReflectionAnim s_ReflMarBellows[] = {
    {"N_FallA3", "MAR_Bellows", "M_FallA3"},
};
static const ReflectionAnim s_ReflPch[] = {
    {"N_TalkD1", "PCH_Back", "N_TalkA1"},     {"N_TalkL1", "PCH_Back", "N_TalkL1"},
    {"N_TalkA1", "PCH_Back", "N_TalkA1"},     {"N_TalkM1", "PCH_Back", "N_TalkA1"},
    {"N_WaitD1", "PCH_Back", "N_WaitA1"},     {"N_WaitL1", "PCH_Back", "N_WaitA1"},
    {"N_WarryA1", "PCH_Back", "N_WaitA1"},    {"N_SurpriseA1", "PCH_Back", "N_WaitB1"},
    {"N_SurpriseA2", "PCH_Back", "N_WaitB1"}, {"N_ReadyA1", "PCH_Back", "N_WaitC1"},
    {"N_StretchA1", "PCH_Back", "N_StretchA1"},
    {"N_Hair2_TalkA1", "PCH_Back", "N_Hair2_TalkA1"},
};
static const ReflectionAnim s_ReflPchBack[] = {
    {"N_MakeA1", "PCH", "N_TalkA1"},
};
static const ReflectionAnim s_ReflShadowhide[] = {
    {"MARVVA_N_HideInA1", "Shadowhide", "MARVVA_R_HideInA1"},
    {"MARVVA_N_HideOutA1", "Shadowhide", "MARVVA_R_HideOutA1"},
};
static const ReflectionAnim s_ReflShadowhideMar[] = {
    {"MARVVA_N_HideInA1", "Shadowhide_MAR", "MARVVA_R_HideInA1"},
    {"MARVVA_N_HideOutA1", "Shadowhide_MAR", "MARVVA_R_HideOutA1"},
};
static const ReflectionAnim s_ReflYos[] = {
    {"N_GetonA1", "YOSB_Back", "N_GetonA1"},   {"N_GodownA1", "YOSB_Back", "N_GodownA1"},
    {"N_JumpB1", "YOSB_Back", "N_JumpB1"},     {"N_JumpC1", "YOSB_Back", "N_JumpC1"},
    {"N_RunB1", "YOSB_Back", "N_RunB1"},       {"N_TalkB1", "YOSB_Back", "N_TalkB1"},
    {"N_WaitB1", "YOSB_Back", "N_WaitB1"},     {"NR_RunB1", "YOSB_Back", "NR_RunB1"},
    {"NR_JumpC1", "YOSB_Back", "NR_JumpC1"},   {"N_SleepA1", "YOSB_Back", "N_SleepA1"},
};
static const ReflectionAnim s_ReflYosBb[] = {
    {"N_GetonA1", "YOSBB_Back", "N_GetonA1"},   {"N_GodownA1", "YOSBB_Back", "N_GodownA1"},
    {"N_JumpB1", "YOSBB_Back", "N_JumpB1"},     {"N_JumpC1", "YOSBB_Back", "N_JumpC1"},
    {"N_RunB1", "YOSBB_Back", "N_RunB1"},       {"N_TalkB1", "YOSBB_Back", "N_TalkB1"},
    {"N_WaitB1", "YOSBB_Back", "N_WaitB1"},     {"NR_JumpC1", "YOSBB_Back", "NR_JumpC1"},
    {"NR_RunB1", "YOSBB_Back", "NR_RunB1"},     {"N_SleepA1", "YOSBB_Back", "N_SleepA1"},
};
static const ReflectionAnim s_ReflYosBbl[] = {
    {"N_GetonA1", "YOSBBL_Back", "N_GetonA1"},   {"N_GodownA1", "YOSBBL_Back", "N_GodownA1"},
    {"N_JumpB1", "YOSBBL_Back", "N_JumpB1"},     {"N_JumpC1", "YOSBBL_Back", "N_JumpC1"},
    {"N_RunB1", "YOSBBL_Back", "N_RunB1"},       {"N_TalkB1", "YOSBBL_Back", "N_TalkB1"},
    {"N_WaitB1", "YOSBBL_Back", "N_WaitB1"},     {"NR_JumpC1", "YOSBBL_Back", "NR_JumpC1"},
    {"NR_RunB1", "YOSBBL_Back", "NR_RunB1"},     {"N_SleepA1", "YOSBBL_Back", "N_SleepA1"},
};
static const ReflectionAnim s_ReflYosBp[] = {
    {"N_GetonA1", "YOSBP_Back", "N_GetonA1"},   {"N_GodownA1", "YOSBP_Back", "N_GodownA1"},
    {"N_JumpB1", "YOSBP_Back", "N_JumpB1"},     {"N_JumpC1", "YOSBP_Back", "N_JumpC1"},
    {"N_RunB1", "YOSBP_Back", "N_RunB1"},       {"N_TalkB1", "YOSBP_Back", "N_TalkB1"},
    {"N_WaitB1", "YOSBP_Back", "N_WaitB1"},     {"NR_JumpC1", "YOSBP_Back", "NR_JumpC1"},
    {"NR_RunB1", "YOSBP_Back", "NR_RunB1"},     {"N_SleepA1", "YOSBP_Back", "N_SleepA1"},
};
static const ReflectionAnim s_ReflYosBr[] = {
    {"N_GetonA1", "YOSBR_Back", "N_GetonA1"},   {"N_GodownA1", "YOSBR_Back", "N_GodownA1"},
    {"N_JumpB1", "YOSBR_Back", "N_JumpB1"},     {"N_JumpC1", "YOSBR_Back", "N_JumpC1"},
    {"N_RunB1", "YOSBR_Back", "N_RunB1"},       {"N_TalkB1", "YOSBR_Back", "N_TalkB1"},
    {"N_WaitB1", "YOSBR_Back", "N_WaitB1"},     {"NR_JumpC1", "YOSBR_Back", "NR_JumpC1"},
    {"NR_RunB1", "YOSBR_Back", "NR_RunB1"},     {"N_SleepA1", "YOSBR_Back", "N_SleepA1"},
};
static const ReflectionAnim s_ReflYosBo[] = {
    {"N_GetonA1", "YOSBO_Back", "N_GetonA1"},   {"N_GodownA1", "YOSBO_Back", "N_GodownA1"},
    {"N_JumpB1", "YOSBO_Back", "N_JumpB1"},     {"N_JumpC1", "YOSBO_Back", "N_JumpC1"},
    {"N_RunB1", "YOSBO_Back", "N_RunB1"},       {"N_TalkB1", "YOSBO_Back", "N_TalkB1"},
    {"N_WaitB1", "YOSBO_Back", "N_WaitB1"},     {"NR_JumpC1", "YOSBO_Back", "NR_JumpC1"},
    {"NR_RunB1", "YOSBO_Back", "NR_RunB1"},     {"N_SleepA1", "YOSBO_Back", "N_SleepA1"},
};
static const ReflectionAnim s_ReflYosBw[] = {
    {"N_GetonA1", "YOSBW_Back", "N_GetonA1"},   {"N_GodownA1", "YOSBW_Back", "N_GodownA1"},
    {"N_JumpB1", "YOSBW_Back", "N_JumpB1"},     {"N_JumpC1", "YOSBW_Back", "N_JumpC1"},
    {"N_RunB1", "YOSBW_Back", "N_RunB1"},       {"N_TalkB1", "YOSBW_Back", "N_TalkB1"},
    {"N_WaitB1", "YOSBW_Back", "N_WaitB1"},     {"NR_JumpC1", "YOSBW_Back", "NR_JumpC1"},
    {"NR_RunB1", "YOSBW_Back", "NR_RunB1"},     {"N_SleepA1", "YOSBW_Back", "N_SleepA1"},
};
static const ReflectionAnim s_ReflClda[] = {
    {"N_AttackE1", "CLDA_Back", "N_AttackE1"},
    {"N_AttackE2", "CLDA_Back", "N_AttackE2"},
    {"N_AttackE3", "CLDA_Back", "N_AttackE3"},
    {"N_SleepA1", "CLDA_Back", "N_SleepA1"},
};
static const ReflectionAnim s_ReflBomb[] = {
    {"N_SitA1", "BOMB_Back", "N_SitA1"},     {"N_SitB1", "BOMB_Back", "N_SitB1"},
    {"N_WaitB1", "BOMB_Back", "N_WaitB1"},   {"N_WalkB1", "BOMB_Back", "N_WalkB1"},
    {"N_AttackC1", "BOMB_Back", "N_AttackC1"},
    {"N_JumpA2", "BOMB_Back", "N_JumpA2"},   {"N_FallA1", "BOMB_Back", "N_FallA1"},
    {"N_SleepA1", "BOMB_Back", "N_SleepA1"},
};
static const ReflectionAnim s_ReflKurs[] = {{"N_SleepA1", "KURS_Back", "N_SleepA1"}};
static const ReflectionAnim s_ReflNokt[] = {{"N_SleepA1", "NOKT_Back", "N_SleepA1"}};
static const ReflectionAnim s_ReflTyur[] = {
    {"N_SleepA1", "TYUR_Back", "N_SleepA1"},
    {"N_AttackC1", "TYUR_Back", "N_AttackC1"},
    {"N_AppealC1", "TYUR_Back", "N_AppealC1"},
    {"N_WinA1", "TYUR_Back", "N_WinA1"},
};
static const ReflectionAnim s_ReflVva[] = {
    {"N_SleepA1", "VVA_Back", "N_SleepA1"},
    {"N_AttackB2", "VVA_Back", "N_AttackB2"},
};

static const ReflectionEntry s_ReflectionTable[] = {
    {"MAR", s_ReflMar, 41},
    {"MAR_Back", s_ReflMarBack, 2},
    {"MAR_HammerR", s_ReflMarHammerR, 35},
    {"MAR_Bellows", s_ReflMarBellows, 1},
    {"PCH", s_ReflPch, 12},
    {"PCH_Back", s_ReflPchBack, 1},
    {"Shadowhide", s_ReflShadowhide, 2},
    {"Shadowhide_MAR", s_ReflShadowhideMar, 2},
    {"YOSB", s_ReflYos, 10},
    {"YOSBB", s_ReflYosBb, 10},
    {"YOSBBL", s_ReflYosBbl, 10},
    {"YOSBP", s_ReflYosBp, 10},
    {"YOSBR", s_ReflYosBr, 10},
    {"YOSBO", s_ReflYosBo, 10},
    {"YOSBW", s_ReflYosBw, 10},
    {"CLDA", s_ReflClda, 4},
    {"BOMB", s_ReflBomb, 8},
    {"KURS", s_ReflKurs, 1},
    {"NOKT", s_ReflNokt, 1},
    {"TYUR", s_ReflTyur, 4},
    {"VVA", s_ReflVva, 2},
};

// What the reflection of the model `modelName` plays for its animation `animeName`, or null.
const ReflectionAnim* FindReflection(std::string_view modelName, std::string_view animeName) {
    for (ReflectionEntry re : s_ReflectionTable) {
        if (re.model != modelName) {
            continue;
        }
        for (const ReflectionAnim* a = re.anims; a != re.anims + re.count; ++a) {
            if (a->anime == animeName) {
                return a;
            }
        }
    }
    return nullptr;
}

// The locator of `obj` on the bone called `name`, or null.
inline gfx::lct::Locator* FindLocator(gfx::models::DefaultObj* obj, const char* name) {
    s32 index = obj->m_Locators->findBoneIndex(name);
    if (index == -1) {
        return nullptr;
    }
    return obj->m_Locators->findLocator(index);
}

// The same, made when there is none yet.
inline gfx::lct::Locator* GetLocator(gfx::models::DefaultObj* obj, const char* name) {
    s32 index = obj->m_Locators->findBoneIndex(name);
    if (index == -1) {
        return nullptr;
    }
    gfx::lct::Locator* locator = obj->m_Locators->findLocator(index);
    return locator != nullptr ? locator : obj->m_Locators->find(index);
}

// Gives the locator `name` of `dst`'s render object the rotation of `src`'s.
// FAKE: always_inline: main has both copies inline; clang's cost is 585 against 569.
__attribute__((always_inline)) inline void CopyLocatorRot(ModelCtrl& dst, const ModelCtrl& src, const char* name) {
    gfx::lct::Locator* srcLct = FindLocator(src.m_Model->getCurrentObj(), name);
    if (srcLct == nullptr) {
        return;
    }
    gfx::lct::Locator* dstLct = GetLocator(dst.m_Model->getCurrentObj(), name);
    if (dstLct == nullptr) {
        return;
    }
    dstLct->m_IsEnabled = true;
    dstLct->m_Rotate->set(*reinterpret_cast<const nn::util::Vector3fType*>(&srcLct->m_Rotate->m_Vec));
}

// The style seen from the other side.
inline s32 GetReflectionStyle(s32 style) {
    switch (style) {
    case 0: return 1;
    case 1: return 0;
    case 2: return 3;
    case 3: return 2;
    case 4: return 5;
    case 5: return 4;
    default: return style;
    }
}

// The model's render object when it is a PeraChara, or null.
inline gfx::models::PeraChara* GetPera(const base::ModelUnit* unit) {
    bool isPera = typeid(gfx::models::PeraChara) == *reinterpret_cast<const std::type_info*>(unit->m_TypeInfo);
    gfx::models::DefaultObj* obj = unit->obj;
    return isPera ? static_cast<gfx::models::PeraChara*>(obj) : nullptr;
}

}  // namespace

// 0x7100a86f38
void SlitModelCtrl::update(const ModelCtrl& owner, bool slitMode) {
    gfx::ReflectionObj* scene = gfx::g_Manager->m_Renderer->find<gfx::ReflectionObj>("ReflectionObj");
    bool reflects = scene != nullptr && scene->m_IsModelReflectionEnabled;
    if (gfx::ModelReflectionComponent* refl = gfx::FindComponent<gfx::ModelReflectionComponent>(m_Loads4.m_Model->getObj())) {
        refl->m_Ctrl->m_Enable = reflects;
    }
    m_ReflectionAlbedo->m_Core->m_IsDrawn = reflects;
    if (!reflects) {
        return;
    }
    const Model& loads = static_cast<const Model&>(owner);
    m_Loads4.setMotion(loads.m_MotionName.empty() ? nullptr : loads.m_MotionName.c_str(), true);
    s32 style = GetReflectionStyle(loads.m_ModelStyle);
    if (m_Loads4.m_ModelStyle != style) {
        m_Loads4.m_ModelStyle = style;
        m_Loads4.reload();
    }

    bool noAnim = false;
    for (s32 i = 0; i < m_AnimeChannels; ++i) {
        const char* animeName = loads.m_AnimeNames[i].c_str();
        if (animeName[0] == '\0') {
            if (!m_Loads4.m_AnimeNames[i].empty()) {
                m_Loads4.m_AnimeNames[i] = "";
                m_Loads4.m_Model->destroyAnime(i);
            }
            if (i == 0) {
                noAnim = true;
            }
            continue;
        }
        u32 currentObj = loads.m_Model->m_CurrentObj;
        const fld::data::ModelData* srcData = reinterpret_cast<const fld::data::ModelData*>(loads.m_MotionSource);
        std::string_view modelName = srcData->m_Files[currentObj].m_Name;
        const char* firstName = loads.m_AnimeNames[0].c_str();
        const ModelCtrl::AnimeEntry* entry =
            const_cast<Model&>(loads).findAnime(loads.m_MotionName, loads.m_ModelStyle, loads.m_AnimeNames[0], true);
        std::string_view foundName =
            entry != nullptr && !entry->name.empty() ? entry->name.c_str() : firstName;

        const ReflectionAnim* match = FindReflection(modelName, foundName);
        // Holds the reflection's animation still at the model's frame.
        auto followFrame = [&]() {
            gfx::ModelAnim* dstAnim = m_Loads4.m_Model->getObj()->m_AnimSet->m_Anims[i].get();
            if (dstAnim != nullptr) {
                dstAnim->m_Speed = 0.0f;
            }
            gfx::ModelAnim* srcAnim = loads.m_Model->getObj()->m_AnimSet->m_Anims[i].get();
            f32 frame = (srcAnim != nullptr && srcAnim->m_FrameCtrl != nullptr) ? srcAnim->m_FrameCtrl->m_Frame : 0.0f;
            m_Loads4.m_Model->setAnimeFrame(frame, i);
        };
        s32 targetObj = -1;
        if (match != nullptr) {
            targetObj = FindModelIndex(m_Loads4.m_MotionSource, match->model);
        }
        if (targetObj >= 0) {
            m_Loads4.changeObjAnime(match->model, match->target, i);
            followFrame();
        } else if (m_Loads4.hasAnime(animeName, m_Loads4.m_ModelStyle, true)) {
            m_Loads4.changeAnime(animeName, i, false, 0);
            if (m_Loads4.m_ModelStyle != style && i == 0) {
                noAnim = true;
            }
        } else if (i == 0) {
            noAnim = true;
        }
        followFrame();
    }

    if (noAnim) {
        s32 ownerStyle = loads.m_ModelStyle;
        if (m_Loads4.m_ModelStyle != ownerStyle) {
            m_Loads4.m_ModelStyle = ownerStyle;
            m_Loads4.reload();
        }
        m_ReflectionAlbedo->m_Core->m_Mirror = true;
        m_ReflectionAlbedo->m_Core->m_FitBounds = !slitMode;
        CopyLocatorRot(m_Loads4, loads, "Roll_Lct");
        CopyLocatorRot(m_Loads4, loads, "Export");
    } else {
        m_ReflectionAlbedo->m_Core->m_Mirror = false;
        m_ReflectionAlbedo->m_Core->m_FitBounds = !slitMode;
    }

    base::ModelUnit* dstUnit = m_Loads4.m_Model->m_Objs.data()[m_Loads4.m_Model->m_CurrentObj];
    gfx::models::PeraChara* dstPera = GetPera(dstUnit);
    base::ModelUnit* srcUnit = loads.m_Model->m_Objs.data()[loads.m_Model->m_CurrentObj];
    gfx::models::PeraChara* srcPera = GetPera(srcUnit);
    if (dstPera != nullptr && srcPera != nullptr) {
        for (s32 i = 0; i < 10; ++i) {
            dstPera->m_YFlipBits[i] = srcPera->m_YFlipBits[i];
        }
        dstPera->m_UsesWhiteBackValue = srcPera->m_UsesWhiteBackValue;
        dstPera->m_WhiteBackValue = srcPera->m_WhiteBackValue;
    }

    if (s_ModeParams[m_Mode].backAlbedo) {
        if (gfx::UseCombineAlbedoComponent* comp =
                gfx::FindComponent<gfx::UseCombineAlbedoComponent>(m_Loads4.m_Model->getObj())) {
            comp->replaceName(std::string("_front"), std::string("_back"));
        }
    }
}

}  // namespace chr
}  // namespace wld
