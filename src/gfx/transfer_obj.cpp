// gfx::TransferObj, and the shader variation helpers main has after it (gfx::ShaderVariations;
// gfx::ShaderSelector follows in src/gfx/shader_selector.cpp).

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

// Runs the owner's update function, if it set one.
// 0x7100a8bdd4
void TransferObj::calc() {
    if (m_Calc) {
        m_Calc();
    }
}

// Runs the owner's draw function, if it set one.
// 0x7100a8bdec
void TransferObj::draw(CommandBuffer& buffer) {
    if (m_Draw) {
        m_Draw(buffer);
    }
}

// Runs the owner's function for the time before the drawing, if it set one.
// 0x7100a8be04
void TransferObj::prepareDraw() {
    if (m_PrepareDraw) {
        m_PrepareDraw();
    }
}

// Runs the owner's draw task function. True when there is none.
// 0x7100a8be1c
bool TransferObj::drawMain(CommandBuffer& buffer, int taskIndex) {
    if (!m_DrawMain) {
        return true;
    }
    return m_DrawMain(buffer, taskIndex);
}

// Runs the owner's function for the time after the drawing, if it set one.
// 0x7100a8be5c
void TransferObj::drawPost(CommandBuffer& buffer) {
    if (m_DrawPost) {
        m_DrawPost(buffer);
    }
}

// Adds a shader option with `count` possible values, which multiplies the number of variations.
// 0x7100a8be74
void ShaderVariations::addOption(const char* name, size_t length, s32 count) {
    // FAKE: mirror std::vector fast path and extend name/length liveness so RegAllocGreedy assigns
    // x22=length, x23=name, x24=old_size_bytes as in main.
    Option** vec = reinterpret_cast<Option**>(&m_Options);
    if (vec[1] < vec[2]) {
        Option* end = vec[1];
        *end = Option{name, length, count};
        vec[1] = end + 1;
        FAKE_USE_VOLATILE(name);
        // FAKE: an empty asm reads `length` here, so that it stays live up to this point.
        FAKE_USE_VOLATILE(length);
    } else {
        m_Options.emplace_back(Option{name, length, count});
    }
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

// FAKE: out of line here, so that ReflectionObj::draw inlines it only at the link.
void ShaderVariations::Combination::add(s32 value, s32 count) {
    m_Values[m_Depth++] = value;
    m_Index += m_Stride * value;
    m_Stride *= count;
}

}  // namespace gfx
