// gfx::shapes::TextPane: the shape that draws the text of a layout's text pane.

#include "gfx/shapes/text_pane.h"

#include <cfloat>
#include <cmath>
#include <cstring>

#include "gfx/command_buffer.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/shape.h"
#include "msg/lms.h"
#include "msg/manager.h"
#include "msg/text_writer.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/util/util_Color.h"
#include "nn/util/util_Vector.h"
#include "pouch/pouch.h"
#include "ui/ui.h"

namespace gfx {
namespace shapes {

namespace {

// Each character takes 0x120 bytes of vertices and as many of indices.
const size_t CHAR_BUFFER_SIZE = 0x120;

// The constants the constructor stores into m_ShaderParams (0x350 ... 0x3d0): sixteen 2D
// directions of about unit length (a sampling pattern).
const f32 SHADER_PARAMS[0x20] = {
    -0.204906f, -0.314239f, 0.622509f,  0.874008f,  -0.632071f, 0.684859f,  -0.452685f, -0.911474f,
    -0.197121f, -0.067316f, 0.958105f,  -0.985369f, 0.420201f,  -0.682914f, 0.246397f,  0.485023f,
    -0.782744f, 0.918651f,  -0.88661f,  0.834292f,  0.181486f,  0.882374f,  0.614207f,  -0.999501f,
    -0.988523f, 0.059364f,  0.763762f,  0.49934f,   -0.301624f, 0.233806f,  -0.241339f, -0.632147f,
};

}  // namespace

// 0x7100274c30
TextPane::TextPane(Shape* shape, models::DefaultObj* model, ui::UI* locator, u32 charMax)
    : m_Shape(shape), m_Model(model), m_Locator(locator), m_CharMax(charMax) {
    m_Writer = new msg::TextWriter();
    m_Pool = nullptr;
    m_SamplerSlot = -1;
    m_DrawParam.reset(new PaneDrawParam());
    m_Clip = false;
    m_ClipSet = false;
    // TODO: the rest of the constructor (0x7100274d04 onward):
    //  - m_ClipMin and m_ClipMax from nn::util's zero vector, the buffers zeroed, m_VertexBuffer
    //    and m_IndexBuffer constructed, m_ShadowSampler constructed, m_ShadowSamplerSlot = -1;
    //  - the display string buffer for m_CharMax characters: its work memory from the memory
    //    manager (heap 3) through the SDK's size query (0x71001b9198), then its Initialize
    //    (0x71001b9114) on the graphics device;
    //  - m_Sampler with the default SamplerInfo and filter 0x202 / address 0x2a, registered
    //    through gfx::Manager::registerSampler into m_SamplerSlot; m_ShadowSampler with filter 0
    //    into m_ShadowSamplerSlot;
    //  - the two buffers of m_CharMax * CHAR_BUFFER_SIZE bytes: from the shape's memory (the
    //    pool at Shape+0x690, 0x710024fb1c) when it has room, else from a new "TextPanePool"
    //    GpuMemory (heap 0x22, m_CharMax * 0x240 bytes) kept in m_Pool;
    //  - the vertex state: six attributes (position, colours, texture coordinates; offsets 0,
    //    0xc, 0x1c, 0x2c, 0x38, 0x40), stride 0x48, its memory in m_VertexStateMemory;
    //  - the writer's back pointers (pane, display string), its scale (1, -1), the draw
    //    parameter and the font from gfx::Manager+0x148, flags 0x111;
    //  - m_ShaderParams from SHADER_PARAMS, m_CharWork cleared, m_CharCount = 0.
    std::memcpy(m_ShaderParams, SHADER_PARAMS, sizeof(m_ShaderParams));
    std::memset(m_CharWork, 0, sizeof(m_CharWork));
    m_CharCount = 0;
}

// 0x71002753a8 (the deleting destructor 0x7100275558 frees the pane after it)
TextPane::~TextPane() {
    nn::gfx::Device* device = &g_Manager->m_Device;
    m_VertexState.Finalize(device);
    if (m_VertexBuffer.IsInitialized()) {
        m_VertexBuffer.Finalize(device);
    }
    if (m_IndexBuffer.IsInitialized()) {
        m_IndexBuffer.Finalize(device);
    }
    if (m_Pool != nullptr) {
        m_Pool->destroy();
    }
    m_Sampler.Finalize(device);
    m_ShadowSampler.Finalize(device);
    if (m_DispStringWork != nullptr) {
        operator delete(m_DispStringWork);
    }
    // TODO: the display string buffer's destructor (0x71001b9184) runs here, before the
    // members' own destructors.
    delete m_Writer;
    m_Writer = nullptr;
}

// 0x710027679c
void TextPane::update() {}

// 0x710027559c
void TextPane::draw(CommandBuffer& cmd) {
    struct CharEntry {
        f32 m_Width;          // 0x00
        f32 m_Height;         // 0x04
        f32 m_X;              // 0x08
        f32 m_Y;              // 0x0c
        u8 m_Color[4];        // 0x10
        u32 m_Pad14;          // 0x14
        f32 m_U0;             // 0x18
        f32 m_V0;             // 0x1c
        f32 m_U1;             // 0x20
        f32 m_V1;             // 0x24
        uintptr_t m_Texture;  // 0x28
        u16 m_Pad30;          // 0x30
        u8 m_Sheet;           // 0x32
        u8 m_Flags;           // 0x33
        u32 m_Pad34;          // 0x34
    };
    static_assert(sizeof(CharEntry) == 0x38, "CharEntry size");

    struct TextVertex {
        f32 m_X, m_Y, m_Z;
        f32 m_R, m_G, m_B, m_A;
        f32 m_ShadowR, m_ShadowG, m_ShadowB, m_ShadowA;
        f32 m_U, m_V, m_Sheet;
        f32 m_ScreenU, m_ScreenV;
        f32 m_PaneU, m_PaneV;
    };
    static_assert(sizeof(TextVertex) == 0x48, "TextVertex size");

    static const char* const RAINBOW_LABELS[10] = {
        "RED", "BLUE", "GREEN", "PURPLE", "PINK", "ORANGE", "BROWN", "LIGHT_BLUE", "LIGHT_GREEN", "BLACK",
    };

    f32* charWork = reinterpret_cast<f32*>(m_CharWork);
    for (s32 i = 0; i < 0x60; i++) {
        if (charWork[i] > 0.0f) {
            charWork[i] = (charWork[i] - 1.0f) * 0.5f + 1.0f;
        }
    }

    m_CharCount += static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
    m_Locator->update();

    s32 charCount = *reinterpret_cast<const s32*>(m_DispString + 0x9c);
    if (charCount == 0) {
        return;
    }

    if (m_Clip) {
        nn::util::Vector3fType clipMin;
        nn::util::Vector3fType clipMax;
        m_Locator->getShapeBounds(&clipMin, &clipMax);
        if (m_ClipSet) {
            clipMax._v = vminq_f32(clipMax._v, m_ClipMax._v);
            clipMin._v = vmaxq_f32(clipMin._v, m_ClipMin._v);
        }
        f32 minX = vgetq_lane_f32(clipMin._v, 0);
        f32 minY = vgetq_lane_f32(clipMin._v, 1);
        f32 maxX = vgetq_lane_f32(clipMax._v, 0);
        f32 maxY = vgetq_lane_f32(clipMax._v, 1);

        f32 sceneW = m_Model->m_Scene->getWidth();
        f32 sceneH = m_Model->m_Scene->getHeight();
        s32 intW = static_cast<s32>(sceneW);
        s32 intH = static_cast<s32>(sceneH);

        nn::gfx::ViewportScissorState& vpState =
            g_Manager->m_ViewportStates[g_Manager->getDrawThreadIndex()].m_State;
        nn::gfx::ViewportScissorState::Data* vpData = vpState.ToData();
        vpData->scissor[0] = static_cast<s32>((static_cast<f32>(intW) / 1920.0f) * minX + static_cast<f32>(intW / 2));
        vpData->scissor[1] = static_cast<s32>((static_cast<f32>(intH) / 1080.0f) * minY + static_cast<f32>(intH / 2));
        vpData->scissor[2] = static_cast<s32>((static_cast<f32>(intW) / 1920.0f) * (maxX - minX));
        vpData->scissor[3] = static_cast<s32>((static_cast<f32>(intH) / 1080.0f) * (maxY - minY));
        cmd.current().SetViewportScissorState(&vpState);
    }

    nn::util::Vector3fType boundsMin;
    nn::util::Vector3fType boundsMax;
    m_Locator->getShapeBounds(&boundsMin, &boundsMax);

    const nn::util::MatrixRowMajor4x3fType& worldMtx =
        m_Locator->m_Skeleton->GetWorldMtxArray()[m_Locator->m_BoneIndex];
    nn::util::Vector3fType invMin;
    nn::util::Vector3fType invMax;
    f32 det;
    {
        using namespace nn::util::neon;
        float32x4_t r0 = worldMtx._m.val[0];
        float32x4_t r1 = worldMtx._m.val[1];
        float32x4_t r2 = worldMtx._m.val[2];
        float32x4_t t = worldMtx._m.val[3];
        float32x4_t triple = vmulq_f32(vmulq_f32(r0, VectorSwizzle(r1, detail::SwizzleYZ, detail::SwizzleXW)),
                                       VectorSwizzle(r2, detail::SwizzleZX, detail::SwizzleYW));
        triple = vsubq_f32(triple, vmulq_f32(vmulq_f32(VectorSwizzle(r1, detail::SwizzleZX, detail::SwizzleYW), r0),
                                             VectorSwizzle(r2, detail::SwizzleYZ, detail::SwizzleXW)));
        float32x2_t sum = vpadd_f32(vget_low_f32(triple), vget_high_f32(triple));
        float32x4_t determinant = vdupq_lane_f32(vadd_f32(sum, vdup_lane_f32(sum, 1)), 0);
        det = vgetq_lane_f32(determinant, 0);
        if (det == 0.0f) {
            invMin = boundsMin;
            invMax = boundsMax;
        } else {
            float32x4_t rcp = vrecpeq_f32(determinant);
            rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, determinant));
            rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, determinant));
            float32x4x4_t transposed;
            MatrixTranspose4x3(&transposed, r0, r1, r2);
            float32x4_t i0 = vmulq_f32(rcp, VectorCross(transposed.val[1], transposed.val[2]));
            float32x4_t i1 = vmulq_f32(rcp, VectorCross(transposed.val[2], transposed.val[0]));
            float32x4_t i2 = vmulq_f32(rcp, VectorCross(transposed.val[0], transposed.val[1]));
            float32x4_t i3 = vmulq_laneq_f32(vnegq_f32(i0), t, 0);
            i3 = vfmsq_laneq_f32(i3, i1, t, 1);
            i3 = vfmsq_laneq_f32(i3, i2, t, 2);
            uint32x4_t isZero = vceqq_f32(determinant, vdupq_n_f32(0.0f));
            float32x4x4_t invMtx;
            invMtx.val[0] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(i0), isZero));
            invMtx.val[1] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(i1), isZero));
            invMtx.val[2] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(i2), isZero));
            invMtx.val[3] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(i3), isZero));

            float32x4_t tMin = VectorTransform(boundsMin._v, invMtx);
            float32x4_t tMax = VectorTransform(boundsMax._v, invMtx);
            invMin._v = vminq_f32(tMin, tMax);
            invMax._v = vmaxq_f32(tMin, tMax);
        }
    }

    s32 bufIdx = *reinterpret_cast<s32*>(&m_BufferOffset) ^ 1;
    *reinterpret_cast<s32*>(&m_BufferOffset) = bufIdx;
    nn::gfx::Buffer* vtxBuf = &(&m_VertexBuffer)[bufIdx];
    TextVertex* vertices = static_cast<TextVertex*>(vtxBuf->Map());
    TextVertex* curVtx = vertices;

    const CharEntry* entries = static_cast<const CharEntry*>(m_DispStringWork);
    if (charCount > 0) {
        f32 invMinX = vgetq_lane_f32(invMin._v, 0);
        f32 invMinY = vgetq_lane_f32(invMin._v, 1);
        f32 invSizeX = vgetq_lane_f32(invMax._v, 0) - invMinX;
        f32 invSizeY = vgetq_lane_f32(invMax._v, 1) - invMinY;
        u32 colorIdx = 0;

        for (s32 i = 0; i < charCount; i++) {
            const CharEntry& entry = entries[i];
            f32 scale = 1.0f;
            u8 flags = entry.m_Flags;
            f32 param = 0.0f;
            if ((flags & 1) != 0) {
                param = m_ShaderParams[colorIdx & 0x1f];
            }
            u8 sheet = entry.m_Sheet;

            f32 r, g, b, a;
            if (((flags >> 1) & 1) == 0) {
                r = static_cast<f32>(entry.m_Color[0]);
                b = static_cast<f32>(entry.m_Color[2]);
                a = static_cast<f32>(entry.m_Color[3]);
                g = static_cast<f32>(entry.m_Color[1]);
            } else {
                LMS_Color lmsColor;
                LMS_GetColorByLabel(msg::g_Manager->m_Project->m_Binary, RAINBOW_LABELS[i % 10], &lmsColor);
                flags = entry.m_Flags;
                r = static_cast<f32>(lmsColor.r);
                g = static_cast<f32>(lmsColor.g);
                b = static_cast<f32>(lmsColor.b);
                a = static_cast<f32>(lmsColor.a);
            }
            a *= (1.0f / 255.0f);
            b *= (1.0f / 255.0f);
            g *= (1.0f / 255.0f);
            r *= (1.0f / 255.0f);

            const nn::util::Color4f& shadowColor =
                (flags & 4) != 0 ? nn::util::Color4f::ConstantBlack : nn::util::Color4f::ConstantWhite;

            f32 offX = 0.0f;
            f32 offY = 0.0f;
            if (((flags >> 6) & 1) != 0) {
                f32 phase = (static_cast<f32>(m_CharCount) / 60.0f) * 1000.0f * 0.01f + entry.m_X * -0.5f * 0.02f;
                offX = std::cos(phase) * -6.0f;
                offY = std::sin(phase) * 6.0f;
                flags = entry.m_Flags;
            }
            if ((flags & 0x80) != 0) {
                offY = 0.0f;
                scale = 1.0f;
                if (colorIdx < 0x60) {
                    scale = charWork[colorIdx];
                    if (scale == 0.0f) {
                        scale = 3.0f;
                        charWork[colorIdx] = 3.0f;
                        flags = entry.m_Flags;
                    }
                }
                offX = 0.0f;
            }
            if (((flags >> 5) & 1) != 0) {
                u32 idx = static_cast<u32>(m_CharCount) + colorIdx;
                offX = m_ShaderParams[idx & 0x1f] * 2.0f;
                offY = m_ShaderParams[(idx + 1) & 0x1f] * 2.0f;
            }

            f32 halfW = entry.m_Width * 0.5f;
            f32 halfH = entry.m_Height * 0.5f;
            f32 angle = param * *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(msg::g_Manager) + 0x98);
            f32 cosA = std::cos(angle);
            f32 sinA = std::sin(angle);
            f32 sinW = scale * halfW * sinA;
            f32 yStep = *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(msg::g_Manager) + 0x94);
            f32 italic = ((entry.m_Flags >> 3) & 1) == 0
                             ? 0.0f
                             : -sinW / *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(msg::g_Manager) + 0x88);

            f32 sinH = scale * halfH * sinA;
            f32 cosW = scale * halfW * cosA;
            f32 cosH = scale * halfH * cosA;
            f32 centerX = offX + halfW + entry.m_X + 0.0f;
            f32 centerY = offY + halfH + entry.m_Y + param * yStep;
            f32 fSheet = static_cast<f32>(sheet);

            // Vertex 0 (top-left)
            {
                f32 vx = centerX + (sinH - cosW) + italic;
                f32 vy = centerY + (-sinW - cosH);
                curVtx[0].m_X = vx;
                curVtx[0].m_Y = vy;
                curVtx[0].m_Z = 0.0f;
                curVtx[0].m_R = r;
                curVtx[0].m_G = g;
                curVtx[0].m_B = b;
                curVtx[0].m_A = a;
                curVtx[0].m_ShadowR = shadowColor.v[0];
                curVtx[0].m_ShadowG = shadowColor.v[1];
                curVtx[0].m_ShadowB = shadowColor.v[2];
                curVtx[0].m_ShadowA = shadowColor.v[3];
                curVtx[0].m_U = entry.m_U0;
                curVtx[0].m_V = entry.m_V0;
                curVtx[0].m_Sheet = fSheet;
                curVtx[0].m_ScreenU = (vx / 1920.0f) * 3.75f;
                curVtx[0].m_ScreenV = (vy / 1080.0f) * 3.75f * 0.5625f;
                if (det != 0.0f) {
                    curVtx[0].m_PaneU = (vx - invMinX) / invSizeX;
                    curVtx[0].m_PaneV = 1.0f - (vy - invMinY) / invSizeY;
                } else {
                    curVtx[0].m_PaneU = 1.0f;
                    curVtx[0].m_PaneV = 1.0f;
                }
            }
            // Vertex 1 (top-right)
            {
                f32 vx = centerX + cosW + sinH + italic;
                f32 vy = (sinW - cosH) + centerY;
                curVtx[1].m_X = vx;
                curVtx[1].m_Y = vy;
                curVtx[1].m_Z = 0.0f;
                curVtx[1].m_R = r;
                curVtx[1].m_G = g;
                curVtx[1].m_B = b;
                curVtx[1].m_A = a;
                curVtx[1].m_ShadowR = shadowColor.v[0];
                curVtx[1].m_ShadowG = shadowColor.v[1];
                curVtx[1].m_ShadowB = shadowColor.v[2];
                curVtx[1].m_ShadowA = shadowColor.v[3];
                curVtx[1].m_U = entry.m_U1;
                curVtx[1].m_V = entry.m_V0;
                curVtx[1].m_Sheet = fSheet;
                curVtx[1].m_ScreenU = (vx / 1920.0f) * 3.75f;
                curVtx[1].m_ScreenV = (vy / 1080.0f) * 3.75f * 0.5625f;
                if (det != 0.0f) {
                    curVtx[1].m_PaneU = (vx - invMinX) / invSizeX;
                    curVtx[1].m_PaneV = 1.0f - (vy - invMinY) / invSizeY;
                } else {
                    curVtx[1].m_PaneU = 0.0f;
                    curVtx[1].m_PaneV = 1.0f;
                }
            }
            // Vertex 2 (bottom-right)
            {
                f32 vx = centerX + (cosW - sinH) + italic;
                f32 vy = cosH + sinW + centerY;
                curVtx[2].m_X = vx;
                curVtx[2].m_Y = vy;
                curVtx[2].m_Z = 0.0f;
                curVtx[2].m_R = r;
                curVtx[2].m_G = g;
                curVtx[2].m_B = b;
                curVtx[2].m_A = a;
                curVtx[2].m_ShadowR = shadowColor.v[0];
                curVtx[2].m_ShadowG = shadowColor.v[1];
                curVtx[2].m_ShadowB = shadowColor.v[2];
                curVtx[2].m_ShadowA = shadowColor.v[3];
                curVtx[2].m_U = entry.m_U1;
                curVtx[2].m_V = entry.m_V1;
                curVtx[2].m_Sheet = fSheet;
                curVtx[2].m_ScreenU = (vx / 1920.0f) * 3.75f;
                curVtx[2].m_ScreenV = (vy / 1080.0f) * 3.75f * 0.5625f;
                if (det != 0.0f) {
                    curVtx[2].m_PaneU = (vx - invMinX) / invSizeX;
                    curVtx[2].m_PaneV = 1.0f - (vy - invMinY) / invSizeY;
                } else {
                    curVtx[2].m_PaneU = 0.0f;
                    curVtx[2].m_PaneV = 0.0f;
                }
            }
            // Vertex 3 (bottom-left)
            {
                f32 vx = centerX + (-cosW - sinH) + italic;
                f32 vy = (cosH - sinW) + centerY;
                curVtx[3].m_X = vx;
                curVtx[3].m_Y = vy;
                curVtx[3].m_Z = 0.0f;
                curVtx[3].m_R = r;
                curVtx[3].m_G = g;
                curVtx[3].m_B = b;
                curVtx[3].m_A = a;
                curVtx[3].m_ShadowR = shadowColor.v[0];
                curVtx[3].m_ShadowG = shadowColor.v[1];
                curVtx[3].m_ShadowB = shadowColor.v[2];
                curVtx[3].m_ShadowA = shadowColor.v[3];
                curVtx[3].m_U = entry.m_U0;
                curVtx[3].m_V = entry.m_V1;
                curVtx[3].m_Sheet = fSheet;
                curVtx[3].m_ScreenU = (vx / 1920.0f) * 3.75f;
                curVtx[3].m_ScreenV = (vy / 1080.0f) * 3.75f * 0.5625f;
                if (det != 0.0f) {
                    curVtx[3].m_PaneU = (vx - invMinX) / invSizeX;
                    curVtx[3].m_PaneV = 1.0f - (vy - invMinY) / invSizeY;
                } else {
                    curVtx[3].m_PaneU = 1.0f;
                    curVtx[3].m_PaneV = 0.0f;
                }
            }

            curVtx += 4;
            colorIdx += ((entry.m_Flags >> 3) ^ 1) & 1;
        }
    }

    if (m_NarrowStyle) {
        nn::util::Vector3fType paneMin;
        nn::util::Vector3fType paneMax;
        m_Locator->getShapeBounds(&paneMin, &paneMax);
        s32 vertexCount = static_cast<s32>(curVtx - vertices);
        float32x4_t textMin = {FLT_MAX, FLT_MAX, 0.0f, 0.0f};
        float32x4_t textMax = {FLT_MIN, FLT_MIN, 0.0f, 0.0f};
        for (s32 i = 0; i < vertexCount; i++) {
            float32x4_t p = {vertices[i].m_X, vertices[i].m_Y, vertices[i].m_Z, 0.0f};
            textMin = vminq_f32(textMin, p);
            textMax = vmaxq_f32(textMax, p);
        }
        f32 paneWidth = vgetq_lane_f32(paneMax._v, 0) - vgetq_lane_f32(paneMin._v, 0);
        f32 textWidth =
            vgetq_lane_f32(nn::util::neon::VectorTransform(textMax, worldMtx._m), 0) -
            vgetq_lane_f32(nn::util::neon::VectorTransform(textMin, worldMtx._m), 0);
        if (paneWidth < textWidth) {
            if (((entries[0].m_Flags >> 4) & 1) == 0) {
                f32 scale = paneWidth / textWidth;
                for (s32 i = 0; i < vertexCount; i++) {
                    vertices[i].m_X *= scale;
                }
            } else {
                f32 prefixEnd = vertices[8].m_X;
                f32 prefixW = prefixEnd - vertices[0].m_X;
                f32 scale = (paneWidth - prefixW) / (textWidth - prefixW);
                for (s32 i = 0; i < vertexCount; i++) {
                    if (i > 8 && i != 11) {
                        vertices[i].m_X = prefixEnd + scale * (vertices[i].m_X - prefixEnd);
                    }
                }
            }
        }
    }

    vtxBuf->Unmap();

    cmd.current().SetVertexState(&m_VertexState);
    nn::gfx::GpuAddress vtxAddr;
    vtxBuf->GetGpuAddress(&vtxAddr);
    cmd.current().SetVertexBuffer(0, vtxAddr, sizeof(TextVertex), static_cast<size_t>(charCount) * CHAR_BUFFER_SIZE);

    static std::unique_ptr<QuadBuffer> s_QuadBuffer;
    if (!s_QuadBuffer) {
        QuadBuffer* qb = new QuadBuffer;
        GpuMemory::InitArg arg;
        arg.m_Name = "TextIndexPool";
        arg.m_PoolProperty = 0x22;
        arg.m_Size = 0xc000;
        qb->m_Memory = new GpuMemory(g_Manager, arg);
        g_Manager->addGpuMemory(qb->m_Memory);

        nn::gfx::BufferInfo info;
        info.SetDefault();
        info.SetSize(0xc000);
        info.SetGpuAccessFlags(nn::gfx::GpuAccess_IndexBuffer);
        size_t align = nn::gfx::Buffer::GetBufferAlignment(&g_Manager->m_Device, info);
        ptrdiff_t offset = qb->m_Memory->allocate(align, info.GetSize());
        qb->m_Buffer.Initialize(&g_Manager->m_Device, info, &qb->m_Memory->m_Pool, offset, info.GetSize());
        u16* indices = static_cast<u16*>(qb->m_Buffer.Map());
        if (indices != nullptr) {
            for (s32 i = 0; i < 0x1000; i++) {
                u16 base = static_cast<u16>(i << 2);
                indices[0] = base;
                indices[1] = base | 2;
                indices[2] = base | 1;
                indices[3] = base;
                indices[4] = base | 3;
                indices[5] = base | 2;
                indices += 6;
            }
            qb->m_Buffer.FlushMappedRange(0, 0xc000);
            qb->m_Buffer.Unmap();
        }
        s_QuadBuffer.reset(qb);
    }

    nn::gfx::GpuAddress idxAddr;
    s_QuadBuffer->m_Buffer.GetGpuAddress(&idxAddr);

    s32 i = 0;
    while (i < charCount) {
        s32 run = charCount - i;
        uintptr_t texPtr = entries[i].m_Texture & ~uintptr_t(1);
        for (s32 j = 1; j < run; j++) {
            if ((entries[i + j].m_Texture & ~uintptr_t(1)) != texPtr) {
                run = j;
                break;
            }
        }
        const nn::gfx::DescriptorSlot* texSlot =
            reinterpret_cast<const nn::gfx::DescriptorSlot*>(texPtr + 0x20);
        if (texSlot->IsValid()) {
            cmd.current().SetTextureAndSampler(
                1, nn::gfx::ShaderStage_Pixel, *texSlot,
                *reinterpret_cast<const nn::gfx::DescriptorSlot*>(&m_SamplerSlot));
        }
        cmd.current().DrawIndexed(nn::gfx::PrimitiveTopology_TriangleList,
                                  nn::gfx::IndexFormat_Uint16, idxAddr, run * 6, i * 4);
        i += run;
    }

    if (m_Clip) {
        f32 sceneW = m_Model->m_Scene->getWidth();
        f32 sceneH = m_Model->m_Scene->getHeight();
        nn::gfx::ViewportScissorState& vpState =
            g_Manager->m_ViewportStates[g_Manager->getDrawThreadIndex()].m_State;
        nn::gfx::ViewportScissorState::Data* vpData = vpState.ToData();
        vpData->scissor[0] = 0;
        vpData->scissor[1] = 0;
        vpData->scissor[2] = static_cast<s32>(sceneW);
        vpData->scissor[3] = static_cast<s32>(sceneH);
        cmd.current().SetViewportScissorState(&vpState);
    }
}

// The destructor of draw's static quad buffer (0x71002767a0 is its unique_ptr's).
TextPane::QuadBuffer::~QuadBuffer() {
    m_Buffer.Finalize(&g_Manager->m_Device);
    m_Memory->destroy();
}

}  // namespace shapes
}  // namespace gfx
