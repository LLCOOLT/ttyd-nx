// LibMessageStudio: loading message and project files and looking things up in them.

#include "msg/lms.h"

extern "C" {

static const LMS_FileHeader* LMSi_GetFileHeader(const LMS_Binary* binary) {
    return reinterpret_cast<const LMS_FileHeader*>(binary->file);
}

static const LMS_BlockHeader* LMSi_GetBlockHeader(const LMS_Binary* binary, size_t offset) {
    return reinterpret_cast<const LMS_BlockHeader*>(binary->file + offset);
}

// 0x7100287850
void LMSi_AnalyzeBinary(LMS_Binary* binary, const char* magic, s32 version) {
    binary->encoding = LMSi_GetFileHeader(binary)->encoding;
    binary->numBlocks = LMSi_GetFileHeader(binary)->numBlocks;
    if (binary->numBlocks == 0) {
        binary->blocks = nullptr;
        binary->fileSize = LMSi_GetFileHeader(binary)->fileSize;
        return;
    }
    binary->blocks = static_cast<LMS_Block*>(LMSi_Malloc(binary->numBlocks * sizeof(LMS_Block)));
    binary->fileSize = LMSi_GetFileHeader(binary)->fileSize;
    size_t offset = sizeof(LMS_FileHeader);
    for (s32 i = 0; i < binary->numBlocks; i++) {
        LMS_Block* block = &binary->blocks[i];
        block->data = binary->file + offset + sizeof(LMS_BlockHeader);
        for (s32 j = 0; j < 4; j++) {
            block->type[j] = LMSi_GetBlockHeader(binary, offset)->type[j];
        }
        block->size = LMSi_GetBlockHeader(binary, offset)->size;
        block->reserved = LMSi_GetBlockHeader(binary, offset)->reserved;
        offset = (offset + sizeof(LMS_BlockHeader) + block->size + 0xF) & ~static_cast<size_t>(0xF);
    }
}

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

// 0x7100287960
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

// 0x7100287b80
// FAKE: noinline (docs/FAKES.md): main calls it out of line from msg::Manager callers.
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

// 0x7100287cb0
const void* LMS_GetTextByLabel(const LMS_MessageBinary* msg, const char* label) {
    s32 index = LMS_GetTextIndexByLabel(msg, label);
    if (index < 0) {
        return nullptr;
    }
    return LMS_GetText(msg, index);
}

static s32 LMS_GetStyleIndex(const LMS_MessageBinary* msg, s32 index) {
    if (msg->tsy1 == -1) {
        return -3;
    }
    return static_cast<const s32*>(msg->common.blocks[msg->tsy1].data)[index];
}

// 0x7100287df0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) s32 LMS_GetStyleIndexByLabel(const LMS_MessageBinary* msg, const char* label) {
    s32 index = LMS_GetTextIndexByLabel(msg, label);
    if (index < 0) {
        return index;
    }
    return LMS_GetStyleIndex(msg, index);
}

// 0x7100287f40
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

static s32 LMS_GetColorIndexByLabel(const LMS_ProjectBinary* prj, const char* label) {
    if (prj->clb1 == -1) {
        return -2;
    }
    return LMSi_SearchLabelByName(&prj->common, prj->clb1, label);
}

// 0x71002883d0
s32 LMS_GetColorByLabel(const LMS_ProjectBinary* prj, const char* label, LMS_Color* color) {
    return LMS_GetColor(prj, LMS_GetColorIndexByLabel(prj, label), color);
}

static s32 LMS_GetAttrIndexByLabel(const LMS_ProjectBinary* prj, const char* label) {
    if (prj->alb1 == -1) {
        return -2;
    }
    return LMSi_SearchLabelByName(&prj->common, prj->alb1, label);
}

static const char* LMS_GetAttrListItemName(const LMS_ProjectBinary* prj, s32 attr, s32 index) {
    if (prj->ati2 == -1) {
        return nullptr;
    }
    const LMS_AttrInfoTable* info = static_cast<const LMS_AttrInfoTable*>(prj->common.blocks[prj->ati2].data);
    if (attr >= static_cast<s32>(info->count)) {
        return nullptr;
    }
    if (info->entries[attr].type != LMS_ATTR_TYPE_LIST) {
        return nullptr;
    }
    if (prj->ali2 == -1) {
        return nullptr;
    }
    const LMS_OffsetTable* lists = static_cast<const LMS_OffsetTable*>(prj->common.blocks[prj->ali2].data);
    const LMS_OffsetTable* list = reinterpret_cast<const LMS_OffsetTable*>(
        reinterpret_cast<const u8*>(lists) + lists->offsets[info->entries[attr].listIndex]);
    if (index >= static_cast<s32>(list->count)) {
        return nullptr;
    }
    return reinterpret_cast<const char*>(list) + list->offsets[index];
}

// 0x7100288550
const char* LMS_GetAttrListItemNameByLabel(const LMS_ProjectBinary* prj, const char* label, s32 index) {
    s32 attr = LMS_GetAttrIndexByLabel(prj, label);
    if (attr < 0) {
        return nullptr;
    }
    return LMS_GetAttrListItemName(prj, attr, index);
}

}  // extern "C"
