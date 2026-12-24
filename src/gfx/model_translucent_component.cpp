// gfx::ModelTranslucentComponent and what its copies share, gfx::ModelTranslucentCtrl: a model drawn as a
// whole into a picture of its own and laid over the scene translucently.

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
#include "nn/util/util_MathTypes.h"
#include "sys/system.h"

namespace gfx {

namespace {

/** m_Uniforms[0]: what the resolve and the translucent draw read (slot 0xb). */
struct ScreenParams {
    f32 m_Alpha;               // 0x00: the opacity with every modifier
    f32 m_Opaque;              // 0x04: 1 when the model is drawn opaque
    f32 pad_08[2];
    nn::util::Float4 m_AlphaBlendColor;  // 0x10: the colour and m_BlendAlpha
    nn::util::Float3 m_BlendColor;       // 0x20
    f32 pad_2c;
    nn::util::FloatColumnMajor4x3 m_ScreenMatrix;  // 0x30: the model's world matrix in the screen rectangle
};

/** m_Uniforms[1]: what the model's own shapes read (beginShape). */
struct AlphaParams {
    f32 m_Alpha;   // 0x00
    f32 m_Opaque;  // 0x04
    f32 pad_08[2];
};

/** The inverse of the 4x3 matrix `m`: nn::util::neon::MatrixInverse4x3 with its steps in another order. */
static inline float32x4x4_t MatrixInverse4x3Local(float32x4x4_t m) {
    float32x4_t r1_yzxw = nn::util::neon::VectorSwizzle(
        m.val[1], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t r0_r1 = vmulq_f32(m.val[0], r1_yzxw);
    float32x4_t r2_zxyw = nn::util::neon::VectorSwizzle(
        m.val[2], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t p0 = vmulq_f32(r0_r1, r2_zxyw);
    float32x4_t r1_zxyw = nn::util::neon::VectorSwizzle(
        m.val[1], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t r2_yzxw = nn::util::neon::VectorSwizzle(
        m.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    // FAKE: FAKE_VALUE_FP has no effect; it keeps the order of the multiplications.
    float32x4_t r0 = m.val[0];
    FAKE_VALUE_FP(r0);
    float32x4_t p1 = vmulq_f32(vmulq_f32(r1_zxyw, r0), r2_yzxw);
    float32x4_t detTerm = vsubq_f32(p0, p1);
    float32x2_t detPair = vpadd_f32(vget_low_f32(detTerm), vget_high_f32(detTerm));
    float32x2_t det2 = vadd_f32(detPair, vdup_lane_f32(detPair, 1));
    float32x4_t det4 = vdupq_lane_f32(det2, 0);

    float32x4_t rcp = vrecpeq_f32(det4);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    float32x4_t rcpStep2 = vrecpsq_f32(rcp, det4);
    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));
    rcp = vmulq_f32(rcp, rcpStep2);

    float32x4x4_t t;
    nn::util::neon::MatrixTranspose4x3(&t, r0, m.val[1], m.val[2]);
    float32x4_t t1_yzxw = nn::util::neon::VectorSwizzle(
        t.val[1], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t t2_zxyw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c0_mul = vmulq_f32(t1_yzxw, t2_zxyw);
    float32x4_t t2_yzxw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t t1_zxyw = nn::util::neon::VectorSwizzle(
        t.val[1], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c0 = vfmsq_f32(c0_mul, t2_yzxw, t1_zxyw);
    float32x4_t row0 = vmulq_f32(rcp, c0);

    float32x4_t t0_zxyw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c1_mul = vmulq_f32(t2_yzxw, t0_zxyw);
    float32x4_t t0_yzxw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t c1 = vfmsq_f32(c1_mul, t0_yzxw, t2_zxyw);
    float32x4_t row1 = vmulq_f32(rcp, c1);

    float32x4_t c2 = vfmsq_f32(vmulq_f32(t1_zxyw, t0_yzxw), t1_yzxw, t0_zxyw);
    float32x4_t row2 = vmulq_f32(rcp, c2);
    float32x4_t tr = m.val[3];
    float32x4_t row3 = vmulq_laneq_f32(vnegq_f32(row0), tr, 0);
    row3 = vfmsq_laneq_f32(row3, row1, tr, 1);
    row3 = vfmsq_laneq_f32(row3, row2, tr, 2);

    float32x4x4_t inverse;
    inverse.val[0] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row0), isZero));
    inverse.val[1] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row1), isZero));
    inverse.val[2] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row2), isZero));
    inverse.val[3] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row3), isZero));
    return inverse;
}

}  // namespace

static_assert(offsetof(ModelTranslucentCtrl, m_Uniforms) == 0x20, "");
static_assert(offsetof(ModelTranslucentCtrl, m_Target) == 0x1a0, "");
static_assert(offsetof(ModelTranslucentCtrl, m_Memory) == 0x248, "");
static_assert(offsetof(ModelTranslucentCtrl, m_AlphaModifiers) == 0x258, "");

ModelTranslucentCtrl::ModelTranslucentCtrl()
    : m_BlendColor(nn::util::Vector3f::ConstantOne), m_AlphaBlendColor(nn::util::Vector3f::ConstantZero) {
    m_Renderer = g_Manager->m_Renderer->find<ModelTranslucentRenderer>("ModelTranslucentRenderer");
}

/**
 * Creates what a see-through model needs: two constant buffers and a 512x512 texture with its own memory that
 * the model is drawn into first.
 */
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
            info.SetImageStorageDimension(nn::gfx::ImageStorageDimension_2d);
            info.SetImageFormat(nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm);
            info.SetGpuAccessFlags(nn::gfx::GpuAccess_Texture | nn::gfx::GpuAccess_ColorBuffer);
            info.SetMipCount(1);
            size = nn::gfx::Texture::CalculateMipDataSize(device, info);
            nn::gfx::Texture::CalculateMipDataAlignment(device, info);
        }
        GpuMemory::InitArg memoryArg;
        memoryArg.m_Name = "ModelTranslucent";
        memoryArg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuInvisible | nn::gfx::MemoryPoolProperty_GpuCached |
                                   nn::gfx::MemoryPoolProperty_Compressible;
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

/** Adds a function that may change the opacity. */
void ModelTranslucentCtrl::addAlphaModifier(const std::function<void(f32*)>& modifier) {
    m_AlphaModifiers.emplace_back(modifier);
}

/** Binds the component to `model`, sharing `source`'s settings when there is one. */
void ModelTranslucentComponent::attach(models::DefaultObj* model, const ModelTranslucentComponent* source,
                                       const ModelTranslucentCtrl::InitArg&) {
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

/** Whether the model is drawn translucent this frame. */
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

/**
 * The screen rectangle is the model's box seen from the camera of the renderer, in the model's space: the
 * eight corners are projected from the eye onto the plane z = 0 and the rectangle is their extent, widened by
 * 1.01 (and by 1.5 for a model with an active tessellation component whose yflip bit 4 is set or that is not
 * batched).
 */
void ModelTranslucentComponent::calc() {
    models::DefaultObj* model = m_Model;
    if (model->isHidden()) {
        return;
    }
    ModelTranslucentCtrl* ctrl = m_Ctrl.get();
    ModelTranslucentRenderer* renderer = m_Renderer;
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
    const Srt* srt = model->m_Srt;
    {
        nn::util::Vector3fType cameraEye[2];  // the camera's position and direction
        util::ModelBounds bounds;
        if (util::CalcModelBounds(&bounds, model, false)) {
            math::Mtx43 inverse(MatrixInverse4x3Local(model->m_Srt->m_WorldMatrix._m));
            renderer->m_Camera->m_View->getEyeAndDir(static_cast<math::Vec3*>(&cameraEye[0]),
                                                       static_cast<math::Vec3*>(&cameraEye[1]));
            math::Vec3 eye = inverse.Transform(static_cast<math::Vec3&>(cameraEye[0]));
            if (std::fabs(eye.get_z()) < 0.5f) {
                scaleX = 1.0f;
                scaleY = 1.0f;
                offsetX = 0.0f;
                offsetY = 0.0f;
            } else {
                // Each corner's offset from the eye, scaled by D.z / -E.z and added to the
                // eye.
                math::Vec3 min;
                math::Vec3 max;
                const nn::g3d::Aabb box = bounds.m_ShapeBox;
// Kept (possibly original): the pragma unrolls the loop.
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
                        min._v = point._v;
                        max._v = point._v;
                    } else {
                        min._v = vminq_f32(min._v, point._v);
                        max._v = vmaxq_f32(max._v, point._v);
                    }
                }
                math::Vec3 size = max - min;
                math::Vec3 center = (min + max) * 0.5f;
                scaleX = size.get_x() * 1.01f;
                scaleY = size.get_y() * 1.01f;
                offsetX = center.get_x();
                offsetY = center.get_y();
            }
        }
    }
    {
        auto it = model->m_Components.find(static_cast<u16>(TessellationComponent::KIND));
        if (it != model->m_Components.end() && it->second != nullptr) {
            TessellationComponent* tess = static_cast<TessellationComponent*>(it->second);
            if (tess->m_Enabled &&
                (!tess->m_Model->isPeraChara() || static_cast<models::PeraChara*>(tess->m_Model)->m_YFlipBits[4])) {
                scaleX *= 1.5f;
            }
        }
    }

    f32 alpha = 1.0f;
    // FAKE: none of the three has an effect; they keep the default and the flag's test apart from the code
    // around them.
    FAKE_VALUE_FP(alpha);
    s32 isOpaque = ctrl->m_IsOpaque;
    FAKE_VALUE(isOpaque);
    FAKE_NEW_BLOCK();
    math::Mtx43 world(srt->m_WorldMatrix._m);
    if (isOpaque == 0) {
        alpha = ctrl->calcAlpha();
    }
    // The rectangle's matrix times the world matrix.
    math::Mtx43 screen;
    screen.SetScale(math::Vec3(scaleX, scaleY, 1.0f));
    screen.SetTranslate(math::Vec3(offsetX, offsetY, 0.0f));
    screen = screen * world;
    ScreenParams* params = ctrl->m_Uniforms[0].map<ScreenParams>();
    params->m_Alpha = alpha;
    params->m_Opaque = ctrl->m_IsOpaque ? 1.0f : 0.0f;
    nn::util::Vector3f blendColor = ctrl->m_BlendColor;
    nn::util::VectorStore(&params->m_BlendColor, blendColor);
    nn::util::Vector4f alphaBlendColor;
    alphaBlendColor._v = vsetq_lane_f32(ctrl->m_BlendAlpha, ctrl->m_AlphaBlendColor._v, 3);
    nn::util::VectorStore(&params->m_AlphaBlendColor, alphaBlendColor);
    nn::util::MatrixStore(&params->m_ScreenMatrix, screen);
    ctrl->m_Uniforms[0].unmap();

    AlphaParams* alphaParams = ctrl->m_Uniforms[1].map<AlphaParams>();
    alphaParams->m_Alpha = alpha;
    alphaParams->m_Opaque = ctrl->m_IsOpaque ? 1.0f : 0.0f;
    ctrl->m_Uniforms[1].unmap();
}

/** Binds the opacity buffer for the draws of a fading model (MODEL_SHADER_MODEL_FADE and _GI). */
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

/** Binds the screen rectangle buffer to slot 0xb of the vertex and pixel stages. */
void ModelTranslucentComponent::bindUniforms(CommandBuffer& buffer) {
    const UniformBuffer& uniform = m_Ctrl->m_Uniforms[0];
    nn::gfx::GpuAddress address;
    uniform.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Vertex, address, uniform.m_Size);
    buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, uniform.m_Size);
}

/** Draws the model's translucent pass (the element DefaultObj::collect adds as "modelTranslucent"). */
void ModelTranslucentComponent::drawTranslucent(CommandBuffer& buffer) {
    m_Renderer->m_Shaders[2]->m_Program->Load(&buffer.current());
    bindUniforms(buffer);
    const util::TextureSet& target = m_Ctrl->m_Target;
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, target.m_TextureSlot, target.m_SamplerSlot);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLE_STRIP, 0, 4);
}

/** Makes the viewport the size of the texture the model is drawn into. */
void ModelTranslucentComponent::setTargetViewport(CommandBuffer& buffer) {
    const ModelTranslucentCtrl* ctrl = m_Ctrl.get();
    g_Manager->setViewport(buffer, static_cast<f32>(ctrl->m_TargetWidth), static_cast<f32>(ctrl->m_TargetHeight));
}

}  // namespace gfx
