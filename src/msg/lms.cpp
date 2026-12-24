// LibMessageStudio: loading message and project files and looking things up in them.

#include "msg/lms.h"

extern "C" {

/**
 * The allocation hooks. They belong to the library, not to msg::Manager's unit: there they are only declared,
 * so alias analysis does not know their size and keeps the constructor's byte and memset stores ahead of
 * LMS_SetMemFuncs's two stores, as in main. Hidden, so every unit still reaches them directly (adrp), as main
 * does.
 */
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) LMS_MallocFunc LMSi_MallocFunc;
__attribute__((visibility("hidden"))) LMS_FreeFunc LMSi_FreeFunc;

/** SEARCH */
static s32 LMSi_SearchLabelByName(const LMS_Binary* binary, s32 block, const char* label) {
    size_t length = 0;
    while (label[length++] != '\0') {
    }
    s32 size = length - 1;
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
    u32 i = 0;
    for (;;) {
        u8 labelLength = bytes[offset];
        if (labelLength + 1 == static_cast<s32>(length)) {
            size_t start = static_cast<size_t>(offset) + 1;
            const char* name = reinterpret_cast<const char*>(bytes + start);
            if (LMSi_CompareLabel(label, name, size) == 0) {
                return *reinterpret_cast<const u32*>(bytes + (start + labelLength));
            }
        }
        if (++i == count) {
            return -1;
        }
        offset += labelLength + 5;
    }
    return -1;
}

/**
 * The label search. LibMessageStudio is built at -O2 (configure.py): the label-size test of the compare stays
 * in the loop, where -O3's non-trivial unswitching versions the loop on it. The length is compared as an int,
 * the compare runs over the label's own size.
 */
static s32 LMSi_SearchBlockByName(const LMS_Binary* binary, const char* name) {
    s32 index = -1;
    for (u16 i = 0; i < binary->numBlocks; i++) {
        if (LMSi_MemCmp(binary->blocks[i].type, name, 4)) {
            index = i;
            break;
        }
    }
    return index;
}

/** Loads a message file. */
LMS_MessageBinary* LMS_InitMessage(const void* file) {
    LMS_MessageBinary* msg = static_cast<LMS_MessageBinary*>(LMSi_Malloc(sizeof(LMS_MessageBinary)));
    msg->common.file = static_cast<const u8*>(file);
    LMSi_AnalyzeBinary(&msg->common, "MsgStdBn", 3);
    msg->lbl1 = LMSi_SearchBlockByName(&msg->common, "LBL1");
    msg->txt2 = LMSi_SearchBlockByName(&msg->common, "TXT2");
    msg->atr1 = LMSi_SearchBlockByName(&msg->common, "ATR1");
    msg->ato1 = LMSi_SearchBlockByName(&msg->common, "ATO1");
    msg->tsy1 = LMSi_SearchBlockByName(&msg->common, "TSY1");
    return msg;
}

/** No address in main: inlined at link into the msg::Manager callers (with the -O2 search). */
s32 LMS_GetTextIndexByLabel(const LMS_MessageBinary* msg, const char* label) {
    if (msg->lbl1 == -1) {
        return -2;
    }
    return LMSi_SearchLabelByName(&msg->common, msg->lbl1, label);
}

/** Text `index` of a message file, or null. */
static const void* LMS_GetText(const LMS_MessageBinary* msg, s32 index) {
    if (msg->txt2 == -1) {
        return nullptr;
    }
    const u32* table = static_cast<const u32*>(msg->common.blocks[msg->txt2].data);
    if (index >= static_cast<s32>(table[0])) {
        return nullptr;
    }
    return reinterpret_cast<const u8*>(table) + table[index + 1];
}

/**
 * The length of text `index` in bytes without its end mark, -1 when there is no such text. A tag counts with
 * its parameters.
 */
// FAKE: noinline: main calls it out of line from msg::Manager callers.
__attribute__((noinline)) s32 LMS_GetTextSize(const LMS_MessageBinary* msg, s32 index) {
    const u8* text = static_cast<const u8*>(LMS_GetText(msg, index));
    if (text == nullptr) {
        return -1;
    }
    const u8* p = text;
    switch (msg->common.encoding) {
    case LMS_ENCODING_UTF8:
        for (;;) {
            u8 c = *p;
            size_t step;
            if (c == LMS_CHAR_TAG) {
                step = *reinterpret_cast<const u16*>(p + 5) + 7;
            } else if (c == LMS_CHAR_TAG_END) {
                step = 6;
            } else if (c == 0) {
                break;
            } else {
                step = 1;
            }
            p += step;
        }
        break;
    case LMS_ENCODING_UTF16:
        for (;;) {
            u16 c = *reinterpret_cast<const u16*>(p);
            size_t step;
            if (c == LMS_CHAR_TAG) {
                step = *reinterpret_cast<const u16*>(p + 6) + 8;
            } else if (c == LMS_CHAR_TAG_END) {
                step = 6;
            } else if (c == 0) {
                break;
            } else {
                step = 2;
            }
            p += step;
        }
        break;
    case LMS_ENCODING_UTF32:
        for (;;) {
            u32 c = *reinterpret_cast<const u32*>(p);
            size_t step;
            if (c == LMS_CHAR_TAG) {
                step = *reinterpret_cast<const u16*>(p + 8) + 10;
            } else if (c == LMS_CHAR_TAG_END) {
                step = 6;
            } else if (c == 0) {
                break;
            } else {
                step = 4;
            }
            p += step;
        }
        break;
    default:
        return -1;
    }
    return static_cast<s32>(p - text);
}

/** The text with this label, or null. */
const void* LMS_GetTextByLabel(const LMS_MessageBinary* msg, const char* label) {
    s32 index = LMS_GetTextIndexByLabel(msg, label);
    if (index < 0) {
        return nullptr;
    }
    return LMS_GetText(msg, index);
}

/** The style number of text `index`, -3 when the file has no styles. */
static s32 LMS_GetStyleIndex(const LMS_MessageBinary* msg, s32 index) {
    if (msg->tsy1 == -1) {
        return -3;
    }
    return static_cast<const s32*>(msg->common.blocks[msg->tsy1].data)[index];
}

/** The style index of the text called `label`, a negative number when there is no such text. */
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) s32 LMS_GetStyleIndexByLabel(const LMS_MessageBinary* msg, const char* label) {
    s32 index = LMS_GetTextIndexByLabel(msg, label);
    if (index < 0) {
        return index;
    }
    return LMS_GetStyleIndex(msg, index);
}

/** Loads a project file. */
LMS_ProjectBinary* LMS_InitProject(const void* file) {
    LMS_ProjectBinary* prj = static_cast<LMS_ProjectBinary*>(LMSi_Malloc(sizeof(LMS_ProjectBinary)));
    prj->common.file = static_cast<const u8*>(file);
    LMSi_AnalyzeBinary(&prj->common, "MsgPrjBn", 4);
    prj->clr1 = LMSi_SearchBlockByName(&prj->common, "CLR1");
    prj->clb1 = LMSi_SearchBlockByName(&prj->common, "CLB1");
    prj->ati2 = LMSi_SearchBlockByName(&prj->common, "ATI2");
    prj->alb1 = LMSi_SearchBlockByName(&prj->common, "ALB1");
    prj->ali2 = LMSi_SearchBlockByName(&prj->common, "ALI2");
    prj->tgg2 = LMSi_SearchBlockByName(&prj->common, "TGG2");
    prj->tag2 = LMSi_SearchBlockByName(&prj->common, "TAG2");
    prj->tgp2 = LMSi_SearchBlockByName(&prj->common, "TGP2");
    prj->tgl2 = LMSi_SearchBlockByName(&prj->common, "TGL2");
    prj->syl3 = LMSi_SearchBlockByName(&prj->common, "SYL3");
    prj->slb1 = LMSi_SearchBlockByName(&prj->common, "SLB1");
    prj->cti1 = LMSi_SearchBlockByName(&prj->common, "CTI1");
    return prj;
}

/** The index of the colour with this label, -2 when the project has no colours. */
static s32 LMS_GetColorIndexByLabel(const LMS_ProjectBinary* prj, const char* label) {
    if (prj->clb1 == -1) {
        return -2;
    }
    // FAKE: through a copy of the header: main reads the block list before it measures the label, only here.
    const LMS_Binary binary = prj->common;
    return LMSi_SearchLabelByName(&binary, prj->clb1, label);
}

/** The colour with this label: 0, -1 not found, -5 no colours. */
s32 LMS_GetColorByLabel(const LMS_ProjectBinary* prj, const char* label, LMS_Color* color) {
    return LMS_GetColor(prj, LMS_GetColorIndexByLabel(prj, label), color);
}

/** The index of the attribute with this label, -2 when the project has no attributes. */
static s32 LMS_GetAttrIndexByLabel(const LMS_ProjectBinary* prj, const char* label) {
    if (prj->alb1 == -1) {
        return -2;
    }
    return LMSi_SearchLabelByName(&prj->common, prj->alb1, label);
}

/** The name of entry `index` in the list of attribute `attr`, or null. */
static const char* LMS_GetAttrListItemName(const LMS_ProjectBinary* prj, s32 attr, s32 index) {
    if (prj->ati2 == -1) {
        return nullptr;
    }
    const LMS_AttrInfoTable* info = static_cast<const LMS_AttrInfoTable*>(prj->common.blocks[prj->ati2].data);
    if (attr >= static_cast<s32>(info->count)) {
        return nullptr;
    }
    const u8* entries = reinterpret_cast<const u8*>(info) + 4;
    if (entries[static_cast<u64>(attr) * 8] != LMS_ATTR_TYPE_LIST) {
        return nullptr;
    }
    if (prj->ali2 == -1) {
        return nullptr;
    }
    const LMS_OffsetTable* lists = static_cast<const LMS_OffsetTable*>(prj->common.blocks[prj->ali2].data);
    const LMS_OffsetTable* list = reinterpret_cast<const LMS_OffsetTable*>(
        reinterpret_cast<const u8*>(lists) + lists->offsets[reinterpret_cast<const LMS_AttrInfo*>(entries)[static_cast<u64>(attr)].listIndex]);
    if (index >= static_cast<s32>(list->count)) {
        return nullptr;
    }
    return reinterpret_cast<const char*>(list) + list->offsets[index];
}

/** Item `index` of the list attribute with this label, or null. */
const char* LMS_GetAttrListItemNameByLabel(const LMS_ProjectBinary* prj, const char* label, s32 index) {
    s32 attr = LMS_GetAttrIndexByLabel(prj, label);
    if (attr < 0) {
        return nullptr;
    }
    return LMS_GetAttrListItemName(prj, attr, index);
}

}  // extern "C"
