// gfx::TransferObj, and the shader variation helpers main has after it (gfx::ShaderVariations,
// gfx::ShaderSelector).

#include "gfx/transfer_obj.h"

#include <cstring>

#include "gfx/manager.h"
#include "gfx/pre_hud.h"
#include "gfx/shader.h"
#include "gfx/tile_based_obj.h"
#include "nn/g3d/g3d_ResShader.h"

namespace gfx {

// The object starts paused (inlined into wld::GfxObj::initialize).
TransferObj::TransferObj(Manager& manager) : RenderObj(manager) {
    m_IsPaused = true;
}

// The std::function members destroy themselves.
// 0x7100a8bb4c
TransferObj::~TransferObj() {}

bool TransferObj::destroy() {
    return true;
}

// 0x7100a8bdd4
void TransferObj::calc() {
    if (m_Calc) {
        m_Calc();
    }
}

// 0x7100a8bdec
void TransferObj::draw(CommandBuffer& buffer) {
    if (m_Draw) {
        m_Draw(buffer);
    }
}

// 0x7100a8be04
void TransferObj::prepareDraw() {
    if (m_PrepareDraw) {
        m_PrepareDraw();
    }
}

// 0x7100a8be1c
bool TransferObj::drawMain(CommandBuffer& buffer, int taskIndex) {
    if (!m_DrawMain) {
        return true;
    }
    return m_DrawMain(buffer, taskIndex);
}

// 0x7100a8be5c
void TransferObj::drawPost(CommandBuffer& buffer) {
    if (m_DrawPost) {
        m_DrawPost(buffer);
    }
}

// 0x7100a8be74
void ShaderVariations::addOption(const char* name, size_t length, s32 count) {
    m_Options.emplace_back(Option{name, length, count});
    m_Count *= count;
}

// 0x7100a8bfd0
std::vector<std::shared_ptr<Shader>>& ShaderVariations::build(Manager* manager, const char* archive,
                                                                 size_t archiveLength, const char* name,
                                                                 size_t nameLength) {
    m_Shaders.resize(m_Count);
    size_t count = m_Shaders.size();
    for (size_t i = 0; i < count; i++) {
        m_Shaders[i] = std::make_shared<Shader>(archive, name);
    }
    Combination combination;
    setOptions(combination, 0);
    return m_Shaders;
}

// 0x7100a8c1b0
void ShaderVariations::setOptions(const Combination& combination, s32 level) {
    if (static_cast<size_t>(level) >= m_Options.size()) {
        // Every option has its value: give them to the combination's shader.
        s32 index = combination.m_Index;
        for (size_t i = 0; m_Options.size() > i; i++) {
            m_Shaders[index]->addOption(m_Options[i].m_Name, combination.m_Values[i]);
        }
    } else {
        const Option& option = m_Options[level];
        for (s32 value = 0; value < option.m_Count; value++) {
            Combination next = combination;
            next.m_Index += next.m_Stride * value;
            next.m_Stride *= option.m_Count;
            next.m_Values[next.m_Depth++] = value;
            setOptions(next, level + 1);
        }
    }
    if (level == 0) {
        for (const std::shared_ptr<Shader>& shader : m_Shaders) {
            shader->selectProgram();
        }
    }
}

// 0x7100a8c310
void ShaderSelector::initialize(const char* archive, size_t archiveLength, const char* name, size_t nameLength) {
    ShaderVariations variations;
    variations.m_Options.reserve(16);
    const nn::g3d::ResShaderArchive* resArchive = g_Manager->m_ShaderLibrary->find(archive);
    const nn::g3d::ResShadingModel* model = resArchive->FindShadingModel(name);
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

// 0x7100a8c794
const std::shared_ptr<Shader>& ShaderSelector::select(const OptionValue* values, size_t count) const {
    const nn::g3d::ResShadingModel* model = m_Programs[0]->m_ShadingModel;
    ShaderVariations::Combination combination;
    size_t optionCount = m_OptionCounts.size();
    const OptionValue* end = values + count;
    for (size_t i = 0; i < optionCount; i++) {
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
            if (index == -1) {
                continue;
            }
            if (static_cast<u32>(index) == i) {
                value = entry->m_Value < 0 ? 0 : entry->m_Value;
                break;
            }
        }
        combination.m_Index += combination.m_Stride * value;
        combination.m_Stride *= m_OptionCounts[i];
        combination.m_Values[combination.m_Depth++] = value;
    }
    return m_Programs[combination.m_Index];
}

}  // namespace gfx
