// font::BitmapFontFile: a .bffnt font file, set up as an nn::font::ResFont whose textures get slots
// in gfx::Manager's texture descriptor pool.

#include "font/font_file.h"

#include "gfx/manager.h"

namespace font {

namespace {

// 0x7100233714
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

// 0x7100233690
void UnregisterTextureView(nn::gfx::DescriptorSlot* slot, const nn::gfx::TTextureView<nn::gfx::DefaultApi>& view,
                           void* userData) {
    s32 index = gfx::g_Manager->m_TexturePool.GetDescriptorSlotIndex(*slot);
    gfx::Manager* mgr = gfx::g_Manager;
    std::lock_guard<nn::os::Mutex> lock(mgr->m_DescriptorMutex);
    mgr->m_TextureSlotBits.release(index - mgr->m_TextureSlotBase);
}

}  // namespace

// 0x71002332cc (deleting: 0x7100233354)
BitmapFontFile::~BitmapFontFile() {
    if (getData() != nullptr && isFlag(fs::File::FLAG_REGISTERED)) {
        nn::gfx::TDevice<nn::gfx::DefaultApi>* device = gfx::g_Manager->getDevice();
        m_Font.UnregisterTextureViewFromDescriptorPool(UnregisterTextureView, nullptr);
        m_Font.RemoveResource(device);
        m_Font.Finalize(device);
    }
}

// 0x7100233404
void BitmapFontFile::_setupTask() {
    if (getData() != nullptr && !isFlag(fs::File::FLAG_DISCARD | fs::File::FLAG_REGISTERED)) {
        m_Font.SetResource(gfx::g_Manager->getDevice(), getData(), nullptr, 0, 0);
        m_Font.RegisterTextureViewToDescriptorPool(RegisterTextureView, const_cast<char*>(getName()));
        onFlag(fs::File::FLAG_REGISTERED);
    }
    onFlag(fs::File::FLAG_READY);
}

// 0x71002334bc
bool BitmapFontFile::_isGpuResource() { return true; }

// 0x71002334c4
bool BitmapFontFile::_needsSetup() { return true; }

// 0x71002334cc
void BitmapFontFile::setParameter(s32 value) { m_Font.m_LineFeed = value; }

// 0x71002334d4
nn::font::Font* BitmapFontFile::getFont() { return &m_Font; }

// 0x71002334dc
void BitmapFontFile::getGlyph(s32 code, void* glyph, void* info) {
    static_cast<nn::font::ResFont*>(getFont())->GetGlyphInfo(code, glyph, info);
}

// 0x7100233520
void BitmapFontFile::registerText(const char* text, s32 length) {}

// 0x7100233664
int _ResFont::GetLineFeed() const {
    if (m_LineFeed > 0) {
        return m_LineFeed;
    }
    return ResFontBase::GetLineFeed();
}

}  // namespace font

// 0x7100233608: _ResFont's deleting destructor, from the inline destructor in font/font_file.h.
