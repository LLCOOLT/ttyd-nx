// gfx::ShaderSelector: the programs of every static option combination of a shading model, and the one for a
// set of option values.

#include <cstring>

#include "gfx/manager.h"
#include "gfx/pre_hud.h"
#include "gfx/shader.h"
#include "gfx/shader_archive_fields.h"
#include "gfx/tile_based_obj.h"
#include "nn/g3d/g3d_ResShader.h"

namespace gfx {

/** Builds the programs of every combination of the static options of shading model `name` of `archive`. */
void ShaderSelector::initialize(const char* archive, size_t archiveLength, const char* name, size_t nameLength) {
    ShaderVariations variations;
    variations.m_Options.reserve(16);
    const nn::g3d::ResShaderArchive* resArchive = g_Manager->m_ShaderLibrary->find(archive);
    const nn::g3d::ResShadingModel* model = FindShadingModelOutOfLine(resArchive, name);
    s32 optionCount = model->GetStaticOptionCount();
    for (s32 i = 0; i < optionCount; i++) {
        const nn::g3d::ResShaderOption* option = model->GetStaticOption(i);
        const char* optionName = option->GetName();
        s32 count = option->GetChoiceCount();
        variations.addOption(optionName, std::strlen(optionName), count);
        m_OptionCounts.push_back(count);
    }
    m_Programs = std::move(variations.build(g_Manager, archive, archiveLength, name, nameLength));
    m_ShadingModel = model;
}

/** The program for the option values `values` (options not among them take 0). */
const std::shared_ptr<Shader>& ShaderSelector::select(const OptionValue* values, size_t count) const {
    const nn::g3d::ResShadingModel* model = m_Programs[0]->m_ShadingModel;
    ShaderVariations::Combination combination;
    size_t optionCount = m_OptionCounts.size();
    const OptionValue* end = values + count;
    for (s32 i = 0; i < optionCount; i++) {
        s32 value = 0;
        for (const OptionValue* entry = values; entry != end; entry++) {
            if (entry->m_Length == 0) {
                continue;
            }
            const nn::g3d::ResDic* options = model->GetStaticOptionDic();
            if (options == nullptr) {
                continue;
            }
            s32 index = options->FindIndex(entry->m_Name);
            if (index == i) {
                value = entry->m_Value < 0 ? 0 : entry->m_Value;
                break;
            }
        }
        s32 choices = m_OptionCounts[i];
        combination.m_Index += combination.m_Stride * value;
        combination.m_Stride *= choices;
        combination.m_Values[combination.m_Depth++] = value;
    }
    return m_Programs[combination.m_Index];
}

}  // namespace gfx
