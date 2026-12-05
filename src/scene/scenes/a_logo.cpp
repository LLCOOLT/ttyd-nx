#include "scene/scenes/a_logo.h"

#include <string>

#include "fade/fade.h"
#include "fs/manager.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "nn/gfx/gfx_Nvn.h"
#include "math/math.h"
#include "nn/os/os_Tick.h"
#include "pouch/pouch.h"
#include "scene/manager.h"
#include "sys/proc/proc.h"
#include "sys/time/manager.h"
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

// Fades channel `ch` with `name` unless a fade was queued for it.
inline void RunFade(s32 ch, const char* name, s32 msec) {
    fade::g_Manager->runOrNext(ch, name, msec, math::Vec3());
}

// Whether the fade of channel `ch` has ended (no fade counts as ended).
inline bool IsFadeEnd(u32 ch) {
    fade::Fade* fade = fade::g_Manager->getFade(ch);
    return fade == nullptr || fade->isEnd();
}

// Shows the logo model `name` of `file` in the logo scene.
gfx::models::DefaultObj* CreateLogo(gfx::SceneObj* scene, const char* name, const fs::File* file) {
    gfx::models::DefaultObj::CreateArg arg;
    arg.m_Name = name;
    arg.m_File = file;
    arg.m_Option = nullptr;
    arg.m_Flags = 0;
    arg.m_MemoryPoolSet = nullptr;
    gfx::models::DefaultObj* logo = new gfx::models::DefaultObj(*scene->m_Manager, scene, arg);
    scene->addModel(logo);
    return logo;
}

// The frame step and the clock of the game timer.
inline f32 FrameRate() {
    return sys::time::g_TimeManager->m_Timers[1].m_Rate;
}
inline s64 TotalTicks() {
    return sys::time::g_TimeManager->m_Timers[1].m_TotalTicks;
}

}  // namespace

A_Logo::A_Logo(Manager* manager)
    : Scene(manager), m_Timer(0.0f), m_LoadStartTick(0), m_IsDemo(false), m_Started(false), m_Scene(nullptr),
      m_Camera(nullptr), m_LogoFiles(), m_Logos() {
    // The camera the logos are drawn with, 200 in front of the origin.
    {
        gfx::Camera::InitArg cameraArg;
        cameraArg.m_Name = "logo_camera";
        cameraArg.m_IsOrtho = true;
        cameraArg.m_FovyRad = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180 * 45.0f;
        cameraArg.m_Aspect = 16.0f / 9.0f;
        cameraArg.m_Left = -960.0f;
        cameraArg.m_Right = 960.0f;
        cameraArg.m_Near = 0.0f;
        cameraArg.m_Far = 500.0f;
        cameraArg.m_Bottom = -540.0f;
        cameraArg.m_Top = 540.0f;
        cameraArg.m_Unk2c = 0.0f;
        cameraArg.m_Scale = 1.0f;
        cameraArg.m_Memory = nullptr;
        gfx::Manager* gfxManager = gfx::g_Manager;
        gfx::Camera* camera = new gfx::Camera(gfxManager, cameraArg);
        gfxManager->addCamera(camera);
        m_Camera = camera;
    }
    gfx::cam::View* view = m_Camera->m_View;
    view->m_Eye = math::Vec3(0.0f, 0.0f, 200.0f);
    view->m_At = math::Vec3(0.0f, 0.0f, 0.0f);
    view->m_Up = math::Vec3(0.0f, 1.0f, 0.0f);
    view->m_TwistDeg = 0.0f;
    view->m_TwistRad = 0.0f;
    view->calcLookAt(false);

    // The scene the logos are drawn in.
    gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
    gfx::SceneObjOrthoClipZ* scene = new gfx::SceneObjOrthoClipZ(*renderer->m_Manager);
    renderer->add(scene, "logo_scene", 0xe8);
    m_Scene = scene;
    m_Scene->m_Camera = m_Camera;
    {
        std::shared_ptr<gfx::FrameBuffer> frameBuffer = gfx::g_Manager->m_SceneFrameBuffer;
        m_Scene->m_FrameBuffer = frameBuffer;
    }
    m_Scene->m_CollectMask = 0x3ff;
    m_Scene->m_Pass = 10;
    gfx::element::Manager* elementManager = m_Scene->m_ElementManager.get();
    elementManager->m_DepthTest = false;
    for (s32 i = 0; i < 3; i++) {
        pfnc_nvnDepthStencilStateSetDepthTestEnable(elementManager->m_DepthStencilStates[i].GetNvnDepthStencilState(), false);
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

// 0x71003fc464
Scene* A_Logo::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<A_Logo>(name, 0x32, manager);
}

// 0x71003fbb80
bool A_Logo::exec() {
    // Once the system's message data is ready, load the first messages: the title demo's when the
    // save's event is not the start ("STG0_00").
    // TODO: the three ready flags are those of the object at +0x28 of the manager at
    // 0x7100f0c848 (+0x260, +0x2a0, +0x2e0); the load is 0x7100304a78 on 0x7100f0c0d0.
    if (!m_Started) {
        std::string event = pouch::g_PouchData->configGswEvent;
        m_IsDemo = event != "STG0_00";
        // TODO: msg load (m_IsDemo ? "dmo_00" : "sys_03", true, 0, 0).
        m_Started = true;
    }
    f32 rate = FrameRate();
    // With the demo next, any button but the d-pad skips the logos.
    // TODO: the held buttons are the pouch's key state at 0x4a7c (wld::MakeKey).
    bool skip = m_IsDemo && (pouch::g_PouchData->buttonTrigger & 0xfff1) != 0;
    if (skip && m_Step <= STEP_IS_LOGO_WAIT && m_Step != STEP_IS_LOGO) {
        RunFade(5, "black_out", 500);
        m_Step = STEP_SKIP;
    }
    switch (m_Step) {
    case STEP_NINTENDO_LOGO:
        m_LogoFiles[0] = fs::g_Manager->open<fs::ResFile>("contents:/ui/demo/Nin_Logo.bfres", &fs::g_Memory);
        m_Logos[0] = CreateLogo(m_Scene, "NinLogo", m_LogoFiles[0]);
        RunFade(1, "black_in", 1000);
        m_Step = STEP_NINTENDO_LOGO_WAIT;
        m_Timer = LOGO_FRAMES;
        // fallthrough
    case STEP_NINTENDO_LOGO_WAIT:
        if (!IsFadeEnd(1)) {
            return true;
        }
        m_Timer -= rate;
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
        // TODO: waits for the first loaded font of gfx's list at +0x5a78 and for the message
        // manager's file (0x7100f0c400 +0x12b9, +0x12ba) first.
        wld::res::g_ResManager->loadCommon();
        m_Step = STEP_IS_LOGO;
        // fallthrough
    case STEP_IS_LOGO:
        if (nn::os::ConvertToTimeSpan(nn::os::Tick(TotalTicks() - m_LoadStartTick)).GetNanoSeconds() < 1000000000) {
            return true;
        }
        m_Logos[0]->m_HideFlags |= 1;
        m_LogoFiles[1] = fs::g_Manager->open<fs::ResFile>("contents:/ui/demo/IS_Logo.bfres", &fs::g_Memory);
        m_Logos[1] = CreateLogo(m_Scene, "IsLogo", m_LogoFiles[1]);
        RunFade(1, "black_in", 1000);
        m_Step = STEP_IS_LOGO_WAIT;
        m_Timer = LOGO_FRAMES;
        // fallthrough
    case STEP_IS_LOGO_WAIT:
        if (!IsFadeEnd(1)) {
            return true;
        }
        m_Timer -= rate;
        if (m_Timer > 0.0f) {
            return true;
        }
        RunFade(1, "black_out", 1000);
        m_Step = STEP_FADE_OUT;
        break;
    case STEP_SKIP:
        // TODO: waits for channel 5's fade and the messages, then clears channel 5 and fades
        // channel 1 out at once (0x710022f75c, 0x710022e794).
        if (!IsFadeEnd(5)) {
            return true;
        }
        fade::g_Manager->clear(5);
        fade::g_Manager->run(1, "black_out", 0, math::Vec3());
        m_Step = STEP_FADE_OUT;
        break;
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
    m_Timer -= rate;
    if (m_Timer > 0.0f) {
        return true;
    }
    // TODO: waits for the messages as STEP_SKIP does.
    if (m_IsDemo) {
        // The title demo: the field's dmo_00 through the "demo_title" link.
        // TODO: clears the byte at +0xc of the field manager (0x7100f0bf38).
        m_Manager->m_Params->set("mapId", "dmo_00");
        m_Manager->m_Params->set("linkId", "demo_title");
        m_Manager->m_NextLabel = "D_GamePlay";
    } else {
        m_Manager->m_NextLabel = "B_Title";
    }
    // TODO: the tail after the label (the scene change's flags at +0x88 on) is not traced.
    return true;
}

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
