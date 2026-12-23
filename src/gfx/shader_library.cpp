// gfx::ShaderLibrary: the game's shader archives, by name.

#include <cstring>

#include "fs/manager.h"
#include "gfx/manager.h"
#include "nn/util/util_StringUtil.h"
#include "nn/util/util_FormatString.h"
#include "fs/memory.h"
#include "gfx/shader.h"

namespace gfx {

/** The archives under contents:/shaders/. */
static const char* const s_ArchiveNames[] = {
    "basic",  "base",      "base_ex",      "chara",        "forward",
    "shadow", "lighting",  "reflection",   "posteft",      "tonemap",
    "aa",     "decal",     "filter",       "ui",           "font",
    "grass",  "final",     "housedoor",    "aurora_sheet", "layerd_tracing_paper",
    "virtual", "wave",     "ext",          "vat",          "tessellation",
    "change_layer", "receive_shadow",
};

/** Builds the programs of every shading model of `archive`. */
static void SetupPrograms(nn::g3d::ResShaderArchive* const& archive, nn::gfx::Device* device) {
    s32 modelCount = archive->GetShadingModelCount();
    for (s32 i = 0; i < modelCount; i++) {
        nn::g3d::ResShadingModel* model = archive->GetShadingModel(i);
        s32 programCount = model->GetShaderProgramCount();
        for (s32 j = 0; j < programCount; j++) {
            model->GetShaderProgram(j)->Update(device);
        }
    }
}

/** Opens the archive `name`, or every archive of the game's list when null, and adds it. */
void ShaderLibrary::load(const char* name) {
    for (const char* const* entry = s_ArchiveNames; entry != std::end(s_ArchiveNames); entry++) {
        if (name != nullptr && strcmp(*entry, name) != 0) {
            continue;
        }
        char path[0x100];
        nn::util::SNPrintf(path, sizeof(path), "contents:/shaders/%s.bfsha", *entry);
        fs::GfxFile* file = fs::g_Manager->openNow<fs::GfxFile>(path, &fs::g_Memory);
        nn::g3d::ResShaderArchive* archive = nn::g3d::ResShaderFile::ResCast(file->getData())->GetResShaderArchive();
        archive->Setup(&g_Manager->m_Device, nullptr, 0);
        m_Archives[*entry] = archive;
        archive->SetUserPtr(file);
        if (name != nullptr) {
            break;
        }
    }
    if (m_Archives.begin() == m_Archives.end()) {
        return;
    }
    nn::gfx::Device* device = &g_Manager->m_Device;
    if (name == nullptr) {
        for (auto& [archiveName, archive] : m_Archives) {
            SetupPrograms(archive, device);
        }
    } else {
        for (auto& [archiveName, archive] : m_Archives) {
            if (archiveName == name) {
                SetupPrograms(archive, device);
                break;
            }
        }
    }
}

// FAKE: a construction that makes this unit emit `std::__shared_ptr_emplace<Shader>` (its vtable and
// members), which the original places after ShaderLibrary::load; with the unit early in data/link_order.txt
// the shader users reach the vtable through the GOT, as in the original.
std::shared_ptr<Shader> MakeShader() { return std::make_shared<Shader>("", ""); }

}  // namespace gfx
