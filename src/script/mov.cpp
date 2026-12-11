// The script namespace `mov`: movie playback (webm files) and movie textures on characters.

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "fs/manager.h"
#include "mov/manager.h"
#include "mov/movie_draw_obj.h"
#include "script/game.h"

static void Setup() {
    as::Context::current()->done();
}

static void Unset() {
    as::Context::current()->done();
}

static bool Playback(const as::string& webm, bool disableAudio) {
    std::string path = std::string("contents:/movie/") + webm.c_str() + std::string(".webm");
    bool exists = fs::g_Manager->exists(path.c_str());
    if (exists) {
        mov::g_Manager->playback(path.c_str(), disableAudio);
    }
    as::Context::current()->done();
    return exists;
}

// 0x7100869750
static bool IsPlaying() {
    std::vector<std::unique_ptr<mov::Movie>>& movies = mov::g_Manager->m_Movies;
    bool playing = std::any_of(movies.begin(), movies.end(),
                               [](const std::unique_ptr<mov::Movie>& movie) {
        mov::MovieDrawObj* draw = movie->m_DrawObj;
        if (draw != nullptr && !draw->m_IsDone) {
            return true;
        }
        mov::MovieSound* sound = movie->m_Sound.get();
        return sound != nullptr && !sound->m_EndOfStream;
    });
    as::Context::current()->done();
    return playing;
}

static void Stop() {
    mov::Manager* manager = mov::g_Manager;
    for (std::unique_ptr<mov::Movie>& movie : manager->m_Movies) {
        movie->stop();
    }
    manager->m_Movies.clear();
    as::Context::current()->done();
}

static void SetTarget(u64& work, const as::string& textureName) {
    mov::g_Manager->setTarget(work, textureName.c_str());
    as::Context::current()->done();
}

static void AddRenderingTarget(wld::chr::ChrHandle handle, const as::string& textureName) {
    mov::g_Manager->addRenderingTarget(handle, textureName.c_str());
    as::Context::current()->done();
}

static void RemoveRenderingTarget(wld::chr::ChrHandle handle, const as::string& textureName) {
    mov::g_Manager->removeRenderingTarget(handle, textureName.c_str());
    as::Context::current()->done();
}

// 0x7100869c80
static void Prepare(const as::string& webm, bool chromakeyMask) {
    std::string path = std::string("contents:/movie/") + webm.c_str() + std::string(".webm");
    mov::PlayParam param;
    param.m_Flag5 = true;
    param.m_ChromakeyMask = chromakeyMask;
    mov::g_Manager->prepare(path.c_str(), param);
    as::Context::current()->done();
}

// 0x7100869fa0
static void PrepareBackground(const as::string& webm) {
    std::string path = std::string("contents:/movie/") + webm.c_str() + std::string(".webm");
    mov::PlayParam param;
    param.m_Flag5 = true;
    param.m_HasTarget = true;
    param.m_Background = true;
    mov::g_Manager->prepare(path.c_str(), param);
    as::Context::current()->done();
}

// 0x710086a2b0
static void Start(const as::string& webm) {
    std::string path = std::string("contents:/movie/") + webm.c_str() + std::string(".webm");
    mov::Manager* manager = mov::g_Manager;
    const char* name = path.c_str();
    for (std::unique_ptr<mov::Movie>& movie : manager->m_Movies) {
        if (movie->m_Path.compare(name) == 0) {
            movie->m_Held = false;
        }
    }
    as::Context::current()->done();
}

static void Stop(const as::string& webm) {
    std::string path = std::string("contents:/movie/") + webm.c_str() + std::string(".webm");
    mov::g_Manager->stop(path.c_str());
    as::Context::current()->done();
}

// 0x710086a760
static void StartAndPause(const as::string& webm) {
    std::string path = std::string("contents:/movie/") + webm.c_str() + std::string(".webm");
    mov::Manager* manager = mov::g_Manager;
    const char* name = path.c_str();
    for (std::unique_ptr<mov::Movie>& entry : manager->m_Movies) {
        if (entry->m_Path.compare(name) == 0) {
            mov::Movie* movie = entry.get();
            movie->m_Held = false;
            movie->m_Paused = true;
        }
    }
    as::Context::current()->done();
}

// 0x710086a9e0
static void Restart(const as::string& webm) {
    std::string path = std::string("contents:/movie/") + webm.c_str() + std::string(".webm");
    mov::Manager* manager = mov::g_Manager;
    const char* name = path.c_str();
    for (std::unique_ptr<mov::Movie>& movie : manager->m_Movies) {
        if (movie->m_Path.compare(name) == 0) {
            movie->m_Paused = false;
        }
    }
    as::Context::current()->done();
}

// 0x710086ac50
static bool CanStartRendering(const as::string& webm) {
    std::string path = std::string("contents:/movie/") + webm.c_str() + std::string(".webm");
    mov::Manager* manager = mov::g_Manager;
    const char* name = path.c_str();
    bool can = false;
    for (std::unique_ptr<mov::Movie>& movie : manager->m_Movies) {
        if (movie->m_Path.compare(name) == 0) {
            mov::MovieDrawObj* draw = movie->m_DrawObj;
            if (draw != nullptr) {
                can = draw->m_ShownIndex >= 0;
            }
            break;
        }
    }
    as::Context::current()->done();
    return can;
}

static void Preload(const as::string& webm) {
    std::string path = std::string("contents:/movie/") + webm.c_str() + std::string(".webm");
    mov::g_Manager->preload(path.c_str());
    as::Context::current()->done();
}

// 0x710086b110
static bool isReadyPreload(const as::string& webm) {
    std::string path = std::string("contents:/movie/") + webm.c_str() + std::string(".webm");
    bool ready = mov::g_Manager->isReadyPreload(path.c_str());
    as::Context::current()->done();
    return ready;
}

static bool isReadyPreloadAll() {
    bool ready = mov::g_Manager->isReadyPreloadAll();
    as::Context::current()->done();
    return ready;
}

static void SetVolume(f32 vol) {
    for (std::unique_ptr<mov::Movie>& movie : mov::g_Manager->m_Movies) {
        movie->m_Volume = std::fmax(vol, 0.0f);
    }
    as::Context::current()->done();
}

// The script API.
static as::RegisterGlobalFunction s_Setup("mov", asFUNCTION(Setup), "void Setup()");
static as::RegisterGlobalFunction s_Unset("mov", asFUNCTION(Unset), "void Unset()");
static as::RegisterGlobalFunction s_Playback("mov", asFUNCTION(Playback), "bool Playback(const string &webm, bool disable_audio)");
static as::RegisterGlobalFunction s_IsPlaying("mov", asFUNCTION(IsPlaying), "bool IsPlaying()");
static as::RegisterGlobalFunction s_Stop("mov", asFUNCTIONPR(Stop, (), void), "void Stop()");
static as::RegisterGlobalFunction s_SetTarget("mov", asFUNCTION(SetTarget), "void SetTarget(as_u64& work, const string& texture_name)");
static as::RegisterGlobalFunction s_AddRenderingTarget("mov", asFUNCTION(AddRenderingTarget), "void AddRenderingTarget(chr::Handle handle, const string& texture_name)");
static as::RegisterGlobalFunction s_RemoveRenderingTarget("mov", asFUNCTION(RemoveRenderingTarget), "void RemoveRenderingTarget(chr::Handle handle, const string& texture_name)");
static as::RegisterGlobalFunction s_Prepare("mov", asFUNCTION(Prepare), "void Prepare(const string& webm, bool chromakey_mask)");
static as::RegisterGlobalFunction s_PrepareBackground("mov", asFUNCTION(PrepareBackground), "void PrepareBackground(const string &webm)");
static as::RegisterGlobalFunction s_Start("mov", asFUNCTION(Start), "void Start(const string& webm)");
static as::RegisterGlobalFunction s_Stop2("mov", asFUNCTIONPR(Stop, (const as::string&), void), "void Stop(const string& webm)");
static as::RegisterGlobalFunction s_StartAndPause("mov", asFUNCTION(StartAndPause), "void StartAndPause(const string& webm)");
static as::RegisterGlobalFunction s_Restart("mov", asFUNCTION(Restart), "void Restart(const string& webm)");
static as::RegisterGlobalFunction s_CanStartRendering("mov", asFUNCTION(CanStartRendering), "bool CanStartRendering(const string& webm)");
static as::RegisterGlobalFunction s_Preload("mov", asFUNCTION(Preload), "void Preload(const string& webm)");
static as::RegisterGlobalFunction s_isReadyPreload("mov", asFUNCTION(isReadyPreload), "bool isReadyPreload(const string& webm)");
static as::RegisterGlobalFunction s_isReadyPreloadAll("mov", asFUNCTION(isReadyPreloadAll), "bool isReadyPreloadAll()");
static as::RegisterGlobalFunction s_SetVolume("mov", asFUNCTION(SetVolume), "void SetVolume(float vol)");
