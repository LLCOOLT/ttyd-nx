// gfx::util's texture-file and render-target helpers.

#include "gfx/util/texture.h"

#include <cstdio>
#include <cstring>
#include <algorithm>
#include <string>

#include "gfx/manager.h"
#include "gfx/texture.h"
#include "gfx/util/sampler.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/settings/settings_Language.h"

namespace sys {
/** include/script/game.h. */
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) nn::settings::Language g_Language;
extern __attribute__((visibility("hidden"))) nn::settings::LanguageCode g_LanguageCode;
}  // namespace sys

// NintendoWare g3d's external file lookup.
namespace nn {
namespace g3d {

/** The file embedded in the resource under `name`, null when there is none. */
ResExternalFile* ResFile::FindExternalFile(const char* name) {
    int index;
    if (m_pExternalFileDic == nullptr) {
        return nullptr;
    }
    index = m_pExternalFileDic->FindIndex(name);
    if (index == -1) {
        return nullptr;
    }
    return &m_pExternalFileArray[index];
}

}  // namespace g3d
}  // namespace nn

namespace gfx {
namespace util {

namespace {

/** The texture `name` of `file`, or a null reference when the file has none. */
inline bool FindFileTexture(nn::g3d::TextureRef* ref, nn::gfx::ResTextureFile* file, const char* name) {
    if (file == nullptr) {
        return false;
    }
    int index = file->GetTextureDic()->FindIndex(name);
    if (index == -1) {
        return false;
    }
    const nn::gfx::ResTexture* texture = file->GetResTexture(index);
    ref->pTextureView = texture->GetTextureView();
    ref->descriptorSlot = texture->GetUserDescriptorSlot();
    return true;
}

/**
 * The bind callback of a model file with one texture file (`userData`, or null): its texture, or the texture
 * library's.
 */
nn::g3d::TextureRef FindTextureRef(const char* name, void* userData) {
    nn::gfx::ResTextureFile* file = static_cast<nn::gfx::ResTextureFile*>(userData);
    if (file == nullptr) {
        return g_Manager->m_TextureLibrary->findTextureOrDefault(0, name);
    }
    int index = file->GetTextureDic()->FindIndex(name);
    if (index != -1) {
        const nn::gfx::ResTexture* texture = file->GetResTexture(index);
        nn::g3d::TextureRef ref;
        ref.pTextureView = texture->GetTextureView();
        ref.descriptorSlot = texture->GetUserDescriptorSlot();
        return ref;
    }
    return g_Manager->m_TextureLibrary->findTextureOrDefault(0, name);
}

/** The same with the model file's texture file and its language's (`userData` holds both). */
nn::g3d::TextureRef FindLocalizedTextureRef(const char* name, void* userData) {
    nn::gfx::ResTextureFile** files = static_cast<nn::gfx::ResTextureFile**>(userData);
    if (files == nullptr) {
        return g_Manager->m_TextureLibrary->findTextureOrDefault(0, name);
    }
    nn::gfx::ResTextureFile* file = files[0];
    int index = -1;
    if (file != nullptr) {
        index = file->GetTextureDic()->FindIndex(name);
    }
    if (index == -1) {
        file = files[1];
        if (file != nullptr) {
            index = file->GetTextureDic()->FindIndex(name);
        }
    }
    if (index != -1) {
        const nn::gfx::ResTexture* texture = file->GetResTexture(index);
        nn::g3d::TextureRef ref;
        ref.pTextureView = texture->GetTextureView();
        ref.descriptorSlot = texture->GetUserDescriptorSlot();
        return ref;
    }
    return g_Manager->m_TextureLibrary->findTextureOrDefault(0, name);
}

}  // namespace

/** Makes a loaded texture file ready for use and registers its textures. */
void InitializeTextureFile(nn::gfx::ResTextureFile* file) {
    file->Initialize(&g_Manager->m_Device);
    g_Manager->registerTextureFile(file);
}

/** Takes back what InitializeTextureFile did, before the file is freed. */
void FinalizeTextureFile(nn::gfx::ResTextureFile* file) {
    file->FinalizeEachPass(&g_Manager->m_Device);
    g_Manager->unregisterTextureFile(file);
}

/** A bone's name. */
// FAKE: the pointer is read as an integer and cast, as the SDK's BinPtr does: ResBone::GetName() reads a
// pointer, and its address is then formed a second time.
static inline const char* GetBoneName(const nn::g3d::ResBone* bone) {
    const uintptr_t name = *reinterpret_cast<const uintptr_t*>(bone);
    return reinterpret_cast<const nn::util::BinString*>(name)->chars;
}

/** Whether a bone name starts with "LANG" (the parent of the per-language bones). */
static inline bool IsLangBone(const char* name) {
    return name[0] == 'L' && name[1] == 'A' && name[2] == 'N' && name[3] == 'G';
}

/**
 * Sets up the texture files embedded in a model file ("<name>.bntx" and the language's "<name>.<lang>.bntx")
 * and binds the materials' textures to them, the texture library standing in for the names they lack.
 */
void InitializeResFileTextures(nn::g3d::ResFile* file) {
    char name[0x40] = {};
    char localizedName[0x40] = {};
    std::sprintf(name, "%s.bntx", file->GetName());
    nn::g3d::ResExternalFile* textures = file->FindExternalFile(name);
    std::sprintf(localizedName, "%s.%s.bntx", file->GetName(),
                 (sys::g_LanguageCode = nn::settings::LanguageCode::Make(sys::g_Language)).string);
    nn::g3d::ResExternalFile* localized = file->FindExternalFile(localizedName);
    file->SetUserPtr(localized);
    nn::gfx::ResTextureFile* textureFile = nullptr;
    if (textures != nullptr) {
        textureFile = nn::gfx::ResTextureFile::ResCast(textures->pData);
        InitializeTextureFile(textureFile);
    }
    nn::gfx::ResTextureFile* localizedFile = nullptr;
    if (localized != nullptr) {
        localizedFile = nn::gfx::ResTextureFile::ResCast(localized->pData);
        InitializeTextureFile(localizedFile);
    }
    if (textureFile != nullptr || localizedFile != nullptr) {
        nn::gfx::ResTextureFile* files[2] = {textureFile, localizedFile};
        file->BindTexture(FindLocalizedTextureRef, files);
    } else {
        file->BindTexture(FindTextureRef, nullptr);
    }
    if (file->GetModelCount() != 0) {
        nn::g3d::ResModel* model = static_cast<nn::g3d::ResModel*>(file->GetModelArray());
        const nn::g3d::ResDic* userDataDic = model->GetUserDataDic();
        if (userDataDic != nullptr && userDataDic->FindIndex("Lang") != -1 && model->GetUserDataArray() != nullptr) {
            sys::g_LanguageCode = nn::settings::LanguageCode::Make(sys::g_Language);
            std::string lang(sys::g_LanguageCode.string);
            for (char& ch : lang) {
                if (ch == '-') {
                    ch = '_';
                }
            }
            lang += "__";

            nn::g3d::ResSkeleton* skeleton = model->GetSkeleton();
            s32 boneCount = skeleton->GetBoneCount();
            for (s32 i = 0; i < boneCount; i++) {
                nn::g3d::ResBone* bone = skeleton->GetBone(i);
                s32 parentIndex = bone->GetParentIndex();
                if (parentIndex < boneCount && IsLangBone(skeleton->GetBone(parentIndex)->GetName())) {
                    std::string boneName(GetBoneName(bone));
                    // Whether the name starts with the language code and "__", compared in place: the
                    // name's data pointer is read before the length check and its dtor reuses it.
                    if (std::equal(lang.data(), lang.data() + lang.size(), boneName.data())) {
                        bone->SetFlag(bone->GetFlag() | 0x0f000000);
                        bone->SetScale(nn::util::Float3{1.0f, 1.0f, 1.0f});
                        bone->SetRotate(nn::util::Float4{0.0f, 0.0f, 0.0f, 1.0f});
                        bone->SetTranslate(nn::util::Float3{0.0f, 0.0f, 0.0f});
                    } else {
                        bone->SetFlag((bone->GetFlag() & ~0x0f000000) | 0x0d000000);
                        bone->SetScale(nn::util::Float3{0.0f, 0.0f, 0.0f});
                        bone->SetRotate(nn::util::Float4{0.0f, 0.0f, 0.0f, 1.0f});
                        bone->SetTranslate(nn::util::Float3{0.0f, 0.0f, 0.0f});
                    }
                }
            }
        }
    }
}

/** Finalizes those texture files (fs::ResFile's destructor). */
void FinalizeResFileTextures(nn::g3d::ResFile* file) {
    char name[0x40];
    std::sprintf(name, "%s.bntx", file->GetName());
    nn::g3d::ResExternalFile* textures = file->FindExternalFile(name);
    if (textures != nullptr) {
        FinalizeTextureFile(static_cast<nn::gfx::ResTextureFile*>(textures->pData));
    }
    nn::g3d::ResExternalFile* localized = static_cast<nn::g3d::ResExternalFile*>(file->GetUserPtr());
    if (localized != nullptr) {
        FinalizeTextureFile(static_cast<nn::gfx::ResTextureFile*>(localized->pData));
    }
}

/**
 * Copies the image of each texture of `src` into the texture of `dst` with its name, format and size, on a
 * command buffer of its own.
 */
void CopyTextureMemory(nn::gfx::ResTextureFile* dst, nn::gfx::ResTextureFile* src) {
    nn::gfx::Queue& queue = g_Manager->m_Queue;
    queue.Sync();
    CommandBuffer::InitArg arg;
    arg.m_Name = "CopyTextureMemory";
    arg.m_Type = 0;
    arg.m_CommandSize = 0x100000;
    arg.m_ControlSize = 0x1000;
    Manager* manager = g_Manager;
    CommandBuffer* buffer = new CommandBuffer(manager, arg);
    manager->addCommandBuffer(buffer);
    buffer->reset();
    buffer->current().Begin();
    s32 count = dst->GetTextureCount();
    for (s32 i = 0; i < count; i++) {
        nn::gfx::ResTexture* to = dst->GetResTexture(i);
        int index = src->FindTextureIndex(to->GetName());
        if (index < 0) {
            continue;
        }
        nn::gfx::ResTexture* from = src->GetResTexture(index);
        if (std::strcmp(from->GetName(), to->GetName()) != 0 || from->GetDataSize() != to->GetDataSize()) {
            continue;
        }
        const nn::gfx::TextureInfo& info = to->GetTextureInfo();
        const nn::gfx::TextureInfo& fromInfo = from->GetTextureInfo();
        if (fromInfo.GetImageFormat() != info.GetImageFormat() || fromInfo.GetImageStorageDimension() != info.GetImageStorageDimension() ||
            fromInfo.GetMipCount() != info.GetMipCount() ||
            fromInfo.GetSwizzle() != info.GetSwizzle()) {
            continue;
        }
        // Every mip level of every array layer, halving the size each level.
        for (s32 layer = 0; layer < info.GetArrayLength(); layer++) {
            s32 width = info.GetWidth();
            s32 height = info.GetHeight();
            for (s32 level = 0; level < info.GetMipCount(); level++) {
                nn::gfx::TextureCopyRegion region;
                region.SetDefault();
                region.SetWidth(width);
                region.SetHeight(height);
                region.SetDepth(info.GetDepth());
                region.SetMipLevel(level);
                region.SetArrayIndex(layer);
                region.SetArrayLength(info.GetArrayLength());
                buffer->current().CopyImage(to->GetTexture(), region.EditSubresource(), 0, 0, 0, from->GetTexture(), region);
                width >>= 1;
                height >>= 1;
            }
        }
    }
    buffer->current().End();
    queue.ExecuteCommand(&buffer->current(), nullptr);
    queue.Sync();
    g_Manager->destroyCommandBuffer(buffer);
}

/** Binds `texture` and `sampler` at every stage the program samples sampler `samplerIndex` in. */
void SetTextureAndSampler(nn::gfx::CommandBuffer* buffer, const nn::gfx::DescriptorSlot& texture,
                          const nn::gfx::DescriptorSlot& sampler, const nn::g3d::ResShaderProgram* program,
                          int samplerIndex) {
    s32 location = program->GetSamplerLocation(samplerIndex, nn::g3d::ResShaderProgram::Stage_Vertex);
    if (location != -1) {
        buffer->SetTextureAndSampler(location, nn::gfx::ShaderStage_Vertex, texture, sampler);
    }
    location = program->GetSamplerLocation(samplerIndex, nn::g3d::ResShaderProgram::Stage_Geometry);
    if (location != -1) {
        buffer->SetTextureAndSampler(location, nn::gfx::ShaderStage_Geometry, texture, sampler);
    }
    location = program->GetSamplerLocation(samplerIndex, nn::g3d::ResShaderProgram::Stage_Pixel);
    if (location != -1) {
        buffer->SetTextureAndSampler(location, nn::gfx::ShaderStage_Pixel, texture, sampler);
    }
    location = program->GetSamplerLocation(samplerIndex, nn::g3d::ResShaderProgram::Stage_Compute);
    if (location != -1) {
        buffer->SetTextureAndSampler(location, nn::gfx::ShaderStage_Compute, texture, sampler);
    }
}

/**
 * Makes `color` and `depth` (either may be null) the render targets; with `setViewport`, the viewport takes
 * the size of the first.
 */
void SetRenderTargets(CommandBuffer& buffer, ColorBuffer* color, DepthBuffer* depth, bool setViewport) {
    if (color == nullptr && depth == nullptr) {
        return;
    }
    const nn::gfx::ColorTargetView* colorView = color != nullptr ? &color->m_Targets[0] : nullptr;
    const nn::gfx::DepthStencilView* depthView = depth != nullptr ? &depth->m_Targets[0] : nullptr;
    const nn::gfx::ColorTargetView* views[1] = {colorView};
    s32 count = colorView != nullptr ? 1 : 0;
    nn::gfx::CommandBuffer& cmd = buffer.current();
    cmd.SetRenderTargets(count, views, depthView);
    if (setViewport) {
        Texture* target = color;
        // Kept (possibly original): branch hint.
        if (__builtin_expect(color == nullptr, 0)) {
            target = depth;
        }
        f32 width = target->m_Info->GetWidth();
        f32 height = target->m_Info->GetHeight();
        g_Manager->setViewport(buffer, width, height);
    }
}

/**
 * Draws a screen-filling triangle into `target`: `setup` gets the target's view first, then `source` is bound
 * with `sampler` at pixel slot 0.
 */
void DrawFullScreen(CommandBuffer& buffer, Texture* source, ColorBuffer* target, const Sampler& sampler,
                    std::function<void(CommandBuffer&, nn::gfx::ColorTargetView*)> setup) {
    nvnCommandBufferBarrier(buffer.currentNvn(),
                            NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    const nn::gfx::ColorTargetView* views[1] = {target->m_Targets.get()};
    setup(buffer, target->m_Targets.get());
    buffer.current().SetRenderTargets(1, views, nullptr);
    f32 width = target->m_Info->GetWidth();
    f32 height = target->m_Info->GetHeight();
    g_Manager->setViewport(buffer, width, height);
    if (source != nullptr) {
        s32 current = buffer.m_Current;
        nn::gfx::DescriptorSlot slot = source->getSlot();
        buffer.m_Buffers[current].SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, slot, sampler.m_Slot);
    }
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

}  // namespace util
}  // namespace gfx
