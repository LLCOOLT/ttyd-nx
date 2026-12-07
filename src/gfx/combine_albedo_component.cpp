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

namespace {
template <class F>
inline void StandIn(F) {}
}  // namespace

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
    core->m_ViewSize.x = core->m_Size.x;
    core->m_ViewSize.y = core->m_Size.y;
    core->m_ViewCenter.x = core->m_Center.x;
    core->m_ViewCenter.y = core->m_Center.y;
    // Fitted to the model's bounds, when asked.
    util::ModelBounds bounds;
    if (core->m_FitBounds && util::CalcModelBounds(&bounds, static_cast<models::DefaultObj*>(m_Model), true)) {
        core->m_ViewSize.x = nn::util::VectorGetX(bounds.m_Box.max) - nn::util::VectorGetX(bounds.m_Box.min);
        core->m_ViewSize.y = nn::util::VectorGetY(bounds.m_Box.max) - nn::util::VectorGetY(bounds.m_Box.min);
        core->m_ViewCenter.x = (nn::util::VectorGetX(bounds.m_Box.min) + nn::util::VectorGetX(bounds.m_Box.max)) * 0.5f;
        core->m_ViewCenter.y = (nn::util::VectorGetY(bounds.m_Box.min) + nn::util::VectorGetY(bounds.m_Box.max)) * 0.5f;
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
        m_Core = std::make_shared<CombineAlbedoCore>();
        m_Core->setup(::util::PtrHolder<models::DefaultObj>{model}, arg);
    }
    m_Model = model;
    m_Name.assign(arg.m_Name);
}

// Inlined into CombineAlbedoComponent::setup in main (by ThinLTO: the call is a tail-call candidate
// there, which an inline definition in this unit's own bitcode would have prevented).
void CombineAlbedoCore::setup(::util::PtrHolder<models::DefaultObj> model, const InitArg& arg) {
    // FAKE: a lambda that takes the number $_0 of main's first one, which is gone after inlining.
    StandIn([] {});
    m_Flip = arg.m_Flip;
    m_FollowModel = arg.m_FollowModel;
    m_Unk1a = arg.m_Unk2f;
    m_FitBounds = arg.m_FitBounds;
    m_Category = arg.m_Category;
    m_Flags = arg.m_Flags;
    m_MipCount = arg.m_MipCount;
    math::Vec2 volumeSize = arg.m_Size;
    math::Vec2 volumeCenter = arg.m_Center;
    m_Size = volumeSize;
    m_Center = volumeCenter;
    m_Offset = arg.m_Flip ? math::Vec2(-0.02f, -0.2f) : math::Vec2(0.0f, 0.0f);
    s32 width = arg.m_Width;
    s32 height = arg.m_Height;
    m_Width = width;
    // The texture gets a memory of its own, sized for it.
    GpuMemory* memory;
    {
    nn::gfx::Device* device = &g_Manager->m_Device;
    nn::gfx::TextureInfo info = {};
    info.SetDefault();
    m_Height = height;
    info.SetTileMode(2);
    info.SetMultisampleCount(arg.m_MipCount);
    info.SetImageFormat(nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm);
    info.SetGpuAccessFlags(0xa0);
    info.SetWidth(width);
    info.SetHeight(height);
    info.SetDepth(1);
    info.SetArrayLength(1);
    size_t size = nn::gfx::Texture::CalculateMipDataSize(device, info);
    nn::gfx::Texture::CalculateMipDataAlignment(device, info);
    GpuMemory::InitArg memoryArg;
    memoryArg.m_Name = arg.m_Name;
    memoryArg.m_Property = 0xa1;
    memoryArg.m_Size = size;
    Manager* manager = g_Manager;
    memory = new GpuMemory(manager, memoryArg);
    manager->addGpuMemory(memory);
    m_Memory = memory;
    }
    m_Target.initialize(m_Width, m_Height, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, memory,
                        [this](TextureInitArg& textureArg) { textureArg.m_MultisampleCount = m_MipCount; });
    // The mips are written as images (_makeMipmap).
    ColorBuffer* texture = m_Target.m_Texture.get();
    texture->m_HasImageSlots = true;
    if (texture->m_ImageSlots.empty() && texture->m_ViewCount != 0) {
        texture->m_ImageSlots.resize(texture->m_ViewCount);
        for (s32 i = 0; i < texture->m_ViewCount; i++) {
            texture->m_ImageSlots[i] = texture->m_Manager->registerImage(&texture->m_Views[i]);
        }
    }
    m_Finalizer += &m_Target;
    // The camera that draws the albedo: orthographic over the volume, 1 to 200 deep.
    Camera* camera;
    {
    Camera::InitArg cameraArg = {};
    cameraArg.m_Name = "CombineAlbedo";
    cameraArg.m_IsOrtho = true;
    cameraArg.m_FovyRad = nn::util::FloatPi / 180.0f * 45.0f;
    cameraArg.m_Aspect = 16.0f / 9.0f;
    cameraArg.m_Near = 1.0f;
    cameraArg.m_Far = 200.0f;
    f32 halfWidth = volumeSize.x * 0.5f;
    f32 halfHeight = volumeSize.y * -0.5f;
    cameraArg.m_Left = volumeCenter.x - halfWidth;
    cameraArg.m_Right = volumeCenter.x + halfWidth;
    cameraArg.m_Bottom = volumeCenter.y - halfHeight;
    cameraArg.m_Top = volumeCenter.y + halfHeight;
    cameraArg.m_Unk2c = 0.0f;
    cameraArg.m_Scale = 1.0f;
    cameraArg.m_Memory = model.get()->m_BufferMemory;
    m_CameraHolder.reset(new Camera(g_Manager, cameraArg));
    }
    camera = m_CameraHolder.get();
    cam::View* view = camera->m_View;
    nn::util::VectorSet(&view->m_Eye, 0.0f, 0.0f, 100.0f);
    nn::util::VectorSet(&view->m_At, 0.0f, 0.0f, 0.0f);
    nn::util::VectorSet(&view->m_Up, 0.0f, 1.0f, 0.0f);
    view->calcLookAt();
    camera->calc();
    camera->m_IsCalcedByOwner = true;
    m_Camera = camera;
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
    buffer.current().CopyImage(shared->m_Colors[0]->m_Texture.get(), dstSubresource, 0, 0, 0, m_Target.m_Texture->m_Texture.get(), region);
}

}  // namespace gfx
