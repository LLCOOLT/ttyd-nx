#pragma once

// The game's font manager (font::Manager; RTTI names its member class font::Manager::FontFile).
// Only the font the message code reads is mapped.

#include "fs/file.h"
#include "nn/font/font_Font.h"
#include "types.h"

namespace font {

// A font file of the manager (font::BitmapFontFile and font::ScalableFontFile derive from it;
// their virtual functions after fs::File's are 0x71002334cc onward for the bitmap font).
class FontFile : public fs::File {
public:
    // Stores `value` at 0x4dc of a bitmap font file.
    virtual void setParameter(s32 value);
    virtual nn::font::Font* getFont();
    // Passes its arguments on to the font (0x71001bb174 for a bitmap font).
    virtual void getGlyph(s32 code, void* glyph, void* info);
    // Prepares the characters of `text` (`length` -1: all of it); a bitmap font does nothing.
    virtual void registerText(const char* text, s32 length);
};

const s32 FONT_FILE_COUNT = 41;

class Manager {
public:
    // Has every font file prepare the characters of `text`.
    void registerText(const char* text, s32 length) {
        for (s32 i = 0; i < FONT_FILE_COUNT; i++) {
            if (m_Files[i] != nullptr) {
                m_Files[i]->registerText(text, length);
            }
        }
    }

    union {
        u8 pad_0[0x148];
        FontFile* m_Files[FONT_FILE_COUNT];
    };
    // The message font (its exact nn::font class is not known yet).
    nn::font::Font m_Font;
};

// The manager (0x7102525080).
extern Manager* g_Manager;

// One font file the manager loads: its name under contents:/font and a parameter for it.
struct FontFileEntry {
    const char* name;
    s32 param;
};

// The font files of one language (FONT_FILE_COUNT entries).
struct LanguageFonts {
    s32 language;  // nn::settings::Language
    const FontFileEntry* files;
};
const s32 LANGUAGE_FONTS_COUNT = 17;

// The font files of each language (0x7100eba018); languages that share a script share files.
extern __attribute__((visibility("hidden"))) const LanguageFonts g_LanguageFonts[LANGUAGE_FONTS_COUNT];

// The fonts of `language`, or of the first entry for a language the table does not have.
inline const LanguageFonts& GetLanguageFonts(s32 language) {
    u32 index = language - 1;
    return g_LanguageFonts[index < LANGUAGE_FONTS_COUNT - 1 ? index + 1UL : 0UL];
}

}  // namespace font
