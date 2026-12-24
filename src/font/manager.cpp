#include "font/manager.h"

#include <stdio.h>
#include <string.h>

#include "font/font_file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "script/game.h"

namespace font {

namespace {

/** The character shown for those a font does not have. */
const u32 WHITE_SQUARE = 0x25a1;

/** The first and last characters of the CJK ideographs and of the Hangul syllables. */
const u32 IDEOGRAPH_FIRST = 0x4e00;
const u32 IDEOGRAPH_LAST = 0x9fef;
const u32 HANGUL_FIRST = 0xac00;
const u32 HANGUL_LAST = 0xd7af;

/** The path of the font file being opened. */
char s_Path[0x100];

/**
 * Whether the style fonts 2 to 6 (and their aliases) of `language` are pair fonts of its own script: true for
 * Chinese and Korean.
 */
bool UsesPairFonts(s32 language) {
    switch (language) {
    case nn::settings::Language_Chinese:
    case nn::settings::Language_Korean:
    case nn::settings::Language_Taiwanese:
    case nn::settings::Language_SimplifiedChinese:
    case nn::settings::Language_TraditionalChinese:
        return true;
    default:
        return false;
    }
}

/** Limits the font of `file` to `count` ranges of characters, from `first[i]` to `last[i]`. */
inline void SetCodeRange(FontFile* file, s32 count, u32* first, u32* last) { file->setCodeRange(count, first, last); }

// Pairs the font `file` (limited to the CJK ideographs) with the font `base`.
#define PAIR_WITH_IDEOGRAPHS(pair, file, base)                 \
    do {                                                       \
        u32 first = IDEOGRAPH_FIRST;                           \
        u32 last = IDEOGRAPH_LAST;                             \
        SetCodeRange(file, 1, &first, &last);                  \
        (pair).SetFont((file)->getFont(), (base)->getFont());  \
    } while (0)

// Pairs `base` with the font `file`, limited to the Hangul syllables and the CJK
// ideographs.
#define PAIR_WITH_HANGUL(pair, base, file)                     \
    do {                                                       \
        u32 first[2] = {HANGUL_FIRST, IDEOGRAPH_FIRST};        \
        u32 last[2] = {HANGUL_LAST, IDEOGRAPH_LAST};           \
        SetCodeRange(file, 2, first, last);                    \
        (pair).SetFont((base)->getFont(), (file)->getFont());  \
    } while (0)

}  // namespace

/** Clears the file table. */
Manager::Manager() : m_Files{} {
    m_IsReady = false;
    m_IsExtraReady = false;
    m_ExtraMode = -1;
    m_ExtraFile = nullptr;
}

/** Opens the font files of the game's language. */
void Manager::load() {
    for (s32 i = 0; i < FONT_FILE_COUNT; i++) {
        const FontFileEntry& entry = GetLanguageFonts(sys::g_Language).files[i];
        if (entry.name == nullptr) {
            m_Files[i] = nullptr;
            continue;
        }
        snprintf(s_Path, sizeof(s_Path), "contents:/font/%s", entry.name);
        size_t length = strlen(s_Path);
        // FAKE: the address is added up as an integer, with the length first.
        if (strcmp(reinterpret_cast<const char*>(length + reinterpret_cast<uintptr_t>(s_Path)) - 6, ".bffnt") == 0) {
            s32 baselinePos = entry.baselinePos;
            BitmapFontFile* file = fs::g_Manager->open<BitmapFontFile>(s_Path, &fs::g_Memory);
            m_Files[i] = file;
            file->setBaselinePos(baselinePos);
        } else {
            m_Files[i] = fs::g_Manager->open<ScalableFontFile>(s_Path, &fs::g_Memory);
        }
    }
    m_IsReady = false;
}

/** Once a frame: pairs the fonts once every file has loaded, and the extra file's font once it has. */
void Manager::main() {
    if (!m_IsReady) {
        bool ready = true;
        for (FontFile* file : m_Files) {
            if (file != nullptr && !file->isFlag(fs::File::FLAG_READY)) {
                ready = false;
                break;
            }
        }
        if (ready) {
            // The message font: the scalable font of file 7 over the bitmap font of file 0,
            // with a white square for the characters neither has.
            pairFont(0).SetFont(m_Files[7]->getFont(), m_Files[0]->getFont());
            m_Font.SetAlternateChar(WHITE_SQUARE);
            pairFont(2).SetFont(&pairFont(0), m_Files[1]->getFont());
            // Pair font 4 (file 3's style) is left unpaired in every language.
            switch (static_cast<s32>(sys::g_Language)) {
            case nn::settings::Language_Chinese:
            case nn::settings::Language_SimplifiedChinese: {
                u32 first = IDEOGRAPH_FIRST;
                u32 last = IDEOGRAPH_LAST;
                SetCodeRange(m_Files[23], 1, &first, &last);
                pairFont(3).SetFont(m_Files[23]->getFont(), m_Files[2]->getFont());
                pairFont(8).SetFont(m_Files[35]->getFont(), &pairFont(3));
                pairFont(8).SetAlternateChar(WHITE_SQUARE);
                first = IDEOGRAPH_FIRST;
                last = IDEOGRAPH_LAST;
                SetCodeRange(m_Files[25], 1, &first, &last);
                pairFont(5).SetFont(m_Files[25]->getFont(), m_Files[4]->getFont());
                pairFont(10).SetFont(m_Files[37]->getFont(), &pairFont(5));
                pairFont(10).SetAlternateChar(WHITE_SQUARE);
                first = IDEOGRAPH_FIRST;
                last = IDEOGRAPH_LAST;
                SetCodeRange(m_Files[26], 1, &first, &last);
                pairFont(6).SetFont(m_Files[26]->getFont(), m_Files[5]->getFont());
                pairFont(11).SetFont(m_Files[38]->getFont(), &pairFont(6));
                pairFont(11).SetAlternateChar(WHITE_SQUARE);
                break;
            }
            case nn::settings::Language_Korean:
                PAIR_WITH_HANGUL(pairFont(3), m_Files[2], m_Files[28]);
                pairFont(3).SetAlternateChar(WHITE_SQUARE);
                PAIR_WITH_HANGUL(pairFont(5), m_Files[4], m_Files[30]);
                pairFont(5).SetAlternateChar(WHITE_SQUARE);
                PAIR_WITH_HANGUL(pairFont(6), m_Files[5], m_Files[31]);
                pairFont(6).SetAlternateChar(WHITE_SQUARE);
                break;
            case nn::settings::Language_Taiwanese:
            case nn::settings::Language_TraditionalChinese:
                PAIR_WITH_IDEOGRAPHS(pairFont(3), m_Files[18], m_Files[2]);
                pairFont(3).SetAlternateChar(WHITE_SQUARE);
                PAIR_WITH_IDEOGRAPHS(pairFont(5), m_Files[20], m_Files[4]);
                pairFont(5).SetAlternateChar(WHITE_SQUARE);
                PAIR_WITH_IDEOGRAPHS(pairFont(6), m_Files[21], m_Files[5]);
                pairFont(6).SetAlternateChar(WHITE_SQUARE);
                break;
            default:
                break;
            }
            m_IsReady = true;
        }
    }
    // The extra font file, once it has loaded.
    if (m_ExtraFile != nullptr && !m_IsExtraReady && m_ExtraFile->isFlag(fs::File::FLAG_READY)) {
        if (m_ExtraMode == 0) {
            pairFont(1).SetFont(m_Files[7]->getFont(), m_ExtraFile->getFont());
        }
        m_IsExtraReady = true;
    }
}

/** The font of style font `index`. */
const nn::font::Font* Manager::getFont(u32 index) {
    // The style fonts 10-17 are drawn with the first two files.
    switch (index) {
    case 10:
    case 11:
    case 12:
    case 13:
        index = 0;
        break;
    case 14:
    case 15:
    case 16:
    case 17:
        index = 1;
        break;
    }
    if (UsesPairFonts(sys::g_Language)) {
        switch (index) {
        case 2:
        case 18:
        case 23:
        case 28:
        case 35:
            return &pairFont(3);
        case 3:
        case 19:
        case 24:
        case 29:
        case 36:
            return &pairFont(4);
        case 4:
        case 20:
        case 25:
        case 30:
        case 37:
            return &pairFont(5);
        case 5:
        case 21:
        case 26:
        case 31:
        case 38:
            return &pairFont(6);
        case 6:
        case 22:
        case 27:
        case 32:
        case 39:
            return &pairFont(7);
        }
    }
    u32 file = index > FONT_FILE_COUNT - 1 ? 0 : index;
    switch (file) {
    case 0:
        return &pairFont(0);
    case 1:
        return &pairFont(2);
    default:
        return m_Files[file]->getFont();
    }
}

}  // namespace font

template __attribute__((visibility("default"))) font::BitmapFontFile* fs::Manager::open<font::BitmapFontFile>(
    const char*, nn::MemoryResource*);
template __attribute__((visibility("default"))) font::ScalableFontFile* fs::Manager::open<font::ScalableFontFile>(
    const char*, nn::MemoryResource*);
