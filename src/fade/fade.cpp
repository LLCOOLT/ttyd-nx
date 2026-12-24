#include "fade/fade.h"

#include "fake.h"

#include <algorithm>

#include "gfx/vat_component.h"
#include "fs/manager.h"
#include "gfx/camera.h"
#include "gfx/planar_shadow_receiver.h"
#include "gfx/scene_obj_offscreen.h"
#include "gfx/script_targets.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/player.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "gfx/manager.h"
#include "nn/os/os_Tick.h"
#include "pouch/pouch.h"
#include "wld/fld/player/manager.h"

namespace fade {

// The depths the colour fades are drawn at (GetFillDepth).
const f32 c_FillDepthField = 20.0f;
const f32 c_FillDepthSystem = -40.0f;
const f32 c_FillDepthCinema = -40.0f;
const f32 c_FillDepthSkip = -40.0f;

namespace {

/**
 * Creates a T(args...) as a child of the current process, named `name`, and adds it to the second run list
 * (sys::proc::Manager::CreateChild for several arguments).
 */
template <class T, class... Args>
T* CreateChild(const char* name, u16 priority, Args... args) {
    sys::proc::Manager* manager = sys::proc::g_Manager;
    sys::proc::Proc* parent = manager->m_Current;
    manager->m_NextName = name;
    manager->m_NextPriority = priority;
    T* proc = new (manager->Alloc(sizeof(T), sys::proc::Manager::LINK_CHILD)) T(args...);
    manager->m_Current = parent;
    manager->m_Lists[1].push_back(*proc);
    return proc;
}

/** Takes `proc` out of the process tree (its children stay with it). */
inline void Unlink(sys::proc::Proc* proc) {
    if (proc->m_Parent != nullptr) {
        if (proc->m_Parent->m_FirstChild == proc) {
            proc->m_Parent->m_FirstChild = proc->m_NextSibling;
        }
        if (proc->m_Parent->m_LastChild == proc) {
            proc->m_Parent->m_LastChild = proc->m_PrevSibling;
        }
    }
    if (proc->m_PrevSibling != nullptr) {
        proc->m_PrevSibling->m_NextSibling = proc->m_NextSibling;
    }
    if (proc->m_NextSibling != nullptr) {
        proc->m_NextSibling->m_PrevSibling = proc->m_PrevSibling;
    }
    proc->m_Parent = nullptr;
    proc->m_NextSibling = nullptr;
    proc->m_PrevSibling = nullptr;
}

}  // namespace

/** Starts the sub-process that draws the fade `data`: a colour or a model. */
FadeStandard::FadeStandard(u32 ch, const char* name, const FadeData* data, s32 msec,
                           math::Vec3 center)
    : Fade(ch, name), m_Sub(nullptr), m_SubName() {
    if (strcmp(data->m_Kind, "Color") == 0) {
        gfx::SceneObj* scene = gfx::g_Manager->m_Renderer->find<gfx::SceneObj>(data->m_Scene);
        const char* subName = data->m_Name;
        const char* color = data->m_Anim;
        u32 type = GetFadeType(data->m_Type);
        m_SubName = std::string("FadeSubColor") + std::to_string(static_cast<s32>(ch));
        m_Sub = CreateChild<FadeSubColor>(m_SubName.c_str(), m_Priority - 1, scene, subName, type,
                                          msec, color, ch);
    } else if (strcmp(data->m_Kind, "Model") == 0) {
        gfx::SceneObj* scene = gfx::g_Manager->m_Renderer->find<gfx::SceneObj>(data->m_Scene);
        const char* file = data->m_File;
        const char* anim = data->m_Anim;
        const char* secondAnim = data->m_SecondAnim;
        bool followsMario = data->m_FollowsMario;
        const char* subName = data->m_Name;
        u32 type = GetFadeType(data->m_Type);
        bool loadsAsync = data->m_LoadsAsync;
        math::Vec3 modelCenter;
        modelCenter = center;
        m_SubName = std::string("FadeSubModel") + std::to_string(static_cast<s32>(ch));
        m_Sub = CreateChild<FadeSubModel>(m_SubName.c_str(), m_Priority - 1, scene, subName, file,
                                          anim, secondAnim, type, ch, msec, followsMario, loadsAsync, modelCenter);
    }
}

/** Calls Manager::run with a copy of `center`. */
// FAKE: passing the copy by value gives each of the two calls in runOrNext its own place on the stack for it.
static inline void RunCopy(Manager* manager, u32 ch, const char* name, s32 msec, math::Vec3 center) {
    manager->run(ch, name, msec, center);
}

/**
 * Runs the fade queued for channel `ch` by setNextRun if there is one, `name` otherwise (the script's
 * Fadeout, Fadein and Run).
 */
void Manager::runOrNext(s32 ch, const char* name, s32 msec, math::Vec3 center) {
    if (m_HasNextRun && m_NextRunChannel == ch) {
        RunCopy(this, ch, m_NextRunName.c_str(), m_NextRunMsec, center);
        m_HasNextRun = false;
    } else {
        RunCopy(this, ch, name, msec, center);
    }
}

/** The step of the system that runs once per frame; the fades run as processes, so it does nothing. */
bool Manager::main() {
    return true;
}

/** Starts the "now loading" process, shown after `delay`, unless the next wait was marked to show none. */
void Manager::startNowLoading(f32 delay) {
    if (!m_NoNowLoading) {
        if (m_NowLoading != nullptr) {
            sys::proc::g_Manager->release(m_NowLoading);
        }
        m_NowLoading = nullptr;
        m_NowLoading = CreateChild<NowLoading>("now loading", 0x27);
        m_NowLoading->m_Delay = delay;
        Unlink(m_NowLoading);
    }
    m_NoNowLoading = false;
}

/**
 * Starts the fade `name` again on the running `fade` when that one shows the same thing: a colour, or the
 * same model file in the same scene. False when a new fade has to be made.
 */
static inline bool Restart(Fade* fade, const char* name, s32 msec, math::Vec3 center) {
    const FadeData* data = g_Manager->findData(name);
    if (fade->getSub() == nullptr) {
        return false;
    }
    if (strcmp(data->m_Kind, "Model") == 0) {
        if (strncmp(data->m_Name, "OFF_dokan", 9) == 0) {
            return false;
        }
        const char* file = fade->getSub()->getFileName();
        if (file == nullptr || strcmp(data->m_File, file) != 0) {
            return false;
        }
        const char* scene = fade->getSub()->getSceneName();
        if (scene == nullptr || strcmp(data->m_Scene, scene) != 0) {
            return false;
        }
    } else if (fade->getSub()->getFileName() != nullptr) {
        return false;
    }
    fade->getSub()->start(data, msec, center);
    return true;
}

/**
 * Runs the fade `name` (a FadeData entry) of `msec` on channel `ch` around `center`; a fade already running
 * there is restarted with it when it shows the same thing (the script's Run, Fadein and Fadeout).
 */
// FAKE: noescape tells the compiler that the function does not keep the address of `center`.
void Manager::run(u32 ch, const char* name, s32 msec, __attribute__((noescape)) const math::Vec3& center) {
    const FadeData* data = findData(name);
    if (m_Fades[ch] == nullptr || !Restart(m_Fades[ch], name, msec, center)) {
        if (m_Fades[ch] != nullptr) {
            sys::proc::g_Manager->release(m_Fades[ch]);
        }
        FadeStandard* fade =
            CreateChild<FadeStandard>("FadeStandard", 0x26, ch, name, data, msec, center);
        m_Fades[ch] = fade;
        Unlink(fade);
    }
    const char* type = data->m_Type;
    // FAKE: a use of `data` that does nothing.
    FAKE_USE_VOLATILE(data);
    s32 in = strcmp(type, "FADE_IN");
    s32 loop = strcmp(type, "FADE_LOOP");
    Fade* fade = m_Fades[ch];
    fade->m_Type = in != 0 ? FADE_TYPE_OUT : FADE_TYPE_IN;
    if (loop == 0) {
        fade->m_Type = FADE_TYPE_LOOP;
    }
}

/** Whether every channel leaves the screen uncovered (the script's isBright without a channel). */
bool Manager::isBright() const {
    for (u32 ch = 0; ch < CHANNEL_COUNT; ch++) {
        if (!isBright(ch)) {
            return false;
        }
    }
    return true;
}

/** Ends the fade of channel `ch` and its sub-process at once. */
void Manager::clear(u32 ch) {
    if (m_Fades[ch] != nullptr) {
        if (m_Fades[ch]->getSub() != nullptr) {
            sys::proc::g_Manager->kill(m_Fades[ch]->getSub(), false, false);
        }
        sys::proc::g_Manager->release(m_Fades[ch]);
        m_Fades[ch] = nullptr;
    }
}

/**
 * Queues the fade `name` of `msec` to run next on channel `ch`; the field channel's is also kept in the pouch
 * (the script's NextRun).
 */
void Manager::setNextRun(s32 ch, const char* name, s32 msec) {
    m_NextRunChannel = ch;
    m_HasNextRun = true;
    m_NextRunName = std::string(name);
    m_NextRunMsec = msec;
    if (ch == 0) {
        pouch::PouchData* data = pouch::g_PouchData;
        const std::string nextRunName(name);
        data->nextFadeInfo.name = nextRunName;
        data->nextFadeInfo.msec = msec;
    }
}

/** Runs until a fade in has ended, then takes it off its channel; other fades stay until they are replaced. */
bool FadeStandard::exec() {
    if (m_Type != FADE_TYPE_IN) {
        return true;
    }
    if (!isEnd()) {
        return true;
    }
    if (g_Manager->m_Fades[m_Channel] != nullptr) {
        g_Manager->m_Fades[m_Channel] = nullptr;
    }
    return false;
}

/** Whether the sub-process has ended or is gone. */
bool FadeStandard::isEnd() {
    FadeSub* sub = m_Sub;
    if (sub == nullptr || sys::proc::g_Manager->find(m_SubName.c_str()) == nullptr ||
        !sub->IsLinked()) {
        return true;
    }
    return sub->isEnd();
}

/** The sub-process, or null once it is gone. */
FadeSub* FadeStandard::getSub() {
    return sys::proc::g_Manager->find(m_SubName.c_str()) != nullptr ? m_Sub : nullptr;
}

/** How long the fade takes in frames, 0 once it has ended. */
f32 FadeStandard::getTime() {
    if (isEnd()) {
        return 0.0f;
    }
    return m_Sub->getTime();
}

/** Ends the fade early by ending its sub-process. */
void FadeStandard::skip() {
    if (isEnd()) {
        return;
    }
    m_Sub->isLoop();
    sys::proc::g_Manager->kill(m_Sub, false, false);
    sys::proc::g_Manager->release(m_Sub);
}

/** Whether a model fade still runs its first animation (the script's isLoop). */
bool FadeStandard::isLoop() {
    if (isEnd()) {
        return false;
    }
    return m_Sub->isLoop();
}

/** Sets the point the fade runs around; no fade reads it. */
void FadeStandard::setCenter(const f32* center) {
    m_Sub->setCenter(center);
}

/** Removes the model and releases its file. */
NowLoading::~NowLoading() {
    if (m_Obj != nullptr) {
        m_Obj->destroy();
    }
    if (m_File != nullptr) {
        m_File->m_Manager->release(m_File);
    }
}

Fade::~Fade() {}

FadeStandard::~FadeStandard() {}

/** Removes the colour's object. */
FadeSubColor::~FadeSubColor() {
    m_Obj->destroy();
}

/** Blends the colour for the fade's time, and ends one frame after the last blend. */
bool FadeSubColor::exec() {
    nn::os::Tick elapsed = {sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_TotalTicks - m_StartTicks};
    nn::TimeSpan span = nn::os::ConvertToTimeSpan(elapsed);
    s32 ms = span.GetMilliSeconds();
    f32 rate = 1.0f;
    if (m_TimeMs > 0) {
        f32 total = m_TimeMs;
        rate = std::max(static_cast<f32>(ms) / total, 0.0f);
        if (rate > 1.0f) {
            rate = 1.0f;
        }
    }
    if (rate >= 1.0f) {
        if (m_Frame++ >= 1) {
            m_IsEnd = true;
        }
    }
    if (m_Type == FADE_TYPE_OUT) {
        setAlpha(rate);
    } else if (m_Type == FADE_TYPE_IN) {
        setAlpha(1.0f - rate);
    }
    m_Obj->m_Color = m_Color;
    return true;
}

/** Whether the fade has ended. */
bool FadeSubColor::isEnd() {
    return m_IsEnd;
}

/** The name of the fade. */
const char* FadeSubColor::getFadeName() {
    return m_Name;
}

/** A colour fade has no model file. */
const char* FadeSubColor::getFileName() {
    return nullptr;
}

/** The name of the scene the fade is drawn in. */
const char* FadeSubColor::getSceneName() {
    return m_Scene->m_Name;
}

/** The fade's length in frames of 1/60 second. */
f32 FadeSubColor::getTime() {
    return m_TimeMs / (1000.0f / 60.0f);
}

/** Starts the colour fade `data` over `msec` milliseconds. */
void FadeSubColor::start(const FadeData* data, s32 msec, math::Vec3 center) {
    m_Name = data->m_Name;
    m_Type = GetFadeType(data->m_Type);
    setColor(data->m_Anim);
    m_StartTicks = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_TotalTicks;
    m_TimeMs = msec;
    m_Frame = 0;
    m_IsEnd = false;
    exec();
}

/** Marks the fade as ended. */
void FadeSubColor::finish() {
    m_IsEnd = true;
}

/** Never: a colour fade has no animation. */
bool FadeSubColor::isLoop() {
    return false;
}

/** A colour fade has no middle. */
void FadeSubColor::setCenter(const f32* center) {}

/** Hides the colour, now or as soon as it is made. */
void FadeSubColor::kill() {
    if (m_Obj != nullptr) {
        m_Obj->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    } else {
        m_IsKilled = true;
    }
}

/** Whether the fade has ended. */
bool FadeSubModel::isEnd() {
    return m_IsEnd;
}

/** The name of the fade. */
const char* FadeSubModel::getFadeName() {
    return m_Name;
}

/** The name of the fade's model file. */
const char* FadeSubModel::getFileName() {
    return m_FileName;
}

/** The name of the scene the fade is drawn in. */
const char* FadeSubModel::getSceneName() {
    return m_Scene->m_Name;
}

/** The length of the model's animation in frames, 0 without one or once the fade has ended. */
f32 FadeSubModel::getTime() {
    if (isEnd()) {
        return 0.0f;
    }
    if (m_Model == nullptr) {
        return 0.0f;
    }
    gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[0].get();
    if (anim == nullptr || anim->m_FrameCtrl == nullptr) {
        return 0.0f;
    }
    return anim->m_FrameCtrl->m_EndFrame;
}

/** Marks the fade as ended. */
void FadeSubModel::finish() {
    m_IsEnd = true;
}

/**
 * Whether the fade still runs its first animation: a loop always, a fade out until that has ended, a fade in
 * never.
 */
bool FadeSubModel::isLoop() {
    if (m_Type == FADE_TYPE_IN) {
        return false;
    }
    if (m_Type == FADE_TYPE_OUT && m_IsFirstAnimEnded) {
        return false;
    }
    return true;
}

/** Keeps `center`, which nothing reads, unless the model is still loading. */
void FadeSubModel::setCenter(const f32* center) {
    if (!prepareModel()) {
        return;
    }
    // The script hands over a Vec3 (script/fade.cpp).
    m_Center = *reinterpret_cast<const math::Vec3*>(center);
    reserved_85 = true;
}

/** Hides the model, now or as soon as it is made. */
void FadeSubModel::kill() {
    if (m_Model != nullptr) {
        m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    } else {
        m_IsKilled = true;
    }
}

/** Where GetMarioScreenPos puts a point the camera cannot project: off-screen. */
static const math::Vec3 c_OffScreenPos(1920.0f, 1080.0f, 1.0f);

namespace {

/** The shared zero vector. */
inline const math::Vec3& ZeroVec3() {
    static const math::Vec3 s_Zero(nn::util::Vector3f::ConstantZero);
    return s_Zero;
}
/** The shared unit y vector. */
inline const math::Vec3& UnitYVec3() {
    static const math::Vec3 s_UnitY(nn::util::Vector3f::ConstantUnitY);
    return s_UnitY;
}

/**
 * Where a model fade that follows Mario is centred: three quarters up his hit height, on the 1920x1080 screen
 * with the origin at its centre and y up, kept 100 pixels from the edges; zero when he is hidden or behind
 * the camera.
 */
// FAKE: always_inline, so that it is inlined at every use.
inline __attribute__((always_inline)) math::Vec3 GetMarioScreenPos(wld::fld::player::Player* mario) {
    math::Vec3 pos = ZeroVec3();
    if (mario->isVisible()) {
        nn::util::Vector3fType screen;
        math::Vec3 marioPos = mario->m_Position;
        math::Vec3 head = marioPos + UnitYVec3() * mario->m_HitHeight * 0.75f;
        gfx::Camera* camera = ::g_Wld->m_GfxObj->getCamera3d();
        math::Vec3 pixel;
        if (camera->calcScreenPos(static_cast<math::Vec3*>(&screen), head)) {
            pixel = math::Vec3(screen._v[0] * 960.0f + 960.0f, 540.0f - screen._v[1] * 540.0f, 0.0f);
        } else {
            pixel = c_OffScreenPos;
        }
        if (pixel.get_z() > 0.0f) {
            pos = ZeroVec3();
        } else {
            f32 x = std::fmin(std::fmax(pixel.get_x(), 100.0f), 1820.0f);
            f32 y = std::fmin(std::fmax(pixel.get_y(), 100.0f), 980.0f);
            pos = math::Vec3(static_cast<s32>(x - 960.0f), static_cast<s32>(540.0f - y), 0.0f);
        }
    }
    return pos;
}

/** Places the model at `x`, `y`, `z` (its translation, one component at a time). */
inline void SetModelTranslate(gfx::models::DefaultObj* model, f32 x, f32 y, f32 z) {
    auto* translate = model->m_Translate;
    translate->setX(x);
    translate->setY(y);
    translate->setZ(z);
}

/** Has the locators of `model` recomputed if it was moved. */
inline void MarkLocatorChanged(gfx::models::DefaultObj* model) {
    if (!model->m_LocatorChanged && model->m_Srt->m_IsDirty) {
        model->m_LocatorChanged = true;
    }
}

}  // namespace

/** Turns the depth test of `scene`'s elements on or off. */
inline void SetDepthTest(gfx::SceneObjOrthoClipZ* scene, bool enable) {
    gfx::element::Manager* elements = scene->m_ElementManager.get();
    elements->m_DepthTest = enable;
    for (s32 i = 0; i < 3; i++) {
        nvnDepthStencilStateSetDepthTestEnable(elements->m_DepthStencilStates[i].GetNvnDepthStencilState(), enable);
    }
}

/** Says whether `scene` draws into the shared target and whether it draws alone. */
inline void SetSharedTarget(gfx::SceneObjOrthoClipZ* scene, bool usesSharedTarget, bool drawsAlone) {
    scene->m_UsesSharedTarget = usesSharedTarget;
    scene->m_DrawsAlone = drawsAlone;
}

/** The depths `scene` picks its elements between. */
inline void SetClipDepth(gfx::SceneObjOrthoClipZ* scene, f32 max, f32 min) {
    scene->m_ClipDepthMax = max;
    scene->m_ClipDepthMin = min;
}

/** Has `scene` draw the models that `modelScene` collects. */
inline void SetModelScene(gfx::SceneObjOrthoClipZ* scene, gfx::SceneObj* modelScene) {
    scene->m_ModelScene = modelScene;
}

/** Opens the fade data and creates the fade camera and scenes, then starts the field channel's first fade. */
Manager::Manager()
    : m_Fades(), m_Scene(nullptr), m_SceneNear(nullptr), m_ShadowReceiver(nullptr), m_Camera(nullptr), m_NextRunName(), m_DataFile(nullptr), m_NowLoading(nullptr), m_NoNowLoading(false) {
    m_DataFile = fs::g_Manager->openNow<fs::ElfFile>("contents:/data/param/data_param_fade.elf", &fs::g_Memory);
    for (u32 i = 0; i < CHANNEL_COUNT; i++) {
        m_Fades[i] = nullptr;
    }

    // The orthographic camera the fades are drawn with: 1920x1080 around the origin.
    {
        gfx::Camera::InitArg cameraArg;
        // The argument's defaults (a perspective camera), then the fade camera's own values.
        cameraArg.m_Name = nullptr;
        cameraArg.m_IsOrtho = false;
        cameraArg.m_FovyRad = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180 * 45.0f;
        cameraArg.m_Aspect = 16.0f / 9.0f;
        cameraArg.m_Near = 1.0f;
        cameraArg.m_Far = 10000.0f;
        cameraArg.m_Left = -960.0f;
        cameraArg.m_Right = 960.0f;
        cameraArg.m_Bottom = -540.0f;
        cameraArg.m_Top = 540.0f;
        cameraArg.reserved_2c = 0.0f;
        cameraArg.m_Scale = 1.0f;
        cameraArg.m_Memory = nullptr;
        cameraArg.m_Name = "fade_camera";
        cameraArg.m_Left = -960.0f;
        cameraArg.m_Right = 960.0f;
        cameraArg.m_Bottom = -540.0f;
        cameraArg.m_Top = 540.0f;
        cameraArg.m_Near = 0.0f;
        cameraArg.m_Far = 500.0f;
        cameraArg.m_IsOrtho = true;
        gfx::Manager* gfxManager = gfx::g_Manager;
        gfx::Camera* camera = new gfx::Camera(gfxManager, cameraArg);
        gfxManager->addCamera(camera);
        m_Camera = camera;
        gfx::cam::View* view = camera->m_View;
        view->m_Up = math::Vec3(0.0f, 1.0f, 0.0f);
        view->m_At = math::Vec3(0.0f, 0.0f, 0.0f);
        view->m_Eye = math::Vec3(0.0f, 0.0f, 200.0f);
        view->calcLookAt(false);
    }

    // The scene behind and the scene in front of the fades' models, and their planar shadows.
    gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
    gfx::SceneObjOrthoClipZ* scene = new gfx::SceneObjOrthoClipZ(*renderer->m_Manager);
    renderer->add(scene, "fade_scene", 0xed);
    m_Scene = scene;
    scene->m_Camera = m_Camera;
    scene->m_FrameBuffer = std::shared_ptr<gfx::FrameBuffer>(gfx::g_Manager->m_SceneFrameBuffer);
    m_Scene->m_CollectMask = gfx::element::COLLECT_ALL;
    m_Scene->m_Pass = gfx::COLLECT_TYPE_UNSORTED;
    SetDepthTest(m_Scene, false);
    SetSharedTarget(m_Scene, true, false);
    SetClipDepth(m_Scene, 100.0f, -300.0f);
    m_Scene->m_UpdateMode = gfx::RenderObj::UPDATE_MODE_NONE;

    renderer = gfx::g_Manager->m_Renderer;
    gfx::SceneObjOrthoClipZ* sceneNear = new gfx::SceneObjOrthoClipZ(*renderer->m_Manager);
    renderer->add(sceneNear, "fade_scene_near", 0xef);
    m_SceneNear = sceneNear;
    sceneNear->m_Camera = m_Camera;
    sceneNear->m_FrameBuffer = std::shared_ptr<gfx::FrameBuffer>(gfx::g_Manager->m_SceneFrameBuffer);
    m_SceneNear->m_CollectMask = gfx::element::COLLECT_ALL;
    m_SceneNear->m_Pass = gfx::COLLECT_TYPE_UNSORTED;
    SetDepthTest(m_SceneNear, false);
    SetSharedTarget(m_SceneNear, true, false);
    SetClipDepth(m_SceneNear, 200.0f, 100.0f);
    SetModelScene(m_SceneNear, m_Scene);
    m_SceneNear->m_UpdateMode = gfx::RenderObj::UPDATE_MODE_NONE;

    renderer = gfx::g_Manager->m_Renderer;
    gfx::PlanarShadowReceiver* receiver = new gfx::PlanarShadowReceiver(*renderer->m_Manager);
    renderer->add(receiver, "PlanarShadowReceiver_Fade", 0xef);
    m_ShadowReceiver = receiver;
    receiver->m_Scene = m_Scene;
    receiver->m_FrameBuffer = std::shared_ptr<gfx::FrameBuffer>(gfx::g_Manager->m_SceneFrameBuffer).get();

    {
        std::function<void(gfx::CommandBuffer&, const gfx::element::Element*, gfx::SubRenderPass)> drawHook =
            [this](gfx::CommandBuffer& buffer, const gfx::element::Element* element, gfx::SubRenderPass pass) {
                if (pass != gfx::SUB_RENDER_PASS_DEPTH &&
                    element->m_RenderCategory == gfx::RENDER_CATEGORY_PLANAR_SHADOW_RECEIVER &&
                    element->m_SortOrder == 0) {
                    m_ShadowReceiver->drawEx(buffer);
                }
            };
        m_Scene->m_ElementManager->m_DrawHook = drawHook;
    }

    // The field channel starts dark, or with the fade queued for it.
    if (m_HasNextRun && m_NextRunChannel == 0) {
        run(0, m_NextRunName.c_str(), m_NextRunMsec, math::Vec3());
        m_HasNextRun = false;
    } else {
        run(0, "black_out", 0, math::Vec3());
    }
}

/** Creates the model once its file is loaded, and shows it when the delay has run out. */
bool NowLoading::exec() {
    if (!m_IsShown && m_File->isFlag(fs::File::FLAG_READY)) {
        gfx::models::DefaultObj::CreateArg arg;
        arg.m_MemoryPoolSet = nullptr;
        arg.m_Flags = 0;
        arg.m_Name = "NowLoading";
        arg.m_Option = nullptr;
        arg.m_File = m_File;
        gfx::SceneObj* scene = gfx::g_Manager->m_Renderer->find<gfx::SceneObj>("fade_scene");
        gfx::models::DefaultObj* model = new gfx::models::DefaultObj(*scene->m_Manager, scene, arg);
        scene->addModel(model);
        m_Obj = model;
        SetModelTranslate(model, 860.0f, -440.0f, 100.0f);
        MarkLocatorChanged(model);
        m_Obj->m_AnimSet->play("Loading", 0, 0);
        if (m_Delay > 0.0f) {
            m_Obj->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        }
        m_IsShown = true;
    }
    // Shown once the delay has run out.
    if (m_Delay > 0.0f) {
        m_Delay -= sys::time::g_TimeManager->m_Timers[0].m_Rate;
        if (m_Delay <= 0.0f && m_Obj != nullptr) {
            m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
        }
    }
    return true;
}

/** Removes the model, its sounds and its file, and undoes what the fade changed in the renderer. */
FadeSubModel::~FadeSubModel() {
    if (m_SoundTarget != nullptr) {
        if (m_Sound.isValid()) {
            strcpy(m_SoundSignalName, m_Sound.Get<snd::SoundSignal>()->m_AddName);
            snd::g_Manager->ReleaseSoundSignal(m_Sound);
            m_Sound = snd::Handle();
        }
        if (m_Sound2.isValid()) {
            snd::g_Manager->ReleaseEffectSignal(m_Sound2);
            m_Sound2 = snd::Handle();
        }
        if (!m_Sound.isValid() && !m_Sound2.isValid()) {
            SoundSignalTarget* target = m_SoundTarget;
            m_SoundTarget = nullptr;
            delete target;
        }
    }
    if (m_Model != nullptr) {
        m_Model->destroy();
    }
    if (m_ModelFile != nullptr) {
        m_ModelFile->m_Manager->release(m_ModelFile);
    }
    // Back to the defaults the model fade changed.
    gfx::Manager* gfxManager = gfx::g_Manager;
    gfxManager->m_Renderer->m_StartDrawPriority = 224;
    if (gfx::FrameBuffer* frameBuffer = gfxManager->m_SceneFrameBuffer.get()) {
        frameBuffer->m_ClearColor[0] = 0.5f;
        frameBuffer->m_ClearColor[1] = 0.5f;
        frameBuffer->m_ClearColor[2] = 0.5f;
        frameBuffer->m_ClearColor[3] = 1.0f;
    }
    if (gfx::SceneObjOffscreen* offscreen = gfxManager->m_Renderer->find<gfx::SceneObjOffscreen>("offScreenScene")) {
        offscreen->m_OverwritesParams = false;
    }
    SoundSignalTarget* target = m_SoundTarget;
    m_SoundTarget = nullptr;
    delete target;
}

/** Keeps the model in its place, and ends the fade with the model's animation. */
bool FadeSubModel::exec() {
    if (!prepareModel()) {
        return true;
    }
    updateModel();
    gfx::models::DefaultObj* model = m_Model;
    // A fade with the vertex animation component ends with that component's animation.
    std::map<u16, gfx::ModelComponent*>::iterator it =
        model->m_Components.find(static_cast<u16>(gfx::VatComponent::KIND));
    if (it != model->m_Components.end() && it->second != nullptr) {
        gfx::VatComponent* component = static_cast<gfx::VatComponent*>(it->second);
        if (component->isEnd()) {
            m_IsEnd = true;
            if (gfx::CaptureImage* capture =
                    gfx::g_Manager->m_Renderer->find<gfx::CaptureImage>("CaptureImage")) {
                capture->m_HoldsCapture = false;
            }
            if (m_Type == FADE_TYPE_OUT) {
                m_IsFirstAnimEnded = true;
                return true;
            }
            return false;
        }
        return true;
    }
    if (model->m_AnimSet != nullptr) {
        gfx::anim::Anim* anim = model->m_AnimSet->m_Anims[0].get();
        if (anim == nullptr || anim->m_FrameCtrl == nullptr ||
            (anim->m_FrameCtrl->m_PlayPolicy == nn::g3d::PlayPolicy_Onetime &&
             anim->m_FrameCtrl->m_EndFrame <= anim->m_FrameCtrl->m_Frame)) {
            m_IsEnd = true;
            if (m_Type == FADE_TYPE_OUT && m_SecondAnim != nullptr) {
                if (!m_IsFirstAnimEnded) {
                    // A fade out with a second animation plays it once the first ends.
                    model->m_AnimSet->play(m_SecondAnim, 0, 0);
                    if (m_Sound.isValid()) {
                        snd::SoundSignal::StartAnime(m_Sound.Get<snd::SoundSignal>(), m_SoundTarget, m_SecondAnim, 0);
                    }
                    m_IsFirstAnimEnded = true;
                }
                return true;
            }
            return false;
        }
    }
    return true;
}

/**
 * Starts the model over as the fade `data`, its animation stretched to `msec` milliseconds unless that is 0.
 */
void FadeSubModel::start(const FadeData* data, s32 msec, math::Vec3 center) {
    m_TimeMs = msec;
    m_Name = data->m_Name;
    m_Type = GetFadeType(data->m_Type);
    m_Anim = data->m_Anim;
    m_SecondAnim = data->m_SecondAnim;
    m_IsEnd = false;
    reserved_bc = 0;
    m_FollowsMario = data->m_FollowsMario;
    m_Center = center;
    if (!m_FollowsMario) {
        gfx::models::DefaultObj* model = m_Model;
        SetModelTranslate(model, 0.0f, 0.0f, 0.0f);
        MarkLocatorChanged(model);
    } else {
        wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
        if (mario != nullptr) {
            math::Vec3 pos = GetMarioScreenPos(mario);
            gfx::models::DefaultObj* model = m_Model;
            SetModelTranslate(model, pos.get_x(), pos.get_y(), pos.get_z());
            MarkLocatorChanged(model);
        }
    }
    m_Model->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    if (m_IsKilled) {
        m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        m_IsKilled = false;
    }
    m_Model->m_AnimSet->play(m_Anim, 0, 0);
    if (m_Sound.isValid()) {
        snd::SoundSignal::StartAnime(m_Sound.Get<snd::SoundSignal>(), m_SoundTarget, m_Anim, 0);
    }
    // The animation is stretched over the fade's length.
    if (m_TimeMs != 0) {
        if (gfx::anim::Anim* anim = m_Model->m_AnimSet->m_Anims[0].get()) {
            f32 endFrame = anim->m_FrameCtrl != nullptr ? anim->m_FrameCtrl->m_EndFrame : 0.0f;
            anim->m_Speed = endFrame / (m_TimeMs / 16.666666f);
        }
    }
    exec();
}

/** Creates the fade's model in its scene, and what its materials need. */
void FadeSubModel::initModel() {
    gfx::models::DefaultObj::CreateArg arg;
    arg.m_MemoryPoolSet = nullptr;
    arg.m_Flags = 0;
    arg.m_Name = m_Name;
    arg.m_Option = nullptr;
    arg.m_File = m_ModelFile;
    gfx::SceneObj* scene = m_Scene;
    gfx::models::DefaultObj* model = new gfx::models::DefaultObj(*scene->m_Manager, scene, arg);
    scene->addModel(model);
    m_Model = model;
    model->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    if (m_IsKilled) {
        model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        m_IsKilled = false;
    }
    // The pipe fades ("dokan") show a picture of the screen, which the model's vertex animation moves.
    if (strncmp(m_Name, "OFF_dokan", 9) == 0) {
        gfx::OffscreenComponent* offscreen = gfx::FindComponent<gfx::OffscreenComponent>(model);
        gfx::VatComponent* vat = gfx::FindComponent<gfx::VatComponent>(model);
        if (offscreen != nullptr && vat != nullptr) {
            offscreen->m_BlendRate[0] = 1.0f;
            offscreen->m_BlendRateSet = true;
            if (gfx::SceneObjOffscreen* offscreenScene =
                    gfx::g_Manager->m_Renderer->find<gfx::SceneObjOffscreen>("offScreenScene")) {
                offscreenScene->m_OverwritesParams = true;
                offscreenScene->m_CameraNear = 300.0f;
                offscreenScene->m_CameraFar = 5000.0f;
                offscreenScene->m_UsesCameraParam = true;
            }
            if (gfx::CaptureImage* capture =
                    gfx::g_Manager->m_Renderer->find<gfx::CaptureImage>("CaptureImage")) {
                capture->m_IsCleared = true;
                capture->m_StackIndex = 0;
                capture->requestCapture(gfx::CaptureImage::COPY_TYPE_FULL);
                capture->m_CaptureIndex = 1;
                capture->m_HoldsCapture = true;
            }
            offscreen->setVisible(std::string(""), false);
            offscreen->setVisible(std::string(m_Anim), true);
            offscreen->setVisible(std::string("Evt_BG"), true);
            vat->m_Time = 0.0f;
            vat->m_IsPlaying = true;
            vat->m_Speed = 1.0f;
            vat->m_Frame = 0.0f;
            if (const FadeData* data = g_Manager->findData(m_Name)) {
                if (data->m_Se != nullptr) {
                    snd::se::Play("", data->m_Se, snd::Fade(0.0f), 0.0f, 1.0f);
                }
            }
            if (m_Type == FADE_TYPE_OUT) {
                if (gfx::FrameBuffer* fb = gfx::g_Manager->m_SceneFrameBuffer.get()) {
                    fb->m_ClearColor[0] = 0.0f;
                    fb->m_ClearColor[1] = 0.0f;
                    fb->m_ClearColor[2] = 0.0f;
                    fb->m_ClearColor[3] = 1.0f;
                }
            }
        }
    } else {
        if (m_SoundTarget == nullptr) {
            m_SoundTarget = new SoundSignalTarget(model);
        }
        if (!m_Sound.isValid()) {
            m_Sound = snd::g_Manager->CreateSoundSignal(sys::proc::Proc::m_Name, 8, 1);
            snd::SoundSignal::SetAddName(m_Sound.Get<snd::SoundSignal>(), m_SoundSignalName);
        }
        updateModel();
        m_Model->m_AnimSet->play(m_Anim, 0, 0);
        if (m_Sound.isValid()) {
            snd::SoundSignal::StartAnime(m_Sound.Get<snd::SoundSignal>(), m_SoundTarget, m_Anim, 0);
        }
        if (m_TimeMs > 0) {
            if (gfx::anim::Anim* anim = m_Model->m_AnimSet->m_Anims[0].get()) {
                f32 endFrame = anim->m_FrameCtrl != nullptr ? anim->m_FrameCtrl->m_EndFrame : 0.0f;
                anim->m_Speed = endFrame / (m_TimeMs / 16.666666f);
            }
        }
    }
    if (m_HasGfxFilter) {
        for (s32 i = 0; i < static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShapeCount(); i++) {
            m_Model->m_Shapes[i]->m_RenderCategory = gfx::RENDER_CATEGORY_EVENT_FILTER_MASK;
        }
        m_Model->m_SkipFrustumCulling = true;
    }
}

/** Places the model at its depth, or over Mario for a fade that follows him. */
void FadeSubModel::updateModel() {
    gfx::models::DefaultObj* model;
    if (!m_FollowsMario) {
        // The curtain fades ("maku") sit at their own depths; the others at 0.
        if (strcmp(m_Name, "OFF_d_maku_down") == 0) {
            model = m_Model;
            SetModelTranslate(model, 0.0f, 0.0f, 80.0f);
        } else if (strcmp(m_Name, "OFF_d_maku_up") != 0 && strncmp(m_Name, "OFF_d_maku", 10) == 0) {
            model = m_Model;
            if (m_Channel < CH_Cinema) {
                SetModelTranslate(model, 0.0f, 0.0f, 160.0f);
            } else {
                SetModelTranslate(model, 0.0f, 0.0f, -40.0f);
            }
        } else {
            model = m_Model;
            SetModelTranslate(model, 0.0f, 0.0f, 0.0f);
        }
    } else {
        wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
        if (mario == nullptr) {
            return;
        }
        math::Vec3 pos = GetMarioScreenPos(mario);
        model = m_Model;
        SetModelTranslate(model, pos.get_x(), pos.get_y(), pos.get_z());
        MarkLocatorChanged(model);
        return;
    }
    MarkLocatorChanged(model);
}

}  // namespace fade
