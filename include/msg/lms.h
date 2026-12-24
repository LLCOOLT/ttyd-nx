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

/** Text encodings of a message file (header byte 0x0C). */
enum LMS_Encoding {
    LMS_ENCODING_UTF8 = 0,
    LMS_ENCODING_UTF16 = 1,
    LMS_ENCODING_UTF32 = 2,
};

/** Control characters inside a text. */
const u32 LMS_CHAR_TAG = 0x0E;      // tag start: group, type, parameter size, parameters
const u32 LMS_CHAR_TAG_END = 0x0F;  // tag end: group, type

/** Attribute types of the project file (ATI2). */
const u8 LMS_ATTR_TYPE_LIST = 9;

/** The header of a file as stored (the file size is not aligned). */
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

/** The header of a block as stored. */
struct LMS_BlockHeader {
    char type[4];
    u32 size;
    u16 reserved;
    u8 pad_0A[6];
};

/** One block of a loaded file. */
struct LMS_Block {
    const void* data;
    char type[4];
    u32 size;
    u16 reserved;
};

/** What both loaded files share. */
struct LMS_Binary {
    const u8* file;
    size_t fileSize;
    u8 encoding;
    u16 numBlocks;
    LMS_Block* blocks;
};

/** A loaded message file. Each member is the index of a block in `blocks`, or -1. */
struct LMS_MessageBinary {
    LMS_Binary common;
    s32 lbl1;  // label hash table
    s32 txt2;  // texts
    s32 atr1;  // attributes of each text
    s32 ato1;  // attribute offsets
    s32 tsy1;  // style of each text
};

/** A loaded project file. Each member is the index of a block in `blocks`, or -1. */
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

/** A table of offsets from its own start: a count, then one offset per entry (TXT2, CLR1-like). */
struct LMS_OffsetTable {
    u32 count;
    u32 offsets[];
};

/** Attribute type entry of ATI2. */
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

/** Colour entry of CLR1. */
struct LMS_Color {
    u8 r, g, b, a;
};

struct LMS_ColorTable {
    u32 count;
    LMS_Color colors[];
};

/** Style entry of SYL3. */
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

/**
 * The allocation hooks of the library, set by msg::Manager's constructor through LMS_SetMemFuncs and defined in
 * src/msg/lms.cpp.
 */
// Kept (possibly original): hidden visibility, here and below: the original reaches it as from its own file.
__attribute__((visibility("hidden"))) extern LMS_MallocFunc LMSi_MallocFunc;
__attribute__((visibility("hidden"))) extern LMS_FreeFunc LMSi_FreeFunc;

/** Reads the file header and the block list. */
void LMSi_AnalyzeBinary(LMS_Binary* binary, const char* magic, s32 version);

/** Loads a message file. */
LMS_MessageBinary* LMS_InitMessage(const void* file);
/** The size in bytes of text `index`, up to its terminator; -1 if there is none. */
s32 LMS_GetTextSize(const LMS_MessageBinary* msg, s32 index);
/** Whether the first `size` bytes of `a` and `b` are the same. */
inline bool LMSi_MemCmp(const char* a, const char* b, s32 size) {
    while (size > 0) {
        if (*a++ != *b++) {
            return false;
        }
        size--;
    }
    return true;
}

/** Compares the first `size` characters of two labels: 0 if they are equal (src/msg/lms_common.cpp). */
s32 LMSi_CompareLabel(const char* a, const char* b, s32 size);

/** The slot of `label` in a hash table of `numSlots` slots. */
inline u32 LMSi_GetHashTableIndexFromLabel(const char* label, u32 numSlots) {
    u32 hash = 0;
    while (*label != '\0') {
        hash = hash * 0x492 + static_cast<signed char>(*label);
        label++;
    }
    return hash % numSlots;
}

/** The index of the text with this label: -1 not found, -2 no labels (src/msg/lms.cpp). */
s32 LMS_GetTextIndexByLabel(const LMS_MessageBinary* msg, const char* label);
/** The text with this label, or null. */
const void* LMS_GetTextByLabel(const LMS_MessageBinary* msg, const char* label);
/** The style index of the text with this label: -1 not found, -2 no labels, -3 no styles. */
s32 LMS_GetStyleIndexByLabel(const LMS_MessageBinary* msg, const char* label);

/** Loads a project file. */
LMS_ProjectBinary* LMS_InitProject(const void* file);
/** The colour with this label: 0, -1 not found, -5 no colours. */
s32 LMS_GetColorByLabel(const LMS_ProjectBinary* prj, const char* label, LMS_Color* color);
/** Item `index` of the list attribute with this label, or null. */
const char* LMS_GetAttrListItemNameByLabel(const LMS_ProjectBinary* prj, const char* label, s32 index);

/** Writes colour `index` to `color`: 0, -1 out of range, -5 no colours. */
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

/** The index of the base colour of style `index`, negative if there is none. */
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

/** Sets the functions the library allocates and frees memory with. */
inline void LMS_SetMemFuncs(LMS_MallocFunc mallocFunc, LMS_FreeFunc freeFunc) {
    LMSi_MallocFunc = mallocFunc;
    LMSi_FreeFunc = freeFunc;
}

/** Memory for the library, and its freeing. */
inline void* LMSi_Malloc(size_t size) {
    return LMSi_MallocFunc(size);
}
inline void LMSi_Free(void* ptr) {
    LMSi_FreeFunc(ptr);
}

/** Frees the block list of a loaded file. */
inline void LMSi_CloseBinary(LMS_Binary* binary) {
    if (binary->blocks != nullptr) {
        LMSi_Free(binary->blocks);
    }
}

/** Frees a message or project file (not its loaded data, which belongs to the caller). */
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

/**
 * The allocation hooks msg::Manager's constructor gives LMS_SetMemFuncs: the game's heap through operator new
 * and delete.
 */
void* LmsMalloc(size_t size);
void LmsFree(void* ptr);

}  // namespace msg
