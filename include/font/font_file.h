#pragma once

// The font files of font::Manager: font::BitmapFontFile (a .bffnt, drawn with an nn::font::ResFont)
// and font::ScalableFontFile (a .ttf/.otf/.bfttf/.bfotf, rasterised into an nn::font::TextureCache).
// Class names come from the RTTI; members are laid out from the file classes' code only.

#include <stddef.h>

#include <string>

#include "font/manager.h"
#include "fs/file.h"
#include "nn/font/font_Font.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Texture.h"
#include "types.h"

namespace nn {
namespace gfx {
template <class TTarget>
class TDevice;
}  // namespace gfx

namespace font {

typedef bool (*RegisterTextureViewSlot)(gfx::DescriptorSlot* slot,
                                         const gfx::TTextureView<gfx::DefaultApi>& view, void* userData);
typedef void (*UnregisterTextureViewSlot)(gfx::DescriptorSlot* slot,
                                           const gfx::TTextureView<gfx::DefaultApi>& view, void* userData);

/** The SDK's font classes that the font files hold. Only the calls the files make are declared. */
class ResFontBase : public Font {
public:
    NN_FONT_RUNTIME_TYPEINFO(Font)
    int GetLineFeed() const override;
    int GetBaselinePos() const override;
    /** Whether the font is a border (outlined) font: its info's type is 2. */
    bool IsBorderEffectEnabled() const override { return m_pFontInfo->fontType == 2; }
    void RegisterTextureViewToDescriptorPool(RegisterTextureViewSlot callback, void* userData);
    void UnregisterTextureViewFromDescriptorPool(UnregisterTextureViewSlot callback, void* userData);

    /** The resource's font information block; only its first byte (the font type) is read here. */
    struct FontInformation {
        u8 fontType;  // 0x0
    };

    u8 pad_008[0x20 - 0x8];
    const FontInformation* m_pFontInfo;  // 0x20
};
static_assert(offsetof(ResFontBase, m_pFontInfo) == 0x20, "ResFontBase layout");

/** A bitmap font of the SDK, read from a font file. */
class ResFont : public ResFontBase {
public:
    NN_FONT_RUNTIME_TYPEINFO(ResFontBase)  // (emitted with font::_ResFont's vtable)
    ResFont();
    virtual ~ResFont();
    bool SetResource(gfx::TDevice<gfx::DefaultApi>* device, void* resource,
                     gfx::TMemoryPool<gfx::DefaultApi>* memoryPool, ptrdiff_t offset,
                     size_t size);
    void* RemoveResource(gfx::TDevice<gfx::DefaultApi>* device);
    void Finalize(gfx::TDevice<gfx::DefaultApi>* device);
    /** Has the font show only the characters of `count` ranges, from `first[i]` to `last[i]`. */
    void SetCharacterCodeRange(s32 count, void* first, void* last) const;

    u8 pad_028[0x104 - 0x28];
};

/** The texture that the characters of scalable fonts are drawn into. */
class TextureCache {
public:
    /** What the cache is created from; SetDefault fills in the usual values. */
    struct InitArg {
        /** The file formats of a font (names invented). */
        enum FontFormat {
            FONT_FORMAT_TTF = 0,
            FONT_FORMAT_OTF = 1,
            FONT_FORMAT_BFTTF = 2,
            FONT_FORMAT_BFOTF = 3,
        };
        /** The character sets, named after the languages the game picks them for. */
        enum CharacterSet {
            CHARACTER_SET_SIMPLIFIED_CHINESE = 2,
            CHARACTER_SET_WESTERN = 3,
            CHARACTER_SET_TRADITIONAL_CHINESE = 6,
            CHARACTER_SET_KOREAN = 7,
        };

        void SetDefault();

        u8 pad_0[0x8];
        void* (*allocate)(size_t size, size_t alignment, void* userData);  // 0x00008
        u8 pad_10[0x18 - 0x10];
        void* fontData[0x200];     // 0x00018
        size_t fontDataSize[0x200];  // 0x01018
        u8 pad_2018[0x2818 - 0x2018];
        bool disableBorder[0x1200];  // 0x02818
        u32 fontFormat[0x600];       // 0x03a18: FontFormat
        u32 characterSet[0x4828];    // 0x05218: CharacterSet
        bool useMultiThread;         // 0x172b8
        u8 pad_172b9[0x172bc - 0x172b9];
        s32 threadCount;             // 0x172bc
        u8 pad_172c0[0x172e0 - 0x172c0];
    };

    TextureCache();
    ~TextureCache();
    bool Initialize(gfx::TDevice<gfx::DefaultApi>* device, const InitArg* arg, void* memoryPool, ptrdiff_t offset,
                    size_t size);
    void Finalize(gfx::TDevice<gfx::DefaultApi>* device, void (*free)(void* ptr, void* userData),
                  void* userData);
    void RegisterTextureViewToDescriptorPool(RegisterTextureViewSlot callback, void* userData);
    void UnregisterTextureViewFromDescriptorPool(UnregisterTextureViewSlot callback, void* userData);
    /** Queues the glyphs of `text` for rendering; the count queued. */
    s32 RegisterGlyphsWithLength(const char* text, s32 length, u32 fontFace, u16 lockGroup, u32 flags,
                                 bool noPlot);
    void UpdateTextureCache();
    void CompleteTextureCache();

    u8 pad_0000[0x1ed0];
};
static_assert(sizeof(TextureCache::InitArg) == 0x172e0, "TextureCache::InitArg layout");
static_assert(offsetof(TextureCache::InitArg, threadCount) == 0x172bc, "TextureCache::InitArg layout");

/** A font of the SDK that is drawn from its outlines, through a cache of rendered characters. */
class ScalableFont : public Font {
public:
    struct alignas(16) InitializeArg {
        void SetDefault();
        TextureCache* textureCache;
        s32 fontSize;
        u8 pad_0c[0x18 - 0xc];
    };

    ScalableFont();
    ~ScalableFont();
    void Initialize(const InitializeArg& arg);
};

}  // namespace font
}  // namespace nn

namespace font {

/** The bitmap font's nn::font::ResFont, with a baseline position the manager can set. */
// Hidden visibility, here and below, decides how the other files reach the class's functions; the original
// may have had it too.
class __attribute__((visibility("hidden"))) _ResFont : public nn::font::ResFont {
public:
    ~_ResFont() override {}
    /** Its own baseline position when one was set, the resource's otherwise. */
    __attribute__((visibility("default"))) int GetBaselinePos() const override;

    s32 m_BaselinePos = 0;  // 0x104 (FontFile::setBaselinePos)
};
static_assert(sizeof(_ResFont) == 0x108, "_ResFont layout");
static_assert(offsetof(_ResFont, m_BaselinePos) == 0x104, "_ResFont layout");

/** A .bffnt font file: an nn::font::ResFont whose characters are pictures in the file. */
class __attribute__((visibility("hidden"))) BitmapFontFile : public FontFile {
public:
    /** The font file `name`; _setupTask sets the font up once it is read. */
    BitmapFontFile(fs::Manager* manager, const char* name, nn::MemoryResource* memory)
        : FontFile(manager, name, memory) {}
    /** Gives the textures' slots back and takes the font apart. */
    ~BitmapFontFile() override;

    /** Once the file is read: sets the font up and gives its textures their slots. */
    void _setupTask() override;
    /** The file's textures are read by the GPU. */
    bool _isGpuResource() override;
    /** The font has to be set up after the file is read. */
    bool _needsSetup() override;
    /** Sets the baseline of the font. */
    void setBaselinePos(s32 value) override;
    nn::font::Font* getFont() override;
    void setCodeRange(s32 count, void* first, void* last) override;
    void registerText(const char* text, s32 length) override;

    _ResFont m_Font;  // 0x3d8
};
static_assert(sizeof(BitmapFontFile) == 0x4e0, "BitmapFontFile layout");
static_assert(offsetof(BitmapFontFile, m_Font) == 0x3d8, "BitmapFontFile layout");

/** A TrueType or OpenType font file, whose characters are drawn into a texture when they are first needed. */
class __attribute__((visibility("hidden"))) ScalableFontFile : public FontFile {
public:
    /** The font file `name`; _setupTask sets the font up once it is read. */
    ScalableFontFile(fs::Manager* manager, const char* name, nn::MemoryResource* memory)
        : FontFile(manager, name, memory) {}
    /** Frees the cache of drawn characters. */
    ~ScalableFontFile() override;

    /**
     * Once the file is read: makes the cache of drawn characters, with a thread per free core, and the font.
     */
    void _setupTask() override;
    /** The cache's texture is read by the GPU. */
    bool _isGpuResource() override;
    /** The font has to be set up after the file is read. */
    bool _needsSetup() override;
    /** Keeps the baseline of the font, which nothing reads. */
    void setBaselinePos(s32 value) override;
    nn::font::Font* getFont() override;
    void setCodeRange(s32 count, void* first, void* last) override;
    void registerText(const char* text, s32 length) override;

    nn::font::TextureCache m_TextureCache;  // 0x3d8
    nn::font::ScalableFont m_Font;          // 0x22a8
    // Cleared by _setupTask for every language but Chinese and Korean. Unknown: what the font does with it.
    bool m_UsesLanguageFont;               // 0x22b0
    u8 pad_22b1[0x22b8 - 0x22b1];
    nn::font::TextureCache* m_GlyphCache;  // 0x22b8: the cache registerText draws into
    u32 m_FontFace;                        // 0x22c0
    u8 pad_22c4[0x22cc - 0x22c4];
    s32 m_BaselinePos;                     // 0x22cc: kept by setBaselinePos and never read
    u8 pad_22d0[0x22d8 - 0x22d0];
    bool m_NoPlot;                         // 0x22d8
    u8 pad_22d9;
    u16 m_LockGroup;                       // 0x22da
    u8 pad_22dc[0x22e0 - 0x22dc];
    std::string m_Text;                    // 0x22e0: freed with the file
};
static_assert(sizeof(ScalableFontFile) == 0x2300, "ScalableFontFile layout");
static_assert(offsetof(ScalableFontFile, m_TextureCache) == 0x3d8, "ScalableFontFile layout");
static_assert(offsetof(ScalableFontFile, m_Text) == 0x22e0, "ScalableFontFile layout");

}  // namespace font
