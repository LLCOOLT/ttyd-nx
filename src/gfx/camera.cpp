// gfx::Camera: a Viewproj the renderer draws with, its controller and its uniform buffer.

#include "gfx/camera.h"
#include "nn/util/util_StringUtil.h"

#include "gfx/manager.h"
#include "mem/manager.h"
#include "sys/system.h"

namespace gfx {

/**
 * nn::util::neon::MatrixInverse4x3 with its steps in the order calc has them (the copy in gfx/env_obj.cpp,
 * but for the transpose's row 0).
 */
static inline float32x4x4_t MatrixInverse4x3Local(float32x4x4_t m) {
    using namespace nn::util::neon;
    float32x4_t r1_yzxw = VectorSwizzle(m.val[1], detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t r0_r1 = vmulq_f32(m.val[0], r1_yzxw);
    float32x4_t r2_zxyw = VectorSwizzle(m.val[2], detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t p0 = vmulq_f32(r0_r1, r2_zxyw);
    float32x4_t r1_zxyw = VectorSwizzle(m.val[1], detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t r2_yzxw = VectorSwizzle(m.val[2], detail::SwizzleYZ, detail::SwizzleXW);
    // FAKE: __builtin_annotation: rank r0 and r2_yzxw late so Reassociate keeps
    // (r1_zxyw * r0) * r2_yzxw, without an asm that would hold back the transpose's zips.
    uint64x2_t r0Bits = vreinterpretq_u64_f32(m.val[0]);
    uint64x2_t r0Ranked = {__builtin_annotation(vgetq_lane_u64(r0Bits, 0), "fake"),
                           __builtin_annotation(vgetq_lane_u64(r0Bits, 1), "fake")};
    float32x4_t r0 = vreinterpretq_f32_u64(r0Ranked);
    uint64x2_t r2Bits = vreinterpretq_u64_f32(r2_yzxw);
    // FAKE: the annotation hides `vgetq_lane_u64(r2Bits, 1)` from the optimiser.
    uint64x2_t r2Ranked = {__builtin_annotation(vgetq_lane_u64(r2Bits, 0), "fake"),
                           __builtin_annotation(vgetq_lane_u64(r2Bits, 1), "fake")};
    float32x4_t p1 = vmulq_f32(vmulq_f32(r1_zxyw, r0), vreinterpretq_f32_u64(r2Ranked));
    float32x4_t detTerm = vsubq_f32(p0, p1);
    float32x2_t detPair = vpadd_f32(vget_low_f32(detTerm), vget_high_f32(detTerm));
    float32x2_t det2 = vadd_f32(detPair, vdup_lane_f32(detPair, 1));
    float32x4_t det4 = vdupq_lane_f32(det2, 0);

    float32x4_t rcp = vrecpeq_f32(det4);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    float32x4_t rcpStep2 = vrecpsq_f32(rcp, det4);
    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));
    rcp = vmulq_f32(rcp, rcpStep2);

    // The transpose takes the plain row 0: its zips come before those with zero.
    float32x4x4_t t;
    MatrixTranspose4x3(&t, m.val[0], m.val[1], m.val[2]);
    float32x4_t t1_yzxw = VectorSwizzle(t.val[1], detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t t2_zxyw = VectorSwizzle(t.val[2], detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t c0_mul = vmulq_f32(t1_yzxw, t2_zxyw);
    float32x4_t t2_yzxw = VectorSwizzle(t.val[2], detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t t1_zxyw = VectorSwizzle(t.val[1], detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t c0 = vfmsq_f32(c0_mul, t2_yzxw, t1_zxyw);
    float32x4_t row0 = vmulq_f32(rcp, c0);

    float32x4_t t0_zxyw = VectorSwizzle(t.val[0], detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t c1_mul = vmulq_f32(t2_yzxw, t0_zxyw);
    float32x4_t t0_yzxw = VectorSwizzle(t.val[0], detail::SwizzleYZ, detail::SwizzleXW);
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

/** The sub-pixel offsets of the jittered projection: the Halton sequence of bases 2 and 3. */
static const nn::util::Float2 s_JitterSamples[8] = {
    {0.5f, 1.0f / 3.0f},   {0.25f, 2.0f / 3.0f},  {0.75f, 1.0f / 9.0f},  {0.125f, 4.0f / 9.0f},
    {0.625f, 7.0f / 9.0f}, {0.375f, 2.0f / 9.0f}, {0.875f, 5.0f / 9.0f}, {0.0625f, 8.0f / 9.0f},
};

Camera::Camera(Manager* manager, const InitArg& arg)
    : cam::Viewproj(), DelayDelete(), m_Manager(manager), m_Uniform(), m_IsOrtho(arg.m_IsOrtho), reserved_2ec(arg.reserved_2c),
      m_Scale(arg.m_Scale), m_Clock(&sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE],
                                    sys::SYSTEM_FLAG_PAUSE | sys::SYSTEM_FLAG_DEBUG_PAUSE),
      m_Jitters(false), m_JitterIndex(0), m_JitterScale(1.0f), m_IsCalcedByOwner(false) {
    const char* name = arg.m_Name ? arg.m_Name : "<noname>";
    nn::util::Strlcpy(m_Name, name, static_cast<int>(sizeof(m_Name)));

    if (arg.m_Memory == nullptr) {
        GpuMemory* memory = m_Manager->m_BufferMemory;
        m_Uniform.m_Size = sizeof(Uniform);
        nn::gfx::BufferInfo info = {};
        info.SetDefault();
        info.SetSize(sizeof(Uniform));
        info.SetGpuAccessFlags(nn::gfx::GpuAccess_ConstantBuffer);
        nn::gfx::Device* device = &g_Manager->m_Device;
        for (s32 j = 0; j < UniformBuffer::BUFFER_COUNT; j++) {
            size_t size = info.GetSize();
            size_t alignment = nn::gfx::Buffer::GetBufferAlignment(device, info);
            ptrdiff_t offset = memory->allocate(alignment, size);
            m_Uniform.m_Buffers[j].m_Buffer.Initialize(device, info, &memory->m_Pool, offset, info.GetSize());
        }
    } else {
        m_Uniform.initialize(arg.m_Memory, sizeof(Uniform));
    }

    bool ortho = m_IsOrtho;
    cam::Projection* projection = m_Projection;
    if (!ortho) {
        f32 fovyRad = arg.m_FovyRad;
        f32 aspect = arg.m_Aspect;
        f32 near = arg.m_Near;
        f32 far = arg.m_Far;
        projection->m_Aspect = aspect;
        projection->m_Far = far;
        projection->m_FovyRad = fovyRad;
        projection->m_Near = near;
        projection->m_FovyDeg = nn::util::RadianToDegree(fovyRad);
        projection->setTypeToPerspective(false);
    } else {
        projection->setOrtho(arg.m_Left, arg.m_Right, arg.m_Bottom, arg.m_Top, arg.m_Near, arg.m_Far);
    }

    m_Controller = new CameraController(this);
    m_PrevViewProj = math::Mtx44(1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                                 0.0f, 1.0f);
}

Camera::~Camera() {
    if (m_Controller != nullptr) {
        delete m_Controller;
        m_Controller = nullptr;
    }
    m_Uniform.finalize();
}

/** Steps the shake and the controller once per frame and fills the uniform buffer. */
void Camera::calc() {
    m_Uniform.m_Current ^= 1;
    // The step follows the base timer, unless one of the stop flags is in effect.
    f32 step = 0.0f;
    if (m_Clock.m_LastCounter != sys::g_Counter) {
        m_Clock.m_LastCounter = sys::g_Counter;
        // The stop flags are read before the system flags (as in eft::EmitterTimer::update).
        u32 stopFlags = m_Clock.m_StopFlags;
        u32 active = sys::GetActiveSystemFlags();
        f32 rate = 0.0f;
        if ((active & stopFlags) == 0) {
            rate = m_Clock.m_ParentTimer != nullptr ? m_Clock.m_ParentTimer->m_Rate : 1.0f;
        }
        step = rate * m_Clock.m_Speed;
        m_Clock.m_StopFlags |= m_Clock.m_PendingStopFlags & ~active;
        m_Clock.m_PendingStopFlags &= active;
        m_Clock.m_Step = step;
    }
    m_Shake->calc(step);
    m_Controller->update(step);

    // The first rows are read before the jitter, which changes only the projection's third one.
    float32x4_t viewX = m_ViewMtx._m.val[0];
    float32x4_t projX = m_ProjMtx._m.val[0];
    if (m_Jitters) {
        // Moves the projection by a sub-pixel offset, a different one each frame.
        s32 width = m_Manager->m_Width;
        s32 height = m_Manager->m_Height;
        m_JitterIndex = (m_JitterIndex + 1) & 7;
        const nn::util::Float2& sample = s_JitterSamples[m_JitterIndex];
        f32 x = (sample.x - 0.5f) / static_cast<f32>(width);
        f32 y = (sample.y - 0.5f) / static_cast<f32>(height);
        math::Vec4 row = m_ProjMtx.get_axis_z();
        row.set_x(row.get_x() + x * m_JitterScale);
        row.set_y(row.get_y() + y * m_JitterScale);
        m_ProjMtx.set_axis_z(row);
    }
    float32x4x4_t view = {{viewX, m_ViewMtx._m.val[1], m_ViewMtx._m.val[2], m_ViewMtx._m.val[3]}};
    float32x4x4_t proj = {{projX, m_ProjMtx._m.val[1], m_ProjMtx._m.val[2], m_ProjMtx._m.val[3]}};
    math::Mtx44 viewProj(nn::util::neon::MatrixMultiply4x3(view, proj));

    Uniform* uniform = static_cast<Uniform*>(m_Uniform.m_Buffers[m_Uniform.m_Current].m_Buffer.Map());
    // The shake view gets the plain view matrix too.
    math::Mtx44 invProj(m_ProjMtx);
    invProj.Inverse();
    math::Mtx43 invView(MatrixInverse4x3Local(m_ViewMtx._m));
    math::Mtx44 invViewProj(viewProj);
    invViewProj.Inverse();
    nn::util::MatrixStore(&uniform->m_View, m_ViewMtx);
    nn::util::MatrixStore(&uniform->m_InvView, invView);
    nn::util::MatrixStore(&uniform->m_ShakeView, m_ViewMtx);
    nn::util::MatrixStore(&uniform->m_Proj, m_ProjMtx);
    nn::util::MatrixStore(&uniform->m_InvProj, invProj);
    nn::util::MatrixStore(&uniform->m_ViewProj, viewProj);
    nn::util::MatrixStore(&uniform->m_InvViewProj, invViewProj);
    nn::util::MatrixStore(&uniform->m_PrevViewProj, m_PrevViewProj);
    math::Vec3 eye = invView.get_axis_w();
    nn::util::VectorStore(&uniform->m_Eye, eye);
    math::Vec4 clip(nn::util::Vector4f::ConstantZero);
    cam::Projection* projection = m_Projection;
    clip.set_x(projection->m_Near);
    clip.set_y(projection->m_Far);
    nn::util::VectorStore(&uniform->m_Clip, clip);
    m_Uniform.unmap();
    m_PrevViewProj = viewProj;
}

/**
 * Binds the uniform buffer as constant buffer 2 of the vertex, pixel, geometry and compute stages the flags
 * pick.
 */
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
