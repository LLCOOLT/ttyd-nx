// gfx::models::PrimObj and gfx::models::PrimMaskObj.

#include "gfx/models/prim_obj.h"

#include <cmath>

#include "gfx/command_buffer.h"
#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "mem/manager.h"
#include "nn/gfx/gfx_Nvn.h"
#include "nn/util/util_Color.h"
#include "sys/system.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace gfx {
namespace models {

static_assert(offsetof(PrimObj, m_VertexStateMemory) == 0x5d8 && offsetof(PrimObj, m_VertexState) == 0x620, "");
static_assert(offsetof(PrimMaskObj, m_VertexStateMemory) == 0x5d8 && offsetof(PrimMaskObj, m_VertexState) == 0x620, "");
static_assert(offsetof(PrimObj, m_VertexBuffer) == 0x640, "");
static_assert(offsetof(PrimObj, m_Vertices) == 0x780, "");
static_assert(offsetof(PrimObj, m_Mask) == 0x7c8, "");
static_assert(offsetof(PrimMaskObj, m_Owner) == 0x700, "");

// One vertex attribute of buffer 0.
static void SetAttribute(nn::gfx::VertexAttributeStateInfo* attribute, s32 slot, nn::gfx::AttributeFormat format,
                         s32 offset) {
    attribute->SetDefault();
    attribute->SetShaderSlot(slot);
    attribute->SetBufferIndex(0);
    attribute->SetFormat(format);
    attribute->SetOffset(offset);
}

// 0x710094d570
PrimObj::PrimObj(Manager& manager, SceneObj* scene, const CreateArg& arg)
    : ModelObj(&manager, scene, arg.m_Name), m_Reserved(false), m_VertexBuffer() {
    m_Mask = nullptr;
    m_VertexCount = arg.m_VertexCount;
    m_LineWidth = arg.m_LineWidth;
    m_IsRainbow = arg.m_IsRainbow;
    m_PrimitiveTopology = arg.m_PrimitiveTopology;
    m_UsesTexture = arg.m_UsesTexture;
    m_UseSrgb = arg.m_UseSrgb;

    Manager* gfxManager = m_Manager;
    GpuMemory::InitArg memoryArg;
    memoryArg.m_Name = "Pool_PrimObj";
    memoryArg.m_PoolProperty = 0x22;
    memoryArg.m_Size = (m_VertexCount * 0x48 + 0xfff) & ~static_cast<size_t>(0xfff);
    m_Memory = new GpuMemory(gfxManager, memoryArg);
    gfxManager->addGpuMemory(m_Memory);
    // Position, texture coordinate and colour (0x24 bytes a vertex).
    m_VertexBuffer.initialize(m_Memory, m_VertexCount * 0x24, nn::gfx::GpuAccess_VertexBuffer);
    {
        nn::gfx::VertexStateInfo info = {};
        info.SetDefault();
        nn::gfx::VertexAttributeStateInfo attributes[3] = {};
        SetAttribute(&attributes[0], 0, nn::gfx::AttributeFormat_32_32_32_Float, 0x00);
        SetAttribute(&attributes[1], 1, nn::gfx::AttributeFormat_32_32_Float, 0x0c);
        SetAttribute(&attributes[2], 2, nn::gfx::AttributeFormat_32_32_32_32_Float, 0x14);
        nn::gfx::VertexBufferStateInfo buffer = {};
        buffer.SetDefault();
        buffer.SetStride(0x24);
        info.SetVertexAttributeStateInfoArray(attributes, 3);
        info.SetVertexBufferStateInfoArray(&buffer, 1);
        size_t size = nn::gfx::VertexState::GetRequiredMemorySize(info);
        m_VertexState.SetMemory(m_VertexStateMemory, size);
        m_VertexState.Initialize(&g_Manager->m_Device, info, nullptr);
    }

    m_Shader = std::make_shared<Shader>("ui", "prim");
    m_Shader->addOption("use_texture", m_UsesTexture);
    m_Shader->addOption("use_srgb", m_UseSrgb);
    m_Shader->selectProgram();
    {
        nn::gfx::SamplerInfo info = {};
        info.SetDefault();
        info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
        info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
        info.SetBorderColorType(nn::gfx::TextureBorderColorType_TransparentBlack);
        m_Sampler.Initialize(&gfxManager->m_Device, info);
        m_SamplerSlot = m_Manager->registerSampler(&m_Sampler);
    }
    m_Vertices.reserve(m_VertexCount);

    if (arg.m_HasMask) {
        SceneObj* uiScene = ::g_Wld->m_GfxObj->getSceneObj();
        PrimMaskObj* mask = new PrimMaskObj(uiScene->m_Manager, uiScene, m_Name, m_VertexCount, this);
        uiScene->addModel(mask);
        m_Mask = mask;
    }
}

// Inlined into PrimObj's constructor.
PrimMaskObj::PrimMaskObj(Manager* manager, SceneObj* scene, const char* name, s32 vertexCount, PrimObj* owner)
    : ModelObj(manager, scene, name), m_Reserved(false), m_VertexBuffer() {
    m_Memory = nullptr;
    m_VertexCount = vertexCount;
    m_Owner = owner;

    GpuMemory::InitArg memoryArg;
    memoryArg.m_Name = "Pool_PrimMaskObj";
    memoryArg.m_PoolProperty = 0x22;
    // The triangles of a fan of the vertices: (vertexCount - 2) * 3 positions, twice.
    memoryArg.m_Size = (m_VertexCount * 0x48 + 0xf6f) & ~static_cast<size_t>(0xfff);
    m_Memory = new GpuMemory(m_Manager, memoryArg);
    m_Manager->addGpuMemory(m_Memory);
    m_VertexBuffer.initialize(m_Memory, m_VertexCount * 0x24 - 0x48, nn::gfx::GpuAccess_VertexBuffer);
    {
        nn::gfx::VertexStateInfo info = {};
        info.SetDefault();
        nn::gfx::VertexAttributeStateInfo attribute = {};
        SetAttribute(&attribute, 0, nn::gfx::AttributeFormat_32_32_32_Float, 0);
        nn::gfx::VertexBufferStateInfo buffer = {};
        buffer.SetDefault();
        buffer.SetStride(0xc);
        info.SetVertexAttributeStateInfoArray(&attribute, 1);
        info.SetVertexBufferStateInfoArray(&buffer, 1);
        size_t size = nn::gfx::VertexState::GetRequiredMemorySize(info);
        m_VertexState.SetMemory(m_VertexStateMemory, size);
        m_VertexState.Initialize(&g_Manager->m_Device, info, nullptr);
    }
    m_Shader = std::make_shared<Shader>("ui", "prim");
    m_Shader->addOption("for_mask", 1);
    m_Shader->selectProgram();
}

// 0x710094e120
PrimObj::~PrimObj() {
    nn::gfx::Device* globalDevice = &g_Manager->m_Device;
    nn::gfx::Device* device = &m_Manager->m_Device;
    m_VertexState.Finalize(globalDevice);
    m_VertexBuffer.finalize();
    m_Memory->destroy();
    m_Sampler.Finalize(device);
}

bool PrimObj::destroy() {
    if (m_Mask != nullptr) {
        m_Mask->destroy();
    }
    return ModelObj::destroy();
}

// 0x710094e6e4
// Not matching yet: the zeroing of the argument differs (main clears 0x14-0x38 in one run); the
// function stays U.
bool PrimObj::collect(element::Manager& manager, CollectType type) const {
    element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
        const_cast<PrimObj*>(this)->draw(buffer);
    };
    element::ElementArg arg;
    arg.m_Name = m_Name;
    arg.m_CollectType = 2;
    arg.m_SubType = 2;
    arg.m_Pass = 2;
    arg.m_Depth = m_ElementDepth;
    manager.add(std::move(draw), arg);
    return true;
}

// The colour of a vertex in rainbow mode: a hue that moves with the frame counter.
// FIXME: main picks the channels of the six sectors through a byte table (0x7100d45719); the
// order below is the plain HSV one.
static nn::util::Vector4fType RainbowColor(u32 counter) {
    f32 hue = static_cast<f32>((counter * 2) % 254) / 255.0f * 360.0f / 60.0f;
    s32 sector = static_cast<s32>(std::floor(hue));
    f32 frac = hue - static_cast<f32>(static_cast<s32>(std::floor(hue)));
    f32 down = (sector & 1) == 0 ? 1.0f - frac : frac;
    f32 up = 1.0f - down;
    f32 r = 1.0f;
    f32 g = 0.0f;
    f32 b = up;
    switch (sector - 1) {
    case 0:
        r = down;
        g = 1.0f;
        b = 0.0f;
        break;
    case 1:
        r = 0.0f;
        g = 1.0f;
        b = up;
        break;
    case 2:
        r = 0.0f;
        g = down;
        b = 1.0f;
        break;
    case 3:
        r = up;
        g = 0.0f;
        b = 1.0f;
        break;
    case 4:
        r = 1.0f;
        g = 0.0f;
        b = down;
        break;
    default:
        break;
    }
    nn::util::Vector4fType color;
    color._v = float32x4_t{r, g, b, 1.0f};
    return color;
}

// The vertices drawn: at most m_VertexCount of m_Vertices.
static s32 GetDrawnVertexCount(const PrimObj* obj) {
    s32 size = static_cast<s32>(obj->m_Vertices.size());
    return obj->m_VertexCount < size ? obj->m_VertexCount : size;
}

// One vertex as the vertex buffer holds it (0x24 bytes).
struct PrimVertex {
    f32 m_Position[3];  // 0x00
    f32 m_TexCoord[2];  // 0x0c
    f32 m_Color[4];     // 0x14
};

// 0x710094e374
void PrimObj::calcWorld() {
    s32 count = GetDrawnVertexCount(this);
    PrimVertex* out = m_VertexBuffer.map<PrimVertex>();
    if (out == nullptr) {
        return;
    }
    u32 counter = sys::g_Counter;
    for (s32 i = 0; i < count; i++, counter += 2) {
        const Vertex& vertex = m_Vertices[i];
        out->m_Position[0] = vertex.m_Position._v[0];
        out->m_Position[1] = vertex.m_Position._v[1];
        out->m_Position[2] = vertex.m_Position._v[2];
        out->m_TexCoord[0] = vertex.m_TexCoord._v[0];
        out->m_TexCoord[1] = vertex.m_TexCoord._v[1];
        nn::util::Vector4fType color = m_IsRainbow ? RainbowColor(counter) : vertex.m_Color;
        out->m_Color[0] = color._v[0];
        out->m_Color[1] = color._v[1];
        out->m_Color[2] = color._v[2];
        out->m_Color[3] = color._v[3];
        out++;
    }
    m_VertexBuffer.unmap();
}

// 0x710094e58c
void PrimObj::draw(CommandBuffer& buffer) {
    if (m_Vertices.empty()) {
        return;
    }
    auto* program = m_Shader->m_Program;
    program->Load(&buffer.current());
    s32 count = GetDrawnVertexCount(this);
    nn::gfx::GpuAddress address;
    m_VertexBuffer.getGpuAddress(&address);
    buffer.current().SetVertexBuffer(0, address, sizeof(PrimVertex), count * sizeof(PrimVertex));
    if (m_UsesTexture) {
        nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_FRAGMENTS_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, m_TextureSlot, m_SamplerSlot);
    }
    buffer.current().SetVertexState(&m_VertexState);
    buffer.current().SetLineWidth(m_LineWidth);
    buffer.current().Draw(static_cast<nn::gfx::PrimitiveTopology>(m_PrimitiveTopology), count, 0);
}

// 0x710094e7a0
void PrimObj::addVertex(nn::util::Vector3fType position) {
    Vertex vertex;
    vertex.m_Position = position;
    vertex.m_TexCoord = nn::util::Vector2f::ConstantZero;
    vertex.m_Color = reinterpret_cast<const nn::util::Vector4fType&>(nn::util::Color4f::ConstantWhite);
    m_Vertices.emplace_back(vertex);
}

// Whether `point` is inside the triangle `a`, `b`, `c`: the three cross products have one sign
// (inlined into updateMask).
static bool IsInsideTriangle(float32x4_t point, float32x4_t a, float32x4_t b, float32x4_t c) {
    float32x4_t ab = nn::util::neon::VectorCross(vsubq_f32(b, a), vsubq_f32(point, a));
    float32x4_t bc = nn::util::neon::VectorCross(vsubq_f32(c, b), vsubq_f32(point, b));
    float32x4_t ca = nn::util::neon::VectorCross(vsubq_f32(a, c), vsubq_f32(point, c));
    return (ab[2] > 0.0f && bc[2] > 0.0f && ca[2] > 0.0f) ||
           (ab[2] < 0.0f && bc[2] < 0.0f && ca[2] < 0.0f);
}

// 0x710094e940
// Ear clipping: the vertices' positions without the first (the closing copy of the loop) are cut
// into triangles, starting at the vertex farthest from the origin.
void PrimObj::updateMask() {
    m_MaskTriangles.clear();
    std::vector<nn::util::Vector3fType> points;
    for (const Vertex& vertex : m_Vertices) {
        points.push_back(vertex.m_Position);
    }
    if (points.empty()) {
        return;
    }
    points.erase(points.begin());
    s32 apex = -1;
    while (points.size() > 3) {
        s32 count = static_cast<s32>(points.size());
        if (apex < 0) {
            f32 best = 0.0f;
            for (s32 i = 0; i < count; i++) {
                f32 length = nn::util::neon::VectorLengthSquared(points[i]._v);
                if (length > best) {
                    best = length;
                    apex = i;
                }
            }
        }
        s32 prev = (apex > 0 ? apex : count) - 1;
        s32 next = apex + 1 < count ? apex + 1 : 0;
        float32x4_t a = points[prev]._v;
        float32x4_t b = points[apex]._v;
        float32x4_t c = points[next]._v;
        bool isEar = true;
        for (s32 i = 0; i < count; i++) {
            if (i != prev && i != apex && i != next && IsInsideTriangle(points[i]._v, a, b, c)) {
                isEar = false;
                break;
            }
        }
        if (!isEar) {
            float32x4_t normal = nn::util::neon::VectorCross(vsubq_f32(c, b), vsubq_f32(a, b));
            float32x4_t nextNormal;
            do {
                apex = apex + 1 < count ? apex + 1 : 0;
                s32 nPrev = (apex > 0 ? apex : count) - 1;
                s32 nNext = apex + 1 < count ? apex + 1 : 0;
                float32x4_t na = points[nPrev]._v;
                float32x4_t nb = points[apex]._v;
                float32x4_t nc = points[nNext]._v;
                nextNormal = nn::util::neon::VectorCross(vsubq_f32(nc, nb), vsubq_f32(na, nb));
            } while (vget_lane_f32(nn::util::neon::VectorDot(normal, nextNormal), 0) < 0.0f);
            continue;
        }
        Triangle triangle;
        triangle.m_Positions[0] = points[prev];
        triangle.m_Positions[1] = points[apex];
        triangle.m_Positions[2] = points[next];
        m_MaskTriangles.push_back(triangle);
        points.erase(points.begin() + apex);
        apex = -1;
    }
    if (points.size() == 3) {
        Triangle triangle;
        triangle.m_Positions[0] = points[0];
        triangle.m_Positions[1] = points[1];
        triangle.m_Positions[2] = points[2];
        m_MaskTriangles.push_back(triangle);
    }
}

// 0x710094f068
PrimMaskObj::~PrimMaskObj() {
    m_VertexBuffer.finalize();
    m_VertexState.Finalize(&g_Manager->m_Device);
    m_Memory->destroy();
}

// 0x710094f1e0
void PrimMaskObj::calcWorld() {
    PrimObj* owner = m_Owner;
    if (owner->m_MaskTriangles.empty()) {
        return;
    }
    nn::util::Float3* out = m_VertexBuffer.map<nn::util::Float3>();
    if (out == nullptr) {
        return;
    }
    for (const PrimObj::Triangle& triangle : owner->m_MaskTriangles) {
        nn::util::Vector3fType p0 = triangle.m_Positions[0];
        nn::util::VectorStore(&out[0], p0);
        nn::util::Vector3fType p1 = triangle.m_Positions[1];
        nn::util::VectorStore(&out[1], p1);
        nn::util::Vector3fType p2 = triangle.m_Positions[2];
        nn::util::VectorStore(&out[2], p2);
        out += 3;
    }
    m_VertexBuffer.m_Buffers[m_VertexBuffer.m_Current].m_Buffer.FlushMappedRange(0, m_VertexBuffer.m_Size);
    m_VertexBuffer.m_Buffers[m_VertexBuffer.m_Current].m_Buffer.Unmap();
}

// 0x710094f2c0
void PrimMaskObj::draw(CommandBuffer& buffer) {
    auto* owner = m_Owner;
    if (owner->m_MaskTriangles.empty()) {
        return;
    }
    auto* program = m_Shader->m_Program;
    program->Load(&buffer.current());
    s32 count = static_cast<s32>(owner->m_MaskTriangles.size()) * 3;
    nn::gfx::GpuAddress address;
    m_VertexBuffer.getGpuAddress(&address);
    s32 current = buffer.m_Current;
    size_t size = count * sizeof(nn::util::Float3);
    buffer.m_Buffers[current].SetVertexBuffer(0, address, sizeof(nn::util::Float3), size);
    buffer.current().SetVertexState(&m_VertexState);
    buffer.current().Draw(nn::gfx::PrimitiveTopology_TriangleList, count, 0);
}

// 0x710094f3ac
// Not matching yet, as PrimObj::collect.
bool PrimMaskObj::collect(element::Manager& manager, CollectType type) const {
    if (type == 9) {
        element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
            const_cast<PrimMaskObj*>(this)->draw(buffer);
        };
        element::ElementArg arg;
        arg.m_Name = m_Name;
        arg.m_CollectType = 1;
        arg.m_SubType = 0;
        arg.m_Pass = 0;
        arg.m_Group = 1;
        arg.m_ShaderType = 13;
        arg.m_Depth = 0.0f;
        manager.add(std::move(draw), arg);
    }
    return true;
}

}  // namespace models
}  // namespace gfx
