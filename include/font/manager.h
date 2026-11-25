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

}  // namespace font
