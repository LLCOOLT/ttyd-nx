// fs::ResFile: a model archive (.bfres). Its setup registers the archive with the graphics code and
// loads the ELF modules among its external files, by name.

#include <string.h>

#include "fs/elf_file.h"
#include "fs/gfx_file.h"
#include "gfx/manager.h"
#include "gfx/util/texture.h"
#include "mem/manager.h"
#include "nn/g3d/g3d_ResFile.h"

namespace gfx {
// The archive's registration with the graphics code (0x7100250380).
void RegisterResFile(nn::g3d::ResFile* file);
// The per-model bindings of an archive (0x70 bytes; built by 0x7100921608, destroyed by
// 0x7100922664).
class ResFileBindings {
public:
    ResFileBindings(fs::ResFile* file, nn::g3d::ResFile* resFile);
    ~ResFileBindings();
    u8 pad_00[0x70];
};
}  // namespace gfx

namespace fs {

ResFile::ResFile(Manager* manager, const char* name, nn::MemoryResource* memory)
    : GfxFile(manager, name, memory), m_Blocks(nullptr), m_Bindings(nullptr) {}

// 0x710023779c (deleting: 0x71002379f0)
ResFile::~ResFile() {
    if (getData() != nullptr) {
        if (isFlag(FLAG_REGISTERED)) {
            gfx::util::FinalizeResFileTextures(nn::g3d::ResFile::ResCast(getData()));
            nn::g3d::ResFile::ResCast(getData())->ReleaseTexture();
            nn::g3d::ResFile::ResCast(getData())->Cleanup(gfx::g_Manager->getDevice());
            nn::g3d::ResFile::ResCast(getData())->ReleaseMemoryPool();
            offFlag(FLAG_REGISTERED);
            for (std::map<std::string, void*>::iterator it = m_EmbeddedFiles.begin(); it != m_EmbeddedFiles.end();
                 ++it) {
                if (it->second != nullptr) {
                    mem::g_Manager->GetAllocator(0)->Free(it->second);
                }
            }
            m_EmbeddedFiles.clear();
        }
        if (auto* blocks = m_Blocks) {
            if (blocks->m_Blocks != nullptr) {
                for (s32 i = 0; i < blocks->m_Count; i++) {
                    if (blocks->m_Blocks[i] != nullptr) {
                        mem::g_Manager->GetAllocator(0)->Free(blocks->m_Blocks[i]);
                    }
                }
            }
            if (blocks->m_Blocks != nullptr) {
                mem::g_Manager->GetAllocator(0)->Free(blocks->m_Blocks);
            }
            mem::g_Manager->GetAllocator(0)->Free(blocks);
        }
        if (m_Bindings != nullptr) {
            delete m_Bindings;
        }
    }
}

// 0x7100237a34
void ResFile::_setupTask() {
    if (getData() != nullptr && !isFlag(FLAG_DISCARD)) {
        if (!isFlag(FLAG_REGISTERED)) {
            nn::g3d::ResFile::ResCast(getData())->Setup(gfx::g_Manager->getDevice());
            gfx::RegisterResFile(nn::g3d::ResFile::ResCast(getData()));
            onFlag(FLAG_REGISTERED);
        }
        u16 count = nn::g3d::ResFile::ResCast(getData())->GetExternalFileCount();
        for (s32 i = 0; i < count; i++) {
            nn::g3d::ResFile::ExternalFile* ext = nn::g3d::ResFile::ResCast(getData())->GetExternalFile(i);
            if (ext->data[0] == 0x7f && ext->data[1] == 'E' && ext->data[2] == 'L' && ext->data[3] == 'F') {
                const char* text = nn::g3d::ResFile::ResCast(getData())->GetExternalFileName(i);
                u8* image = ext->data;
                Elf* elf = new Elf();
                elf->load(image);
                m_EmbeddedFiles[std::string(text)] = elf;
            }
        }
        if (m_Bindings == nullptr) {
            m_Bindings = new gfx::ResFileBindings(this, nullptr);
        }
        if (m_Blocks == nullptr) {
            BlockTable* table = new BlockTable;
            table->m_File = this;
            table->m_Count = 0;
            table->m_Blocks = nullptr;
            table->m_Count = nn::g3d::ResFile::ResCast(getData())->GetModelCount();
            if (table->m_Count != 0) {
                table->m_Blocks = new void*[table->m_Count];
                for (s32 i = 0; i < table->m_Count; i++) {
                    table->m_Blocks[i] = nullptr;
                }
            }
            m_Blocks = table;
        }
    }
    onFlag(FLAG_READY);
}

}  // namespace fs
