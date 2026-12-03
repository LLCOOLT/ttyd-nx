// gfx::CombineAlbedoComponent (declared with gfx::CombineAlbedoScene, which draws the models that
// have one).

#include "gfx/combine_albedo_scene.h"

#include "gfx/command_buffer.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/camera.h"
#include "gfx/cam/viewproj.h"
#include "gfx/util/model.h"
#include "nn/util/util_MathEst.h"
#include "sys/system.h"

namespace gfx {

CombineAlbedoComponent::CombineAlbedoComponent() : m_Model(nullptr) {}

CombineAlbedoComponent::~CombineAlbedoComponent() {}

// 0x7100a83454
void CombineAlbedoComponent::calc() {
    CombineAlbedoCore* core = m_Core.get();
    if (m_Model->isHidden() || !(core->m_IsDrawn || core->m_IsDrawnShading) ||
        core->m_LastCounter == sys::g_Counter) {
        return;
    }
    core->m_LastCounter = sys::g_Counter;
    core->m_ViewSize = core->m_Size;
    core->m_ViewCenter = core->m_Center;
    // Fitted to the model's bounds, when asked.
    util::ModelBounds bounds;
    if (core->m_FitBounds && util::CalcModelBounds(&bounds, static_cast<models::DefaultObj*>(m_Model), true)) {
        core->m_ViewSize = math::Vec2(nn::util::VectorGetX(bounds.m_Box.max) - nn::util::VectorGetX(bounds.m_Box.min), nn::util::VectorGetY(bounds.m_Box.max) - nn::util::VectorGetY(bounds.m_Box.min));
        core->m_ViewCenter = math::Vec2((nn::util::VectorGetX(bounds.m_Box.min) + nn::util::VectorGetX(bounds.m_Box.max)) * 0.5f,
                                        (nn::util::VectorGetY(bounds.m_Box.min) + nn::util::VectorGetY(bounds.m_Box.max)) * 0.5f);
    }
    // A tessellated model is drawn wider (the enabled component of key 0x34 whose model is not
    // hidden or has its byte 0x940 set).
    // TODO: the component of key 0x34 (see bindConstants).
    std::map<u16, ModelComponent*>::iterator found = m_Model->m_Components.find(0x34);
    if (found != m_Model->m_Components.end() && found->second != nullptr) {
        core->m_ViewSize.x *= 1.5f;
    }
    cam::Projection* projection = core->m_Camera->m_Projection;
    cam::View* view = core->m_Camera->m_View;
    if (!core->m_FollowModel) {
        // Looks along z at the volume, from behind when mirrored.
        f32 side = core->m_Mirror ? -1.0f : 1.0f;
        nn::util::VectorSet(&view->m_Eye, 0.0f, 0.0f, side * 100.0f);
        nn::util::VectorSet(&view->m_At, 0.0f, 0.0f, 0.0f);
        nn::util::VectorSet(&view->m_Up, 0.0f, 1.0f, 0.0f);
        view->calcLookAt();
        f32 halfWidth = core->m_ViewSize.x * 0.5f;
        f32 halfHeight = core->m_ViewSize.y * 0.5f;
        f32 centerX = side * core->m_ViewCenter.x;
        f32 centerY = core->m_ViewCenter.y;
        projection->setOrtho(centerX - halfWidth, centerX + halfWidth, centerY - halfHeight,
                             centerY + halfHeight, 1.0f, 200.0f);
        core->m_Camera->calc();
        return;
    }
    // TODO: 0x7100a83628-0x7100a838cc: following the model, the camera looks along the z axis of
    // the model's world matrix (m_Srt->m_Matrix) from 100 units in front of its origin, with its
    // y axis up; m_Behind is set when the eye is behind the model (the volume's x then flips),
    // the volume is scaled by the lengths of the matrix's x and y axes, and m_VolumeMtx takes the
    // volume (size, centre and m_Offset) transformed by the matrix.
    projection->setOrtho(-core->m_ViewSize.x * 0.5f, core->m_ViewSize.x * 0.5f, -core->m_ViewSize.y * 0.5f,
                         core->m_ViewSize.y * 0.5f, 1.0f, 200.0f);
    core->m_Camera->calc();
}

// 0x7100a838d0
void CombineAlbedoComponent::setup(models::DefaultObj* model, const CombineAlbedoComponent* share,
                                   const CombineAlbedoCore::InitArg& arg) {
    if (m_Model != nullptr) {
        return;
    }
    if (share != nullptr) {
        m_Core = share->m_Core;
    } else {
        // CombineAlbedoCore::setup, inlined.
        m_Core = std::make_shared<CombineAlbedoCore>();
        CombineAlbedoCore* core = m_Core.get();
        core->m_Flip = arg.m_Flip;
        core->m_FollowModel = arg.m_FollowModel;
        core->m_Unk1a = arg.m_Unk2f;
        core->m_FitBounds = arg.m_FitBounds;
        core->m_Category = arg.m_Category;
        core->m_Flags = arg.m_Flags;
        core->m_MipCount = arg.m_MipCount;
        core->m_Size = arg.m_Size;
        core->m_Center = arg.m_Center;
        core->m_Offset = arg.m_Flip ? math::Vec2(-0.02f, -0.2f) : math::Vec2(0.0f, 0.0f);
        core->m_Width = arg.m_Width;
        core->m_Height = arg.m_Height;
        // TODO: 0x7100a83a54-0x7100a83c74: a GpuMemory "<arg.m_Name>" (property 0xa1) of the size
        // a m_Width x m_Height texture of format 0xb01 with mips needs (0x7100206d2c) is made and
        // added to the manager (m_Memory); the TextureSet at 0xb0 (m_Target) is initialized on it
        // with the setup lambda $_1 (it captures the core); its target then has a mip view per mip
        // (m_MipSlots, registered with Manager::registerImage) and the Finalizer takes the set.
        // The camera that draws the albedo: orthographic over the volume, 1 to 200 deep.
        Camera::InitArg cameraArg = {};
        cameraArg.m_Name = "CombineAlbedo";
        cameraArg.m_IsOrtho = true;
        cameraArg.m_FovyRad = nn::util::FloatPi / 180.0f * 45.0f;
        cameraArg.m_Aspect = 16.0f / 9.0f;
        cameraArg.m_Near = 1.0f;
        cameraArg.m_Far = 200.0f;
        f32 halfWidth = arg.m_Size.x * 0.5f;
        f32 halfHeight = arg.m_Size.y * -0.5f;
        cameraArg.m_Left = arg.m_Center.x - halfWidth;
        cameraArg.m_Right = arg.m_Center.x + halfWidth;
        cameraArg.m_Bottom = arg.m_Center.y - halfHeight;
        cameraArg.m_Top = arg.m_Center.y + halfHeight;
        cameraArg.m_Unk2c = 0.0f;
        cameraArg.m_Scale = 1.0f;
        cameraArg.m_Memory = model->m_BufferMemory;
        core->m_CameraHolder.reset(new Camera(g_Manager, cameraArg));
        Camera* camera = core->m_CameraHolder.get();
        cam::View* view = camera->m_View;
        nn::util::VectorSet(&view->m_Eye, 0.0f, 0.0f, 100.0f);
        nn::util::VectorSet(&view->m_At, 0.0f, 0.0f, 0.0f);
        nn::util::VectorSet(&view->m_Up, 0.0f, 1.0f, 0.0f);
        view->calcLookAt();
        camera->calc();
        // FIXME: the byte at 0x36c of the camera (cleared by its constructor) is set.
        core->m_Camera = camera;
    }
    m_Model = model;
    m_Name.assign(arg.m_Name);
}

// 0x7100a83e14
void CombineAlbedoComponent::bindConstants(CommandBuffer& buffer, models::DefaultObj* model) const {
    nn::gfx::GpuAddress address;
    m_Core->m_Camera->m_Uniform.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
    buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    if (model == nullptr) {
        return;
    }
    // TODO: the component of key 0x34 (its class is not known): enabled at +8 and its model
    // (+0x10) either not hidden (slot 0xa0 false) or with its byte 0x940 set.
    std::map<u16, ModelComponent*>::iterator found = model->m_Components.find(0x34);
    if (found != model->m_Components.end() && found->second != nullptr) {
        m_Core->m_Camera->m_Uniform.getGpuAddress(&address);
        buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Domain, address, 0x1f0);
    }
}

// 0x7100a83200
void CombineAlbedoCore::copyResult(CommandBuffer& buffer) const {
    nn::gfx::TextureSubresource subresource;
    subresource.SetDefault();
    nn::gfx::TextureCopyRegion region;
    region.SetDefault();
    region.SetWidth(m_Width);
    region.SetHeight(m_Height);
    nn::gfx::TextureSubresource dstSubresource;
    dstSubresource.SetDefault();
    std::shared_ptr<FrameBuffer> shared = g_Manager->m_SharedFrameBuffer;
    // Into the shared frame buffer's first colour target.
    buffer.current().CopyImage(shared->m_Colors[0]->m_Texture.get(), dstSubresource, 0, 0, 0, m_Target->m_Texture, region);
}

}  // namespace gfx
