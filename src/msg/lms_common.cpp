// LibMessageStudio: the reading of a file's header and block list, shared by the message and
// project loaders (src/msg/lms.cpp). A file of its own: the loaders pass it the magic and the
// version, which it never reads, so it was compiled apart from them.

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
    s32 count = binary->numBlocks;
    binary->fileSize = LMSi_GetFileHeader(binary)->fileSize;
    if (count == 0) {
        return;
    }
    size_t offset = sizeof(LMS_FileHeader);
    s32 i = 0;
    do {
        LMS_Block* block = &binary->blocks[i];
        block->data = binary->file + offset + sizeof(LMS_BlockHeader);
        for (s32 j = 0; j < 4; j++) {
            size_t off = offset + j;
            block->type[j] = binary->file[off];
        }
        size_t sizeOff = offset + offsetof(LMS_BlockHeader, size);
        block->size = *reinterpret_cast<const u32*>(binary->file + sizeOff);
        size_t resOff = offset + offsetof(LMS_BlockHeader, reserved);
        block->reserved = *reinterpret_cast<const u16*>(binary->file + resOff);
        offset = (offset + sizeof(LMS_BlockHeader) + block->size + 0xF) & ~static_cast<size_t>(0xF);
        i++;
    } while (i < binary->numBlocks);
}


}  // extern "C"
