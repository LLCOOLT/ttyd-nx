// gfx::Camera: a Viewproj the renderer draws with, its controller and its uniform buffer.

#include "gfx/camera.h"

#include "gfx/manager.h"
#include "mem/manager.h"
#include "sys/system.h"

namespace gfx {

// The sub-pixel offsets of the jittered projection: the Halton sequence of bases 2 and 3.
static const nn::util::Float2 s_JitterSamples[8] = {
    {{{0.5f, 1.0f / 3.0f}}},   {{{0.25f, 2.0f / 3.0f}}},   {{{0.75f, 1.0f / 9.0f}}},   {{{0.125f, 4.0f / 9.0f}}},
    {{{0.625f, 7.0f / 9.0f}}}, {{{0.375f, 2.0f / 9.0f}}}, {{{0.875f, 5.0f / 9.0f}}}, {{{0.0625f, 8.0f / 9.0f}}},
};

// 0x7100247c4c
Camera::Camera(Manager* manager, const InitArg& arg) : cam::Viewproj(), DelayDelete(), m_Manager(manager), m_Uniform() {
    m_IsOrtho = arg.m_IsOrtho;
    m_Unk2c = arg.m_Unk2c;
    m_Scale = arg.m_Scale;
    m_StopFlags = sys::SYSTEM_FLAG_PAUSE | sys::SYSTEM_FLAG_DEBUG_PAUSE;
    m_PendingStopFlags = 0;
    m_LastCounter = 0;
    m_Jitters = false;
    m_Speed = 1.0f;
    m_Step = 1.0f;
    m_ParentTimer = &sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE];
    m_JitterIndex = 0;
    m_JitterScale = 1.0f;

    const char* name = arg.m_Name ? arg.m_Name : "<noname>";
    size_t i = 0;
    for (; i < sizeof(m_Name) - 1 && name[i] != '\0'; i++) {
        m_Name[i] = name[i];
    }
    m_Name[i] = '\0';

    if (arg.m_Memory == nullptr) {
        // The manager's buffer memory (UniformBuffer::initialize, inlined).
        GpuMemory* memory = m_Manager->m_BufferMemory;
        m_Uniform.m_Size = sizeof(Uniform);
        nn::gfx::BufferInfo info = {};
        info.SetDefault();
        info.SetSize(sizeof(Uniform));
        info.SetGpuAccessFlags(nn::gfx::GpuAccess_ConstantBuffer);
        nn::gfx::Device* device = &g_Manager->m_Device;
        for (s32 j = 0; j < UniformBuffer::BUFFER_COUNT; j++) {
            size_t alignment = nn::gfx::Buffer::GetBufferAlignment(device, info);
            ptrdiff_t offset = memory->allocate(alignment, info.GetSize());
            m_Uniform.m_Buffers[j].m_Buffer.Initialize(device, info, &memory->m_Pool, offset, info.GetSize());
        }
    } else {
        m_Uniform.initialize(arg.m_Memory, sizeof(Uniform));
    }

    cam::Projection* projection = m_Projection;
    if (!m_IsOrtho) {
        projection->m_Aspect = arg.m_Aspect;
        projection->m_Far = arg.m_Far;
        projection->m_FovyRad = arg.m_FovyRad;
        projection->m_Near = arg.m_Near;
        projection->m_FovyDeg = nn::util::RadianToDegree(arg.m_FovyRad);
        projection->setTypeToPerspective(false);
    } else {
        projection->m_Near = arg.m_Near;
        projection->m_Far = arg.m_Far;
        projection->m_OrthoLeft = arg.m_Left;
        projection->m_OrthoRight = arg.m_Right;
        projection->m_OrthoBottom = arg.m_Bottom;
        projection->m_OrthoTop = arg.m_Top;
        projection->setTypeToOrtho(false);
    }

    m_Controller = new CameraController(this);
    m_PrevViewProj = math::Mtx44(1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                                 0.0f, 1.0f);
}

// 0x710024832c
Camera::~Camera() {
    if (m_Controller != nullptr) {
        delete m_Controller;
        m_Controller = nullptr;
    }
    m_Uniform.finalize();
}

// 0x71002485f4
void Camera::calc() {
    m_Uniform.m_Current ^= 1;
    // The step follows the base timer, unless one of the stop flags is in effect.
    f32 step = 0.0f;
    if (m_LastCounter != sys::g_Counter) {
        m_LastCounter = sys::g_Counter;
        u32 active = sys::GetActiveSystemFlags();
        f32 rate = 0.0f;
        if (!(active & m_StopFlags)) {
            rate = m_ParentTimer != nullptr ? m_ParentTimer->m_Rate : 1.0f;
        }
        step = rate * m_Speed;
        u32 pending = m_PendingStopFlags;
        m_StopFlags = (pending & ~active) | m_StopFlags;
        m_PendingStopFlags = pending & active;
        m_Step = step;
    }
    m_Shake->calc(step);
    m_Controller->update(step);

    if (m_Jitters) {
        // Moves the projection by a sub-pixel offset, a different one each frame.
        m_JitterIndex = (m_JitterIndex + 1) & 7;
        const nn::util::Float2& sample = s_JitterSamples[m_JitterIndex];
        f32 x = (sample.x - 0.5f) / static_cast<f32>(m_Manager->m_Width);
        f32 y = (sample.y - 0.5f) / static_cast<f32>(m_Manager->m_Height);
        math::Vec4 row = m_ProjMtx.get_axis_z();
        row.set_x(row.get_x() + x * m_JitterScale);
        row.set_y(row.get_y() + y * m_JitterScale);
        m_ProjMtx.set_axis_z(row);
    }
    math::Mtx44 viewProj = m_ViewMtx * m_ProjMtx;

    Uniform* uniform = static_cast<Uniform*>(m_Uniform.m_Buffers[m_Uniform.m_Current].m_Buffer.Map());
    // TODO: the matrices main writes are read off the store offsets only (0x71002485f4 is 2 KB of
    // NEON); the inverses and the shake view in particular are not checked.
    math::Mtx43 invView(m_ViewMtx);
    invView.Inverse();
    math::Mtx44 invProj(m_ProjMtx);
    invProj.Inverse();
    math::Mtx44 invViewProj(viewProj);
    invViewProj.Inverse();
    nn::util::MatrixStore(&uniform->m_View, m_ViewMtx);
    nn::util::MatrixStore(&uniform->m_InvView, invView);
    nn::util::MatrixStore(&uniform->m_ShakeView, m_InvViewMtx);
    nn::util::MatrixStore(&uniform->m_Proj, m_ProjMtx);
    nn::util::MatrixStore(&uniform->m_InvProj, invProj);
    nn::util::MatrixStore(&uniform->m_ViewProj, viewProj);
    nn::util::MatrixStore(&uniform->m_InvViewProj, invViewProj);
    nn::util::MatrixStore(&uniform->m_PrevViewProj, m_PrevViewProj);
    math::Vec3 eye = invView.get_axis_w();
    uniform->m_Eye = {eye.get_x(), eye.get_y(), eye.get_z()};
    cam::Projection* projection = m_Projection;
    uniform->m_Clip = {projection->m_Near, projection->m_Far, 0.0f, 0.0f};
    m_Uniform.unmap();
    m_PrevViewProj = viewProj;
}

// 0x7100248ddc
void Camera::setConstantBuffer(CommandBuffer& buffer, bool vertex, bool pixel, bool geometry, bool compute) const {
    nn::gfx::GpuAddress address;
    m_Uniform.m_Buffers[m_Uniform.m_Current].m_Buffer.GetGpuAddress(&address);
    nn::gfx::CommandBuffer& commands = buffer.current();
    if (vertex) {
        commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Vertex, address, sizeof(Uniform));
    }
    if (pixel) {
        commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Pixel, address, sizeof(Uniform));
    }
    if (geometry) {
        commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Geometry, address, sizeof(Uniform));
    }
    if (compute) {
        commands.SetConstantBuffer(2, nn::gfx::ShaderStage_Compute, address, sizeof(Uniform));
    }
}

}  // namespace gfx
