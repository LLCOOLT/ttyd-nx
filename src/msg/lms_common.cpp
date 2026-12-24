// LibMessageStudio: the reading of a file's header and block list and the label compare, shared by
// the message and project code (src/msg/lms.cpp). A file of its own: the loaders pass it the magic and the
// version, which it never reads, so it was compiled apart from them.

#include "msg/lms.h"

extern "C" {

static const LMS_FileHeader* LMSi_GetFileHeader(const LMS_Binary* binary) {
    return reinterpret_cast<const LMS_FileHeader*>(binary->file);
}

static const LMS_BlockHeader* LMSi_GetBlockHeader(const LMS_Binary* binary, size_t offset) {
    return reinterpret_cast<const LMS_BlockHeader*>(binary->file + offset);
}

/** Reads the file header and the block list. */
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

/** Compares `size` characters of two labels: 0 when they are equal. */
// FAKE: a function in a file of its own: the original has it inlined in the label searches, whose compare loop
// shows that it was compiled apart from them (the name's index is formed after the loop's counter).
s32 LMSi_CompareLabel(const char* a, const char* b, s32 size) {
    for (s32 i = 0; i < size; i++) {
        if (a[i] != b[i]) {
            return a[i] - b[i];
        }
    }
    return 0;
}

}  // extern "C"
