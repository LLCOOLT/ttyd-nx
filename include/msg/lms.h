#pragma once

// LibMessageStudio (LMS): Nintendo's runtime for the message files the game ships, `.msbt`
// (MsgStdBn: one file of labelled texts) and `.msbp` (MsgPrjBn: the project file with colours,
// attributes, tags and styles). The library is C. Its functions keep the `LMS_` prefix that
// the format's tools use; the binary has no symbols for them (see NAME_PROVENANCE.md).
//
// Both files start with a 0x20-byte header followed by blocks, each a 0x10-byte block header
// (four-character type, size) and its data, padded to 16 bytes.

#include <stddef.h>

#include "types.h"

extern "C" {

// Text encodings of a message file (header byte 0x0C).
enum LMS_Encoding {
    LMS_ENCODING_UTF8 = 0,
    LMS_ENCODING_UTF16 = 1,
    LMS_ENCODING_UTF32 = 2,
};

// Control characters inside a text.
const u32 LMS_CHAR_TAG = 0x0E;      // tag start: group, type, parameter size, parameters
const u32 LMS_CHAR_TAG_END = 0x0F;  // tag end: group, type

// Attribute types of the project file (ATI2).
const u8 LMS_ATTR_TYPE_LIST = 9;

// The header of a file as stored (the file size is not aligned).
struct __attribute__((packed)) LMS_FileHeader {
    char magic[8];
    u16 byteOrder;
    u16 pad_0A;
    u8 encoding;
    u8 version;
    u16 numBlocks;
    u16 pad_10;
    u32 fileSize;
    u8 pad_16[0xA];
};

// The header of a block as stored.
struct LMS_BlockHeader {
    char type[4];
    u32 size;
    u16 reserved;
    u8 pad_0A[6];
};

// One block of a loaded file.
struct LMS_Block {
    const void* data;
    char type[4];
    u32 size;
    u16 reserved;
};

// What both loaded files share.
struct LMS_Binary {
    const u8* file;
    size_t fileSize;
    u8 encoding;
    u16 numBlocks;
    LMS_Block* blocks;
};

// A loaded message file. Each member is the index of a block in `blocks`, or -1.
struct LMS_MessageBinary {
    LMS_Binary common;
    s32 lbl1;  // label hash table
    s32 txt2;  // texts
    s32 atr1;  // attributes of each text
    s32 ato1;  // attribute offsets
    s32 tsy1;  // style of each text
};

// A loaded project file. Each member is the index of a block in `blocks`, or -1.
struct LMS_ProjectBinary {
    LMS_Binary common;
    s32 clb1;  // colour labels
    s32 clr1;  // colours
    s32 alb1;  // attribute labels
    s32 ati2;  // attribute types
    s32 ali2;  // attribute lists
    s32 tgg2;  // tag groups
    s32 tag2;  // tags
    s32 tgp2;  // tag parameters
    s32 tgl2;  // tag list items
    s32 syl3;  // styles
    s32 slb1;  // style labels
    s32 cti1;  // source file names
};

// A table of offsets from its own start: a count, then one offset per entry (TXT2, CLR1-like).
struct LMS_OffsetTable {
    u32 count;
    u32 offsets[];
};

// Attribute type entry of ATI2.
struct LMS_AttrInfo {
    u8 type;
    u8 pad_01;
    u16 listIndex;
    u32 offset;
};

struct LMS_AttrInfoTable {
    u32 count;
    LMS_AttrInfo entries[];
};

// Colour entry of CLR1.
struct LMS_Color {
    u8 r, g, b, a;
};

struct LMS_ColorTable {
    u32 count;
    LMS_Color colors[];
};

// Style entry of SYL3.
struct LMS_Style {
    u32 regionWidth;
    u32 lineNum;
    s32 fontIndex;
    s32 baseColorIndex;
};

struct LMS_StyleTable {
    u32 count;
    LMS_Style styles[];
};

typedef void* (*LMS_MallocFunc)(size_t size);
typedef void (*LMS_FreeFunc)(void* ptr);

// The allocation hooks (0x7102505c58, 0x7102505c60), set by msg::Manager's constructor through
// the inlined LMS_SetMemFuncs. Defined in src/msg/message_file.cpp, that constructor's unit; until
// the constructor is written, data/lto_symbols.txt lists them as `extern` so that LTO does not
// fold the never-stored pointers to null.
__attribute__((visibility("hidden"))) extern LMS_MallocFunc LMSi_MallocFunc;
__attribute__((visibility("hidden"))) extern LMS_FreeFunc LMSi_FreeFunc;

// Reads the file header and the block list (0x7100287850).
void LMSi_AnalyzeBinary(LMS_Binary* binary, const char* magic, s32 version);

// Loads a message file (0x7100287960).
LMS_MessageBinary* LMS_InitMessage(const void* file);
// The size in bytes of text `index`, up to its terminator (0x7100287b80); -1 if there is none.
s32 LMS_GetTextSize(const LMS_MessageBinary* msg, s32 index);
inline bool LMSi_MemCmp(const char* a, const char* b, s32 size) {
    while (size > 0) {
        if (*a++ != *b++) {
            return false;
        }
        size--;
    }
    return true;
}

// The compare of a label with the stored one (the label search counts it up, as a for loop does).
inline bool LMSi_LabelEquals(const char* a, const char* b, s32 size) {
    for (s32 i = 0; i < size; i++) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

inline u32 LMSi_GetHashTableIndexFromLabel(const char* label, u32 numSlots) {
    u32 hash = 0;
    while (*label != '\0') {
        hash = hash * 0x492 + static_cast<signed char>(*label);
        label++;
    }
    return hash % numSlots;
}

// The hash table of a label block: a slot count, then {label count, offset} per slot. At each
// offset are the slot's labels: a length byte, the characters, the item index.
inline s32 LMSi_SearchLabelByName(const LMS_Binary* binary, s32 block, const char* label) {
    size_t length = 0;
    do {
    } while (label[length++] != '\0');
    const u32* table = static_cast<const u32*>(binary->blocks[block].data);
    const u8* bytes = reinterpret_cast<const u8*>(table);
    u32 slot = LMSi_GetHashTableIndexFromLabel(label, table[0]);
    s32 countIndex = slot * 2 + 1;
    u32 count = table[countIndex];
    if (count == 0) {
        return -1;
    }
    s32 offsetIndex = slot * 2 + 2;
    u32 offset = table[offsetIndex];
    for (u32 i = 0; i < count; i++) {
        u8 labelLength = bytes[offset];
        if (labelLength + 1 == length &&
            LMSi_LabelEquals(label, reinterpret_cast<const char*>(bytes + offset + 1), labelLength)) {
            return *reinterpret_cast<const u32*>(bytes + offset + 1 + labelLength);
        }
        offset += labelLength + 5;
    }
    return -1;
}

// The index of the text with this label: -1 not found, -2 no labels (inlined into every caller).
inline s32 LMS_GetTextIndexByLabel(const LMS_MessageBinary* msg, const char* label) {
    if (msg->lbl1 == -1) {
        return -2;
    }
    return LMSi_SearchLabelByName(&msg->common, msg->lbl1, label);
}
// The text with this label (0x7100287cb0), or null.
const void* LMS_GetTextByLabel(const LMS_MessageBinary* msg, const char* label);
// The style index of the text with this label (0x7100287df0): -1 not found, -2 no labels,
// -3 no styles.
s32 LMS_GetStyleIndexByLabel(const LMS_MessageBinary* msg, const char* label);

// Loads a project file (0x7100287f40).
LMS_ProjectBinary* LMS_InitProject(const void* file);
// The colour with this label (0x71002883d0): 0, -1 not found, -5 no colours.
s32 LMS_GetColorByLabel(const LMS_ProjectBinary* prj, const char* label, LMS_Color* color);
// Item `index` of the list attribute with this label (0x7100288550), or null.
const char* LMS_GetAttrListItemNameByLabel(const LMS_ProjectBinary* prj, const char* label, s32 index);

// Colour `index` (inlined by msg::Manager): 0, -1 out of range, -5 no colours.
inline s32 LMS_GetColor(const LMS_ProjectBinary* prj, s32 index, LMS_Color* color) {
    if (prj->clr1 == -1) {
        return -5;
    }
    const LMS_ColorTable* table = static_cast<const LMS_ColorTable*>(prj->common.blocks[prj->clr1].data);
    if (index >= static_cast<s32>(table->count)) {
        return -1;
    }
    color->r = table->colors[index].r;
    color->g = table->colors[index].g;
    color->b = table->colors[index].b;
    color->a = table->colors[index].a;
    return 0;
}

// The base colour index of style `index` (inlined by msg::Manager), negative if there is none.
inline s32 LMS_GetStyleBaseColorIndex(const LMS_ProjectBinary* prj, u32 index) {
    if (prj->syl3 == -1) {
        return -5;
    }
    const LMS_StyleTable* table = static_cast<const LMS_StyleTable*>(prj->common.blocks[prj->syl3].data);
    if (index >= table->count) {
        return -1;
    }
    return table->styles[index].baseColorIndex;
}

inline void LMS_SetMemFuncs(LMS_MallocFunc mallocFunc, LMS_FreeFunc freeFunc) {
    LMSi_MallocFunc = mallocFunc;
    LMSi_FreeFunc = freeFunc;
}

inline void* LMSi_Malloc(size_t size) { return LMSi_MallocFunc(size); }
inline void LMSi_Free(void* ptr) { LMSi_FreeFunc(ptr); }

inline void LMSi_CloseBinary(LMS_Binary* binary) {
    if (binary->blocks != nullptr) {
        LMSi_Free(binary->blocks);
    }
}

inline void LMS_CloseMessage(LMS_MessageBinary* msg) {
    LMSi_CloseBinary(&msg->common);
    LMSi_Free(msg);
}

inline void LMS_CloseProject(LMS_ProjectBinary* prj) {
    LMSi_CloseBinary(&prj->common);
    LMSi_Free(prj);
}

}  // extern "C"

namespace msg {

// The allocation hooks msg::Manager's constructor gives LMS_SetMemFuncs: the game's heap through
// operator new and delete (0x710028b214, 0x710028b230).
void* LmsMalloc(size_t size);
void LmsFree(void* ptr);

}  // namespace msg
