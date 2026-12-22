// gfx::shapes::TextPane: the shape that draws the text of a layout's text pane.

#include "gfx/shapes/text_pane.h"
#include "fake.h"

#include <cfloat>
#include <cmath>
#include <cstring>
#include <new>

#include "font/manager.h"
#include "gfx/command_buffer.h"
#include "gfx/manager.h"
#include "gfx/memory_pool_set.h"
#include "gfx/model_obj.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/shape.h"
#include "gfx/uniform_buffer.h"
#include "mem/manager.h"
#include "msg/lms.h"
#include "msg/manager.h"
#include "msg/text_writer.h"
#include "nn/g3d/g3d_ModelObj.h"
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

inline void getShapeBoundsInline(const lct::Locator* locator, nn::util::Vector3fType* min,
                                 nn::util::Vector3fType* max) {
    if (!locator->m_KeepsBounds) {
        const nn::g3d::ShapeObj* shape =
            static_cast<nn::g3d::ModelObj*>(locator->m_Manager->m_Model->getG3dModel())
                ->GetShape(locator->m_ShapeIndex);
        const nn::g3d::Aabb* boxes = shape->GetSubMeshBoundingArray();
        s32 count = shape->GetResource()->GetSubMeshCount();
        if (count == 0) {
            return;
        }
        for (s32 i = 0; i < count; i++) {
            if (i == 0) {
                *min = boxes[i].min;
                *max = boxes[i].max;
            }
            min->_v = vminq_f32(min->_v, boxes[i].min._v);
            max->_v = vmaxq_f32(max->_v, boxes[i].max._v);
        }
    } else {
        min->_v = locator->m_BoundsMin._v;
        max->_v = locator->m_BoundsMax._v;
    }
}

// Sets the pane's vertex state up for the characters' vertices (0x48 bytes each).
inline void InitVertexState(TextPane* pane, nn::gfx::Device* device) {
    nn::gfx::VertexStateInfo vsInfo = {};
    vsInfo.SetDefault();
    nn::gfx::VertexAttributeStateInfo attrs[6] = {};
    attrs[0].SetDefault();
    attrs[0].SetOffset(0x00);
    attrs[0].SetFormat(nn::gfx::AttributeFormat_32_32_32_Float);
    attrs[0].SetShaderSlot(0);
    attrs[0].SetBufferIndex(0);

    attrs[1].SetDefault();
    attrs[1].SetOffset(0x0c);
    attrs[1].SetFormat(nn::gfx::AttributeFormat_32_32_32_32_Float);
    attrs[1].SetShaderSlot(1);
    attrs[1].SetBufferIndex(0);

    attrs[2].SetDefault();
    attrs[2].SetOffset(0x1c);
    attrs[2].SetFormat(nn::gfx::AttributeFormat_32_32_32_32_Float);
    attrs[2].SetShaderSlot(2);
    attrs[2].SetBufferIndex(0);

    attrs[3].SetDefault();
    attrs[3].SetOffset(0x2c);
    attrs[3].SetFormat(nn::gfx::AttributeFormat_32_32_32_Float);
    attrs[3].SetShaderSlot(3);
    attrs[3].SetBufferIndex(0);

    attrs[4].SetDefault();
    attrs[4].SetOffset(0x38);
    attrs[4].SetFormat(nn::gfx::AttributeFormat_32_32_Float);
    attrs[4].SetShaderSlot(4);
    attrs[4].SetBufferIndex(0);

    attrs[5].SetDefault();
    attrs[5].SetOffset(0x40);
    attrs[5].SetFormat(nn::gfx::AttributeFormat_32_32_Float);
    attrs[5].SetShaderSlot(5);
    attrs[5].SetBufferIndex(0);

    nn::gfx::VertexBufferStateInfo vbInfo = {};
    vbInfo.SetDefault();
    vbInfo.SetStride(0x48);

    vsInfo.SetVertexAttributeStateInfoArray(attrs, 6);
    vsInfo.SetVertexBufferStateInfoArray(&vbInfo, 1);

    pane->m_VertexState.SetMemory(pane->m_VertexStateMemory, nn::gfx::VertexState::GetRequiredMemorySize(vsInfo));
    pane->m_VertexState.Initialize(device, vsInfo, nullptr);
}

}  // namespace

// 0x7100274c30
TextPane::TextPane(Shape* shape, models::DefaultObj* model, ui::UI* locator, u32 charMax)
    : ShapeObj(shape, model),
      m_Locator(locator),
      m_CharMax(charMax),
      m_Writer(new msg::TextWriter()),
      m_Pool(nullptr),
      m_SamplerSlot(-1),
      m_DrawParam(new msg::TagProcessor()),
      m_Clip(false),
      m_ClipSet(false),
      m_ClipMin(nn::util::Vector3f::ConstantZero),
      m_ClipMax(nn::util::Vector3f::ConstantZero),
      m_UniformBuffer(),
      m_ShadowSamplerSlot(-1),
      m_NarrowStyle(false),
      m_CharCount(0) {
    nn::font::DispStringBuffer* dispString = &m_DispString;

    {
        nn::font::DispStringBuffer::InitializeArg dispArg = {};
        dispArg.charCountMax = m_CharMax;
        size_t dispMemSize = nn::font::DispStringBuffer::GetRequiredMemorySize(dispArg);
        dispArg.pDrawBuffer = mem::g_Manager->Alloc(dispMemSize, 0x10, 3);
        dispString->Initialize(&g_Manager->m_Device, dispArg);
    }

    {
        nn::gfx::SamplerInfo samplerInfo = {};
        samplerInfo.SetDefault();
        samplerInfo.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
        samplerInfo.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
        samplerInfo.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
        samplerInfo.SetBorderColorType(nn::gfx::TextureBorderColorType_White);
        m_Sampler.Initialize(&g_Manager->m_Device, samplerInfo);
        nn::gfx::DescriptorSlot slot = g_Manager->registerSampler(&m_Sampler);
        std::memcpy(&m_SamplerSlot, &slot, sizeof(m_SamplerSlot));

        samplerInfo.SetDefault();
        samplerInfo.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
        samplerInfo.SetAddressU(nn::gfx::TextureAddressMode_Repeat);
        samplerInfo.SetAddressV(nn::gfx::TextureAddressMode_Repeat);
        m_ShadowSampler.Initialize(&g_Manager->m_Device, samplerInfo);
        nn::gfx::DescriptorSlot shadowSlot = g_Manager->registerSampler(&m_ShadowSampler);
        std::memcpy(&m_ShadowSamplerSlot, &shadowSlot, sizeof(m_ShadowSamplerSlot));
    }

    {
        size_t poolSize = static_cast<size_t>(m_CharMax) * (CHAR_BUFFER_SIZE * 2);
        nn::gfx::BufferInfo alignInfo = {};
        alignInfo.SetDefault();
        alignInfo.SetGpuAccessFlags(nn::gfx::GpuAccess_VertexBuffer);
        size_t alignment = nn::gfx::Buffer::GetBufferAlignment(&g_Manager->m_Device, alignInfo);

        MemoryPoolSet* pools = m_Model->m_SharedPools;
        bool useShared = false;
        if (pools != nullptr) {
            if (pools->m_Mode != 1 && pools->m_Pools.size() < 3) {
                useShared = true;
            } else {
                GpuMemory* mem = pools->m_Mode == 1 ? pools->m_Pools[0] : pools->m_Pools[2];
                ptrdiff_t off = (mem->m_Offset + alignment - 1) & -alignment;
                if (static_cast<size_t>(off + poolSize) <= mem->m_Size) {
                    useShared = true;
                }
            }
        }

        if (useShared) {
            m_UniformBuffer.initialize(pools, static_cast<size_t>(m_CharMax) * CHAR_BUFFER_SIZE,
                                       nn::gfx::GpuAccess_VertexBuffer);
        } else {
            Manager* manager = g_Manager;
            GpuMemory::InitArg poolArg;
            poolArg.m_Name = "TextPanePool";
            poolArg.m_PoolProperty = 0x22;
            poolArg.m_Size = poolSize;
            GpuMemory* pool = new GpuMemory(manager, poolArg);
            manager->addGpuMemory(pool);
            m_Pool = pool;

            m_UniformBuffer.initialize(pool, static_cast<size_t>(m_CharMax) * CHAR_BUFFER_SIZE,
                                       nn::gfx::GpuAccess_VertexBuffer);
        }
    }

    InitVertexState(this, &g_Manager->m_Device);

    m_Writer->m_Pane = this;
    m_Writer->SetDispStringBuffer(dispString);
    {
        msg::TextWriter* writer = m_Writer.get();
        writer->m_BaseScaleX = 1.0f;
        writer->m_BaseScaleY = -1.0f;
        writer->SetScale(writer->GetFontSize() * writer->m_WidthRatio, -writer->GetFontSize());
    }
    m_Writer->SetTagProcessor(m_DrawParam.get());
    m_Writer->SetFont(&font::g_Manager->m_Font);
    m_Writer->SetDrawFlag(0x111);
    m_Writer->ClearDrawFlags(0xff);

    std::memcpy(m_ShaderParams, SHADER_PARAMS, sizeof(m_ShaderParams));
    std::memset(m_CharWork, 0, sizeof(m_CharWork));
    m_CharCount = 0;
}

// 0x71002753a8 (the deleting destructor 0x7100275558 frees the pane after it)
TextPane::~TextPane() {
    nn::gfx::Device* device = &g_Manager->m_Device;
    m_VertexState.Finalize(device);
    m_UniformBuffer.finalize();
    if (m_Pool != nullptr) {
        m_Pool->destroy();
    }
    m_Sampler.Finalize(&g_Manager->m_Device);
    m_ShadowSampler.Finalize(&g_Manager->m_Device);
    nn::font::DispStringBuffer* dispString = &m_DispString;
    if (m_DispStringWork != nullptr) {
        mem::g_Manager->GetAllocator(3)->Free(m_DispStringWork);
    }
    dispString->Finalize(&g_Manager->m_Device);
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

    {
        f32* charWork = reinterpret_cast<f32*>(m_CharWork);
        for (s32 i = 0; i < 0x60; i++) {
            if (charWork[i] > 0.0f) {
                charWork[i] = (charWork[i] - 1.0f) * 0.5f + 1.0f;
            }
        }
    }

    m_CharCount += static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
    m_Locator->update();

    if (*reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(&m_DispString) + 0x9c) == 0) {
        return;
    }

    if (m_Clip) {
        nn::util::Vector3fType clipMin;
        nn::util::Vector3fType clipMax;
        getShapeBoundsInline(m_Locator, &clipMin, &clipMax);
        if (m_ClipSet) {
            clipMin._v = vmaxq_f32(clipMin._v, m_ClipMin._v);
            clipMax._v = vminq_f32(clipMax._v, m_ClipMax._v);
        }
        f32 minX = vgetq_lane_f32(clipMin._v, 0);
        f32 minY = vgetq_lane_f32(clipMin._v, 1);
        f32 maxX = vgetq_lane_f32(clipMax._v, 0);
        f32 maxY = vgetq_lane_f32(clipMax._v, 1);

        f32 sceneW = m_Model->m_Scene->getWidth();
        s32 intW = static_cast<s32>(sceneW);
        f32 sceneH = m_Model->m_Scene->getHeight();
        s32 intH = static_cast<s32>(sceneH);
        f32 scaleX = static_cast<f32>(static_cast<s32>(sceneW)) / 1920.0f;
        f32 scaleY = static_cast<f32>(static_cast<s32>(sceneH)) / 1080.0f;
        s32 scissorX = static_cast<s32>(scaleX * minX + static_cast<f32>(intW / 2));
        s32 scissorY = static_cast<s32>(scaleY * minY + static_cast<f32>(intH / 2));
        s32 scissorW = static_cast<s32>(scaleX * (maxX - minX));
        s32 scissorH = static_cast<s32>(scaleY * (maxY - minY));

        nn::gfx::ViewportScissorState& vpState =
            g_Manager->m_ViewportStates[g_Manager->getDrawThreadIndex()].m_State;
        nn::gfx::ViewportScissorState::Data* vpData = vpState.ToData();
        vpData->scissor[0] = scissorX;
        vpData->scissor[1] = scissorY;
        vpData->scissor[2] = scissorW;
        vpData->scissor[3] = scissorH;
        cmd.current().SetViewportScissorState(&vpState);
    }

    nn::util::Vector3fType boundsMin;
    nn::util::Vector3fType boundsMax;
    getShapeBoundsInline(m_Locator, &boundsMin, &boundsMax);

    nn::util::Vector3fType invMin;
    nn::util::Vector3fType invMax;
    f32 det;
    {
        const nn::util::MatrixRowMajor4x3fType& worldMtx =
            m_Locator->m_Skeleton->GetWorldMtxArray()[m_Locator->m_BoneIndex];
        using namespace nn::util::neon;
        float32x4x4_t invMtx = MatrixInverse4x3(&det, worldMtx._m);
        if (det != 0.0f) {
            float32x4_t tMin = VectorTransform(boundsMin._v, invMtx);
            float32x4_t tMax = VectorTransform(boundsMax._v, invMtx);
            invMin._v = vminq_f32(tMin, tMax);
            invMax._v = vmaxq_f32(tMin, tMax);
        } else {
            invMin = boundsMin;
            invMax = boundsMax;
        }
    }

    m_UniformBuffer.m_Current ^= 1;
    nn::gfx::Buffer* vtxBuf = &m_UniformBuffer.m_Buffers[m_UniformBuffer.m_Current].m_Buffer;
    TextVertex* vertices = static_cast<TextVertex*>(vtxBuf->Map());
    TextVertex* curVtx = vertices;

    s32 charCount = *reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(&m_DispString) + 0x9c);
    if (charCount > 0) {
        const CharEntry* entries = static_cast<const CharEntry*>(m_DispStringWork);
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

            nn::util::Color4f color;
            if (((flags >> 1) & 1) == 0) {
                color.v[0] = static_cast<f32>(entry.m_Color[0]) * (1.0f / 255.0f);
                color.v[1] = static_cast<f32>(entry.m_Color[1]) * (1.0f / 255.0f);
                color.v[2] = static_cast<f32>(entry.m_Color[2]) * (1.0f / 255.0f);
                color.v[3] = static_cast<f32>(entry.m_Color[3]) * (1.0f / 255.0f);
            } else {
                LMS_Color lmsColor;
                LMS_GetColorByLabel(msg::g_Manager->m_Project->m_Binary, RAINBOW_LABELS[i % 10], &lmsColor);
                color.v[0] = static_cast<f32>(lmsColor.r) * (1.0f / 255.0f);
                color.v[1] = static_cast<f32>(lmsColor.g) * (1.0f / 255.0f);
                color.v[2] = static_cast<f32>(lmsColor.b) * (1.0f / 255.0f);
                color.v[3] = static_cast<f32>(lmsColor.a) * (1.0f / 255.0f);
                flags = entry.m_Flags;
            }
            f32 r = color.v[0];
            f32 g = color.v[1];
            f32 b = color.v[2];
            f32 a = color.v[3];

            nn::util::Color4f shadowColor =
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
                    scale = reinterpret_cast<f32*>(m_CharWork)[colorIdx];
                    if (scale == 0.0f) {
                        scale = 3.0f;
                        reinterpret_cast<f32*>(m_CharWork)[colorIdx] = 3.0f;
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
            f32 angle = param * *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(msg::g_Manager) + 0x98);
            f32 cosA = std::cos(angle);
            f32 sinA = std::sin(angle);
            f32 sinW = scale * (halfW * sinA);
            f32 yStep = *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(msg::g_Manager) + 0x94);
            f32 italic;
            if ((entry.m_Flags & 8) == 0) {
                FAKE_NEW_BLOCK();  // FAKE: keep italic == 0 as fallthrough block before flags & 0x40/0x80
                italic = 0.0f;
            } else {
                italic = -sinW / *reinterpret_cast<const f32*>(reinterpret_cast<const u8*>(msg::g_Manager) + 0x88);
            }

            nn::util::Vector3fType unusedMin, unusedMax;
            getShapeBoundsInline(m_Locator, &unusedMin, &unusedMax);

            f32 halfH = entry.m_Height * 0.5f;
            f32 sinH = scale * (halfH * sinA);
            f32 cosW = scale * (halfW * cosA);
            f32 cosH = scale * (halfH * cosA);
            f32 centerX = offX + (halfW + entry.m_X) + 0.0f;
            f32 centerY = offY + (halfH + entry.m_Y) + param * yStep;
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
        const CharEntry* entries = static_cast<const CharEntry*>(m_DispStringWork);
        nn::util::Vector3fType paneMin;
        nn::util::Vector3fType paneMax;
        getShapeBoundsInline(m_Locator, &paneMin, &paneMax);
        size_t vertexCount = static_cast<size_t>(curVtx - vertices);
        float32x4_t textMin = {FLT_MAX, FLT_MAX, 0.0f, 0.0f};
        float32x4_t textMax = {FLT_MIN, FLT_MIN, 0.0f, 0.0f};
        if (curVtx != vertices) {
            size_t i = 0;
            do {
                float32x2_t z = {vertices[i].m_Z, 0.0f};
                float32x4_t p = vcombine_f32(vld1_f32(&vertices[i].m_X), z);
                textMin = vminq_f32(textMin, p);
                textMax = vmaxq_f32(textMax, p);
                i++;
            } while (i < vertexCount);
        }
        const nn::util::MatrixRowMajor4x3fType& narrowWorldMtx =
            m_Locator->m_Skeleton->GetWorldMtxArray()[m_Locator->m_BoneIndex];
        f32 paneWidth = vgetq_lane_f32(paneMax._v, 0) - vgetq_lane_f32(paneMin._v, 0);
        f32 textWidth =
            vgetq_lane_f32(nn::util::neon::VectorTransform(textMax, narrowWorldMtx._m), 0) -
            vgetq_lane_f32(nn::util::neon::VectorTransform(textMin, narrowWorldMtx._m), 0);
        if (paneWidth < textWidth) {
            if (((entries[0].m_Flags >> 4) & 1) == 0) {
                f32 scale = paneWidth / textWidth;
                for (size_t i = 0; i < vertexCount; i++) {
                    vertices[i].m_X *= scale;
                }
            } else {
                f32 prefixW = vertices[8].m_X - vertices[0].m_X;
                f32 scale = (paneWidth - prefixW) / (textWidth - prefixW);
                for (size_t i = 0; i < vertexCount; i++) {
                    if (i >= 9 && i != 11) {
                        vertices[i].m_X = vertices[8].m_X + scale * (vertices[i].m_X - vertices[8].m_X);
                    }
                }
            }
        }
    }

    m_UniformBuffer.m_Buffers[m_UniformBuffer.m_Current].m_Buffer.Unmap();

    cmd.current().SetVertexState(&m_VertexState);
    nn::gfx::GpuAddress vtxAddr;
    m_UniformBuffer.m_Buffers[m_UniformBuffer.m_Current].m_Buffer.GetGpuAddress(&vtxAddr);
    cmd.current().SetVertexBuffer(
        0, vtxAddr, sizeof(TextVertex),
        static_cast<size_t>(*reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(&m_DispString) + 0x9c)) *
            CHAR_BUFFER_SIZE);

    const CharEntry* entries = static_cast<const CharEntry*>(m_DispStringWork);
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
    while (i < *reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(&m_DispString) + 0x9c)) {
        s32 run = *reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(&m_DispString) + 0x9c) - i;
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
        s32 intW = static_cast<s32>(m_Model->m_Scene->getWidth());
        s32 intH = static_cast<s32>(m_Model->m_Scene->getHeight());
        nn::gfx::ViewportScissorState& vpState =
            g_Manager->m_ViewportStates[g_Manager->getDrawThreadIndex()].m_State;
        nn::gfx::ViewportScissorState::Data* vpData = vpState.ToData();
        vpData->scissor[0] = 0;
        vpData->scissor[1] = 0;
        vpData->scissor[2] = intW;
        vpData->scissor[3] = intH;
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
