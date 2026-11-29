// font::ScalableFontFile: a TrueType/OpenType font file (.ttf, .otf, .bfttf, .bfotf), rasterised
// into an nn::font::TextureCache and drawn as an nn::font::ScalableFont.

#include "font/font_file.h"

#include <string.h>

#include "gfx/manager.h"
#include "mem/manager.h"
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
    gfx::g_Manager->freeTextureSlot(*slot);
}

// 0x7100233d64
void* AllocateMemory(size_t size, size_t alignment, void* userData) {
    return mem::g_Manager->Alloc(size, alignment, 0);
}

// 0x7100233d80
bool RegisterTextureView(nn::gfx::DescriptorSlot* slot, const nn::gfx::TTextureView<nn::gfx::DefaultApi>& view,
                         void* userData) {
    gfx::g_Manager->allocTextureSlot(view, slot);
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
        // TODO: the init argument's fields are written by offset in the original: the allocator
        // (AllocateMemory), the texture size, the bit mask of the 64 font faces, the font data
        // (m_Data and m_Size), the per-language glyph set (a jump table on the language at
        // 0x710251c740: 2, 3, 6 or 7) and the format from GetFontFormat(getName()).
        nn::font::TextureCache::InitArg* arg = new nn::font::TextureCache::InitArg();
        arg->SetDefault();
        m_TextureCache.Initialize(device, arg, nullptr, 0, 0);
        m_TextureCache.RegisterTextureViewToDescriptorPool(RegisterTextureView, const_cast<char*>(getName()));
        delete arg;

        nn::font::ScalableFont::InitializeArg fontArg;
        fontArg.SetDefault();
        fontArg.textureCache = &m_TextureCache;
        fontArg.fontSize = 50;
        m_Font.Initialize(fontArg);
        if (!IsBorderLanguage(sys::g_Language)) {
            m_UsesLanguageFont = false;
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
