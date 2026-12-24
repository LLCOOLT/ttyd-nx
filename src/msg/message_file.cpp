// msg::ProjectFile and msg::MessageFile: the loaded message files; and msg::Manager, which looks texts up in them and
// keeps the open message windows.

#include "msg/message_file.h"
#include "msg/tag.h"

#include <algorithm>
#include <vector>

#include "msg/manager.h"

#include <cstdio>
#include <cwctype>

#include "gfx/cam/viewproj.h"
#include "gfx/camera.h"
#include "script/game.h"
#include "wld/chr/chr.h"
#include "wld/fld/data.h"
#include "wld/fld/npc/npc.h"
#include "util/split.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "nn/settings/settings_Language.h"
#include "wld/res/res.h"
#include "fs/memory.h"
#include "script/field.h"

namespace msg {

ProjectFile::~ProjectFile() {
    LMS_CloseProject(m_Binary);
}

/** Hands the loaded project file to LibMessageStudio. */
void ProjectFile::_setupTask() {
    m_Binary = LMS_InitProject(getData());
    onFlag(FLAG_READY);
}

/** The file has a set-up step. */
bool ProjectFile::_needsSetup() {
    return true;
}

namespace {

/** The depth of the first window of each group; each further one lies 1 deeper. */
const f32 DEPTH_TARGET = -100.0f;
const f32 DEPTH_NO_TARGET = -50.0f;
const f32 DEPTH_PRIORITY = -10.0f;

}  // namespace

/**
 * Updates the open windows, orders the depth of those that leave it to the manager by their targets' distance
 * from the camera, and deletes the stopped ones.
 */
void Manager::update() {
    for (Message& message : m_Messages) {
        message.update();
    }

    std::vector<Message*> list;
    list.reserve(getMessageNum());

    // The windows with a target, nearest first.
    for (Message& message : m_Messages) {
        if (message.isAutoDepth() && !message.m_Priority && message.hasTarget()) {
            list.push_back(&message);
        }
    }
    std::sort(list.begin(), list.end(),
              [](Message* const& a, Message* const& b) { return a->getTargetDistance() < b->getTargetDistance(); });
    f32 depth = DEPTH_TARGET;
    for (Message* message : list) {
        message->m_Pos.set_z(depth);
        depth -= 1.0f;
    }
    list.clear();

    // The windows without one.
    for (Message& message : m_Messages) {
        if (message.isAutoDepth() && !message.m_Priority && !message.hasTarget()) {
            list.push_back(&message);
        }
    }
    std::sort(list.begin(), list.end(),
              [](Message* const& a, Message* const& b) { return a->getTargetDistance() < b->getTargetDistance(); });
    depth = DEPTH_NO_TARGET;
    for (Message* message : list) {
        message->m_Pos.set_z(depth);
        depth -= 1.0f;
    }
    list.clear();

    // The priority windows, in front of the others.
    for (Message& message : m_Messages) {
        if (message.isAutoDepth() && message.m_Priority) {
            list.push_back(&message);
        }
    }
    std::sort(list.begin(), list.end(),
              [](Message* const& a, Message* const& b) { return a->getTargetDistance() < b->getTargetDistance(); });
    depth = DEPTH_PRIORITY;
    for (Message* message : list) {
        message->m_Pos.set_z(depth);
        depth -= 1.0f;
    }

    // A stopped window is deleted once its layout file is loaded.
    for (MessageList::iterator it = m_Messages.begin(); it != m_Messages.end();) {
        Message& message = *it;
        ++it;
        if (message.m_Stopped &&
            (message.m_LayoutFile == nullptr || message.m_LayoutFile->isFlag(fs::File::FLAG_READY))) {
            if (message.IsLinked()) {
                message.m_Manager->m_Messages.erase(message);
            }
            delete &message;
        }
    }
}

/** Deletes all open message windows. */
void Manager::deleteMessages() {
    while (!m_Messages.empty()) {
        Message& message = m_Messages.back();
        if (message.IsLinked()) {
            m_Messages.erase(message);
        }
        delete &message;
    }
}

/** Releases the message files of the map's slot. */
void Manager::releaseMapSlot() {
    for (;;) {
        std::vector<FileEntry>::iterator it =
            std::find_if(m_Files.begin(), m_Files.end(), [](const FileEntry& entry) { return entry.second != 0; });
        if (it == m_Files.end()) {
            break;
        }
        it->first->m_Manager->release(it->first);
        m_Files.erase(it);
    }
}

/** The base colour of the style of the text with this label, or white. */
nn::util::Color4u8 Manager::getTextColor(const char* label) {
    u32 style = getStyleIndex(label);
    LMS_ProjectBinary* project = m_Project->m_Binary;
    nn::util::Color4u8 color;
    s32 index = LMS_GetStyleBaseColorIndex(project, style);
    if (index >= 0) {
        // FAKE: the result's memory is used as the library's colour, as the original does.
        LMS_GetColor(project, index, reinterpret_cast<LMS_Color*>(&color));
    } else {
        color = nn::util::Color4u8::ConstantWhite;
    }
    return color;
}

/** Style `index` of the UI data, or null. */
static inline const UIStyleData* FindStyleData(s32 index) {
    wld::res::ResElf* elf = g_Wld->m_UiData.getAs<wld::res::ResElf>();
    if (elf->m_File != nullptr) {
        const UIStyleData* data = static_cast<const UIStyleData*>(elf->getSymbol("wld::fld::data::s_UIStyleData"));
        if (data != nullptr) {
            s32 count = 0;
            for (const UIStyleData* style = data; style->name != nullptr; style++) {
                count++;
            }
            if (index < count) {
                return &data[index];
            }
        }
    }
    return nullptr;
}

/** The UI style of the text with this label, or the first style when it has none. */
const UIStyleData* Manager::getStyleData(const char* label) {
    const UIStyleData* data = FindStyleData(getStyleIndex(label));
    if (data == nullptr) {
        wld::res::ResElf* elf = g_Wld->m_UiData.getAs<wld::res::ResElf>();
        if (elf->m_File != nullptr) {
            data = static_cast<const UIStyleData*>(elf->getSymbol("wld::fld::data::s_UIStyleData"));
            if (data != nullptr && data->name != nullptr) {
                // FAKE: a loop over the table that does nothing, written with a byte offset as in the original.
                s64 off = sizeof(UIStyleData);
                const char* name;
                do {
                    FAKE_VALUE(off);
                    name = reinterpret_cast<const UIStyleData*>(reinterpret_cast<const u8*>(data) + off)->name;
                    off += sizeof(UIStyleData);
                } while (name != nullptr);
                return data;
            }
        }
        return nullptr;
    }
    return data;
}

/** The memory LibMessageStudio asks for, from the game's heap. */
void* LmsMalloc(size_t size) {
    return ::operator new(size);
}

/** Frees memory that LmsMalloc gave. */
void LmsFree(void* ptr) {
    ::operator delete(ptr);
}

/** The size in bytes of the text with this label in the first ready file that has it, or `missing`. */
// FAKE: always_inline: the original has it inlined at each use.
static inline __attribute__((always_inline)) s32 LabelTextSize(const std::vector<Manager::FileEntry>& files,
                                                               const char* label, s32 missing) {
    for (const Manager::FileEntry& entry : files) {
        MessageFile* file = entry.first;
        if (file->isFlag(fs::File::FLAG_READY)) {
            s32 index = LMS_GetTextIndexByLabel(file->m_Binary, label);
            if (index >= 0) {
                return LMS_GetTextSize(file->m_Binary, index);
            }
        }
    }
    return missing;
}

/** The size in bytes of the text called `label`; of a space when no file has it. */
// FAKE: noinline: the original calls it as a function.
__attribute__((noinline)) s32 Manager::getTextSize(const char* label) {
    return LabelTextSize(m_Files, label, sizeof(char16_t));
}

/** Loads the message files of a map, whose names `fileName` lists with commas, in place of the last map's. */
void Manager::loadMapSlot(const char* fileName) {
    releaseMapSlot();
    std::vector<std::string> names;
    util::Split(names, std::string(fileName), ',');
    for (s32 i = 0; i < names.size(); i++) {
        loadFile(names[i].c_str(), 1);
    }
}

/** Copies the text called `label` into `out` as copyText does. `unused` is not read. */
// FAKE: noinline: the original calls it as a function.
__attribute__((noinline)) size_t Manager::copyLabelText(__attribute__((noescape)) u16* out, size_t outSize,
                                                        const char* label, bool pageBreaks, bool kana, bool unused) {
    const u16* text = getText(label);
    return copyText(out, outSize, text, LabelTextSize(m_Files, label, sizeof(char16_t)), pageBreaks, kana);
}

namespace {

/** A language (nn::settings::Language) and the folder of its message files under contents:/msg. */
struct LanguageDir {
    s32 language;
    const char* name;
};
/** The folder of each language, in the order of sys::g_Language; the first is used for any other language. */
const LanguageDir s_LanguageDirs[17] = {
    {nn::settings::Language_Japanese, "JPja"},
    {nn::settings::Language_AmericanEnglish, "US_English_Final"},
    {nn::settings::Language_French, "EU_French"},
    {nn::settings::Language_German, "EU_German"},
    {nn::settings::Language_Italian, "EU_Italian"},
    {nn::settings::Language_Spanish, "EU_Spanish"},
    {nn::settings::Language_Chinese, "CNzh"},
    {nn::settings::Language_Korean, "KRko"},
    {nn::settings::Language_Dutch, "EU_Dutch"},
    {nn::settings::Language_Portuguese, "EU_English"},
    {nn::settings::Language_Russian, "EU_English"},
    {nn::settings::Language_Taiwanese, "TWzh"},
    {nn::settings::Language_BritishEnglish, "EU_English"},
    {nn::settings::Language_CanadianFrench, "US_French"},
    {nn::settings::Language_LatinAmericanSpanish, "US_Spanish"},
    {nn::settings::Language_SimplifiedChinese, "CNzh"},
    {nn::settings::Language_TraditionalChinese, "TWzh"},
};

/** The folder of the message files in the game's language. */
const char* GetLanguageDir() {
    u32 language = static_cast<u32>(sys::g_Language) - 1;
    u64 index = 0;
    if (language < 16) {
        index = static_cast<u64>(language) + 1;
    }
    return s_LanguageDirs[index].name;
}

/** The attributes of a text in the ATR1 block (the record size is the block's second word). */
struct TextAttr {
    u32 sortIndex[3];  // 0x00: for most languages, for traditional and for simplified Chinese
    u8 holder;         // 0x0c: an item of the "holder" list
};

/** The attributes of text `index`: the ATR1 block has the number of records, their size, then the records. */
inline const TextAttr* AttrOfText(const LMS_MessageBinary* msg, s32 index) {
    const u32* block = static_cast<const u32*>(msg->common.blocks[msg->atr1].data);
    return reinterpret_cast<const TextAttr*>(reinterpret_cast<const u8*>(block) + 8 + block[1] * index);
}

/** The attribute record of the text with this label in the first ready file that has it. */
const TextAttr* FindTextAttr(const std::vector<Manager::FileEntry>& files, const char* label) {
    for (const Manager::FileEntry& entry : files) {
        MessageFile* file = entry.first;
        if (!file->isFlag(fs::File::FLAG_READY)) {
            continue;
        }
        const LMS_MessageBinary* msg = file->m_Binary;
        if (msg->lbl1 == -1) {
            continue;
        }
        s32 index = LMS_GetTextIndexByLabel(msg, label);
        if (index < 0) {
            continue;
        }
        return AttrOfText(msg, index);
    }
    return nullptr;
}

}  // namespace

/** Hands LibMessageStudio the allocator and opens the project and message files of the game's language. */
Manager::Manager() {
    // LibMessageStudio allocates from the game's heap.
    LMS_SetMemFuncs(LmsMalloc, LmsFree);
    char path[0x100];
    snprintf(path, sizeof(path), "contents:/msg/%s/msg.msbp", GetLanguageDir());
    m_Project = fs::g_Manager->openNow<ProjectFile>(path, &fs::g_Memory);
    static const char* const s_Files[] = {
        "glossary",
        "global",
        "hint",
        "hint_enemy",
        "item",
        "mail",
        "luigi",
        "ui",
        "kpa",
        "las",
        "epilogue",
        "field_tutorial",
        "shop",
        "gor_shop",
        "tik_shop",
        "hint_npc",
        "hint_party",
        "peach",
        "stage_global",
        "gallery",
        "article_plural",
    };
    for (const char* name : s_Files) {
        loadFile(name, 0);
    }
    // The letters a frame prints: fewer in the languages whose letters say more.
    static const struct {
        s32 language;
        f32 step;
    } s_LanguageSteps[] = {{nn::settings::Language_Japanese, 1.5f},
                           {nn::settings::Language_Chinese, 1.5f},
                           {nn::settings::Language_Korean, 1.5f}};
    f32 step = 2.0f;
    for (s32 i = 0; i < 3; i++) {
        if (s_LanguageSteps[i].language == sys::g_Language) {
            step = s_LanguageSteps[i].step;
            break;
        }
    }
    m_DefaultStep = step;
}

/** Opens the message file `name` of the game's language, if there is one, in `slot` (0, or 1 for the map's files). */
void Manager::loadFile(const char* name, s32 slot) {
    char path[0x100];
    snprintf(path, sizeof(path), "contents:/msg/%s/%s.msbt", GetLanguageDir(), name);
    if (!fs::g_Manager->exists(path)) {
        return;
    }
    MessageFile* file = fs::g_Manager->open<MessageFile>(path, &fs::g_Memory);
    m_Files.push_back(std::make_pair(file, slot));
}

/** Copies the text with this label into `out` as copyCaseText does, and gives its length; 0 without a label. */
s32 Manager::copyLabelCaseText(u16* out, s32 outSize, const char* label, bool lower, bool upper) {
    if (label == nullptr) {
        return 0;
    }
    const u16* text = getText(label);
    return copyCaseText(out, outSize, text, LabelTextSize(m_Files, label, sizeof(char16_t)), lower, upper);
}

namespace {

/**
 * Changes the case of the first letter of `text` (`count` units), skipping tags. In Dutch an "IJ" pair
 * changes together.
 */
void ChangeFirstCase(u16* text, s32 count, bool toLower) {
    bool dutch = sys::g_Language == nn::settings::Language_Dutch;
    for (s32 i = 0; i < count; i++) {
        u16 c = text[i];
        if (c == LMS_CHAR_TAG) {
            i += 3;
            i += text[i];  // BUG: the size is in bytes, but as many units are skipped
            continue;
        }
        if (c == LMS_CHAR_TAG_END) {
            i += 2;
            continue;
        }
        if (text[i] == 0 || !iswalpha(text[i])) {
            break;
        }
        u16 ch = text[i];
        u16 first = toLower ? u'A' : u'a';
        u16 last = toLower ? u'Z' : u'z';
        if (ch < first || ch > last) {
            break;
        }
        u16 letterI = toLower ? u'I' : u'i';
        u16 letterJ = toLower ? u'J' : u'j';
        if (dutch && i + 1 < count && ch == letterI && text[i + 1] == letterJ) {
            text[i] = toLower ? u'i' : u'I';
            text[i + 1] = toLower ? u'j' : u'J';
        } else {
            text[i] = toLower ? ch + 0x20 : ch - 0x20;
        }
        break;
    }
}

}  // namespace

/**
 * Copies the text of `size` bytes into `out` (`outSize` bytes) with its tags, then makes its first letter small
 * (`lower`) or a capital (`upper`). Gives the number of units copied.
 */
s32 Manager::copyCaseText(u16* out, s32 outSize, const u16* text, size_t size, bool lower, bool upper) {
    s32 outUnits = outSize >> 1;
    size_t count = 0;
    if (outUnits - 1 != 0 && size > 1) {
        size_t maxSrc = size / 2;
        size_t maxOut = outUnits - 1;
        u16* dst = out;
        const u16* src = text;
        for (;;) {
            u16 c = *src;
            if (c == LMS_CHAR_TAG) {
                u16* curDst = dst;
                curDst[0] = LMS_CHAR_TAG;
                curDst[1] = src[1];
                curDst[2] = src[2];
                dst += 4;
                src += 3;
                u16 tagLen = *src;
                curDst[3] = tagLen;
                for (u16 k = 0; k < tagLen / 2;) {
                    *dst++ = *++src;
                }
            } else if (c == LMS_CHAR_TAG_END) {
                dst[0] = LMS_CHAR_TAG_END;
                dst[1] = src[1];
                dst[2] = src[2];
                dst += 3;
                src += 2;
            } else if (c == 0) {
                break;
            } else {
                *dst++ = c;
            }
            count = dst - out;
            src++;
            if (count >= maxOut || static_cast<size_t>(src - text) >= maxSrc) {
                break;
            }
        }
    }
    // FAKE: a branch weight, for the order of the original's code.
    if (__builtin_expect_with_probability(lower && outSize > 1, true, 0.45)) {
        ChangeFirstCase(out, outUnits, true);
    }
    if (upper && outSize > 1) {
        ChangeFirstCase(out, outUnits, false);
    }
    return count;
}

/** A letter of the sort order: the characters that sort as it, and what is written for them (one or two units). */
struct SortReading {
    const char16_t* chars;
    const char16_t* reading;
};

/** The sort readings for Spanish: Ñ is a letter of its own. */
static const SortReading s_SortReadingsSpanish[] = {
    {u"Aa\u00c1\u00e1\u00c0\u00e0\u00c2\u00e2\u00c4\u00e4\u00c3\u00e3", u"a"},
    {u"\u00c6\u00e6", u"ae"},
    {u"Bb", u"b"},
    {u"Cc\u00c7\u00e7", u"c"},
    {u"Dd", u"d"},
    {u"Ee\u00c9\u00e9\u00c8\u00e8\u00ca\u00ea\u00cb\u00eb", u"e"},
    {u"Ff", u"f"},
    {u"Gg", u"g"},
    {u"Hh", u"h"},
    {u"Ii\u00cc\u00ec\u00cd\u00ed\u00ce\u00ee\u00cf\u00ef", u"i"},
    {u"Jj", u"j"},
    {u"Kk", u"k"},
    {u"Ll", u"l"},
    {u"Mm", u"m"},
    {u"Nn", u"n"},
    {u"\u00d1\u00f1", u"n\u00f1"},
    {u"Oo\u00d3\u00f3\u00d2\u00f2\u00d4\u00f4\u00d6\u00f6\u00d5\u00f5", u"o"},
    {u"\u0152\u0153", u"oe"},
    {u"Pp", u"p"},
    {u"Qq", u"q"},
    {u"Rr", u"r"},
    {u"Ss", u"s"},
    {u"\u00df", u"ss"},
    {u"Tt", u"t"},
    {u"Uu\u00da\u00fa\u00d9\u00f9\u00db\u00fb\u00dc\u00fc", u"u"},
    {u"Vv", u"v"},
    {u"Ww", u"w"},
    {u"Xx", u"x"},
    {u"Yy\u0178\u00ff", u"y"},
    {u"Zz", u"z"},
    {nullptr, nullptr},
};

/** The sort readings for the other languages. */
static const SortReading s_SortReadings[] = {
    {u"Aa\u00c1\u00e1\u00c0\u00e0\u00c2\u00e2\u00c4\u00e4\u00c3\u00e3", u"a"},
    {u"\u00c6\u00e6", u"ae"},
    {u"Bb", u"b"},
    {u"Cc\u00c7\u00e7", u"c"},
    {u"Dd", u"d"},
    {u"Ee\u00c9\u00e9\u00c8\u00e8\u00ca\u00ea\u00cb\u00eb", u"e"},
    {u"Ff", u"f"},
    {u"Gg", u"g"},
    {u"Hh", u"h"},
    {u"Ii\u00cc\u00ec\u00cd\u00ed\u00ce\u00ee\u00cf\u00ef", u"i"},
    {u"Jj", u"j"},
    {u"Kk", u"k"},
    {u"Ll", u"l"},
    {u"Mm", u"m"},
    {u"Nn\u00d1\u00f1", u"n"},
    {u"Oo\u00d3\u00f3\u00d2\u00f2\u00d4\u00f4\u00d6\u00f6\u00d5\u00f5", u"o"},
    {u"\u0152\u0153", u"oe"},
    {u"Pp", u"p"},
    {u"Qq", u"q"},
    {u"Rr", u"r"},
    {u"Ss", u"s"},
    {u"\u00df", u"ss"},
    {u"Tt", u"t"},
    {u"Uu\u00da\u00fa\u00d9\u00f9\u00db\u00fb\u00dc\u00fc", u"u"},
    {u"Vv", u"v"},
    {u"Ww", u"w"},
    {u"Xx", u"x"},
    {u"Yy\u0178\u00ff", u"y"},
    {u"Zz", u"z"},
    {nullptr, nullptr},
};

/**
 * Writes the reading of the entry of `table` whose characters hold `c` to `dst`, or `c` itself when there is
 * none (the table ends with an empty entry).
 */
static void PutSortReading(u16*& dst, const SortReading* table, u16 c) {
    for (u32 i = 0; table[i].chars != nullptr; i++) {
        for (const char16_t* p = table[i].chars; *p != 0; p++) {
            if (*p == c) {
                const char16_t* reading = table[i].reading;
                u16 first = reading[0];
                u16 second = reading[1];
                if (first != 0) {
                    *dst++ = first;
                }
                if (second != 0) {
                    *dst++ = second;
                }
                return;
            }
        }
    }
    *dst++ = c;
}

/**
 * Copies the text of `size` bytes into `out` (`outSize` bytes) without its tags, and gives its length in units. With
 * `pageBreaks` the line feeds stay and a page break becomes two of them, else both are left out. With `kana` the text
 * is written as it is sorted: hiragana as katakana, full-width and accented letters as plain small ones.
 */
size_t Manager::copyText(u16* out, size_t outSize, const u16* text, size_t size, bool pageBreaks, bool kana) {
    size_t outUnits = outSize / 2 - 1;
    if (outUnits == 0) {
        *out = 0;
        return 0;
    }
    size_t count = 0;
    u16* dst = out;
    const u16* src = text;
    while (count < outUnits && static_cast<size_t>(src - text) < size / 2) {
        u16 c = *src;
        if (c == u'\n' && !pageBreaks) {
            // dropped
        } else
            switch (c) {
            case 0:
                *dst = 0;
                return count;
            case LMS_CHAR_TAG: {
                u16 group = src[1];
                u16 type = src[2];
                src += 3;
                size_t skip = *src / 2;
                // A page break becomes two line feeds.
                bool pageBreak = group == TAG_GROUP_SYSTEM && type == TAG_PAGE_BREAK;
                bool written = pageBreaks && pageBreak;
                if (written) {
                    *dst++ = u'\n';
                    *dst++ = u'\n';
                }
                src += skip;
                break;
            }
            case LMS_CHAR_TAG_END:
                src += 2;
                break;
            default:
                if (kana) {
                    u16 key = c;
                    if (c == u'\u3063' || c == u'\u30c3') {
                        // The small tsu, hiragana or katakana, sorts as the katakana tsu.
                        key = u'\u30c4';
                    } else if (static_cast<u16>(c - u'\u3041') < 0x56) {
                        // Hiragana become katakana.
                        *dst++ = c + 0x60;
                        break;
                    } else if (static_cast<u16>(c - u'\uff21') < 26) {
                        // Full-width capitals and small letters become ASCII ones (the 16-bit sum wraps round).
                        *dst++ = c + 0x120;
                        break;
                    } else if (static_cast<u16>(c - u'\uff41') < 26) {
                        *dst++ = c + 0x120;
                        break;
                    }
                    if (sys::g_Language == nn::settings::Language_LatinAmericanSpanish ||
                        sys::g_Language == nn::settings::Language_Spanish) {
                        PutSortReading(dst, s_SortReadingsSpanish, key);
                    } else {
                        PutSortReading(dst, s_SortReadings, key);
                    }
                } else {
                    *dst++ = c;
                }
                break;
            }
        count = dst - out;
        src++;
    }
    *dst = 0;
    return count;
}

/**
 * The number of characters of the text with this label: line feeds and tags not counted, a ruby tag counted
 * as its base text.
 */
s32 Manager::getCharNum(const char* label) {
    const u16* text = getText(label);
    size_t units = sizeof(u" ") / sizeof(u16);
    for (const FileEntry& entry : m_Files) {
        MessageFile* file = entry.first;
        if (file->isFlag(fs::File::FLAG_READY)) {
            s32 index = LMS_GetTextIndexByLabel(file->m_Binary, label);
            if (index >= 0) {
                units = LMS_GetTextSize(file->m_Binary, index);
                break;
            }
        }
    }
    s32 count = 0;
    for (size_t i = 0; i < units; i++, text++) {
        switch (*text) {
        case 0:
            return count;
        case u'\n':
            break;
        case LMS_CHAR_TAG: {
            // A ruby tag counts as its base text.
            const u16* params = text + 3;
            size_t size = *params / 2;
            u16 group = text[1];
            u16 type = text[2];
            bool ruby = group == TAG_GROUP_SYSTEM && type == TAG_RUBY;
            if (ruby) {
                count += text[5] / 2;
            }
            text = params + size;
            break;
        }
        case LMS_CHAR_TAG_END:
            text += 2;
            break;
        default:
            count++;
            break;
        }
    }
    return count;
}

namespace {

/** The voice of the speaker a text names (its "holder"): a sound, or that of a partner or NPC. */
struct VoiceEntry {
    const char* holder;
    const char* voice;     // null: the voice of `dataName`
    const char* dataName;  // the name in the partner or NPC table
};

/** The voices, by speaker. */
const VoiceEntry s_VoiceTable[20] = {
    {"read", "SE_SYS_MSG_Letter", nullptr},
    {"Dossun", "SE_SYS_MSG_DSN", nullptr},
    {"MechaDossun", "SE_SYS_MSG_DSNMecha", nullptr},
    {"Tec", "SE_SYS_MSG_TEC", nullptr},
    {"Majin_Slit", "SE_SYS_MSG_PMJ_Box_Slit", nullptr},
    {"Majin_Plane", "SE_SYS_MSG_PMJ_Box_Plane", nullptr},
    {"Majin_Roll", "SE_SYS_MSG_PMJ_Box_Roll", nullptr},
    {"Majin_Ship", "SE_SYS_MSG_PMJ_Box_Ship", nullptr},
    {"Mail_Peach", "SE_SYS_MSG_Mail", nullptr},
    {"Poster", "SE_SYS_MSG_TEST", nullptr},
    {"Christine", nullptr, "クリスチーヌ"},
    {"Nokotaro", nullptr, "ノコタロウ"},
    {"Cloud", nullptr, "クラウダ"},
    {"Yoshi", nullptr, "チビヨッシー"},
    {"Vivian", nullptr, "ビビアン"},
    {"Barrel", nullptr, "バレル"},
    {"Chuchulina", nullptr, "チュチュリーナ"},
    {"Koopa", "SE_SYS_MSG_KPA", nullptr},
    {"Peach", "SE_SYS_MSG_PCH", nullptr},
    {"System_Aji", "SE_SYS_MSG_System_aji", nullptr},
};

}  // namespace

/** Who speaks the text called `label` (its "holder" attribute), or null. */
// FAKE: noinline: the original calls it as a function.
__attribute__((noinline)) const char* Manager::getHolder(const char* label) {
    const TextAttr* attr = FindTextAttr(m_Files, label);
    if (attr == nullptr) {
        return nullptr;
    }
    return LMS_GetAttrListItemNameByLabel(m_Project->m_Binary, "holder", attr->holder);
}

/** The sound the speaker of the text called `label` talks with, or null. */
// FAKE: noinline: the original calls it as a function.
__attribute__((noinline)) const char* Manager::getVoice(const char* label) {
    const TextAttr* attr = FindTextAttr(m_Files, label);
    if (attr == nullptr) {
        return nullptr;
    }
    const char* holder = LMS_GetAttrListItemNameByLabel(m_Project->m_Binary, "holder", attr->holder);
    if (holder == nullptr) {
        return nullptr;
    }
    s64 i = 0;
    for (; i < 20; i++) {
        if (strcmp(holder, s_VoiceTable[i].holder) == 0) {
            // FAKE: keeps one use of the index below for all rounds of the loop, as in the original.
            FAKE_VALUE(i);
            goto found;
        }
    }
    return nullptr;
found:
    // The entries that take their voice from the character's data, 10 to 16.
    // FAKE: a bit test (10 to 16, and 20 past the end) before the range check: the original has both.
    if ((0x11fc00ULL >> i) & 1) {
        if (static_cast<u64>(i - 10) > 6) {
            return nullptr;
        }
        const char* name = s_VoiceTable[i].dataName;
        if (const wld::fld::data::PartyData* party = wld::fld::data::FindPartyData(name)) {
            return party->voiceSE;
        }
        if (const wld::fld::npc::NpcData* npc = wld::fld::data::FindNpcData(name)) {
            return npc->voiceSE;
        }
        return nullptr;
    }
    return s_VoiceTable[i].voice;
}

/** The text's place in a sorted list for the game's language, 0 when no file has the text. */
// FAKE: noinline: the original calls it as a function.
__attribute__((noinline)) u32 Manager::getSortIndex(const char* label) {
    s32 language = sys::g_Language;
    u32 result = 0;
    for (const FileEntry& entry : m_Files) {
        MessageFile* file = entry.first;
        if (!file->isFlag(fs::File::FLAG_READY)) {
            continue;
        }
        const LMS_MessageBinary* msg = file->m_Binary;
        if (msg->lbl1 == -1) {
            continue;
        }
        s32 index = LMS_GetTextIndexByLabel(msg, label);
        if (index < 0) {
            continue;
        }
        const TextAttr* attr = AttrOfText(msg, index);
        switch (language) {
        case nn::settings::Language_Chinese:
        case nn::settings::Language_SimplifiedChinese:
            result = attr->sortIndex[2];
            break;
        case nn::settings::Language_Taiwanese:
        case nn::settings::Language_TraditionalChinese:
            result = attr->sortIndex[1];
            break;
        default:
            result = attr->sortIndex[0];
            break;
        }
        break;
    }
    return result;
}

/**
 * Whether the top of `chr` is above the tail's border on screen (UI_PARAM_TOGE_CHECK_BORDER_Y, in pixels of a
 * 1080-line screen).
 */
bool Manager::isTogeOverLimit(const wld::chr::ChrHandle& chr) {
    f32 border = GetParameter("UI_PARAM_TOGE_CHECK_BORDER_Y", 0)->m_Float;
    wld::chr::Chr* target = chr.get();
    math::Vec3 top = target->m_Position + math::Vec3(0.0f, target->m_HitHeight, 0.0f);
    math::Vec3 screen(0.0f, 0.0f, 0.0f);
    gfx::cam::Viewproj* view = g_Wld->m_GfxObj->getCamera3d();
    if (!view->calcScreenPos(&screen, top)) {
        screen = math::Vec3(0.0f, 0.0f, 0.0f);
    }
    f32 y = screen.get_y() * 1080.0f * 0.5f;
    return y > static_cast<f32>(static_cast<s32>(border));
}

MessageFile::~MessageFile() {
    LMS_CloseMessage(m_Binary);
}

/** Hands the loaded message file to LibMessageStudio. */
void MessageFile::_setupTask() {
    m_Binary = LMS_InitMessage(getData());
    onFlag(FLAG_READY);
}

/** The file has a set-up step. */
bool MessageFile::_needsSetup() {
    return true;
}

}  // namespace msg
