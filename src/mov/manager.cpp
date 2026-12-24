// mov::Manager: the movies being played, the files loaded ahead for them and the characters they
// are drawn on; and the allocator of the movie library.

#include "mov/manager.h"

#include <string.h>

#include <algorithm>

#include "fs/file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "mem/manager.h"
#include "mov/movie_draw_obj.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/gfx/gfx_Texture.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"

namespace mov {

/** Describes a plane or colour texture of `width` x `height` in `format`. */
static nn::gfx::TextureInfo MovieTextureInfo(s32 width, s32 height, nn::gfx::ImageFormat format) {
    nn::gfx::TextureInfo info = {};
    info.SetDefault();
    info.SetWidth(width);
    info.SetHeight(height);
    info.SetImageFormat(format);
    info.SetArrayLength(1);
    return info;
}

/** `offset` aligned for a texture of `width` x `height` in `format`, plus the memory it needs. */
size_t AddTextureSize(size_t offset, s32 width, s32 height, nn::gfx::ImageFormat format) {
    size_t size;
    size_t alignment;
    nn::gfx::TextureInfo info = MovieTextureInfo(width, height, format);
    nn::gfx::Texture::CalculateMipDataSizeAndAlignment(&size, &alignment, &gfx::g_Manager->m_Device, info);
    return size + ((offset + alignment - 1) & -alignment);
}

/** The heap the movie library allocates from. */
static const s32 MOVIE_HEAP = 1;

/** Hands the movie library its allocator and the cores it may use. */
Manager::Manager() {
    movie::SetAllocator(MovieAllocate, MovieFree, MovieReallocate, nullptr);
    movie::SetCoreMask(nn::os::GetThreadAvailableCoreMask());
}

/** Stops the movies and releases the files. */
Manager::~Manager() {
    stopForExit();
}

/**
 * Stops the movies before the application exits: stops and deletes the movies, releases the preloaded files
 * and forgets the targets.
 */
void Manager::stopForExit() {
    for (std::unique_ptr<Movie>& movie : m_Movies) {
        movie->stop();
    }
    m_Movies.clear();
    for (std::map<std::string, fs::File*>::iterator it = m_Preloads.begin(); it != m_Preloads.end();
         ++it) {
        fs::File* file = it->second;
        file->m_Manager->release(file);
    }
    m_Preloads.clear();
    m_RenderingTargets.clear();
    m_Target = 0;
    m_TargetTexture = "";
}

/** Restarts the looping movies that have ended. */
bool Manager::exec() {
    for (std::unique_ptr<Movie>& entry : m_Movies) {
        Movie* movie = entry.get();
        if (movie->m_Param.m_Loop && (movie->m_DrawObj == nullptr || movie->m_DrawObj->m_IsDone) &&
            (movie->m_Sound == nullptr || movie->m_Sound->m_EndOfStream)) {
            movie->restart();
        }
    }
    return true;
}

/** Plays the movie at `path`, without its sound when `disableAudio` is set. */
void Manager::playback(const char* path, bool disableAudio) {
    std::unique_ptr<Movie> movie(new Movie());
    PlayParam param;
    param.m_HasTarget = !m_RenderingTargets.empty() || m_Target != 0;
    param.m_DisableAudio = disableAudio;
    param.m_RenderingTargets = m_RenderingTargets;
    param.m_Target = m_Target;
    param.m_TargetTexture = m_TargetTexture;
    movie->play(path, param);
    m_Movies.push_back(std::move(movie));
}

/** Creates a movie and plays the movie at `path` with `param`. */
void Manager::prepare(const char* path, const PlayParam& param) {
    std::unique_ptr<Movie> movie(new Movie());
    movie->play(path, param);
    m_Movies.push_back(std::move(movie));
}

/** Stops and releases the movie at `path`. */
void Manager::stop(const char* path) {
    for (std::unique_ptr<Movie>& movie : m_Movies) {
        if (movie->m_Path.compare(path) == 0) {
            movie->stop();
            m_Movies.erase(std::remove(m_Movies.begin(), m_Movies.end(), movie), m_Movies.end());
            return;
        }
    }
}

/** Starts loading the file of the movie at `path` ahead, unless it was asked for before. */
void Manager::preload(const char* path) {
    const std::map<std::string, fs::File*>& preloads = m_Preloads;
    if (preloads.find(path) != preloads.end()) {
        return;
    }
    fs::File* file = fs::g_Manager->open<fs::File>(path, &fs::g_Memory);
    m_Preloads[path] = file;
}

/** Whether the file `path`, loaded ahead, is ready. */
bool Manager::isReadyPreload(const char* path) {
    std::map<std::string, fs::File*>::iterator it = m_Preloads.find(path);
    if (it == m_Preloads.end()) {
        return false;
    }
    return it->second->isFlag(fs::File::FLAG_READY);
}

/** Whether every file loaded ahead is ready. */
bool Manager::isReadyPreloadAll() {
    for (std::map<std::string, fs::File*>::iterator it = m_Preloads.begin(); it != m_Preloads.end();
         ++it) {
        std::pair<std::string, fs::File*> entry = *it;
        if (!entry.second->isFlag(fs::File::FLAG_READY)) {
            return false;
        }
    }
    return true;
}

/** Shows the movies on the character `handle`, in place of its texture `texture`. */
void Manager::addRenderingTarget(wld::chr::ChrHandle handle, const char* texture) {
    if (std::find_if(m_RenderingTargets.begin(), m_RenderingTargets.end(),
                     [handle, texture](const RenderingTarget& target) {
                         return target.m_Chr.get() == handle.get() &&
                                target.m_Texture.compare(texture) == 0;
                     }) == m_RenderingTargets.end()) {
        m_RenderingTargets.emplace_back(wld::chr::ChrHandle(handle), texture);
    }
    for (std::unique_ptr<Movie>& movie : m_Movies) {
        movie->m_Param.m_RenderingTargets = m_RenderingTargets;
    }
}

/** Stops showing the movies on the character `handle`: its materials get their own texture `texture` back. */
void Manager::removeRenderingTarget(wld::chr::ChrHandle handle, const char* texture) {
    wld::chr::Chr* chr = handle.get();
    if (chr != nullptr) {
        nn::g3d::ModelObj* model =
            static_cast<nn::g3d::ModelObj*>(chr->m_ModelLoads.m_Model.get()->getObj()->getG3dModel());
        s32 materialCount = model->GetMaterialCount();
        for (s32 i = 0; i < materialCount; i++) {
            nn::g3d::MaterialObj* material = model->GetMaterial(i);
            s32 textureCount = material->GetResource()->GetTextureCount();
            for (s32 j = 0; j < textureCount; j++) {
                const nn::g3d::ResMaterial* res = material->GetResource();
                if (strcmp(texture, res->GetTextureName(j)) == 0) {
                    material->SetTexture(j, res->GetTexture(j));
                }
            }
        }
    }
    m_RenderingTargets.erase(
        std::remove_if(m_RenderingTargets.begin(), m_RenderingTargets.end(),
                       [handle, texture](const RenderingTarget& target) {
                           return target.m_Chr.get() == handle.get() &&
                                  target.m_Texture.compare(texture) == 0;
                       }),
        m_RenderingTargets.end());
    for (std::unique_ptr<Movie>& movie : m_Movies) {
        movie->m_Param.m_RenderingTargets = m_RenderingTargets;
    }
}

/** Allocates a block for the movie library. */
void* MovieAllocate(size_t size, size_t alignment, void* userData) {
    return mem::g_Manager->Alloc(size, alignment, MOVIE_HEAP);
}

/** Frees a block of the movie library. */
void MovieFree(void* p, void* userData) {
    if (p != nullptr) {
        mem::g_Manager->GetAllocator(MOVIE_HEAP)->Free(p);
    }
}

/** Changes the size of a block of the movie library. */
void* MovieReallocate(void* p, size_t size, void* userData) {
    if (p == nullptr) {
        return mem::g_Manager->Alloc(size, 0x10, 0);
    }
    return mem::g_Manager->GetAllocator(MOVIE_HEAP)->Reallocate(p, size);
}

}  // namespace mov
