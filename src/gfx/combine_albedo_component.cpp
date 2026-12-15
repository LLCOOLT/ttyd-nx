// gfx::CombineAlbedoComponent (declared with gfx::CombineAlbedoScene, which draws the models that
// have one).

#include "gfx/combine_albedo_scene.h"

#include "gfx/command_buffer.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/pera_chara.h"
#include "gfx/tessellation_component.h"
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
    std::map<u16, ModelComponent*>::iterator found = m_Model->m_Components.find(0x34);
    if (found != m_Model->m_Components.end() && found->second != nullptr) {
        TessellationComponent* tess = static_cast<TessellationComponent*>(found->second);
        if (tess->m_Enabled &&
            (!tess->m_Model->isBatched() || static_cast<models::PeraChara*>(tess->m_Model)->m_YFlipBits[4])) {
            core->m_ViewSize.x *= 1.5f;
        }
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
    const nn::util::MatrixRowMajor4x3fType& world =
        static_cast<models::DefaultObj*>(m_Model)->m_Srt->m_WorldMatrix;
    nn::util::Vector3fType zero;
    nn::util::VectorSet(&zero, 0.0f, 0.0f, 0.0f);
    nn::util::Vector3fType unitX;
    nn::util::VectorSet(&unitX, 1.0f, 0.0f, 0.0f);
    nn::util::Vector3fType unitY;
    nn::util::VectorSet(&unitY, 0.0f, 1.0f, 0.0f);
    nn::util::Vector3fType unitZ;
    nn::util::VectorSet(&unitZ, 0.0f, 0.0f, 100.0f);

    nn::util::Vector3fType at;
    nn::util::VectorTransform(&at, zero, world);
    nn::util::Vector3fType xPos;
    nn::util::VectorTransform(&xPos, unitX, world);
    nn::util::Vector3fType yPos;
    nn::util::VectorTransform(&yPos, unitY, world);
    nn::util::Vector3fType eye;
    nn::util::VectorTransform(&eye, unitZ, world);

    nn::util::Vector3fType xAxis;
    xAxis._v = vsubq_f32(xPos._v, at._v);
    nn::util::Vector3fType yAxis;
    yAxis._v = vsubq_f32(yPos._v, at._v);

    f32 scaleX = nn::util::VectorLength(xAxis);
    f32 scaleY = nn::util::VectorLength(yAxis);

    nn::util::Vector3fType up;
    nn::util::VectorNormalize(&up, yAxis);

    view->m_Eye._v = eye._v;
    view->m_At._v = at._v;
    view->m_Up._v = up._v;
    view->calcLookAt();

    float32x4_t normal = nn::util::neon::VectorCross(xAxis._v, yAxis._v);
    float32x4_t eyeDir = vsubq_f32(eye._v, at._v);
    core->m_Behind = vget_lane_f32(nn::util::neon::VectorDot(eyeDir, normal), 0) < 0.0f;

    f32 centerX = core->m_Behind ? -core->m_ViewCenter.x : core->m_ViewCenter.x;
    f32 centerY = core->m_ViewCenter.y;
    f32 halfWidth = core->m_ViewSize.x * 0.5f;
    f32 halfHeight = core->m_ViewSize.y * 0.5f;
    projection->setOrtho((centerX - halfWidth) * scaleX, (centerX + halfWidth) * scaleX,
                         (centerY - halfHeight) * scaleY, (centerY + halfHeight) * scaleY, 1.0f, 200.0f);
    core->m_Camera->calc();

    float32x4x4_t local;
    local.val[0] = nn::util::neon::VectorSet(core->m_ViewSize.x, 0.0f, 0.0f, 0.0f);
    local.val[1] = nn::util::neon::VectorSet(0.0f, core->m_ViewSize.y, 0.0f, 0.0f);
    local.val[2] = nn::util::neon::VectorSet(0.0f, 0.0f, 1.0f, 0.0f);
    local.val[3] = nn::util::neon::VectorSet(core->m_ViewCenter.x + core->m_Offset.x,
                                             core->m_ViewCenter.y + core->m_Offset.y, 0.0f, 0.0f);
    core->m_VolumeMtx._m = nn::util::neon::MatrixMultiply4x3(local, world._m);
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
    f32 offsetX = m_Flip ? -0.02f : 0.0f;
    f32 offsetY = m_Flip ? -0.2f : 0.0f;
    m_FollowModel = arg.m_FollowModel;
    m_Unk1a = arg.m_Unk2f;
    m_FitBounds = arg.m_FitBounds;
    m_Category = arg.m_Category;
    m_Flags = arg.m_Flags;
    s32 mipCount = arg.m_MipCount;
    m_MipCount = mipCount;
    math::Vec2 volumeSize = arg.m_Size;
    f32 centerY = arg.m_Center.y;
    f32 centerX = arg.m_Center.x;
    math::Vec2 volumeCenter(centerX, centerY);
    m_Size = volumeSize;
    m_Center = volumeCenter;
    m_Offset.set_y(offsetY);
    m_Offset.set_x(offsetX);
    s32 width = arg.m_Width;
    m_Width = width;
    // The texture gets a memory of its own, sized for it.
    GpuMemory* memory;
    size_t size;
    {
    nn::gfx::Device* device = &g_Manager->m_Device;
    nn::gfx::TextureInfo info = {};
    s32 height = arg.m_Height;
    m_Height = height;
    info.SetDefault();
    info.SetWidth(width);
    info.SetHeight(height);
    info.SetDepth(1);
    info.SetArrayLength(1);
    info.SetTileMode(2);
    info.SetMultisampleCount(mipCount);
    info.SetImageFormat(nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm);
    info.SetGpuAccessFlags(0xa0);
    size = nn::gfx::Texture::CalculateMipDataSize(device, info);
    nn::gfx::Texture::CalculateMipDataAlignment(device, info);
    }
    {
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
                        [this](TextureInitArg& textureArg) { textureArg.m_MultisampleCount = m_MipCount; },
                        nullptr);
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
    Camera::InitArg cameraArg;
    cameraArg.m_Name = "CombineAlbedo";
    cameraArg.m_FovyRad = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180 * 45.0f;
    cameraArg.m_Aspect = 16.0f / 9.0f;
    f32 halfWidth = volumeSize.x * 0.5f;
    f32 halfHeight = volumeSize.y * -0.5f;
    cameraArg.m_Left = volumeCenter.x - halfWidth;
    cameraArg.m_Right = volumeCenter.x + halfWidth;
    cameraArg.m_Bottom = volumeCenter.y - halfHeight;
    cameraArg.m_Top = halfHeight + volumeCenter.y;
    cameraArg.m_Unk2c = 0.0f;
    cameraArg.m_Scale = 1.0f;
    cameraArg.m_Near = 1.0f;
    cameraArg.m_Far = 200.0f;
    cameraArg.m_Memory = model.get()->m_BufferMemory;
    cameraArg.m_IsOrtho = true;
    Manager* manager = g_Manager;
    m_CameraHolder.reset(new Camera(manager, cameraArg));
    }
    camera = m_CameraHolder.get();
    cam::View* view = camera->m_View;
    nn::util::VectorSet(&view->m_At, 0.0f, 0.0f, 0.0f);
    nn::util::VectorSet(&view->m_Up, 0.0f, 1.0f, 0.0f);
    nn::util::VectorSet(&view->m_Eye, 0.0f, 0.0f, 100.0f);
    view->calcLookAt();
    camera->calc();
    camera->m_IsCalcedByOwner = true;
    m_Camera = camera;
}

// 0x7100a83e14
void CombineAlbedoComponent::bindConstants(CommandBuffer& buffer, models::DefaultObj* model) const {
    Camera* camera = m_Core->m_Camera;
    {
        nn::gfx::GpuAddress address;
        camera->m_Uniform.getGpuAddress(&address);
        nn::gfx::CommandBuffer& cmd = buffer.current();
        cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, 0x1f0);
        cmd.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, 0x1f0);
    }
    if (model == nullptr) {
        return;
    }
    std::map<u16, ModelComponent*>::iterator found = model->m_Components.find(0x34);
    if (found != model->m_Components.end() && found->second != nullptr) {
        TessellationComponent* tess = static_cast<TessellationComponent*>(found->second);
        if (tess->m_Enabled &&
            (!tess->m_Model->isBatched() || static_cast<models::PeraChara*>(tess->m_Model)->m_YFlipBits[4])) {
            nn::gfx::GpuAddress domainAddress;
            camera->m_Uniform.getGpuAddress(&domainAddress);
            buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Domain, domainAddress, 0x1f0);
        }
    }
}

// 0x7100a83200
void CombineAlbedoCore::copyResult(CommandBuffer& buffer) const {
    Manager* mgr = g_Manager;
    nn::gfx::TextureSubresource dstSubresource;
    dstSubresource.SetDefault();
    nn::gfx::TextureCopyRegion region;
    region.SetDefault();
    region.SetWidth(m_Width);
    region.SetHeight(m_Height);
    region.EditSubresource().SetDefault();
    ColorBuffer* src = std::shared_ptr<FrameBuffer>(mgr->m_SharedFrameBuffer)->m_Colors[0].get();
    s32 current = buffer.m_Current;
    nn::gfx::Texture* dst = m_Target.m_Texture->m_Texture.get();
    buffer.m_Buffers[current].CopyImage(dst, dstSubresource, 0, 0, 0, src->m_Texture.get(), region);
}

}  // namespace gfx
