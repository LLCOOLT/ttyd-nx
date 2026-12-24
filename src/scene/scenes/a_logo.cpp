// scene::scenes::A_Logo: shows the Nintendo and the Intelligent Systems logo while the common data loads, then goes on
// to the title or to its demo.

#include "scene/scenes/a_logo.h"

#include <algorithm>
#include <cstdio>
#include <string>

#include "as/context.h"
#include "as/script.h"
#include "as/manager.h"
#include "fade/fade.h"
#include "fs/manager.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "nn/gfx/gfx_Nvn.h"
#include "math/math.h"
#include "nn/os/os_Tick.h"
#include "pouch/pouch.h"
#include "save/manager.h"
#include "scene/manager.h"
#include "snd/gogo_s.h"
#include "snd/group_ctrl.h"
#include "sys/proc/proc.h"
#include "sys/time/manager.h"
#include "wld/fld/manager.h"
#include "wld/res/manager.h"

namespace scene {
namespace scenes {

namespace {

// The debug menu: label, scene to go to.
const char* s_Menu[] = {
    "起動メニューに戻る", "A_Boot",
    "*タイトルへ", "B_Title",
    "*客待ちデモへ", "D_GamePlay",
};

SceneEntry s_Entry = {"A_Logo", A_Logo::Create, s_Menu, 3, 4};

SceneRegistrar s_Registrar(&s_Entry);

// The frames each logo stays up.
const f32 LOGO_FRAMES = 70.0f;
// PouchData::buttonHold with any button, the d-pad included. Bits 1 to 3 are never set.
const s32 ANY_BUTTON = 0xfff1;

/** Fades channel `ch` with `name` unless a fade was queued for it. */
inline void RunFade(s32 ch, const char* name, s32 msec) {
    fade::g_Manager->runOrNext(ch, name, msec, math::Vec3());
}

/** Whether the fade of channel `ch` has ended (no fade counts as ended). */
inline bool IsFadeEnd(u32 ch) {
    fade::Fade* fade = fade::g_Manager->getFade(ch);
    return fade == nullptr || fade->isEnd();
}

/** Shows the logo model `name` of `file` in the logo scene, built from `arg`. */
gfx::models::DefaultObj* CreateLogo(gfx::models::DefaultObj::CreateArg& arg, gfx::SceneObj* scene, const char* name,
                                    const fs::File* file) {
    arg.m_MemoryPoolSet = nullptr;
    arg.m_File = file;
    arg.m_Option = nullptr;
    arg.m_Name = name;
    arg.m_Flags = 0;
    gfx::models::DefaultObj* logo = new gfx::models::DefaultObj(*scene->m_Manager, scene, arg);
    scene->addModel(logo);
    return logo;
}

/**
 * Turns the script manager's threaded build off once its current build is done; false while it
 * is still building.
 */
inline bool EndThreadBuild() {
    // Kept (possibly original): __builtin_expect: a hint that the build is mostly still running here.
    if (__builtin_expect(as::g_Manager->m_ThreadBuild, 1)) {
        if (__builtin_expect(as::g_Manager->m_Building, 1)) {
            return false;
        }
        as::g_Manager->m_ThreadBuild = false;
    }
    return true;
}

/** The length of this frame in the game's time, in frames. */
inline f32 FrameRate() {
    return sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate;
}
/** The game's time so far, in system ticks. */
inline s64 TotalTicks() {
    return sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_TotalTicks;
}

}  // namespace

A_Logo::A_Logo(Manager* manager)
    : Scene(manager), m_Timer(0.0f), m_LoadStartTick(0), m_IsDemo(false), m_Started(false), m_Scene(nullptr),
      m_Camera(nullptr), m_LogoFiles(), m_Logos() {
    // The camera the logos are drawn with, 200 in front of the origin.
    {
        gfx::Camera::InitArg cameraArg;
        cameraArg.m_FovyRad = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180 * 45.0f;
        cameraArg.m_Aspect = 16.0f / 9.0f;
        cameraArg.m_Right = 960.0f;
        cameraArg.reserved_2c = 0.0f;
        cameraArg.m_Left = -960.0f;
        cameraArg.m_Name = "logo_camera";
        cameraArg.m_Memory = nullptr;
        cameraArg.m_Scale = 1.0f;
        cameraArg.m_Bottom = -540.0f;
        cameraArg.m_Top = 540.0f;
        cameraArg.m_Near = 0.0f;
        cameraArg.m_Far = 500.0f;
        cameraArg.m_IsOrtho = true;
        gfx::Manager* gfxManager = gfx::g_Manager;
        gfx::Camera* camera = new gfx::Camera(gfxManager, cameraArg);
        gfxManager->addCamera(camera);
        m_Camera = camera;
    }
    gfx::cam::View* view = m_Camera->m_View;
    view->m_Up = math::Vec3(0.0f, 1.0f, 0.0f);
    view->m_At = math::Vec3(0.0f, 0.0f, 0.0f);
    view->m_Eye = math::Vec3(0.0f, 0.0f, 200.0f);
    view->calcLookAt(false);

    // The scene the logos are drawn in.
    gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
    gfx::SceneObjOrthoClipZ* scene = new gfx::SceneObjOrthoClipZ(*renderer->m_Manager);
    renderer->add(scene, "logo_scene", 0xe8);
    m_Scene = scene;
    scene->m_Camera = m_Camera;
    {
        std::shared_ptr<gfx::FrameBuffer> frameBuffer = gfx::g_Manager->m_SceneFrameBuffer;
        scene->m_FrameBuffer = frameBuffer;
    }
    m_Scene->m_CollectMask = gfx::element::COLLECT_ALL;
    m_Scene->m_Pass = gfx::COLLECT_TYPE_UNSORTED;
    gfx::element::Manager* elementManager = m_Scene->m_ElementManager.get();
    elementManager->m_DepthTest = false;
    for (s32 i = 0; i < 3; i++) {
        NVNdepthStencilState* state = elementManager->m_DepthStencilStates[i].GetNvnDepthStencilState();
        pfnc_nvnDepthStencilStateSetDepthTestEnable(state, false);
    }
    {
        gfx::SceneObj* target = m_Scene;
        target->m_UsesSharedTarget = true;
        target->m_DrawsAlone = false;
    }
    gfx::SceneObjOrthoClipZ* clipScene = static_cast<gfx::SceneObjOrthoClipZ*>(m_Scene);
    clipScene->m_ClipDepthMax = 100.0f;
    clipScene->m_ClipDepthMin = -300.0f;
    m_Scene->m_UpdateMode = gfx::RenderObj::UPDATE_MODE_NONE;

    // The screen starts dark.
    fade::g_Manager->clear(0);
    RunFade(1, "black_out", 0);
}

/** Creates the scene under the scene manager. */
Scene* A_Logo::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<A_Logo>(name, 0x32, manager);
}

/**
 * Shows one logo after the other and loads the common data between them, then waits for it and for the sounds. Then comes
 * the title, or the title demo once a game past the opening has been saved. With the demo next, a button skips to the
 * title.
 */
bool A_Logo::exec() {
    // Once the save system's tasks are idle, preload the first map's files: the title demo's
    // when the save's event is not the start ("STG0_00").
    if (!m_Started && save::g_Manager->m_Storage->m_Tasks->isIdle()) {
        m_IsDemo = std::string(pouch::g_PouchData->config.configGswEvent) != "STG0_00";
        fs::g_Manager->preLoad(m_IsDemo ? "dmo_00" : "sys_03", true, false, false);
        m_Started = true;
    }
    // With the demo next, any button skips the logos; the sticks do not.
    if (m_Step <= 6 && m_Step != STEP_IS_LOGO && m_IsDemo && (pouch::g_PouchData->buttonHold[0] & ANY_BUTTON) != 0) {
        RunFade(5, "black_out", 500);
        m_Step = STEP_SKIP;
    }
    switch (m_Step) {
    case STEP_NINTENDO_LOGO:
        {
            char path[128];
            std::snprintf(path, sizeof(path), "contents:/ui/demo/Nin_Logo.bfres");
            m_LogoFiles[0] = fs::g_Manager->openNow<fs::ResFile>(path, &fs::g_Memory);
            gfx::models::DefaultObj::CreateArg arg;
            m_Logos[0] = CreateLogo(arg, m_Scene, "NinLogo", m_LogoFiles[0]);
            RunFade(1, "black_in", 1000);
        }
        m_Step = STEP_NINTENDO_LOGO_WAIT;
        m_Timer = LOGO_FRAMES;
        // fallthrough
    case STEP_NINTENDO_LOGO_WAIT:
        if (!IsFadeEnd(1)) {
            return true;
        }
        m_Timer -= FrameRate();
        if (m_Timer > 0.0f) {
            return true;
        }
        RunFade(1, "black_out", 1000);
        m_Step = STEP_LOAD_COMMON;
        // fallthrough
    case STEP_LOAD_COMMON:
        if (!IsFadeEnd(1)) {
            return true;
        }
        m_LoadStartTick = TotalTicks();
        {
            const std::vector<gfx::TextureLibrary::Entry>& entries = gfx::g_Manager->m_TextureLibrary->m_Entries;
            if (entries.empty() || !std::all_of(entries.begin(), entries.end(),
                                                [](const gfx::TextureLibrary::Entry& e) { return e.m_IsLoaded; })) {
                return true;
            }
        }
        if (!as::g_Manager->m_ThreadBuild) {
            if (as::g_Manager->m_Building) {
                return true;
            }
            as::g_Manager->m_ThreadBuild = true;
        }
        wld::res::g_ResManager->loadCommon();
        m_Step = STEP_IS_LOGO;
        // fallthrough
    case STEP_IS_LOGO:
        if (nn::os::ConvertToTimeSpan(nn::os::Tick(TotalTicks() - m_LoadStartTick)).GetNanoSeconds() < 1000000000) {
            return true;
        }
        m_Logos[0]->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        {
            char path[128];
            std::snprintf(path, sizeof(path), "contents:/ui/demo/IS_Logo.bfres");
            m_LogoFiles[1] = fs::g_Manager->openNow<fs::ResFile>(path, &fs::g_Memory);
            gfx::models::DefaultObj::CreateArg arg;
            m_Logos[1] = CreateLogo(arg, m_Scene, "IsLogo", m_LogoFiles[1]);
            RunFade(1, "black_in", 1000);
        }
        m_Step = STEP_IS_LOGO_WAIT;
        m_Timer = LOGO_FRAMES;
        // fallthrough
    case STEP_IS_LOGO_WAIT:
        if (!IsFadeEnd(1)) {
            return true;
        }
        m_Timer -= FrameRate();
        if (m_Timer > 0.0f) {
            return true;
        }
        RunFade(1, "black_out", 1000);
        m_Step = STEP_FADE_OUT;
        break;
    case STEP_SKIP:
        if (!IsFadeEnd(5)) {
            return true;
        }
        if (!wld::res::g_ResManager->isLoaded()) {
            return true;
        }
        if (!snd::g_GogoS->m_GroupCtrl->IsLoaded()) {
            return true;
        }
        if (!EndThreadBuild()) {
            return true;
        }
        fade::g_Manager->clear(5);
        RunFade(1, "black_out", 0);
        // Skipping goes straight to the title.
        m_Manager->m_NextLabel = "*タイトルへ";
        m_Manager->m_ChangeRequest = true;
        pouch::g_PouchData->titleSeq = 0;
        return false;
    case STEP_FADE_OUT:
    case STEP_NEXT:
        break;
    default:
        return true;
    }
    if (m_Step == STEP_FADE_OUT) {
        if (!IsFadeEnd(1) || !m_Started) {
            return true;
        }
        if (!m_IsDemo) {
            m_Timer = 30.0f;
        }
        m_Step = STEP_NEXT;
    }
    m_Timer -= FrameRate();
    if (m_Timer > 0.0f) {
        return true;
    }
    if (!wld::res::g_ResManager->isLoaded()) {
        return true;
    }
    if (!snd::g_GogoS->m_GroupCtrl->IsLoaded()) {
        return true;
    }
    if (!EndThreadBuild()) {
        return true;
    }
    if (m_IsDemo) {
        // The title demo: the field's dmo_00 through the "demo_title" link.
        wld::fld::g_Manager->m_SceneMap = false;
        m_Manager->m_Params->set("mapId", "dmo_00");
        m_Manager->m_Params->set("linkId", "demo_title");
        m_Manager->m_NextLabel = "*客待ちデモへ";
        m_Manager->m_ChangeRequest = true;
        pouch::g_PouchData->titleSeq = 1;
    } else {
        m_Manager->m_NextLabel = "*タイトルへ";
        m_Manager->m_ChangeRequest = true;
        pouch::g_PouchData->titleSeq = 0;
    }
    return false;
}

/** Frees the logos and their files, and removes the camera and the scene. */
A_Logo::~A_Logo() {
    for (s32 i = 0; i < LOGO_COUNT; i++) {
        if (m_Logos[i] != nullptr) {
            m_Logos[i]->destroy();
        }
        if (m_LogoFiles[i] != nullptr) {
            m_LogoFiles[i]->m_Manager->release(m_LogoFiles[i]);
        }
    }
    m_Camera->m_Manager->removeCamera(m_Camera);
    gfx::g_Manager->m_Renderer->remove("logo_scene");
}

}  // namespace scenes
}  // namespace scene
