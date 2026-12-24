// gfx::OffscreenComponent: renders a layout model into a texture (ui::model::Offscreen*).

#include <cfloat>
#include <cstring>
#include <string>

#include "fake.h"
#include "gfx/cam/viewproj.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/script_targets.h"
#include "gfx/shader.h"
#include "gfx/util/state.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace gfx {

OffscreenComponent::OffscreenComponent()
    : m_TargetModel(nullptr), m_RenderType(0), m_DepthCompType(0), m_BlendPixelPattern(0),
      m_NonBlendPixelAlphaType(0) {
    m_Clip.m_EveryTime = false;
    m_Clip.m_Dirty = false;
    m_BlendRate[0] = 0.0f;
    m_BlendRate[1] = 0.0f;
    m_BlendRateSet = false;
    m_BlendToFrameBuffer = false;
    m_Shaders.m_Shaders[0] = std::make_shared<Shader>("ui", "offscreen_overwrite_alpha");
    m_Shaders.m_Shaders[0]->addOption("overWriteAlpha", 0);
    m_Shaders.m_Shaders[0]->selectProgram();
    // Kept (possibly original): unroll(disable): the original keeps this loop rolled.
#pragma clang loop unroll(disable)
    for (s32 i = 1; i < SHADER_COUNT; i++) {
        m_Shaders.m_Shaders[i] = std::make_shared<Shader>("ui", "offscreen_overwrite_alpha");
        m_Shaders.m_Shaders[i]->addOption("overWriteAlpha", 1);
        m_Shaders.m_Shaders[i]->addOption("type", i - 1);
        m_Shaders.m_Shaders[i]->selectProgram();
    }
    util::InitializeBlendState(&m_AlphaBlend, 0, 1, 8, false);
    util::InitializeBlendState(&m_FrameBufferBlend, 1, 1, 0xf, false);
    util::InitializeDepthStencilState(&m_DepthTest, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
        info.SetDepthTestEnabled(true);
        info.SetDepthWriteEnabled(true);
        info.SetStencilTestEnabled(false);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        front.SetStencilRef(0);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetDepthFailOperation(nn::gfx::StencilOperation_Replace);
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        back.SetStencilRef(0);
    });
    util::InitializeDepthStencilState(&m_DepthAlways, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetStencilWriteMask(2);
        info.SetDepthWriteEnabled(true);
        info.SetStencilTestEnabled(true);
        info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
        info.SetDepthTestEnabled(true);
        info.SetStencilReadMask(2);
        nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
        front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
        front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
        front.SetStencilRef(2);
        nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
        back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
        back.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
        back.SetStencilRef(2);
    });
    m_ClipScale[0] = 1.0f;
    m_ClipScale[1] = 1.0f;
    m_ClipScale[2] = 1.0f;
    m_TranslateRate = math::Vec2(0.0f, 0.0f);
    m_Translate = math::Vec2(0.0f, 0.0f);
    m_UvScale = math::Vec2(1.0f, 1.0f);
    m_ModelScale = math::Vec2(1.0f, 1.0f);
    m_ModelScaleZ = 1.0f;
    m_EdgeColor[0] = 1.0f;
    m_EdgeColor[1] = 1.0f;
    m_EdgeColor[2] = 1.0f;
    m_DirLightColor[0] = 1.0f;
    m_DirLightColor[1] = 1.0f;
    m_DirLightColor[2] = 1.0f;
    m_EdgeParams[0] = 0.04f;
    m_EdgeParams[1] = 0.1f;
    m_EdgeParams[2] = 0.0f;
    m_EdgeParams[3] = 1.0f;
}

OffscreenComponent::~OffscreenComponent() {
    m_Constants.finalize();
    util::FinalizeBlendState(&m_AlphaBlend);
    util::FinalizeBlendState(&m_FrameBufferBlend);
    Manager* manager = g_Manager;
    m_DepthTest.Finalize(&manager->m_Device);
    manager = g_Manager;
    m_DepthAlways.Finalize(&manager->m_Device);
}

/** Updates the clip and writes the constants. */
void OffscreenComponent::calc() {
    updateClip();
    nn::util::Vector3fType scale = nn::util::MakeVector3fType(
        m_ClipScale[0] * m_ModelScale.x, m_ClipScale[1] * m_ModelScale.y, m_ClipScale[2] * m_ModelScaleZ);
    math::Vec2 uvScale(m_ClipScale[0] * m_UvScale.x, m_ClipScale[1] * m_UvScale.y);
    nn::util::Vector3fType translate = nn::util::MakeVector3fType(m_Translate.x, -m_Translate.y, 0.0f);
    static const uint32x4_t MASK_X = {0xffffffff, 0, 0, 0};
    static const uint32x4_t MASK_Y = {0, 0xffffffff, 0, 0};
    static const uint32x4_t MASK_Z = {0, 0, 0xffffffff, 0};
    nn::util::MatrixRowMajor4x3fType mtx;
    mtx._m.val[0] = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(scale._v), MASK_X));
    mtx._m.val[1] = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(scale._v), MASK_Y));
    mtx._m.val[2] = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(scale._v), MASK_Z));
    mtx._m.val[3] = translate._v;
    math::Vec2 translateRate = m_TranslateRate;
    f32 blendRate0 = m_BlendRate[0];
    f32 blendRate1 = m_BlendRate[1];
    f32 blendRateSet = m_BlendRateSet ? 1.0f : 0.0f;
    f32 blendToFrameBuffer = m_BlendToFrameBuffer ? 1.0f : 0.0f;
    Constants* constants = m_Constants.map<Constants>();
    nn::util::MatrixStore(&constants->m_Transform, mtx);
    constants->m_UvScale = uvScale;
    constants->m_TranslateRate = translateRate;
    constants->m_BlendRate[0] = blendRate0;
    constants->m_BlendRate[1] = blendRate1;
    constants->m_BlendRateSet = blendRateSet;
    constants->m_BlendToFrameBuffer = blendToFrameBuffer;
    // FAKE: the first two multiply colors go through a local copy so they are loaded with the third before the stores
    f32 mul[2];
    std::memcpy(mul, m_EdgeColor, 2 * sizeof(f32));
    f32 mul2 = m_EdgeColor[2];
    std::memcpy(constants->m_EdgeColor, mul, 2 * sizeof(f32));
    constants->m_EdgeColor[2] = mul2;
    constants->m_EdgeColor[3] = 1.0f;
    f32 add2 = m_DirLightColor[2];
    std::memcpy(constants->m_DirLightColor, m_DirLightColor, 2 * sizeof(f32));
    constants->m_DirLightColor[2] = add2;
    constants->m_DirLightColor[3] = 1.0f;
    f32 edge2 = m_EdgeParams[2];
    f32 edge3 = m_EdgeParams[3];
    std::memcpy(constants->m_EdgeParams, m_EdgeParams, 2 * sizeof(f32));
    constants->m_EdgeParams[2] = edge2;
    constants->m_EdgeParams[3] = edge3;
    constants->m_BlendPixelPattern = m_BlendPixelPattern;
    constants->m_NonBlendPixelAlphaType = m_NonBlendPixelAlphaType;
    m_Constants.unmap();
}

/** Updates the clip from m_ClipPos and m_ClipScale. */
void OffscreenComponent::updateClip() {
    if (!m_Clip.m_Dirty) {
        return;
    }
    float32x4_t pos = m_Clip.m_Pos._v;
    float32x4_t scale = m_Clip.m_Scale._v;
    auto corner = [pos, scale](f32 x, f32 y, f32 z) {
        return math::Vec3(vaddq_f32(pos, vmulq_f32(scale, math::Vec3(x, y, z)._v)));
    };
    const math::Vec3 corners[8] = {
        corner(0.5f, 0.5f, 0.5f),   corner(-0.5f, -0.5f, -0.5f), corner(-0.5f, 0.5f, 0.5f),
        corner(-0.5f, -0.5f, 0.5f), corner(0.5f, -0.5f, 0.5f),   corner(0.5f, 0.5f, -0.5f),
        corner(-0.5f, 0.5f, -0.5f), corner(0.5f, -0.5f, -0.5f),
    };
    nn::util::Vector3f screenPos[8];
    math::Vec3 maxPos(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    math::Vec3 minPos(FLT_MAX, FLT_MAX, FLT_MAX);
    for (s32 i = 0; i < 8; i++) {
        auto* camera = ::g_Wld->m_GfxObj->getSceneObj()->m_Camera;
        math::Vec3& screen = static_cast<math::Vec3&>(screenPos[i]);
        camera->calcScreenPos(&screen, corners[i]);
        f32 x = screen.get_x() * 960.0f + 960.0f;
        f32 y = 540.0f - screen.get_y() * 540.0f;
        u32 zb = vgetq_lane_u32(vreinterpretq_u32_f32(screen._v), 2);
        float32x2_t xy = {x, y};
        float32x2_t zvec = vcreate_f32(zb);
        float32x4_t sc = vcombine_f32(xy, zvec);
        if (x > maxPos.get_x()) {
            maxPos.set_x(x);
        }
        screen._v = sc;
        if (x < minPos.get_x()) {
            minPos.set_x(x);
        }
        if (y > maxPos.get_y()) {
            maxPos.set_y(y);
        }
        if (y < minPos.get_y()) {
            minPos.set_y(y);
        }
    }
    math::Vec3 size = maxPos - minPos;
    f32 sizeY = maxPos.get_y() - minPos.get_y();
    math::Vec3 center = minPos + maxPos;
    f32 centerY = minPos.get_y() + maxPos.get_y();
    f32 settingSizeX = m_SettingSize.x;
    f32 centerX = 0.5f * center.get_x();
    m_ClipScale[0] = size.get_x() / settingSizeX;
    f32 halfCenterY = centerY * 0.5f;
    m_ClipScale[1] = sizeY / m_SettingSize.y;
    f32 translateX = centerX - m_SettingCenter.x;
    f32 translateY = halfCenterY - m_SettingCenter.y;
    m_Translate = math::Vec2(translateX, translateY);
    m_TranslateRate = math::Vec2(translateX / 1920.0f, translateY / 1080.0f);
    if (!m_Clip.m_EveryTime) {
        m_Clip.m_EveryTime = false;
        m_Clip.m_Dirty = false;
    }
}

/** Whether `part` occurs in `text`. */
// FAKE: invented helper: the original tests `find(...) != npos` as and(ne, ne). Written in isShapeVisible
// itself, InstCombine turns the one-use `icmp ne` under the branch into `icmp eq` with the successors swapped
// before find is inlined, giving or(eq, eq); a separate function returns the compare, so it is folded into
// and(ne, ne) before it reaches the branch. Also used by beginShape.
static bool ContainsText(const std::string& text, const char* part) {
    return text.find(part) != std::string::npos;
}

// Whether the shading model of the material of shape `shapeIndex` of `model` names an "offscreen" material;
// `assign` gets its shader.
// FAKE: a statement expression: a lambda turns the test of the find result into two branches.
#define IsOffscreenMaterial(model, shapeIndex, assignPtr)                                       \
    ({                                                                                          \
        const nn::g3d::ResModel* resModel =                                                     \
            static_cast<const nn::g3d::ResModel*>(static_cast<models::DefaultObj*>(model)->getResFile()); \
        s32 materialIndex = resModel->GetShape(shapeIndex)->GetMaterialIndex();                 \
        *(assignPtr) = static_cast<models::DefaultObj*>(model)->m_Materials[materialIndex]->m_ShaderAssign; \
        std::string archive((*(assignPtr))->GetShaderArchiveName());                            \
        std::string shadingModel((*(assignPtr))->GetShadingModelName());                        \
        ContainsText(shadingModel, "offscreen");                                                \
    })

/**
 * Binds the constants, the states and the shader of m_RenderType for the shape's material, and the
 * "CaptureImage" captures bound to the shape.
 */
void OffscreenComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    {
        s32 current = buffer.m_Current;
        nn::gfx::GpuAddress address;
        m_Constants.getGpuAddress(&address);
        nn::gfx::CommandBuffer& cmd = buffer.m_Buffers[current];
        cmd.SetConstantBuffer(0xb, nn::gfx::ShaderStage_Vertex, address, sizeof(Constants));
        cmd.SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, sizeof(Constants));

    }
    if (shaderType == 0) {
        switch (m_DepthCompType) {
        case 1:
            buffer.current().SetDepthStencilState(&m_DepthTest);
            break;
        case 2:
            buffer.current().SetDepthStencilState(&m_DepthAlways);
            break;
        }
        if (m_BlendToFrameBuffer) {
            buffer.current().SetBlendState(&m_FrameBufferBlend);
        }
    }
    switch (m_RenderType) {
    case 1: {
        const nn::g3d::ResShaderAssign* assign;
        std::shared_ptr<Shader> shader;
        if (IsOffscreenMaterial(m_TargetModel, shapeIndex, &assign)) {
            // The shader of the material's options: clouds and edge-area maps, alpha from the
            // albedo, both options off, or the plain one.
            shader = [&]() -> std::shared_ptr<Shader> {
                if (std::string(assign->GetShadingModelName()) == "offscreen_clouda") {
                    return m_Shaders.m_Shaders[1];
                }
                const char* edgeArea = assign->FindShaderOption("use_edgearea_map");
                if (edgeArea != nullptr && *edgeArea == '1') {
                    return m_Shaders.m_Shaders[1];
                }
                const char* albedoAlpha = assign->FindShaderOption("use_albedo_alpha");
                if (albedoAlpha != nullptr && *albedoAlpha == '1') {
                    return m_Shaders.m_Shaders[2];
                }
                if (albedoAlpha != nullptr && edgeArea != nullptr && *edgeArea == '0' && *albedoAlpha == '0') {
                    return m_Shaders.m_Shaders[3];
                }
                return m_Shaders.m_Shaders[0];
            }();
        }
        if (shader != nullptr) {
            // The program is read before the command buffer's address (load() reads it after).
            shader->m_Program->Load(&buffer.current());
        }
        buffer.current().SetBlendState(&m_AlphaBlend);
        break;
    }
    case 2: {
        const nn::g3d::ResShaderAssign* assign;
        if (IsOffscreenMaterial(m_TargetModel, shapeIndex, &assign)) {
            std::shared_ptr<Shader> shader = std::string(assign->GetShadingModelName()) == "offscreen_tear"
                                                 ? std::shared_ptr<Shader>(m_Shaders.m_Shaders[4])
                                                 : std::shared_ptr<Shader>(m_Shaders.m_Shaders[3]);
            if (shader != nullptr) {
                shader->load(buffer.current());
            }
        }
        break;
    }
    }

    // The captures bound to the shape, from the "CaptureImage" target.
    std::vector<Renderer::Entry>& entries = g_Manager->m_Renderer->m_Entries;
    std::vector<Renderer::Entry>::iterator it = entries.begin();
    for (; it != entries.end(); ++it) {
        if (strcmp(it->m_Name, "CaptureImage") == 0) {
            break;
        }
    }
    if (it == entries.end() || it->m_Obj == nullptr) {
        return;
    }
    CaptureImage* capture = dynamic_cast<CaptureImage*>(it->m_Obj.get());
    if (capture == nullptr) {
        return;
    }
    s32 before = m_ShapeCaptures[shapeIndex].m_CaptureIndex[0];
    s32 after = m_ShapeCaptures[shapeIndex].m_CaptureIndex[1];
    if (before == -1 && after == -1) {
        s32 index = buffer.m_Current;
        nn::gfx::DescriptorSlot slot = capture->m_StackBuffers[capture->m_StackIndex]->getSlot();
        buffer.m_Buffers[index].SetTextureAndSampler(8, nn::gfx::ShaderStage_Pixel, slot, capture->m_Sampler.m_Slot);
        s32 other = 1 - capture->m_StackIndex;
        index = buffer.m_Current;
        slot = capture->m_StackBuffers[other]->getSlot();
        buffer.m_Buffers[index].SetTextureAndSampler(7, nn::gfx::ShaderStage_Pixel, slot, capture->m_Sampler.m_Slot);
        return;
    }
    if (before != -1) {
        s32 index = buffer.m_Current;
        nn::gfx::DescriptorSlot slot = capture->m_StackBuffers[before]->getSlot();
        buffer.m_Buffers[index].SetTextureAndSampler(7, nn::gfx::ShaderStage_Pixel, slot, capture->m_Sampler.m_Slot);
    }
    s32 second = m_ShapeCaptures[shapeIndex].m_CaptureIndex[1];
    if (second != -1) {
        s32 index = buffer.m_Current;
        nn::gfx::DescriptorSlot slot = capture->m_StackBuffers[second]->getSlot();
        buffer.m_Buffers[index].SetTextureAndSampler(8, nn::gfx::ShaderStage_Pixel, slot, capture->m_Sampler.m_Slot);
    }
}

/** Takes the model drawn off screen, one capture binding per shape and the constants. */
void OffscreenComponent::initialize(models::DefaultObj* model) {
    m_TargetModel = model;
    const nn::g3d::ResModel* resModel = static_cast<const nn::g3d::ResModel*>(model->getResFile());
    m_ShapeCaptures.resize(resModel->GetShapeCount());
    m_Constants.initialize(static_cast<models::DefaultObj*>(m_TargetModel)->m_BufferMemory, sizeof(Constants));
    m_Constants.zero();
}

/** Calls `func` with each shape that follows node `node` (every shape for an empty name). */
void OffscreenComponent::forEachNodeShape(const std::string& node, const std::function<void(s32)>& func) {
    const nn::g3d::ResSkeleton* skeleton =
        static_cast<const nn::g3d::ResModel*>(static_cast<models::DefaultObj*>(m_TargetModel)->getResFile())
            ->GetSkeleton();
    s32 nodeIndex = 0;
    if (!node.empty()) {
        nodeIndex = skeleton->FindBoneIndex(node.c_str());
        // FAKE: the original reads the name again after the lookup (for `node == ""` below); the compiler knows
        // FindBoneIndex only reads memory and keeps the first read.
        FAKE_BARRIER();
        if (nodeIndex == -1) {
            return;
        }
    }
    if (node == "") {
        s32 shapeCount =
            static_cast<const nn::g3d::ResModel*>(static_cast<models::DefaultObj*>(m_TargetModel)->getResFile())
                ->GetShapeCount();
        for (s32 i = 0; i < shapeCount; i++) {
            func(i);
        }
        return;
    }
    s32 shapeCount =
        static_cast<const nn::g3d::ResModel*>(static_cast<models::DefaultObj*>(m_TargetModel)->getResFile())
            ->GetShapeCount();
    for (s32 i = 0; i < shapeCount; i++) {
        const nn::g3d::ResShape* shape =
            static_cast<const nn::g3d::ResModel*>(static_cast<models::DefaultObj*>(m_TargetModel)->getResFile())
                ->GetShape(i);
        if (nodeIndex < 1) {
            continue;
        }
        for (s32 bone = shape->GetBoneIndex(); bone != nn::g3d::ResBone::InvalidIndex;) {
            // The first shape under the node is the only one.
            if (bone == nodeIndex) {
                func(i);
                return;
            }
            if (skeleton->GetBoneArray() == nullptr) {
                break;
            }
            bone = skeleton->GetBone(bone)->GetParentIndex();
        }
    }
}

/** Whether shape `shapeIndex` is drawn with `type`: only visible "offscreen" materials, by m_RenderType. */
bool OffscreenComponent::isShapeVisible(s32 shapeIndex, ModelShaderType type) {
    if (!m_ShapeCaptures[shapeIndex].m_Visible) {
        return false;
    }
    const nn::g3d::ResModel* resModel = static_cast<const nn::g3d::ResModel*>(m_TargetModel->getResFile());
    s32 materialIndex = resModel->GetShape(shapeIndex)->GetMaterialIndex();
    const nn::g3d::ResShaderAssign* assign =
        static_cast<models::DefaultObj*>(m_TargetModel)->m_Materials[materialIndex]->m_ShaderAssign;
    std::string shadingModel(assign->GetShadingModelName());
    bool isOffscreen;
    {
        std::string archive(assign->GetShaderArchiveName());
        isOffscreen = ContainsText(shadingModel, "offscreen");
    }
    if (!isOffscreen) {
        return false;
    }
    if (type == 0x13 && shadingModel == "offscreen_background") {
        return false;
    }
    if (m_RenderType == 0) {
        return true;
    }
    if (m_RenderType != 1) {
        return false;
    }
    if (shadingModel == "offscreen_clouda") {
        return true;
    }
    const char* background = assign->FindShaderOption("background");
    if (background != nullptr && *background == '1') {
        return false;
    }
    const char* edgeArea = assign->FindShaderOption("use_edgearea_map");
    if (edgeArea != nullptr && *edgeArea == '1') {
        return true;
    }
    const char* albedoAlpha = assign->FindShaderOption("use_albedo_alpha");
    if (albedoAlpha == nullptr) {
        return false;
    }
    if (*albedoAlpha == '1') {
        return true;
    }
    if (edgeArea != nullptr && *edgeArea == '0' && *albedoAlpha == '0') {
        return true;
    }
    return false;
}

/**
 * The screen offset of the world position `pos` (from the centre of a 1920 x 1080 screen, y up) as the
 * component's translation and its rate (ui::model::OffscreenClip_Translate).
 */
// FAKE: invented helper in this unit: the escaping position copies were in a function inlined only at the
// link, so that the native's last call stays a tail call.
void SetOffscreenTranslate(OffscreenComponent* part, const math::Vec3& pos) {
    nn::util::Vector3fType screen;
    math::Vec3 world(pos);
    ::g_Wld->m_GfxObj->getSceneObj()->m_Camera->calcScreenPos(static_cast<math::Vec3*>(&screen), world);
    f32 x = screen._v[0] * 960.0f + 960.0f - 960.0f;
    f32 y = screen._v[1] * -540.0f + 540.0f - 540.0f;
    part->m_Translate = math::Vec2(x, y);
    part->m_TranslateRate = math::Vec2(x / 1920.0f, y / 1080.0f);
}

}  // namespace gfx
