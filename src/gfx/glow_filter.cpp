// gfx::GlowFilter.
//
// Lambda numbers: main numbers the element filters of _applyStencilMask $_0-$_1 and the
// constructor's state lambdas $_2-$_5, so the constructor comes after _applyStencilMask here.

#include <cmath>

#include "gfx/camera.h"
#include "gfx/event_filters.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/util/state.h"

namespace gfx {

static_assert(offsetof(GlowFilter, m_BloomShaders) == 0x630, "");
static_assert(offsetof(GlowFilter, m_BlurBuffers) == 0x790, "");
static_assert(offsetof(GlowFilter, m_BlurTargets) == 0xd20, "");
static_assert(offsetof(GlowFilter, m_Power) == 0x1234, "");
static_assert(offsetof(GlowFilter, m_StencilWrite) == 0x12e8, "");
static_assert(offsetof(GlowFilter, m_Elements) == 0x1320, "");

namespace {

// Fills both buffers of `buffer` with the 9-tap Gaussian of blur size `level` (the deviation
// doubles with each size) and the tap step.
void FillBlurParams(UniformBuffer& buffer, s32 level, f32 stepX, f32 stepY) {
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        GlowFilter::BlurParams* params = static_cast<GlowFilter::BlurParams*>(buffer.m_Buffers[buffer.m_Current].Map());
        params->m_TexelStep[0] = stepX;
        params->m_TexelStep[1] = stepY;
        f32 scale = std::ldexp(1.0, level);
        f32 sigma = std::ldexp(1.0, level) * 0.25;
        f32 weights[5];
        for (s32 tap = 0; tap < 5; tap++) {
            f32 x = sigma * tap;
            weights[tap] = std::exp(x * -x) * scale;
        }
        f32 sum = 0.0f + weights[0];
        for (s32 tap = 1; tap < 5; tap++) {
            sum = sum + weights[tap] + weights[tap];
        }
        f32 norm = 1.0f / sum;
        params->m_Weights[0] = weights[4] * norm;
        params->m_Weights[1] = weights[3] * norm;
        params->m_Weights[2] = weights[2] * norm;
        params->m_Weights[3] = weights[1] * norm;
        params->m_Weights[4] = weights[0] * norm;
        params->m_Weights[5] = weights[0] * norm;
        buffer.m_Buffers[buffer.m_Current].FlushMappedRange(0, buffer.m_Size);
        buffer.m_Buffers[buffer.m_Current].Unmap();
        buffer.m_Current ^= 1;
    }
}

// Hands `camera`'s view to `manager`: its view and projection matrices (mode 0), or its eye
// (mode 1). The scenes do the same (src/gfx/scene_obj.cpp).
void SetElementView(element::Manager* manager, const Camera* camera, bool usesMatrices) {
    if (usesMatrices) {
        manager->m_ViewMode = 0;
        if (camera != nullptr) {
            nn::util::MatrixRowMajor4x4fType viewProj;
            viewProj._m = nn::util::neon::MatrixMultiply4x3(camera->m_ViewMtx._m, camera->m_ProjMtx._m);
            nn::util::MatrixStore(&manager->m_ViewProjMtx, viewProj);
        }
    } else {
        const nn::util::Vector3f& eye = camera->m_View->m_Eye;
        manager->m_ViewMode = 1;
        manager->m_Eye = eye;
    }
}

}  // namespace

// Incomplete: only the pickups and the draws of the picked elements are written; the states set
// around them are not decompiled yet (the function is inlined into draw, which stays U).
void GlowFilter::_applyStencilMask(CommandBuffer& buffer) {
    if (m_MasksScene) {
        SceneObj* scene = m_Scene;
        scene->waitUpdateTask();
        std::vector<ModelObj*> models = scene->m_Models;
        if (!models.empty()) {
            CollectModels(models, m_Elements[0].get(), 9, true);
            s32 count = m_Elements[0]->pickup(
                [](const element::Element* e) { return (e->m_FilterFlags & element::Element::FILTER_FLAG_GLOW) != 0; },
                0);
            if (count >= 1) {
                m_Elements[0]->drawPicked(buffer, 5, 0x21);
            }
        }
    }
    if (m_MasksCharaScene) {
        SceneObj* scene = m_CharaScene;
        scene->waitUpdateTask();
        std::vector<ModelObj*> models = scene->m_Models;
        if (!models.empty()) {
            CollectModels(models, m_Elements[1].get(), 9, true);
            s32 count = m_Elements[1]->pickup(
                [](const element::Element* e) { return (e->m_FilterFlags & element::Element::FILTER_FLAG_GLOW) != 0; },
                0);
            if (count >= 1) {
                m_Elements[1]->drawPicked(buffer, 5, 0x21);
            }
        }
    }
}

GlowFilter::GlowFilter(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    for (s32 i = 0; i < 10; i++) {
        m_BloomShaders[i] = std::make_shared<Shader>("posteft", "bloom");
        m_BloomShaders[i]->addOption("shader_pass", i);
        m_BloomShaders[i]->addOption("is_mask_binarization", 0);
        m_BloomShaders[i]->selectProgram();
    }
    m_CopyShader = std::make_shared<Shader>("filter", "copy");
    m_CopyShader->selectProgram();
    m_GlowShader = std::make_shared<Shader>("filter", "glow");
    m_GlowShader->selectProgram();

    GpuMemory* memory = m_Manager->m_BufferMemory;
    m_ParamBuffer.initialize(memory, sizeof(Params));
    for (s32 i = 0; i < UniformBuffer::BUFFER_COUNT; i++) {
        *static_cast<Params*>(m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].Map()) = Params();
        m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].FlushMappedRange(0, m_ParamBuffer.m_Size);
        m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].Unmap();
        m_ParamBuffer.m_Current ^= 1;
    }
    for (s32 level = 0; level < 4; level++) {
        for (s32 dir = 0; dir < 2; dir++) {
            UniformBuffer& buffer = m_BlurBuffers[level][dir];
            buffer.initialize(memory, sizeof(BlurParams));
            if (dir == 0) {
                FillBlurParams(buffer, level, 1.0f / (1600 >> (level + 1)), 0.0f);
            } else {
                FillBlurParams(buffer, level, 0.0f, 1.0f / (900 >> (level + 1)));
            }
        }
    }

    m_HdrBuffer = m_Manager->findColorBuffer("full_r11g11b10");
    m_LdrBuffer = m_Manager->findColorBuffer("full_r8g8b8a8");
    m_LinearSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear); });
    for (s32 i = 0; i < 4; i++) {
        m_BlurTargets[i].initialize(800 >> i, 450 >> i, nn::gfx::ImageFormat_R11_G11_B10_Float, nullptr);
        m_BlurWorkTargets[i].initialize(800 >> i, 450 >> i, nn::gfx::ImageFormat_R11_G11_B10_Float, nullptr);
    }

    util::InitializeDepthStencilState(
        &m_StencilWrite,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            front.SetStencilRef(1);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_StencilTest,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Equal);
            front.SetStencilRef(1);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
    util::InitializeBlendState(&m_GlowBlend, 0xb, 1, 0xf, false);
    util::InitializeBlendState(&m_CopyBlend, 2, 1, 0xf, false);
    m_PointSampler.initialize(
        [](nn::gfx::SamplerInfo& info) { info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint); });

    element::Manager::InitArg arg;
    arg.m_Flag = false;
    arg.m_FrontFace = 0;
    arg.m_DisablesDepthClip = true;
    arg.m_Capacity = 0x400;
    arg.m_Name = "GlowFilter";
    m_Elements[0].reset(new element::Manager(arg));
    m_Elements[1].reset(new element::Manager(arg));
    m_Quality = 1;
}

GlowFilter::~GlowFilter() {
    m_PointSampler.finalize();
    util::FinalizeBlendState(&m_GlowBlend);
    util::FinalizeBlendState(&m_CopyBlend);
    for (s32 i = 0; i < 4; i++) {
        m_BlurTargets[i].finalize();
        m_BlurWorkTargets[i].finalize();
    }
    m_LinearSampler.finalize();
    m_ParamBuffer.finalize();
    for (s32 level = 0; level < 4; level++) {
        for (s32 dir = 0; dir < 2; dir++) {
            m_BlurBuffers[level][dir].finalize();
        }
    }
    m_Finalizer.finalize();
}

// Incomplete: only the mask pass is written; the blur and glow passes are not decompiled yet, so
// the function stays U.
void GlowFilter::draw(CommandBuffer& buffer) {
    _applyStencilMask(buffer);
}

bool GlowFilter::onEvent(s32 event, const void* arg) {
    if (event == 0) {
        const nn::util::Float2* size = static_cast<const nn::util::Float2*>(arg);
        s32 screenWidth = size->x;
        s32 screenHeight = size->y;
        for (s32 i = 0; i < 4; i++) {
            s32 width = screenWidth / (2 << i);
            s32 height = screenHeight / (2 << i);
            m_BlurTargets[i].resize(width, height);
            m_BlurWorkTargets[i].resize(width, height);
        }
    }
    return event == 0;
}

void GlowFilter::calc() {
    ScreenSpaceObj::calc();
    SetElementView(m_Elements[0].get(), m_CharaCamera, true);
    SetElementView(m_Elements[1].get(), m_Camera, false);
    m_ParamBuffer.m_Current ^= 1;
    for (auto& sizes : m_BlurBuffers) {
        for (UniformBuffer& buffer : sizes) {
            buffer.m_Current ^= 1;
        }
    }
    Params* params = static_cast<Params*>(m_ParamBuffer.m_Buffers[m_ParamBuffer.m_Current].Map());
    params->m_Values[1] = m_Power;
    params->m_Values[4] = m_BlendFactor;
    params->m_Values[5] = 1.0f;
    m_ParamBuffer.unmap();
    for (s32 level = 0; level < 4; level++) {
        s32 width = m_Manager->m_Width / (2 << level);
        s32 height = m_Manager->m_Height / (2 << level);
        for (s32 dir = 0; dir < 2; dir++) {
            UniformBuffer& buffer = m_BlurBuffers[level][dir];
            BlurParams* blur = static_cast<BlurParams*>(buffer.m_Buffers[buffer.m_Current].Map());
            if (dir == 0) {
                blur->m_TexelStep[0] = 1.0f / width;
                blur->m_TexelStep[1] = 0.0f;
            } else {
                blur->m_TexelStep[0] = 0.0f;
                blur->m_TexelStep[1] = 1.0f / height;
            }
            buffer.unmap();
        }
    }
}

void GlowFilter::exchangeParams(ParamArchive& archive) {}

}  // namespace gfx
