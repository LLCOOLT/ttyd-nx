// gfx::ModelTranslucentComponent and gfx::ModelTranslucentCtrl.

#include "gfx/model_translucent_renderer.h"

#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/srt.h"
#include "gfx/texture.h"
#include "gfx/util/model.h"
#include "nn/g3d/g3d_Bounding.h"
#include "nn/gfx/gfx_Nvn.h"
#include "sys/system.h"

namespace gfx {

namespace {

// m_Uniforms[0]: what the resolve and the translucent draw read (slot 0xb).
struct ScreenParams {
    f32 m_Alpha;               // 0x00: the opacity with every modifier
    f32 m_Opaque;              // 0x04: 1 when the model is drawn opaque
    f32 pad_08[2];
    f32 m_AlphaBlendColor[3];  // 0x10
    f32 m_BlendAlpha;          // 0x1c
    f32 m_BlendColor[3];       // 0x20
    f32 pad_2c;
    f32 m_ScreenMatrix[3][4];  // 0x30: the model's world matrix in the screen rectangle
};

// m_Uniforms[1]: what the model's own shapes read (beginShape).
struct AlphaParams {
    f32 m_Alpha;   // 0x00
    f32 m_Opaque;  // 0x04
    f32 pad_08[2];
};

}  // namespace

static_assert(offsetof(ModelTranslucentCtrl, m_Uniforms) == 0x20, "");
static_assert(offsetof(ModelTranslucentCtrl, m_Target) == 0x1a0, "");
static_assert(offsetof(ModelTranslucentCtrl, m_Memory) == 0x248, "");
static_assert(offsetof(ModelTranslucentCtrl, m_AlphaModifiers) == 0x258, "");

// 0x7100a891b8
ModelTranslucentCtrl::ModelTranslucentCtrl() {
    m_BlendColor = nn::util::Vector3f::ConstantOne;
    m_AlphaBlendColor = nn::util::Vector3f::ConstantZero;
    m_Renderer = g_Manager->m_Renderer->find<ModelTranslucentRenderer>("ModelTranslucentRenderer");
}

// 0x7100a89304
void ModelTranslucentCtrl::initialize(models::DefaultObj* model) {
    MemoryPoolSet* bufferMemory = model->m_BufferMemory;
    m_Uniforms[0].initialize(bufferMemory, sizeof(ScreenParams));
    m_Uniforms[0].clear<ScreenParams>();
    m_Uniforms[1].initialize(bufferMemory, sizeof(AlphaParams));
    m_Uniforms[1].clear<AlphaParams>();
    m_TargetWidth = 0x200;
    m_TargetHeight = 0x200;

    // The texture gets a memory of its own, sized for it.
    nn::gfx::Device* device = &g_Manager->m_Device;
    nn::gfx::TextureInfo info = {};
    info.SetDefault();
    info.SetTileMode(2);
    info.SetMultisampleCount(1);
    info.SetImageFormat(nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm);
    info.SetGpuAccessFlags(0xa0);
    info.SetWidth(m_TargetWidth);
    info.SetHeight(m_TargetHeight);
    info.SetDepth(1);
    info.SetArrayLength(1);
    size_t size = nn::gfx::Texture::CalculateMipDataSize(device, info);
    nn::gfx::Texture::CalculateMipDataAlignment(device, info);
    GpuMemory::InitArg memoryArg;
    memoryArg.m_Name = "ModelTranslucent";
    memoryArg.m_Property = 0xa1;
    memoryArg.m_Size = size;
    Manager* manager = g_Manager;
    GpuMemory* memory = new GpuMemory(manager, memoryArg);
    manager->addGpuMemory(memory);
    m_Memory = memory;

    m_Target.initialize(m_TargetWidth, m_TargetHeight, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, memory);
    // The resolve writes the texture as an image.
    ColorBuffer* texture = m_Target.m_Texture.get();
    texture->m_HasImageSlots = true;
    if (texture->m_ImageSlots.empty() && texture->m_ViewCount != 0) {
        texture->m_ImageSlots.resize(texture->m_ViewCount);
        for (s32 i = 0; i < texture->m_ViewCount; i++) {
            texture->m_ImageSlots[i] = texture->m_Manager->registerImage(&texture->m_Views[i]);
        }
    }
    m_Finalizer += &m_Target;
}

// 0x7100a89598
void ModelTranslucentCtrl::addAlphaModifier(const std::function<void(f32*)>& modifier) {
    m_AlphaModifiers.push_back(modifier);
}

// 0x7100a89b38
void ModelTranslucentComponent::attach(models::DefaultObj* model, const ModelTranslucentComponent* source) {
    if (m_Model != nullptr) {
        return;
    }
    if (source == nullptr) {
        m_Ctrl = std::make_shared<ModelTranslucentCtrl>();
        m_Ctrl->initialize(model);
    } else {
        m_Ctrl = source->m_Ctrl;
    }
    m_Model = model;
}

// 0x7100a89c58
bool ModelTranslucentComponent::isTranslucent() const {
    const ModelTranslucentCtrl* ctrl = m_Ctrl.get();
    if (ctrl->m_UsesAlpha && !ctrl->m_IsOpaque && ctrl->calcAlpha() < 1.0f) {
        return true;
    }
    return (ctrl->m_ForceTranslucent[1] | ctrl->m_ForceTranslucent[0]) != 0;
}

ModelTranslucentComponent::ModelTranslucentComponent()
    : m_Renderer(g_Manager->m_Renderer->find<ModelTranslucentRenderer>("ModelTranslucentRenderer")) {}

ModelTranslucentComponent::~ModelTranslucentComponent() {
    // Finalizes the shared graphics objects, once (the memory pointer says whether they exist).
    ModelTranslucentCtrl* ctrl = m_Ctrl.get();
    if (ctrl->m_Memory != nullptr) {
        ctrl->m_Finalizer.finalize();
        ctrl->m_Memory->destroy();
        ctrl->m_Memory = nullptr;
        for (UniformBuffer& uniform : ctrl->m_Uniforms) {
            uniform.finalize();
        }
    }
}

// Incomplete: the screen rectangle (the model's box projected through the camera of the renderer,
// widened by 1.01, and by 1.5 for a model with an active component of kind 0x34) is not
// decompiled yet; the stored rectangle is used as it is (the function stays U).
// 0x7100a89d08
void ModelTranslucentComponent::calc() {
    models::DefaultObj* model = m_Model;
    if (model->isHidden()) {
        return;
    }
    ModelTranslucentCtrl* ctrl = m_Ctrl.get();
    if (!isTranslucent()) {
        return;
    }
    if (ctrl->m_UpdatedFrame == static_cast<s32>(sys::g_Counter)) {
        return;
    }
    ctrl->m_UpdatedFrame = sys::g_Counter;
    f32 scaleX = ctrl->m_ScreenScale[0];
    f32 scaleY = ctrl->m_ScreenScale[1];
    f32 offsetX = ctrl->m_ScreenOffset[0];
    f32 offsetY = ctrl->m_ScreenOffset[1];
    const nn::util::MatrixRowMajor4x3fType& world = model->m_Srt->m_WorldMatrix;
    util::ModelBounds bounds;
    if (util::CalcModelBounds(&bounds, model, false)) {
        // TODO: inverts the world matrix, takes the camera's eye and direction
        // (m_Renderer->m_Camera's view, cam::View::getEyeAndDir) and projects the eight
        // corners of bounds.m_Box; when the depth of the eye is at least 0.5 the rectangle is their extent
        // (x 1.01), else scale 1 and offset 0.
    }
    // TODO: a component of kind 0x34 that is on (and whose object's slot 20 returns false or whose
    // byte at 0x940 is set) widens scaleX by 1.5.

    f32 alpha = ctrl->m_IsOpaque ? 1.0f : ctrl->calcAlpha();
    f32 opaque = ctrl->m_IsOpaque ? 1.0f : 0.0f;
    ScreenParams* params = ctrl->m_Uniforms[0].map<ScreenParams>();
    params->m_Alpha = alpha;
    params->m_Opaque = opaque;
    params->m_BlendColor[0] = vgetq_lane_f32(ctrl->m_BlendColor._v, 0);
    params->m_BlendColor[1] = vgetq_lane_f32(ctrl->m_BlendColor._v, 1);
    params->m_BlendColor[2] = vgetq_lane_f32(ctrl->m_BlendColor._v, 2);
    params->m_AlphaBlendColor[0] = vgetq_lane_f32(ctrl->m_AlphaBlendColor._v, 0);
    params->m_AlphaBlendColor[1] = vgetq_lane_f32(ctrl->m_AlphaBlendColor._v, 1);
    params->m_AlphaBlendColor[2] = vgetq_lane_f32(ctrl->m_AlphaBlendColor._v, 2);
    params->m_BlendAlpha = ctrl->m_BlendAlpha;
    // The world matrix's rows mapped into the rectangle: x by scaleX, y by scaleY, then offset.
    for (s32 row = 0; row < 3; row++) {
        f32 x = world._m.val[0][row];
        f32 y = world._m.val[1][row];
        f32 z = world._m.val[2][row];
        f32 w = world._m.val[3][row];
        params->m_ScreenMatrix[row][0] = x * scaleX;
        params->m_ScreenMatrix[row][1] = y * scaleY;
        params->m_ScreenMatrix[row][2] = z;
        params->m_ScreenMatrix[row][3] = w + x * offsetX + y * offsetY;
    }
    ctrl->m_Uniforms[0].unmap();

    AlphaParams* alphaParams = ctrl->m_Uniforms[1].map<AlphaParams>();
    alphaParams->m_Alpha = alpha;
    alphaParams->m_Opaque = opaque;
    ctrl->m_Uniforms[1].unmap();
}

// 0x7100a8a3cc
void ModelTranslucentComponent::beginShape(CommandBuffer& buffer, u64 variant, ModelShaderType type,
                                           s32 shapeIndex) {
    if (!isTranslucent()) {
        return;
    }
    if (variant - 0xb < 2) {
        const UniformBuffer& uniform = m_Ctrl->m_Uniforms[1];
        nn::gfx::GpuAddress address;
        uniform.getGpuAddress(&address);
        buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, uniform.m_Size);
    }
}

// 0x7100a8a4f0
void ModelTranslucentComponent::bindUniforms(CommandBuffer& buffer) {
    const UniformBuffer& uniform = m_Ctrl->m_Uniforms[0];
    nn::gfx::GpuAddress address;
    uniform.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Vertex, address, uniform.m_Size);
    buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, uniform.m_Size);
}

// 0x7100a8a588
void ModelTranslucentComponent::drawTranslucent(CommandBuffer& buffer) {
    m_Renderer->m_Shaders[2]->m_Program->Load(&buffer.current());
    bindUniforms(buffer);
    const util::TextureSet& target = m_Ctrl->m_Target;
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, target.m_TextureSlot, target.m_SamplerSlot);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLE_STRIP, 0, 4);
}

// 0x7100a8a684
void ModelTranslucentComponent::setTargetViewport(CommandBuffer& buffer) {
    const ModelTranslucentCtrl* ctrl = m_Ctrl.get();
    g_Manager->setViewport(buffer, static_cast<f32>(ctrl->m_TargetWidth), static_cast<f32>(ctrl->m_TargetHeight));
}

}  // namespace gfx
