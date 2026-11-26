#include "fade/fade.h"

#include <algorithm>

#include "fs/manager.h"
#include "gfx/manager.h"
#include "nn/os/os_Tick.h"
#include "pouch/pouch.h"

namespace fade {

const f32 c_FillDepthField = 20.0f;
const f32 c_FillDepthSystem = -40.0f;
const f32 c_FillDepthCinema = -40.0f;
const f32 c_FillDepthSkip = -40.0f;

namespace {

// Creates a T(args...) as a child of the current process, named `name`, and adds it to the
// second run list (sys::proc::Manager::CreateChild for several arguments).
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

// Takes `proc` out of the process tree (its children stay with it).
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

FadeStandard::FadeStandard(u32 ch, const char* name, const FadeData* data, s32 msec,
                           math::Vec3 center)
    : Fade(ch, name), m_Sub(nullptr), m_SubName() {
    if (strcmp(data->m_Kind, "Color") == 0) {
        gfx::SceneObj* scene = gfx::g_Manager->m_Renderer->find<gfx::SceneObj>(data->m_Scene);
        const char* subName = data->m_Name;
        u32 type = GetFadeType(data->m_Type);
        const char* color = data->m_Anim;
        m_SubName = std::string("FadeSubColor") + std::to_string(ch);
        m_Sub = CreateChild<FadeSubColor>(m_SubName.c_str(), m_Priority - 1, scene, subName, type,
                                          msec, color, ch);
    } else if (strcmp(data->m_Kind, "Model") == 0) {
        gfx::SceneObj* scene = gfx::g_Manager->m_Renderer->find<gfx::SceneObj>(data->m_Scene);
        const char* file = data->m_File;
        const char* anim = data->m_Anim;
        const char* param = data->m_Param;
        bool flag = data->m_Flag;
        const char* subName = data->m_Name;
        u32 type = GetFadeType(data->m_Type);
        bool loadsAsync = data->m_LoadsAsync;
        m_SubName = std::string("FadeSubModel") + std::to_string(ch);
        m_Sub = CreateChild<FadeSubModel>(m_SubName.c_str(), m_Priority - 1, scene, subName, file,
                                          anim, param, type, ch, msec, flag, loadsAsync, center);
    }
}

// Runs the fade with a copy of `center`. FAKE: the copy is passed by value so it gets a slot of its
// own in each branch of runOrNext, as in main (clang 13 gives no lifetime markers to indirectly
// passed temporaries).
static inline void RunCopy(Manager* manager, u32 ch, const char* name, s32 msec, math::Vec3 center) {
    manager->run(ch, name, msec, center);
}

void Manager::runOrNext(s32 ch, const char* name, s32 msec, math::Vec3 center) {
    if (m_HasNextRun && m_NextRunChannel == ch) {
        RunCopy(this, ch, m_NextRunName.c_str(), m_NextRunMsec, center);
        m_HasNextRun = false;
    } else {
        RunCopy(this, ch, name, msec, center);
    }
}

void Manager::run(u32 ch, const char* name, s32 msec, __attribute__((noescape)) const math::Vec3& center) {
    const FadeData* data = findData(name);
    Fade* fade = m_Fades[ch];
    if (fade != nullptr) {
        math::Vec3 restartCenter = center;
        const FadeData* restart = g_Manager->findData(name);
        if (fade->getSub() != nullptr) {
            if (strcmp(restart->m_Kind, "Model") == 0) {
                if (strncmp(restart->m_Name, "OFF_dokan", 9) != 0) {
                    const char* file = fade->getSub()->getParam2();
                    if (file != nullptr && strcmp(restart->m_File, file) == 0) {
                        const char* scene = fade->getSub()->getName();
                        if (scene != nullptr && strcmp(restart->m_Scene, scene) == 0) {
                            goto restart;
                        }
                    }
                }
            } else if (fade->getSub()->getParam2() == nullptr) {
            restart:
                fade->getSub()->start(restart, msec, restartCenter);
                goto end;
            }
        }
        if (m_Fades[ch] != nullptr) {
            sys::proc::g_Manager->release(m_Fades[ch]);
        }
    }
    {
        FadeStandard* fade =
            CreateChild<FadeStandard>("FadeStandard", 0x26, ch, name, data, msec, center);
        m_Fades[ch] = fade;
        Unlink(fade);
    }
end:
    m_Fades[ch]->m_IsWaiting = GetFadeType(data->m_Type);
}

bool Manager::isBright() const {
    for (u32 ch = 0; ch < CHANNEL_COUNT; ch++) {
        if (!isBright(ch)) {
            return false;
        }
    }
    return true;
}

void Manager::clear(u32 ch) {
    if (m_Fades[ch] != nullptr) {
        if (m_Fades[ch]->getSub() != nullptr) {
            sys::proc::g_Manager->kill(m_Fades[ch]->getSub(), false, false);
        }
        sys::proc::g_Manager->release(m_Fades[ch]);
        m_Fades[ch] = nullptr;
    }
}

void Manager::setNextRun(s32 ch, const char* name, s32 msec) {
    m_NextRunChannel = ch;
    m_HasNextRun = true;
    m_NextRunName = std::string(name);
    m_NextRunMsec = msec;
    if (ch == 0) {
        pouch::PouchData* data = pouch::g_PouchData;
        const std::string nextRunName(name);
        data->nextRunName = nextRunName;
        data->nextRunMsec = msec;
    }
}

bool FadeStandard::exec() {
    if (m_IsWaiting != 0) {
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

bool FadeStandard::isEnd() {
    FadeSub* sub = m_Sub;
    if (sub == nullptr || sys::proc::g_Manager->find(m_SubName.c_str()) == nullptr ||
        !sub->IsLinked()) {
        return true;
    }
    return sub->isEnd();
}

FadeSub* FadeStandard::getSub() {
    return sys::proc::g_Manager->find(m_SubName.c_str()) != nullptr ? m_Sub : nullptr;
}

f32 FadeStandard::getTime() {
    if (isEnd()) {
        return 0.0f;
    }
    return m_Sub->getTime();
}

void FadeStandard::skip() {
    if (isEnd()) {
        return;
    }
    m_Sub->skip();
    sys::proc::g_Manager->kill(m_Sub, false, false);
    sys::proc::g_Manager->release(m_Sub);
}

bool FadeStandard::isSkipping() {
    if (isEnd()) {
        return false;
    }
    return m_Sub->skip();
}

void FadeStandard::setCenter(const f32* center) { m_Sub->setCenter(center); }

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

FadeSubColor::~FadeSubColor() { m_Obj->destroy(); }

bool FadeSubColor::exec() {
    nn::os::Tick elapsed = {sys::time::g_TimeManager->m_Timers[1].m_TotalTicks - m_StartTicks};
    s32 msec = nn::os::ConvertToTimeSpan(elapsed).GetMilliSeconds();
    f32 rate = 1.0f;
    if (m_TimeMs > 0) {
        rate = std::max(static_cast<f32>(msec) / m_TimeMs, 0.0f);
        if (rate > 1.0f) {
            rate = 1.0f;
        }
    }
    if (rate >= 1.0f) {
        if (m_Frame++ >= 1) {
            m_IsEnd = true;
        }
    }
    if (m_Type == FADE_TYPE_IN) {
        setAlpha(1.0f - rate);
    } else if (m_Type == FADE_TYPE_OUT) {
        setAlpha(rate);
    }
    m_Obj->m_Color = m_Color;
    return true;
}

bool FadeSubColor::isEnd() { return m_IsEnd; }

const char* FadeSubColor::getParam() { return m_Name; }

const char* FadeSubColor::getParam2() { return nullptr; }

const char* FadeSubColor::getName() { return m_Scene->m_Name; }

f32 FadeSubColor::getTime() { return m_TimeMs / (1000.0f / 60.0f); }

void FadeSubColor::start(const FadeData* data, s32 msec, math::Vec3 center) {
    m_Name = data->m_Name;
    m_Type = GetFadeType(data->m_Type);
    setColor(data->m_Anim);
    m_StartTicks = sys::time::g_TimeManager->m_Timers[1].m_TotalTicks;
    m_TimeMs = msec;
    m_Frame = 0;
    m_IsEnd = false;
    exec();
}

void FadeSubColor::finish() { m_IsEnd = true; }

bool FadeSubColor::skip() { return false; }

void FadeSubColor::setCenter(const f32* center) {}

void FadeSubColor::kill() {
    if (m_Obj != nullptr) {
        m_Obj->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    } else {
        m_IsKilled = true;
    }
}

bool FadeSubModel::isEnd() { return m_IsEnd; }

const char* FadeSubModel::getParam() { return m_Name; }

const char* FadeSubModel::getParam2() { return m_FileName; }

const char* FadeSubModel::getName() { return m_Scene->m_Name; }

f32 FadeSubModel::getTime() {
    if (isEnd()) {
        return 0.0f;
    }
    if (m_Model == nullptr) {
        return 0.0f;
    }
    gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[0];
    if (anim == nullptr || anim->m_FrameCtrl == nullptr) {
        return 0.0f;
    }
    return anim->m_FrameCtrl->m_EndFrame;
}

void FadeSubModel::finish() { m_IsEnd = true; }

bool FadeSubModel::skip() {
    if (m_Type == FADE_TYPE_IN) {
        return false;
    }
    if (m_Type == FADE_TYPE_OUT && m_IsSkipped) {
        return false;
    }
    return true;
}

void FadeSubModel::setCenter(const f32* center) {
    if (!prepareModel()) {
        return;
    }
    m_Center.set_x(center[0]);
    m_Center.set_y(center[1]);
    m_Center.set_z(center[2]);
    m_IsCenterSet = true;
}

void FadeSubModel::kill() {
    if (m_Model != nullptr) {
        m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    } else {
        m_IsKilled = true;
    }
}

}  // namespace fade
