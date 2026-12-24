// gfx::HouseDoorFilter: shows the captured picture through a house's open door.

#include "gfx/house_door_filter.h"

#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/script_targets.h"
#include "gfx/util/state.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/gfx/gfx_Nvn.h"
#include "sys/time/manager.h"
#include <cmath>
#include "wld/chr/model.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"

namespace gfx {

static_assert(offsetof(HouseDoorFilter, m_Scene) == 0x630, "");
static_assert(offsetof(HouseDoorFilter, m_Camera) == 0x638, "");
static_assert(offsetof(HouseDoorFilter, m_Shader) == 0x640, "");
static_assert(offsetof(HouseDoorFilter, m_UniformBuffer) == 0x6f8, "");
static_assert(offsetof(HouseDoorFilter, m_MaskWrite) == 0x7f4, "");
static_assert(sizeof(HouseDoorFilter) == 0x850, "");

/**
 * Writes 1 into the stencil where the scene's elements of RENDER_CATEGORY_OTHERS_NO_DRAW (the house's door
 * shapes) are seen from m_Camera.
 */
void HouseDoorFilter::_writeStencilMask(CommandBuffer& buffer) {
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
        frame->setDepthTarget(buffer);
    }
    m_Manager->setScreenViewport(buffer);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT);
    s32 count = m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) { return e->m_RenderCategory == RENDER_CATEGORY_OTHERS_NO_DRAW; }, 0);
    if (count <= 0) {
        return;
    }
    nn::gfx::GpuAddress address;
    m_Camera->m_Uniform.getGpuAddress(&address);
    nn::gfx::CommandBuffer& current = buffer.current();
    current.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, sizeof(Camera::Uniform));
    current.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, sizeof(Camera::Uniform));
    buffer.current().SetBlendState(&this->ScreenSpaceObj::m_Blend);
    buffer.current().SetDepthStencilState(&m_MaskWrite);
    // drawPicked culls the elements against this view of the renderer.
    Manager* manager = m_Manager;
    manager->m_Renderer->m_Views[COLLECT_TYPE_GFX_FILTER_MASK] = m_Camera->m_RenderView;
    m_Manager->m_Renderer->clearDrawCache();
    m_Scene->m_ElementManager->drawPicked(buffer, element::KEEP_BLEND_AND_DEPTH, MODEL_SHADER_AUTO);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT);
}

/**
 * While a fade runs: writes the door mask (unless the mode wants none), then blends the picture of the
 * "CaptureImage" render object (the room seen through the door, captured earlier) over the scene, scaled by
 * the fade's alpha, inside or outside the mask by m_StencilMaskMode.
 */
void HouseDoorFilter::draw(CommandBuffer& buffer) {
    if (!m_IsFading) {
        return;
    }
    CaptureImage* capture = g_Manager->m_Renderer->find<CaptureImage>("CaptureImage");
    if (!m_Fade.m_IsActive || capture == nullptr) {
        return;
    }
    if (m_StencilMaskMode != STENCIL_MASK_NONE) {
        _writeStencilMask(buffer);
    }

    // The colour buffer of the screen, drawn with the depth (and stencil) of the scene.
    s32 captureIndex = capture->m_StackIndex;
    {
        const nn::gfx::ColorTargetView* colorTarget;
        {
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_SharedFrameBuffer;
            colorTarget = frame->m_Colors[0]->m_Targets.get();
        }
        const nn::gfx::ColorTargetView* colorTargets[] = {colorTarget};
        nn::gfx::DepthStencilView* depthTarget;
        {
            std::shared_ptr<FrameBuffer> frame = m_Manager->m_FrameBuffer;
            // The shared depth buffer if there is one, else the frame's own.
            DepthBuffer* sharedDepth = frame->m_SharedDepth;
            DepthBuffer* depth = frame->m_Depth.get();
            depthTarget = (sharedDepth != nullptr ? sharedDepth : depth)->m_Targets.get();
        }
        buffer.current().SetRenderTargets(1, colorTargets, depthTarget);
    }
    s32 width = std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->m_Width;
    s32 height = std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->m_Height;
    m_Manager->setViewport(buffer, static_cast<f32>(width), static_cast<f32>(height));

    nn::gfx::DescriptorSlot texture = capture->m_StackTextures[captureIndex].m_Slot;
    buffer.current().SetBlendState(&m_Blend);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, texture, m_Sampler.m_Slot);
    {
        nn::gfx::GpuAddress address;
        s32 index = buffer.m_Current;
        m_UniformBuffer.getGpuAddress(&address);
        nn::gfx::CommandBuffer& current = buffer.m_Buffers[index];
        current.SetConstantBuffer(4, nn::gfx::ShaderStage_Vertex, address, sizeof(Params));
        current.SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, sizeof(Params));
    }
    nn::g3d::ResShaderProgram* program = m_Shader->m_Program;
    program->Load(&buffer.current());
    {
        const nn::gfx::DepthStencilState* states[] = {&m_MaskEqual, &m_MaskNotEqual, &m_DepthStencil};
        s32 index = buffer.m_Current;
        const nn::gfx::DepthStencilState* state = states[m_StencilMaskMode];
        buffer.m_Buffers[index].SetDepthStencilState(state);
    }
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
}

/** Advances the fades and writes the alpha to the constants. */
void HouseDoorFilter::calc() {
    if (!m_IsFading) {
        return;
    }
    s32 width = g_Manager->m_Width;
    s32 height = g_Manager->m_Height;
    if (width != m_Width || height != m_Height) {
        m_Width = width;
        m_Height = height;
    }
    // Seconds of field time this frame.
    f32 step = wld::fld::g_Manager->m_Timer->m_Rate * 16.666666f * 0.001f;

    f32 alpha;
    if (!m_Fade.m_IsActive) {
        alpha = 0.0f;
    } else if (m_UsesExtAlphaFade) {
        f32 exp = m_ExtAlphaExponent;
        m_Fade.m_Elapsed += step;
        f32 t = m_Fade.m_Elapsed / m_Fade.m_Time;
        if (t > 1.0f) {
            t = 1.0f;
        }
        t = powf(t, exp);
        alpha = m_Fade.m_BeginAlpha + t * (m_Fade.m_EndAlpha - m_Fade.m_BeginAlpha);
    } else {
        m_Fade.m_Elapsed += step;
        f32 t = m_Fade.m_Elapsed / m_Fade.m_Time;
        if (t > 1.0f) {
            t = 1.0f;
        }
        alpha = m_Fade.m_BeginAlpha + (m_Fade.m_EndAlpha - m_Fade.m_BeginAlpha) * t;
        alpha = alpha * alpha;
    }

    if (m_BakeFade.m_IsActive) {
        m_BakeFade.m_Elapsed += step;
        if (m_BakeFadeModel != nullptr) {
            size_t count = m_BakeFadeMaterials.size();
            if (count > 0) {
                const std::string* names = m_BakeFadeMaterials.data();
                f32 t = m_BakeFade.m_Elapsed / m_BakeFade.m_Time;
                if (t > 1.0f) {
                    t = 1.0f;
                }
                f32 fade = 1.0f - (m_BakeFade.m_BeginAlpha + (m_BakeFade.m_EndAlpha - m_BakeFade.m_BeginAlpha) * t);
                for (size_t i = 0; i < count; i++) {
                    m_BakeFadeModel->setBakeFade(names[i].c_str(), fade);
                }
            }
        }
    }

    if (m_Fade.m_IsActive) {
        Params* params = m_UniformBuffer.map<Params>();
        params->m_Alpha = alpha;
        m_UniformBuffer.unmap();
    }
}

/** EVENT_RESET_SCRIPT_SETTINGS ends the filter at once (without showing the map again). */
bool HouseDoorFilter::onEvent(s32 event, const void* arg) {
    if (event == Renderer::EVENT_RESET_SCRIPT_SETTINGS) {
        m_IsFading = false;
        m_UsesExtAlphaFade = false;
        m_Fade.m_Time = 0.0f;
        m_Fade.m_Elapsed = 0.0f;
        m_Fade.m_BeginAlpha = 0.0f;
        m_Fade.m_EndAlpha = 1.0f;
        m_Fade.m_IsActive = false;
        m_BakeFade.m_Time = 0.0f;
        m_BakeFade.m_Elapsed = 0.0f;
        m_BakeFade.m_BeginAlpha = 0.0f;
        m_BakeFade.m_EndAlpha = 1.0f;
        m_BakeFade.m_IsActive = false;
        m_DoorShape = nullptr;
        m_BakeFadeModel = nullptr;
        m_BakeFadeMaterials.clear();
    }
    return event == Renderer::EVENT_RESET_SCRIPT_SETTINGS;
}

/** Bake-fades the materials of `model` whose shader has "use_bake_blend". */
void HouseDoorFilter::setBakeFadeModel(models::DefaultObj* model) {
    m_BakeFadeModel = model;
    nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
    s32 count = g3d->GetMaterialCount();
    for (s32 i = 0; i < count; i++) {
        const char* blend = model->m_Materials[i]->m_ShaderAssign->FindShaderOption("use_bake_blend");
        if (blend != nullptr && blend[0] == '1') {
            const nn::g3d::ResDic* names = g3d->GetResource()->GetMaterialDic();
            m_BakeFadeMaterials.push_back(std::string(names != nullptr ? names->GetKeyString(i) : nullptr));
        }
    }
}

/**
 * Shows the shapes of the bone `bone` on the map model `mapModel` and then on the door (script
 * HouseDoorFilterShowMapShape).
 */
void HouseDoorFilter::showMapShape(models::DefaultObj* mapModel, const char* bone) {
    showBoneShapes(mapModel, bone);
    showBoneShapes(m_DoorShape, bone);
}

/**
 * Shows the shapes of `model` bound to the bone `bone` or a bone under it (all of them for the root); nothing
 * when either is null.
 */
void HouseDoorFilter::showBoneShapes(models::DefaultObj* model, const char* bone) {
    if (model == nullptr || bone == nullptr) {
        return;
    }
    const nn::g3d::ResModel* resModel = static_cast<const nn::g3d::ResModel*>(model->getResFile());
    const nn::g3d::ResSkeleton* skeleton = resModel->GetSkeleton();
    const nn::g3d::ResDic* boneDic = skeleton->GetBoneDic();
    if (boneDic == nullptr) {
        return;
    }
    s32 boneIndex = boneDic->FindIndex(bone);
    if (boneIndex == -1) {
        return;
    }
    s32 shapeCount = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetShapeCount();
    for (s32 i = 0; i < shapeCount; i++) {
        const nn::g3d::ResModel* modelRes = static_cast<const nn::g3d::ResModel*>(model->getResFile());
        if (boneIndex > 0) {
            // The shapes whose bone is `bone` or under it.
            u16 index = modelRes->GetShape(i)->GetBoneIndex();
            while (index != nn::g3d::ResBone::InvalidIndex) {
                if (index == boneIndex) {
                    model->m_Shapes[i]->m_Visible = true;
                    break;
                }
                if (skeleton->GetBoneArray() == nullptr) {
                    break;
                }
                index = skeleton->GetBone(index)->GetParentIndex();
            }
        } else {
            // The root: every shape.
            model->m_Shapes[i]->m_Visible = true;
        }
    }
}

/** The shape count of `model`'s resource model. */
static s32 GetResShapeCount(models::DefaultObj* model) {
    return static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetShapeCount();
}

/** The render object the field map shows now, or null. */
static models::DefaultObj* GetMapModel() {
    return wld::fld::g_Manager->m_GmapManager->getGmap()->m_ModelLoads.m_Model->getCurrentObj();
}

/** Shows every shape of a model. */
static void ShowAllShapes(models::DefaultObj* model) {
    s32 count = GetResShapeCount(model);
    for (s32 i = 0; i < count; i++) {
        model->m_Shapes[i]->m_Visible = true;
    }
}

/** Hides every shape of a model except those that serve as the filter's mask. */
static void HideShapesNotCaptureMask(models::DefaultObj* model) {
    s32 count = GetResShapeCount(model);
    for (s32 i = 0; i < count; i++) {
        if (model->m_Shapes[i]->m_Category != models::NODE_CATEGORY_GFX_FILTER_MASK) {
            model->m_Shapes[i]->m_Visible = false;
        }
    }
}

/** Ends the filter: the fades are reset, the map shown again and the bake fades of m_BakeFadeModel undone. */
void HouseDoorFilter::end() {
    m_IsFading = false;
    m_UsesExtAlphaFade = false;
    m_Fade = Fade();
    m_BakeFade.m_Time = 0.0f;
    m_BakeFade.m_Elapsed = 0.0f;
    m_BakeFade.m_BeginAlpha = 0.0f;
    m_BakeFade.m_EndAlpha = 1.0f;
    m_BakeFade.m_IsActive = false;
    showMapAll();
    if (m_BakeFadeModel != nullptr) {
        const std::string* names = m_BakeFadeMaterials.data();
        size_t count = m_BakeFadeMaterials.size();
        for (size_t i = 0; i < count; i++) {
            m_BakeFadeModel->setBakeFade(names[i].c_str(), 0.0f);
        }
    }
    m_BakeFadeModel = nullptr;
    m_BakeFadeMaterials.clear();
}

/** Shows the whole map again. */
void HouseDoorFilter::showMapAll() {
    if (models::DefaultObj* map = GetMapModel()) {
        ShowAllShapes(map);
    }
    if (m_DoorShape != nullptr) {
        ShowAllShapes(m_DoorShape);
    }
}

/** Hides the map shapes outside the capture mask. */
void HouseDoorFilter::hideMapShapeNotCaptureMask() {
    if (models::DefaultObj* map = GetMapModel()) {
        HideShapesNotCaptureMask(map);
    }
    if (m_DoorShape != nullptr) {
        HideShapesNotCaptureMask(m_DoorShape);
    }
}

namespace {

/** The arguments of a stencil-tested filter. */
ScreenSpaceObj::InitArg MakeStencilInitArg(s32 mode, bool test, u8 ref, u8 readMask, u8 writeMask, bool clears) {
    ScreenSpaceObj::InitArg arg = {};
    arg.m_BlendMode = mode;
    arg.m_Stencil.m_StencilTest = test;
    arg.m_Stencil.m_StencilRef = ref;
    arg.m_Stencil.m_StencilReadMask = readMask;
    arg.m_Stencil.m_StencilWriteMask = writeMask;
    arg.m_Stencil.m_StencilFunction = nn::gfx::ComparisonFunction_Equal;
    arg.m_Stencil.m_ClearsStencil = clears;
    return arg;
}

}  // namespace

/** Loads the shader "blend_capture" and makes the sampler, the constants and the stencil states. */
HouseDoorFilter::HouseDoorFilter(Manager& manager)
    : ScreenSpaceObj(manager, MakeStencilInitArg(util::BLEND_MODE_MULTIPLY, false, 0, 7, 7, true)) {
    m_Shader = std::make_shared<Shader>("housedoor", "blend_capture");
    m_Shader->selectProgram();
    util::InitializeBlendState(&m_Blend, util::BLEND_MODE_ALPHA, 1, 0xf, false);
    m_Sampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
    });
    m_UniformBuffer.initialize(m_Manager->m_BufferMemory, sizeof(Params));
    m_UniformBuffer.clear<Params>();
    util::InitializeDepthStencilState(
        &m_MaskWrite,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(true);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_LessEqual);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            front.SetStencilRef(1);
            back.SetStencilRef(1);
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Replace);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_Always);
        },
        &m_Finalizer);
    util::InitializeDepthStencilState(
        &m_MaskEqual,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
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
    util::InitializeDepthStencilState(
        &m_MaskNotEqual,
        [](nn::gfx::DepthStencilStateInfo& info) {
            info.SetDepthTestEnabled(false);
            info.SetDepthWriteEnabled(false);
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(7);
            info.SetStencilWriteMask(7);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            front.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            nn::gfx::StencilStateInfo& back = info.EditBackStencilStateInfo();
            back.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            back.SetComparisonFunction(nn::gfx::ComparisonFunction_NotEqual);
            front.SetStencilRef(1);
            back.SetStencilRef(1);
        },
        &m_Finalizer);
}

HouseDoorFilter::~HouseDoorFilter() {
    util::FinalizeBlendState(&m_Blend);
    m_Sampler.finalize();
    m_UniformBuffer.finalize();
    m_Finalizer.finalize();
}

}  // namespace gfx
