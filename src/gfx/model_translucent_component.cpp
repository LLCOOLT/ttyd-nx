// gfx::ModelTranslucentComponent and gfx::ModelTranslucentCtrl.

#include "gfx/model_translucent_renderer.h"

#include <cmath>

#include "gfx/manager.h"
#include "gfx/cam/viewproj.h"
#include "gfx/camera.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/pera_chara.h"
#include "gfx/srt.h"
#include "gfx/tessellation_component.h"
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

// The component of kind 0x34, whose class is not known: all calc reads of it is its enabled flag.
struct Kind34Component : public ModelComponent {
    bool m_Enabled;  // 0x08
};

}  // namespace

static_assert(offsetof(ModelTranslucentCtrl, m_Uniforms) == 0x20, "");
static_assert(offsetof(ModelTranslucentCtrl, m_Target) == 0x1a0, "");
static_assert(offsetof(ModelTranslucentCtrl, m_Memory) == 0x248, "");
static_assert(offsetof(ModelTranslucentCtrl, m_AlphaModifiers) == 0x258, "");

// 0x7100a891b8
ModelTranslucentCtrl::ModelTranslucentCtrl()
    : m_BlendColor(nn::util::Vector3f::ConstantOne), m_AlphaBlendColor(nn::util::Vector3f::ConstantZero) {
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
    GpuMemory* memory;
    {
        nn::gfx::Device* device = &g_Manager->m_Device;
        size_t size;
        {
            nn::gfx::TextureInfo info = {};
            info.SetDefault();
            info.SetWidth(0x200);
            info.SetHeight(0x200);
            info.SetDepth(1);
            info.SetArrayLength(1);
            info.SetTileMode(2);
            info.SetImageFormat(nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm);
            info.SetGpuAccessFlags(0xa0);
            info.SetMultisampleCount(1);
            size = nn::gfx::Texture::CalculateMipDataSize(device, info);
            nn::gfx::Texture::CalculateMipDataAlignment(device, info);
        }
        GpuMemory::InitArg memoryArg;
        memoryArg.m_Name = "ModelTranslucent";
        memoryArg.m_Property = 0xa1;
        memoryArg.m_Size = size;
        Manager* manager = g_Manager;
        memory = new GpuMemory(manager, memoryArg);
        manager->addGpuMemory(memory);
        m_Memory = memory;
    }

    m_Target.initialize(m_TargetWidth, m_TargetHeight, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, memory, nullptr);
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
    m_AlphaModifiers.emplace_back(modifier);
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
    bool first = ctrl->m_ForceTranslucent[0] != 0;
    bool second = ctrl->m_ForceTranslucent[1] != 0;
    return first || second;
}

ModelTranslucentComponent::ModelTranslucentComponent() {
    m_Renderer = g_Manager->m_Renderer->find<ModelTranslucentRenderer>("ModelTranslucentRenderer");
}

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

// The screen rectangle is the model's box seen from the camera of the renderer, in the model's
// space: the eight corners are projected from the eye onto the plane z = 0 and the rectangle is
// their extent, widened by 1.01 (and by 1.5 for a model with an active component of kind 0x34).
// Incomplete: that component also needs the target of its +0x10 to be hidden (a virtual call) or
// to have its byte 0x940 set; only its enabled flag is tested here (the function stays U).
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
        math::Mtx43 inverse(world._m);
        inverse.Inverse();
        math::Vec3 cameraEye;
        math::Vec3 cameraDir;
        m_Renderer->m_Camera->m_View->getEyeAndDir(&cameraEye, &cameraDir);
        math::Vec3 eye = inverse.Transform(cameraEye);
        if (std::fabs(eye.get_z()) < 0.5f) {
            scaleX = 1.0f;
            scaleY = 1.0f;
            offsetX = 0.0f;
            offsetY = 0.0f;
        } else {
            // Each corner's offset from the eye, scaled by D.z / -E.z (the original divides in
            // this order) and added to the eye.
            f32 minX = 0.0f;
            f32 minY = 0.0f;
            f32 maxX = 0.0f;
            f32 maxY = 0.0f;
            const nn::g3d::Aabb& box = bounds.m_ShapeBox;
#pragma unroll
            for (s32 i = 0; i < 8; i++) {
                const nn::util::Vector3fType& cx = (i & 1) != 0 ? box.max : box.min;
                const nn::util::Vector3fType& cy = (i & 2) != 0 ? box.max : box.min;
                const nn::util::Vector3fType& cz = (i & 4) != 0 ? box.max : box.min;
                math::Vec3 corner(nn::util::VectorGetX(cx), nn::util::VectorGetY(cy), nn::util::VectorGetZ(cz));
                math::Vec3 offset = inverse.Transform(corner) - eye;
                f32 t = offset.get_z() / -eye.get_z();
                math::Vec3 point = eye + offset * t;
                if (i == 0) {
                    minX = maxX = point.get_x();
                    minY = maxY = point.get_y();
                } else {
                    minX = std::fmin(minX, point.get_x());
                    maxX = std::fmax(maxX, point.get_x());
                    minY = std::fmin(minY, point.get_y());
                    maxY = std::fmax(maxY, point.get_y());
                }
            }
            scaleX = 1.01f * (maxX - minX);
            scaleY = 1.01f * (maxY - minY);
            offsetX = (minX + maxX) * 0.5f;
            offsetY = (minY + maxY) * 0.5f;
        }
    }
    {
        auto it = model->m_Components.find(0x34);
        if (it != model->m_Components.end() && it->second != nullptr) {
            TessellationComponent* tess = static_cast<TessellationComponent*>(it->second);
            if (tess->m_Enabled &&
                (!tess->m_Model->isBatched() || static_cast<models::PeraChara*>(tess->m_Model)->m_YFlipBits[4])) {
                scaleX *= 1.5f;
            }
        }
    }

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
void ModelTranslucentComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType,
                                           s32 shapeIndex) {
    if (!isTranslucent()) {
        return;
    }
    if (shaderType - 0xb >= 2) {
        return;
    }
    const UniformBuffer& uniform = m_Ctrl->m_Uniforms[1];
    nn::gfx::GpuAddress address;
    uniform.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, uniform.m_Size);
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
