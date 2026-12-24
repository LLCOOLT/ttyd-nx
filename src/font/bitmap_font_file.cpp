// font::BitmapFontFile: a .bffnt font file, set up as an nn::font::ResFont whose textures get slots
// in gfx::Manager's texture descriptor pool.

#include "font/font_file.h"

#include "gfx/manager.h"

namespace font {

namespace {

/** Gives a font texture a slot in the texture descriptor pool. */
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

/** Gives a font texture's slot back. */
void UnregisterTextureView(nn::gfx::DescriptorSlot* slot, const nn::gfx::TTextureView<nn::gfx::DefaultApi>& view,
                           void* userData) {
    s32 index = gfx::g_Manager->m_TexturePool.GetDescriptorSlotIndex(*slot);
    gfx::Manager* mgr = gfx::g_Manager;
    std::lock_guard<nn::os::Mutex> lock(mgr->m_DescriptorMutex);
    mgr->m_TextureSlotBits.release(index - mgr->m_TextureSlotBase);
}

}  // namespace

/** Gives the textures' slots back and takes the font apart. */
BitmapFontFile::~BitmapFontFile() {
    if (getData() != nullptr && isFlag(fs::File::FLAG_REGISTERED)) {
        nn::gfx::TDevice<nn::gfx::DefaultApi>* device = gfx::g_Manager->getDevice();
        m_Font.UnregisterTextureViewFromDescriptorPool(UnregisterTextureView, nullptr);
        m_Font.RemoveResource(device);
        m_Font.Finalize(device);
    }
}

/** Once the file is read: sets the font up and gives its textures their slots. */
void BitmapFontFile::_setupTask() {
    if (getData() != nullptr && !isFlag(fs::File::FLAG_DISCARD | fs::File::FLAG_REGISTERED)) {
        m_Font.SetResource(gfx::g_Manager->getDevice(), getData(), nullptr, 0, 0);
        m_Font.RegisterTextureViewToDescriptorPool(RegisterTextureView, const_cast<char*>(getName()));
        onFlag(fs::File::FLAG_REGISTERED);
    }
    onFlag(fs::File::FLAG_READY);
}

/** The file's textures are read by the GPU. */
bool BitmapFontFile::_isGpuResource() {
    return true;
}

/** The font has to be set up after the file is read. */
bool BitmapFontFile::_needsSetup() {
    return true;
}

/** Sets the baseline of the font. */
void BitmapFontFile::setBaselinePos(s32 value) {
    m_Font.m_BaselinePos = value;
}

/** The font in the file. */
nn::font::Font* BitmapFontFile::getFont() {
    return &m_Font;
}

/** Limits the font to `count` ranges of characters, from `first[i]` to `last[i]`. */
void BitmapFontFile::setCodeRange(s32 count, void* first, void* last) {
    static_cast<nn::font::ResFont*>(getFont())->SetCharacterCodeRange(count, first, last);
}

/** Nothing to prepare: a bitmap font has the pictures of all its characters. */
void BitmapFontFile::registerText(const char* text, s32 length) {}

/** The baseline that was set, or the font's own. */
int _ResFont::GetBaselinePos() const {
    if (m_BaselinePos > 0) {
        return m_BaselinePos;
    }
    return ResFontBase::GetBaselinePos();
}

}  // namespace font
