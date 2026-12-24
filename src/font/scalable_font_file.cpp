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

/** Frees a block of the glyph cache. */
void FreeMemory(void* ptr, void* userData) {
    if (ptr != nullptr) {
        mem::g_Manager->GetAllocator(0)->Free(ptr);
    }
}

/** Gives the glyph cache's texture slot back. */
void UnregisterTextureView(nn::gfx::DescriptorSlot* slot, const nn::gfx::TTextureView<nn::gfx::DefaultApi>& view,
                           void* userData) {
    s32 index = gfx::g_Manager->m_TexturePool.GetDescriptorSlotIndex(*slot);
    gfx::Manager* mgr = gfx::g_Manager;
    std::lock_guard<nn::os::Mutex> lock(mgr->m_DescriptorMutex);
    mgr->m_TextureSlotBits.release(index - mgr->m_TextureSlotBase);
}

/** Allocates a block for the glyph cache. */
void* AllocateMemory(size_t size, size_t alignment, void* userData) {
    return mem::g_Manager->Alloc(size, alignment, 0);
}

/** Gives the glyph cache's texture a slot in the texture descriptor pool. */
bool RegisterTextureView(nn::gfx::DescriptorSlot* slot, const nn::gfx::TTextureView<nn::gfx::DefaultApi>& view,
                         void* userData) {
    gfx::Manager* mgr = gfx::g_Manager;
    s32 index;
    {
        std::lock_guard<nn::os::Mutex> lock(mgr->m_DescriptorMutex);
        index = mgr->m_TextureSlotBits.acquire(mgr->m_TextureSlotBase);
    }
    nn::gfx::DescriptorPool& pool = gfx::g_Manager->m_TexturePool;
    pool.BeginUpdate();
    pool.SetTextureView(index, &view);
    pool.EndUpdate();
    pool.GetDescriptorSlot(slot, index);
    return true;
}

}  // namespace

/** Frees the glyph cache. */
ScalableFontFile::~ScalableFontFile() {
    if (getData() != nullptr && isFlag(fs::File::FLAG_REGISTERED)) {
        nn::gfx::TDevice<nn::gfx::DefaultApi>* device = gfx::g_Manager->getDevice();
        m_TextureCache.UnregisterTextureViewFromDescriptorPool(UnregisterTextureView, nullptr);
        m_TextureCache.Finalize(device, FreeMemory, nullptr);
    }
}

/** Once the file is read: makes the glyph cache, with a thread per free core, and the font on it. */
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
        case nn::settings::Language_Japanese:
            break;
        case nn::settings::Language_Chinese:
        case nn::settings::Language_SimplifiedChinese:
            arg->characterSet[0] = nn::font::TextureCache::InitArg::CHARACTER_SET_SIMPLIFIED_CHINESE;
            arg->disableBorder[0] = true;
            break;
        case nn::settings::Language_Korean:
            arg->characterSet[0] = nn::font::TextureCache::InitArg::CHARACTER_SET_KOREAN;
            break;
        case nn::settings::Language_Taiwanese:
        case nn::settings::Language_TraditionalChinese:
            arg->characterSet[0] = nn::font::TextureCache::InitArg::CHARACTER_SET_TRADITIONAL_CHINESE;
            break;
        default:
            arg->characterSet[0] = nn::font::TextureCache::InitArg::CHARACTER_SET_WESTERN;
            break;
        }
        const char* name = getName();
        // FAKE: the address is added up as an integer, with the length first.
        const char* end = reinterpret_cast<const char*>(strlen(name) + reinterpret_cast<uintptr_t>(name));
        if (strcmp(end - 4, ".ttf") == 0) {
            arg->fontFormat[0] = nn::font::TextureCache::InitArg::FONT_FORMAT_TTF;
        }
        if (strcmp(end - 4, ".otf") == 0) {
            arg->fontFormat[0] = nn::font::TextureCache::InitArg::FONT_FORMAT_OTF;
        }
        if (strcmp(end - 6, ".bfttf") == 0) {
            arg->fontFormat[0] = nn::font::TextureCache::InitArg::FONT_FORMAT_BFTTF;
        }
        if (strcmp(end - 6, ".bfotf") == 0) {
            arg->fontFormat[0] = nn::font::TextureCache::InitArg::FONT_FORMAT_BFOTF;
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
        case nn::settings::Language_Chinese:
        case nn::settings::Language_Korean:
        case nn::settings::Language_Taiwanese:
        case nn::settings::Language_SimplifiedChinese:
        case nn::settings::Language_TraditionalChinese:
            break;
        default:
            m_UsesLanguageFont = false;
            break;
        }
        onFlag(fs::File::FLAG_REGISTERED);
    }
    onFlag(fs::File::FLAG_READY);
}

/** The glyph cache's texture is read by the GPU. */
bool ScalableFontFile::_isGpuResource() {
    return true;
}

/** The font has to be set up after the file is read. */
bool ScalableFontFile::_needsSetup() {
    return true;
}

/** Keeps the baseline of the font, which nothing reads. */
void ScalableFontFile::setBaselinePos(s32 value) {
    m_BaselinePos = value;
}

/** The font the text writers use. */
nn::font::Font* ScalableFontFile::getFont() {
    return &m_Font;
}

/** Does nothing: a scalable font keeps all its characters. */
void ScalableFontFile::setCodeRange(s32 count, void* first, void* last) {}

/** Draws the characters of `text` into the glyph cache's texture, if the font is ready. */
void ScalableFontFile::registerText(const char* text, s32 length) {
    if (isFlag(fs::File::FLAG_READY) &&
        m_GlyphCache->RegisterGlyphsWithLength(text, -1, m_FontFace, m_LockGroup, length, m_NoPlot) > 0) {
        m_TextureCache.UpdateTextureCache();
        m_TextureCache.CompleteTextureCache();
    }
}

}  // namespace font
