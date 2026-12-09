// msg::ProjectFile and msg::MessageFile: the message files of the file system.

#include "msg/message_file.h"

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
#include "wld/res/res.h"
#include "fs/memory.h"

// The file's destructors reach the hooks directly: they belong to this unit.
extern "C" {
__attribute__((visibility("hidden"))) LMS_MallocFunc LMSi_MallocFunc;
__attribute__((visibility("hidden"))) LMS_FreeFunc LMSi_FreeFunc;
}

// An entry of the field's parameter table and its lookup (src/script/field.cpp).
struct FieldData {
    const char* m_Id;
    f32 m_Float;           // 0x8
    const char* m_String;  // 0x10
};
const FieldData* GetParameter(const char* id, s32 offset);

namespace msg {

ProjectFile::~ProjectFile() { LMS_CloseProject(m_Binary); }

void ProjectFile::_setupTask() {
    m_Binary = LMS_InitProject(getData());
    onFlag(FLAG_READY);
}

bool ProjectFile::_needsSetup() { return true; }

namespace {

// The depth of the first window of each group; each further one lies 1 deeper.
const f32 DEPTH_TARGET = -100.0f;
const f32 DEPTH_NO_TARGET = -50.0f;
const f32 DEPTH_PRIORITY = -10.0f;

}  // namespace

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

// Defined after update: its lambdas are numbered in file order, and the names of update's
// sort instantiations hold their numbers.
void Manager::deleteMessages() {
    while (!m_Messages.empty()) {
        Message& message = m_Messages.back();
        if (message.IsLinked()) {
            m_Messages.erase(message);
        }
        delete &message;
    }
}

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

nn::util::Color4u8 Manager::getTextColor(const char* label) {
    u32 style = getStyleIndex(label);
    LMS_ProjectBinary* project = m_Project->m_Binary;
    nn::util::Color4u8 color;
    s32 index = LMS_GetStyleBaseColorIndex(project, style);
    if (index >= 0) {
        // FAKE: the LMS colour goes straight into the result (docs/FAKES.md).
        LMS_GetColor(project, index, reinterpret_cast<LMS_Color*>(&color));
    } else {
        color = nn::util::Color4u8::ConstantWhite;
    }
    return color;
}

// Style `index` of the UI data, or null.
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

// 0x710028b104
const UIStyleData* Manager::getStyleData(const char* label) {
    const UIStyleData* data = FindStyleData(getStyleIndex(label));
    if (data == nullptr) {
        data = FindStyleData(0);
    }
    return data;
}

// The size of the text with this label in the first ready file that has it, or of a space. The
// copies of a label's text have it in place; the other callers call getTextSize.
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

// 0x71002899fc
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) s32 Manager::getTextSize(const char* label) {
    return LabelTextSize(m_Files, label, sizeof(u" "));
}

// 0x7100289788
void Manager::loadMapSlot(const char* fileName) {
    releaseMapSlot();
    std::vector<std::string> names;
    util::Split(names, std::string(fileName), ',');
    for (size_t i = 0; i < names.size(); i++) {
        loadFile(names[i].c_str(), 1);
    }
}

// 0x710028a464
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) size_t Manager::copyLabelText(__attribute__((noescape)) u16* out, size_t outSize, const char* label, bool pageBreaks, bool kana,
                              bool unused) {
    const u16* text = getText(label);
    return copyText(out, outSize, text, LabelTextSize(m_Files, label, sizeof(char16_t)), pageBreaks, kana);
}

namespace {

// The directory of each language under contents:/msg, by sys::g_Language (0x7100ebd4d0; the
// first is used for languages out of range).
struct LanguageDir {
    s32 language;
    const char* name;
};
const LanguageDir s_LanguageDirs[17] = {
    {0, "JPja"},        {1, "US_English_Final"}, {2, "EU_French"},  {3, "EU_German"},
    {4, "EU_Italian"},  {5, "EU_Spanish"},       {6, "CNzh"},       {7, "KRko"},
    {8, "EU_Dutch"},    {9, "EU_English"},       {10, "EU_English"}, {11, "TWzh"},
    {12, "EU_English"}, {13, "US_French"},       {14, "US_Spanish"}, {15, "CNzh"},
    {16, "TWzh"},
};

const char* GetLanguageDir() {
    u32 language = static_cast<u32>(sys::g_Language) - 1;
    u64 index = 0;
    if (language < 16) {
        index = static_cast<u64>(language) + 1;
    }
    return s_LanguageDirs[index].name;
}

// The attributes of a text in the ATR1 block (the record size is the block's second word).
struct TextAttr {
    u32 sortIndex[3];  // 0x00: for most languages, for languages 11 and 16, for 6 and 15
    u8 holder;         // 0x0c: an item of the "holder" list
};

// The attribute record of the text with this label in the first ready file that has it.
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
        const u32* block = static_cast<const u32*>(msg->common.blocks[msg->atr1].data);
        return reinterpret_cast<const TextAttr*>(reinterpret_cast<const u8*>(block) + 8 + block[1] * index);
    }
    return nullptr;
}

}  // namespace

// 0x71002886dc
Manager::Manager() {
    m_DebugHideDemoBalloon = false;
    u8* raw = reinterpret_cast<u8*>(this);
#define MSG_RAW(T, off) (*reinterpret_cast<T*>(raw + (off)))
    MSG_RAW(s32, 0x50) = 0;
    MSG_RAW(u8, 0x54) = 1;
    MSG_RAW(u16, 0x60) = 0;
    MSG_RAW(f32, 0x78) = 186.0f;
    MSG_RAW(f32, 0x7c) = 52.0f;
    MSG_RAW(f32, 0x80) = 1.0f;
    MSG_RAW(f32, 0x84) = 0.157f;
    MSG_RAW(f32, 0x88) = 0.36f;
    MSG_RAW(f32, 0x8c) = 0.3f;
    MSG_RAW(f32, 0x94) = 5.0f;
    MSG_RAW(f32, 0x98) = 0.2f;
    MSG_RAW(f32, 0x9c) = 0.7f;
    MSG_RAW(f32, 0xa0) = 0.5f;
    MSG_RAW(s32, 0xa4) = 5;
    m_KeyDelayFrame = 5;
    MSG_RAW(s32, 0xac) = 20;
    MSG_RAW(s32, 0xb4) = 150;
    MSG_RAW(s32, 0xb8) = 1000;
    MSG_RAW(s32, 0xbc) = 8000;
    MSG_RAW(s32, 0xc4) = 0;
    m_NotificationWait = 28;
    m_NotificationQuickWait = 13;
    m_LectureWait = 700;
    MSG_RAW(s32, 0xd4) = 300;
    MSG_RAW(f32, 0xd8) = 0.6f;
    m_TogeAutoMargin = 350;
    m_MonosiriBalloonOffsetX = 1.0f;
    m_MonosiriBalloonOffsetZ = -1.0f;
    m_AddScrollFrames = 12;
    MSG_RAW(f32, 0xf4) = 0.25f;
    MSG_RAW(f32, 0xb0) = 1.0f;
    char path[0x100];
    snprintf(path, sizeof(path), "contents:/msg/%s/msg.msbp", GetLanguageDir());
    m_Project = fs::g_Manager->openNow<ProjectFile>(path, &fs::g_Memory);
    static const char* const kFiles[] = {"glossary", "global", "hint", "hint_enemy", "item", "mail", "luigi", "ui", "kpa", "las", "epilogue", "field_tutorial", "shop", "gor_shop", "tik_shop", "hint_npc", "hint_party", "peach", "stage_global", "gallery", "article_plural"};
    for (const char* name : kFiles) {
        loadFile(name, 0);
    }
    MSG_RAW(f32, 0xb0) = (sys::g_Language == 0 || sys::g_Language == 6 || sys::g_Language == 7) ? 1.5f : 2.0f;
#undef MSG_RAW
}

// 0x7100288c90
void Manager::loadFile(const char* name, s32 slot) {
    char path[0x100];
    snprintf(path, sizeof(path), "contents:/msg/%s/%s.msbt", GetLanguageDir(), name);
    if (!fs::g_Manager->exists(path)) {
        return;
    }
    MessageFile* file = fs::g_Manager->open<MessageFile>(path, &fs::g_Memory);
    m_Files.push_back(std::make_pair(file, slot));
}

// 0x7100289c6c
s32 Manager::copyLabelCaseText(u16* out, s32 outSize, const char* label, bool lower, bool upper) {
    if (label == nullptr) {
        return 0;
    }
    const u16* text = getText(label);
    return copyCaseText(out, outSize, text, LabelTextSize(m_Files, label, sizeof(char16_t)), lower, upper);
}

namespace {

// Changes the case of the first letter of `text` (`count` units), skipping tags. In Dutch an
// "IJ" pair changes together.
void ChangeFirstCase(u16* text, s32 count, bool toLower) {
    bool dutch = sys::g_Language == 8;
    for (s32 i = 0; i < count; i++) {
        u16 c = text[i];
        if (c == LMS_CHAR_TAG) {
            i += 3 + text[i + 3];
            continue;
        }
        if (c == LMS_CHAR_TAG_END) {
            i += 2;
            continue;
        }
        if (c == 0 || !iswalpha(c)) {
            break;
        }
        u16 first = toLower ? u'A' : u'a';
        if (static_cast<u16>(c - first) >= 26) {
            break;
        }
        u16 letterI = toLower ? u'I' : u'i';
        u16 letterJ = toLower ? u'J' : u'j';
        if (dutch && i + 1 < count && c == letterI && text[i + 1] == letterJ) {
            text[i] = toLower ? u'i' : u'I';
            text[i + 1] = toLower ? u'j' : u'J';
        } else {
            text[i] = toLower ? c + 0x20 : c - 0x20;
        }
        break;
    }
}

}  // namespace

// 0x7100289e6c
s32 Manager::copyCaseText(u16* out, s32 outSize, const u16* text, size_t size, bool lower, bool upper) {
    s32 outUnits = outSize >> 1;
    size_t count = 0;
    if (outUnits - 1 != 0 && size > 1) {
        u16* dst = out;
        const u16* src = text;
        for (;;) {
            u16 c = *src;
            if (c == LMS_CHAR_TAG) {
                const u16* tag = src;
                dst[0] = LMS_CHAR_TAG;
                dst[1] = src[1];
                dst[2] = src[2];
                dst[3] = src[3];
                dst += 4;
                src += 3;
                for (u16 k = 0; k < tag[3] / 2; k++) {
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
            if (count >= static_cast<size_t>(outUnits - 1) || static_cast<size_t>(src - text) >= size / 2) {
                break;
            }
        }
    }
    if (lower && outSize > 1) {
        ChangeFirstCase(out, outUnits, true);
    }
    if (upper && outSize > 1) {
        ChangeFirstCase(out, outUnits, false);
    }
    return count;
}

// 0x710028a0f0
size_t Manager::copyText(u16* out, size_t outSize, const u16* text, size_t size, bool pageBreaks, bool kana) {
    size_t outUnits = outSize / 2 - 1;
    size_t count = 0;
    u16* dst = out;
    if (outUnits != 0 && size > 1) {
        const u16* src = text;
        for (;;) {
            u16 c = *src;
            if (c == 0) {
                break;
            }
            if (c == LMS_CHAR_TAG) {
                // A page break (group 0, type 4) becomes two line feeds.
                if (pageBreaks && src[1] == 0 && src[2] == 4) {
                    *dst++ = u'\n';
                    *dst++ = u'\n';
                }
                src += 3 + src[3] / 2;
            } else if (c == LMS_CHAR_TAG_END) {
                src += 2;
            } else if (c == u'\n' && !pageBreaks) {
                // dropped
            } else if (kana) {
                // TODO: the sort reading: hiragana become katakana (+0x60), the full-width
                // letter ranges move by 0x120, small tsu becomes tsu, and the other characters
                // are looked up in the reading tables (0x7100ebd7d8 for languages 5 and 14,
                // 0x7100ebd9c8 otherwise: {characters, two-unit reading}).
                if (static_cast<u16>(c - 0x3041) < 0x56) {
                    c += 0x60;
                }
                *dst++ = c;
            } else {
                *dst++ = c;
            }
            count = dst - out;
            src++;
            if (count >= outUnits || static_cast<size_t>(src - text) >= size / 2) {
                break;
            }
        }
    }
    *dst = 0;
    return count;
}

// 0x710028a658
s32 Manager::getCharNum(const char* label) {
    const u16* text = getText(label);
    s32 units = sizeof(u" ");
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
    for (s32 i = 0; i < units; i++, text++) {
        switch (*text) {
        case 0:
            return count;
        case u'\n':
            break;
        case LMS_CHAR_TAG:
            // A ruby tag (group 0, type 0) counts as its base text.
            if (text[1] == 0 && text[2] == 0) {
                count += text[5] / 2;
            }
            text += 3 + text[3] / 2;
            break;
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

struct VoiceEntry {
    const char* holder;
    const char* voice;
    const char* dataName;
};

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
    {"Christine", nullptr, "\xE3\x82\xAF\xE3\x83\xAA\xE3\x82\xB9\xE3\x83\x81\xE3\x83\xBC\xE3\x83\x8C"},
    {"Nokotaro", nullptr, "\xE3\x83\x8E\xE3\x82\xB3\xE3\x82\xBF\xE3\x83\xAD\xE3\x82\xA6"},
    {"Cloud", nullptr, "\xE3\x82\xAF\xE3\x83\xA9\xE3\x82\xA6\xE3\x83\x80"},
    {"Yoshi", nullptr, "\xE3\x83\x81\xE3\x83\x93\xE3\x83\xA8\xE3\x83\x83\xE3\x82\xB7\xE3\x83\xBC"},
    {"Vivian", nullptr, "\xE3\x83\x93\xE3\x83\x93\xE3\x82\xA2\xE3\x83\xB3"},
    {"Barrel", nullptr, "\xE3\x83\x90\xE3\x83\xAC\xE3\x83\xAB"},
    {"Chuchulina", nullptr, "\xE3\x83\x81\xE3\x83\xA5\xE3\x83\x81\xE3\x83\xA5\xE3\x83\xAA\xE3\x83\xBC\xE3\x83\x8A"},
    {"Koopa", "SE_SYS_MSG_KPA", nullptr},
    {"Peach", "SE_SYS_MSG_PCH", nullptr},
    {"System_Aji", "SE_SYS_MSG_System_aji", nullptr},
};

}  // namespace

static inline const char* FindHolder(const std::vector<Manager::FileEntry>& files,
                                     ProjectFile* project, const char* label) {
    const TextAttr* attr = FindTextAttr(files, label);
    if (attr == nullptr) {
        return nullptr;
    }
    return LMS_GetAttrListItemNameByLabel(project->m_Binary, "holder", attr->holder);
}

// 0x710028acc8
const char* Manager::getHolder(const char* label) {
    return FindHolder(m_Files, m_Project, label);
}

// 0x710028a88c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) const char* Manager::getVoice(const char* label) {
    const char* holder = FindHolder(m_Files, m_Project, label);
    if (holder == nullptr) {
        return nullptr;
    }
    s32 index = -1;
    for (s32 i = 0; i < 20; i++) {
        if (strcmp(holder, s_VoiceTable[i].holder) == 0) {
            index = i;
            break;
        }
    }
    switch (index) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 17:
    case 18:
    case 19:
        return s_VoiceTable[index].voice;
    case 10:
    case 11:
    case 12:
    case 13:
    case 14:
    case 15:
    case 16: {
        const char* name = s_VoiceTable[index].dataName;
        if (const wld::fld::data::PartyData* party = wld::fld::data::FindPartyData(name)) {
            return party->voiceSE;
        }
        if (const wld::fld::npc::NpcData* npc = wld::fld::data::FindNpcData(name)) {
            return npc->voiceSE;
        }
        return nullptr;
    }
    default:
        return nullptr;
    }
}

// 0x710028ae5c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) u32 Manager::getSortIndex(const char* label) {
    const TextAttr* attr = FindTextAttr(m_Files, label);
    if (attr == nullptr) {
        return 0;
    }
    switch (sys::g_Language) {
    case 6:
    case 15:
        return attr->sortIndex[2];
    case 11:
    case 16:
        return attr->sortIndex[1];
    default:
        return attr->sortIndex[0];
    }
}

// 0x710028b014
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

MessageFile::~MessageFile() { LMS_CloseMessage(m_Binary); }

void MessageFile::_setupTask() {
    m_Binary = LMS_InitMessage(getData());
    onFlag(FLAG_READY);
}

bool MessageFile::_needsSetup() { return true; }

}  // namespace msg
