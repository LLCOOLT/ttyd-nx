// gfx::Shader's members: their own unit in main (0x7100367774-0x7100368318, ended by its throw stubs before
// gfx::filters::Silhouette's constructor). Split from filters/silhouette.cpp.

#include <cmath>
#include <cstring>
#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/extra_materials.h"
#include "gfx/filters/silhouette_resolver.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "gfx/script_targets.h"
#include "gfx/shader.h"
#include "gfx/util/state.h"
#include "nn/g3d/g3d_ResShader.h"
#include "nn/util/util_StringUtil.h"

namespace gfx {

// 0x7100367774
Shader::Shader(const char* archive, const char* name) {
    m_IsFresh = true;
    m_IgnoresMaterialOptions = false;
    nn::util::Strlcpy(m_ArchiveName, archive, sizeof(m_ArchiveName));
    nn::util::Strlcpy(m_ModelName, name, sizeof(m_ModelName));
    m_ShadingModel = nullptr;
    m_Program = nullptr;
    nn::g3d::ResShaderArchive* resArchive = g_Manager->m_ShaderArchives->find(m_ArchiveName);
    if (resArchive == nullptr) {
        return;
    }
    m_ShadingModel = static_cast<const nn::g3d::ResShaderArchive*>(resArchive)->FindShadingModel(m_ModelName);
    if (m_ShadingModel == nullptr) {
        return;
    }
    std::memset(m_Key, 0, m_ShadingModel->GetStaticKeyLength() * sizeof(s32));
    m_Options.reserve(16);
}

// 0x7100367d3c
Shader* Shader::addOption(const char* name, s32 value) {
    m_Options.emplace_back(name, value);
    return this;
}

// Writes the default choice of every static option, then the choices addOption recorded.
static void WriteKey(const Shader& shader, s32* key) {
    for (s32 i = 0; i < shader.m_ShadingModel->GetStaticOptionCount(); i++) {
        const nn::g3d::ResShaderOption* option = shader.m_ShadingModel->GetStaticOption(i);
        option->WriteStaticKey(key, option->GetDefaultIndex());
    }
    for (const Shader::Option& entry : shader.m_Options) {
        if (const nn::g3d::ResShaderOption* option = shader.m_ShadingModel->FindStaticOption(entry.first.c_str())) {
            option->WriteStaticKey(key, entry.second);
        }
    }
}

// 0x7100367fc8
bool Shader::selectProgram() {
    WriteKey(*this, m_Key);
    s32 index = m_ShadingModel->FindProgramIndex(m_Key);
    s32 picked = index;
    if (index < 0) {
        // The lookups are repeated without effect (an inlined debug report).
        for (const Option& entry : m_Options) {
            m_ShadingModel->FindStaticOption(entry.first.c_str());
        }
        s32 fallback = m_ShadingModel->GetDefaultProgramIndex();
        picked = fallback < 0 ? 0 : fallback;
    }
    m_Program = const_cast<nn::g3d::ResShadingModel*>(m_ShadingModel)->GetShaderProgram(picked);
    m_Program->Update(&g_Manager->m_Device);
    return index >= 0;
}

// 0x7100368210
bool Shader::hasProgram() const {
    s32 key[KEY_LENGTH_MAX];
    std::memset(key, 0, m_ShadingModel->GetStaticKeyLength() * sizeof(s32));
    WriteKey(*this, key);
    return m_ShadingModel->FindProgramIndex(key) >= 0;
}

}  // namespace gfx
