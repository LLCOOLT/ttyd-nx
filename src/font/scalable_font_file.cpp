// font::ScalableFontFile: a TrueType/OpenType font file (.ttf, .otf, .bfttf, .bfotf), rasterised
// into an nn::font::TextureCache and drawn as an nn::font::ScalableFont.

#include "font/font_file.h"

#include <string.h>

#include "gfx/manager.h"
#include "mem/manager.h"
#include "nn/os/os_Thread.h"
#include "script/game.h"

namespace font {

namespace {

// 0x7100233cb0
void FreeMemory(void* ptr, void* userData) {
    if (ptr != nullptr) {
        mem::g_Manager->GetAllocator(0)->Free(ptr);
    }
}

// 0x7100233ce0
void UnregisterTextureView(nn::gfx::DescriptorSlot* slot, const nn::gfx::TTextureView<nn::gfx::DefaultApi>& view,
                           void* userData) {
    s32 index = gfx::g_Manager->m_TexturePool.GetDescriptorSlotIndex(*slot);
    gfx::Manager* mgr = gfx::g_Manager;
    std::lock_guard<nn::os::Mutex> lock(mgr->m_DescriptorMutex);
    mgr->m_TextureSlotBits.release(index - mgr->m_TextureSlotBase);
}

// 0x7100233d64
void* AllocateMemory(size_t size, size_t alignment, void* userData) {
    return mem::g_Manager->Alloc(size, alignment, 0);
}

// 0x7100233d80
bool RegisterTextureView(nn::gfx::DescriptorSlot* slot, const nn::gfx::TTextureView<nn::gfx::DefaultApi>& view,
                         void* userData) {
    gfx::Manager* mgr = gfx::g_Manager;
    s32 index;
    {
        std::lock_guard<nn::os::Mutex> lock(mgr->m_DescriptorMutex);
        s32 bit = 0;
        s32 count = mgr->m_TextureSlotBits.m_Count;
        u64* words = mgr->m_TextureSlotBits.m_Words;
        for (s32 i = 0; i < count; i++) {
            u64 mask = 1ull << (i & 63);
            if ((words[i >> 6] & mask) == 0) {
                words[i >> 6] |= mask;
                bit = i;
                break;
            }
        }
        index = mgr->m_TextureSlotBase + bit;
    }
    nn::gfx::DescriptorPool& pool = gfx::g_Manager->m_TexturePool;
    pool.BeginUpdate();
    pool.SetTextureView(index, &view);
    pool.EndUpdate();
    pool.GetDescriptorSlot(slot, index);
    return true;
}

// The font face the texture cache renders for a font file name, by its extension.
inline u32 GetFontFormat(const char* name) {
    const char* end = name + strlen(name);
    u32 format = 0;
    if (strcmp(end - 4, ".ttf") == 0) {
        format = 0;
    }
    if (strcmp(end - 4, ".otf") == 0) {
        format = 1;
    }
    if (strcmp(end - 6, ".bfttf") == 0) {
        format = 2;
    }
    if (strcmp(end - 6, ".bfotf") == 0) {
        format = 3;
    }
    return format;
}

// The languages whose scalable fonts draw borders (nn::settings::Language 6, 7, 11, 15, 16).
inline bool IsBorderLanguage(u32 language) { return language <= 0x10 && ((1u << language) & 0x188c0) != 0; }

}  // namespace

// 0x7100233828 (deleting: 0x71002338f4)
ScalableFontFile::~ScalableFontFile() {
    if (getData() != nullptr && isFlag(fs::File::FLAG_REGISTERED)) {
        nn::gfx::TDevice<nn::gfx::DefaultApi>* device = gfx::g_Manager->getDevice();
        m_TextureCache.UnregisterTextureViewFromDescriptorPool(UnregisterTextureView, nullptr);
        m_TextureCache.Finalize(device, FreeMemory, nullptr);
    }
}

// 0x7100233938
void ScalableFontFile::_setupTask() {
    if (getData() != nullptr && !isFlag(fs::File::FLAG_DISCARD | fs::File::FLAG_REGISTERED)) {
        nn::gfx::TDevice<nn::gfx::DefaultApi>* device = gfx::g_Manager->getDevice();
        nn::font::TextureCache::InitArg* arg = new nn::font::TextureCache::InitArg();
        arg->SetDefault();
        arg->allocate = AllocateMemory;
        arg->threadCount = 0;
        u64 coreMask = nn::os::GetThreadAvailableCoreMask();
        for (s32 i = 0; i < 64; i++) {
            if ((coreMask >> i) & 1) {
                arg->threadCount++;
            }
        }
        arg->useMultiThread = true;
        arg->fontData[0] = getData();
        arg->fontDataSize[0] = getSize();
        switch (static_cast<s32>(sys::g_Language)) {
        case 0:
            break;
        case 6:
        case 15:
            arg->characterSet[0] = 2;
            arg->disableBorder[0] = true;
            break;
        case 7:
            arg->characterSet[0] = 7;
            break;
        case 11:
        case 16:
            arg->characterSet[0] = 6;
            break;
        default:
            arg->characterSet[0] = 3;
            break;
        }
        const char* name = getName();
        // FAKE: ptrtoint + add with length on the left to match `add x26, x0, x22`.
        const char* end = reinterpret_cast<const char*>(strlen(name) + reinterpret_cast<uintptr_t>(name));
        if (strcmp(end - 4, ".ttf") == 0) {
            arg->fontFormat[0] = 0;
        }
        if (strcmp(end - 4, ".otf") == 0) {
            arg->fontFormat[0] = 1;
        }
        if (strcmp(end - 6, ".bfttf") == 0) {
            arg->fontFormat[0] = 2;
        }
        if (strcmp(end - 6, ".bfotf") == 0) {
            arg->fontFormat[0] = 3;
        }
        m_TextureCache.Initialize(device, arg, nullptr, 0, 0);
        m_TextureCache.RegisterTextureViewToDescriptorPool(RegisterTextureView, const_cast<char*>(getName()));
        delete arg;

        nn::font::ScalableFont::InitializeArg fontArg;
        fontArg.SetDefault();
        fontArg.textureCache = &m_TextureCache;
        fontArg.fontSize = 50;
        m_Font.Initialize(fontArg);
        switch (static_cast<s32>(sys::g_Language)) {
        case 6:
        case 7:
        case 11:
        case 15:
        case 16:
            break;
        default:
            m_UsesLanguageFont = false;
            break;
        }
        onFlag(fs::File::FLAG_REGISTERED);
    }
    onFlag(fs::File::FLAG_READY);
}

// 0x7100233c20
bool ScalableFontFile::_isGpuResource() { return true; }

// 0x7100233c28
bool ScalableFontFile::_needsSetup() { return true; }

// 0x7100233c30
void ScalableFontFile::setParameter(s32 value) { m_Parameter = value; }

// 0x7100233c38
nn::font::Font* ScalableFontFile::getFont() { return &m_Font; }

// 0x7100233534
void ScalableFontFile::getGlyph(s32 code, void* glyph, void* info) {}

// 0x7100233c44
void ScalableFontFile::registerText(const char* text, s32 length) {
    if (isFlag(fs::File::FLAG_READY) &&
        m_GlyphCache->RegisterGlyphsWithLength(text, -1, m_FontFace, m_LockGroup, length, m_NoPlot) > 0) {
        m_TextureCache.UpdateTextureCache();
        m_TextureCache.CompleteTextureCache();
    }
}

}  // namespace font
