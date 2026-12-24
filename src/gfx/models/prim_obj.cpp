// gfx::models::PrimObj, a model built from primitives the game gives it (coloured, optionally textured
// vertices), and gfx::models::PrimMaskObj, the mask its triangles draw into the stencil.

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

static_assert(offsetof(PrimObj, m_VertexState) == 0x5d8 && offsetof(PrimObj, m_VertexState.m_State) == 0x620, "");
static_assert(offsetof(PrimMaskObj, m_VertexState) == 0x5d8 && offsetof(PrimMaskObj, m_VertexState.m_State) == 0x620, "");
static_assert(offsetof(PrimObj, m_VertexBuffer) == 0x640, "");
static_assert(offsetof(PrimObj, m_Vertices) == 0x780, "");
static_assert(offsetof(PrimObj, m_Mask) == 0x7c8, "");
static_assert(offsetof(PrimMaskObj, m_Owner) == 0x700, "");

/** One vertex attribute of buffer 0. */
static void SetAttribute(nn::gfx::VertexAttributeStateInfo* attribute, s32 slot, nn::gfx::AttributeFormat format,
                         s32 offset) {
    attribute->SetDefault();
    attribute->SetFormat(format);
    attribute->SetOffset(offset);
    attribute->SetShaderSlot(slot);
    attribute->SetBufferIndex(0);
}

/** A mask for `owner`'s triangles, with a vertex buffer big enough for them. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) inline PrimMaskObj::PrimMaskObj(Manager* manager, SceneObj* scene, const char* name,
                                                               s32 vertexCount, PrimObj* owner)
    : ModelObj(manager, scene, name), m_VertexBuffer() {
    m_VertexCount = vertexCount;
    m_Owner = owner;

    GpuMemory::InitArg memoryArg;
    memoryArg.m_Name = "Pool_PrimMaskObj";
    memoryArg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuUncached | nn::gfx::MemoryPoolProperty_GpuCached;
    // The triangles of a fan of the vertices: (vertexCount - 2) * 3 positions, twice.
    memoryArg.m_Size = (vertexCount * 0x48 + 0xf6f) & ~static_cast<size_t>(0xfff);
    Manager* gfxManager = m_Manager;
    GpuMemory* memory = new GpuMemory(gfxManager, memoryArg);
    gfxManager->addGpuMemory(memory);
    m_Memory = memory;
    m_VertexBuffer.initialize(m_Memory, m_VertexCount * 0x24 - 0x48, nn::gfx::GpuAccess_VertexBuffer);
    {
        nn::gfx::Device* device = &g_Manager->m_Device;
        nn::gfx::VertexStateInfo info = {};
        info.SetDefault();
        nn::gfx::VertexAttributeStateInfo attribute = {};
        SetAttribute(&attribute, 0, nn::gfx::AttributeFormat_32_32_32_Float, 0);
        nn::gfx::VertexBufferStateInfo buffer = {};
        buffer.SetDefault();
        buffer.SetStride(0xc);
        info.SetVertexAttributeStateInfoArray(&attribute, 1);
        info.SetVertexBufferStateInfoArray(&buffer, 1);
        m_VertexState.m_State.SetMemory(m_VertexState.m_Memory, nn::gfx::VertexState::GetRequiredMemorySize(info));
        m_VertexState.m_State.Initialize(device, info, nullptr);
    }
    m_Shader = std::make_shared<Shader>("ui", "prim");
    m_Shader->addOption("for_mask", 1);
    m_Shader->selectProgram();
}

/** Makes the vertex buffer and the blend and depth states. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) inline void PrimObj::initializeStates() {
    // Position, texture coordinate and colour (0x24 bytes a vertex).
    m_VertexBuffer.initialize(m_Memory, m_VertexCount * 0x24, nn::gfx::GpuAccess_VertexBuffer);
    {
        nn::gfx::Device* device = &g_Manager->m_Device;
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
        m_VertexState.m_State.SetMemory(m_VertexState.m_Memory, nn::gfx::VertexState::GetRequiredMemorySize(info));
        m_VertexState.m_State.Initialize(device, info, nullptr);
    }
}

PrimObj::PrimObj(Manager& manager, SceneObj* scene, const CreateArg& arg)
    : ModelObj(manager, scene, arg), m_VertexBuffer(), m_VertexCount(arg.m_VertexCount),
      m_LineWidth(arg.m_LineWidth), m_IsRainbow(arg.m_IsRainbow), m_PrimitiveTopology(arg.m_PrimitiveTopology),
      m_UsesTexture(arg.m_UsesTexture), m_UseSrgb(arg.m_UseSrgb), m_Mask(nullptr) {
    Manager* gfxManager = m_Manager;
    GpuMemory::InitArg memoryArg;
    memoryArg.m_Name = "Pool_PrimObj";
    memoryArg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuUncached | nn::gfx::MemoryPoolProperty_GpuCached;
    memoryArg.m_Size = (m_VertexCount * 0x48 + 0xfff) & ~static_cast<size_t>(0xfff);
    GpuMemory* memory = new GpuMemory(gfxManager, memoryArg);
    gfxManager->addGpuMemory(memory);
    m_Memory = memory;
    initializeStates();

    m_Shader = std::make_shared<Shader>("ui", "prim");
    m_Shader->addOption("use_texture", m_UsesTexture);
    m_Shader->addOption("use_srgb", m_UseSrgb);
    m_Shader->selectProgram();
    nn::gfx::SamplerInfo samplerInfo = {};
    samplerInfo.SetDefault();
    samplerInfo.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
    samplerInfo.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
    samplerInfo.SetBorderColorType(nn::gfx::TextureBorderColorType_TransparentBlack);
    m_Sampler.Initialize(&gfxManager->m_Device, samplerInfo);
    m_SamplerSlot = m_Manager->registerSampler(&m_Sampler);
    m_Vertices.reserve(m_VertexCount);

    // Kept (possibly original): the branch weight decides which value is kept in a register.
    if (__builtin_expect(arg.m_HasMask, 1)) {
        s32 vertexCount = m_VertexCount;
        SceneObj* uiScene = ::g_Wld->m_GfxObj->getSceneObj();
        PrimMaskObj* mask = new PrimMaskObj(uiScene->m_Manager, uiScene, m_Name, vertexCount, this);
        uiScene->addModel(mask);
        m_Mask = mask;
    }
}

PrimObj::~PrimObj() {
    nn::gfx::Device* globalDevice = &g_Manager->m_Device;
    nn::gfx::Device* device = &m_Manager->m_Device;
    m_VertexState.m_State.Finalize(globalDevice);
    m_VertexBuffer.finalize();
    m_Memory->destroy();
    m_Sampler.Finalize(device);
}

/** Destroys the mask with the model. */
bool PrimObj::destroy() {
    if (m_Mask != nullptr) {
        m_Mask->destroy();
    }
    return ModelObj::destroy();
}

/** Adds one element that draws the model. */
bool PrimObj::collect(element::Manager& manager, CollectType type) const {
    element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
        const_cast<PrimObj*>(this)->draw(buffer);
    };
    element::ElementArg arg;
    arg.m_Name = m_Name;
    arg.m_CollectType = element::COLLECT_LAYER;
    arg.m_BlendType = element::BLEND_TYPE_TRANSLUCENT;
    arg.m_Depth = m_ElementDepth;
    manager.add(std::move(draw), arg);
    return true;
}

/** The colour of a vertex in rainbow mode: a hue that moves with the frame counter. */
static nn::util::Vector4fType RainbowColor(u32 counter) {
    f32 hue = static_cast<f32>((counter % 127) * 2) / 255.0f * 360.0f / 60.0f;
    s32 sector = static_cast<s32>(std::floor(hue));
    f32 frac = hue - static_cast<f32>(static_cast<s32>(std::floor(hue)));
    f32 down = (sector & 1) == 0 ? 1.0f - frac : frac;
    f32 up = 1.0f - down;
    f32 r = 1.0f;
    f32 g = up;
    f32 b = 0.0f;
    switch (sector - 1) {
    case 0:
        r = up;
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
        g = up;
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
        b = up;
        break;
    default:
        break;
    }
    nn::util::Vector4fType color;
    float32x4_t v = vdupq_n_f32(1.0f);
    v = vsetq_lane_f32(b, v, 2);
    v = vsetq_lane_f32(g, v, 1);
    v = vsetq_lane_f32(r, v, 0);
    color._v = v;
    return color;
}

/** The vertices drawn: at most m_VertexCount of m_Vertices. */
static s32 GetDrawnVertexCount(const PrimObj* obj) {
    s32 size = static_cast<s32>(obj->m_Vertices.size());
    return obj->m_VertexCount < size ? obj->m_VertexCount : size;
}

/** One vertex as the vertex buffer holds it (0x24 bytes). */
struct PrimVertex {
    nn::util::Float3 m_Position;  // 0x00
    nn::util::Float2 m_TexCoord;  // 0x0c
    nn::util::Float4 m_Color;     // 0x14
};

/** Writes the vertices to the vertex buffer. */
void PrimObj::calcWorld() {
    s32 count = GetDrawnVertexCount(this);
    PrimVertex* out = m_VertexBuffer.map<PrimVertex>();
    if (out == nullptr) {
        return;
    }
    u32 counter = sys::g_Counter;
    for (s32 i = 0; i < count; i++) {
        nn::util::Vector3fType pos = m_Vertices[i].m_Position;
        // FAKE: FAKE_KEEP_VECTOR has no effect; it keeps the four numbers together.
        FAKE_KEEP_VECTOR(pos._v);
        nn::util::VectorStore(&out->m_Position, pos);
        vst1_f32(&out->m_TexCoord.x, m_Vertices[i].m_TexCoord._v);
        nn::util::Vector4fType color = m_IsRainbow ? RainbowColor(counter + i * 2) : m_Vertices[i].m_Color;
        nn::util::VectorStore(&out->m_Color, color);
        out++;
    }
    m_VertexBuffer.m_Buffers[m_VertexBuffer.m_Current].m_Buffer.FlushMappedRange(0, m_VertexBuffer.m_Size);
    m_VertexBuffer.m_Buffers[m_VertexBuffer.m_Current].m_Buffer.Unmap();
}

/** Draws the vertices with the topology and line width set. */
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
    buffer.current().SetVertexState(&m_VertexState.m_State);
    buffer.current().SetLineWidth(m_LineWidth);
    buffer.current().Draw(static_cast<nn::gfx::PrimitiveTopology>(m_PrimitiveTopology), count, 0);
}

/** Adds a white vertex at `position` to m_Vertices. */
void PrimObj::addVertex(nn::util::Vector3fType position) {
    Vertex vertex;
    vertex.m_Position = position;
    vertex.m_TexCoord = nn::util::Vector2f::ConstantZero;
    vertex.m_Color = reinterpret_cast<const nn::util::Vector4fType&>(nn::util::Color4f::ConstantWhite);
    m_Vertices.emplace_back(vertex);
}

/**
 * Whether `point` is inside the triangle `a`, `b`, `c` with the edges `ab`, `bc`, `ca`: the three cross
 * products have one sign.
 */
static bool IsInsideTriangle(float32x4_t point, float32x4_t a, float32x4_t b, float32x4_t c, float32x4_t ab,
                             float32x4_t bc, float32x4_t ca) {
    float32x4_t ap = vsubq_f32(point, a);
    float32x4_t bp = vsubq_f32(point, b);
    float32x4_t cp = vsubq_f32(point, c);
    f32 abZ = nn::util::neon::VectorCross(ab, ap)[2];
    f32 bcZ = nn::util::neon::VectorCross(bc, bp)[2];
    f32 caZ = nn::util::neon::VectorCross(ca, cp)[2];
    return (abZ > 0.0f && bcZ > 0.0f && caZ > 0.0f) || (abZ < 0.0f && bcZ < 0.0f && caZ < 0.0f);
}

/**
 * Ear clipping: the vertices' positions without the first (the closing copy of the loop) are cut into
 * triangles, starting at the vertex farthest from the origin.
 */
void PrimObj::updateMask() {
    m_MaskTriangles.clear();
    std::vector<nn::util::Vector3fType> points;
    for (const Vertex& vertex : m_Vertices) {
        points.emplace_back(vertex.m_Position);
    }
    points.erase(points.begin());
    s32 apex = -1;
    s32 prev = -1;
    s32 next = -1;
    while (points.size() > 3) {
        s32 count = static_cast<s32>(points.size());
        if (apex < 0) {
            f32 best = 0.0f;
            for (s32 i = 0; i < count; i++) {
                f32 length = nn::util::neon::VectorLengthSquared(points[i]._v);
                if (best < length) {
                    best = length;
                    apex = i;
                }
            }
            prev = apex - 1;
            next = apex + 1;
            if (prev < 0) {
                prev = points.size() - 1;
            }
            if (next >= points.size()) {
                next = 0;
            }
        }
        const nn::util::Vector3fType& prevPoint = points[prev];
        const nn::util::Vector3fType& apexPoint = points[apex];
        const nn::util::Vector3fType& nextPoint = points[next];
        float32x4_t b = apexPoint._v;
        float32x4_t a = prevPoint._v;
        float32x4_t ab = vsubq_f32(b, a);
        float32x4_t c = nextPoint._v;
        float32x4_t bc = vsubq_f32(c, b);
        float32x4_t ca = vsubq_f32(a, c);
        bool isEar = true;
        for (s64 i = 0; i < points.size(); i++) {
            if (i != prev && i != apex && i != next &&
                IsInsideTriangle(points[i]._v, a, b, c, ab, bc, ca)) {
                isEar = false;
                break;
            }
        }
        if (!isEar) {
            float32x4_t normal = nn::util::neon::VectorCross(vsubq_f32(a, b), vsubq_f32(c, b));
            float32x4_t nextNormal;
            do {
                apex = apex + 1 < points.size() ? apex + 1 : 0;
                prev = apex - 1;
                next = apex + 1;
                if (prev < 0) {
                    prev = points.size() - 1;
                }
                if (next >= points.size()) {
                    next = 0;
                }
                float32x4_t na = points[prev]._v;
                float32x4_t nb = points[apex]._v;
                float32x4_t nc = points[next]._v;
                nextNormal = nn::util::neon::VectorCross(vsubq_f32(na, nb), vsubq_f32(nc, nb));
            } while (!(vget_lane_f32(nn::util::neon::VectorDot(normal, nextNormal), 0) >= 0.0f));
            continue;
        }
        Triangle triangle;
        triangle.m_Positions[0]._v = a;
        triangle.m_Positions[1]._v = b;
        triangle.m_Positions[2]._v = c;
        m_MaskTriangles.emplace_back(triangle);
        points.erase(points.begin() + apex);
        apex = -1;
    }
    if (!points.empty()) {
        Triangle triangle;
        triangle.m_Positions[0]._v = points[0]._v;
        triangle.m_Positions[1]._v = points[1]._v;
        triangle.m_Positions[2]._v = points[2]._v;
        m_MaskTriangles.emplace_back(triangle);
    }
}

PrimMaskObj::~PrimMaskObj() {
    m_VertexBuffer.finalize();
    m_VertexState.m_State.Finalize(&g_Manager->m_Device);
    m_Memory->destroy();
}

/** Writes the owner's mask triangles to the vertex buffer. */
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

/** Draws the triangles that the owner has collected for its mask. */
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
    buffer.current().SetVertexState(&m_VertexState.m_State);
    buffer.current().Draw(nn::gfx::PrimitiveTopology_TriangleList, count, 0);
}

/** Adds one stencil element of RENDER_CATEGORY_OTHERS_NO_DRAW for the scenes' own pass. */
bool PrimMaskObj::collect(element::Manager& manager, CollectType type) const {
    if (type == COLLECT_TYPE_DEFAULT) {
        element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
            const_cast<PrimMaskObj*>(this)->draw(buffer);
        };
        element::ElementArg arg;
        arg.m_Name = m_Name;
        arg.m_CollectType = element::COLLECT_DEFAULT;
        arg.m_BlendType = element::BLEND_TYPE_OPAQUE;
        arg.m_CullMode = ModelMaterial::CULL_NONE;
        arg.m_DepthMode = element::DEPTH_MODE_NO_TEST;
        arg.m_RenderCategory = RENDER_CATEGORY_OTHERS_NO_DRAW;
        manager.add(std::move(draw), arg);
    }
    return true;
}

}  // namespace models
}  // namespace gfx
