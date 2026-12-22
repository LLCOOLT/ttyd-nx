#include "global/c_tree_wii_u.h"

#include "global/c_collision_scene.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "collision/dbg/debug_flag.h"
#include "fake.h"
#include "fs/crc32.h"
#include "mem/manager.h"
#include "nn/util/util_MathEst.h"

#include <string.h>

CCollisionSceneWiiU::~CCollisionSceneWiiU() {}

// 0x710021e8a8 (the deleting form is 0x710021e924)
CTreeWiiU::~CTreeWiiU() {
    if (m_Work != nullptr) {
        delete[] m_Work;
        m_Work = nullptr;
    }
}

CTreeNode::~CTreeNode() {}

CBasicData::~CBasicData() {
    if (m_Data != nullptr) {
        delete[] m_Data;
        m_Data = nullptr;
        m_Count = 0;
    }
}

CTreeOT::~CTreeOT() {
    if (m_Root != nullptr) {
        DeleteNode(m_Root);
        m_Root = nullptr;
    }
}

void CTreeOT::DeleteNode(CTreeNode* node) {
    if (node == nullptr) {
        return;
    }
    for (u32 i = 0; i < CTreeNode::CHILD_MAX; i++) {
        if (node->m_Children[i] != nullptr) {
            DeleteNode(node->m_Children[i]);
            node->m_Children[i] = nullptr;
        }
    }
    delete node;
    m_NodeCount--;
}

void CTreeWiiU::ReadFaces(const u32** cursor, CTreeNode* node, u32 childCount) {
    if (node == nullptr || node->m_Faces.m_Count == 0) {
        return;
    }
    if (*cursor != nullptr) {
        for (u32 i = 0; i < node->m_Faces.m_Count; i++) {
            if (*cursor != nullptr) {
                node->m_Faces.m_Data[i] = **cursor;
                (*cursor)++;
            }
        }
    }
    if (node->HasChild()) {
        size_t i = 0;
        do {
            if (node->m_Children[i] != nullptr) {
                ReadFaces(cursor, node->m_Children[i], childCount);
            }
            i++;
        } while (i != childCount);
    }
}


// nn::util::VectorLoad for a 3-vector: x and y as one pair, z with w = 0.
static inline void LoadVector(nn::util::Vector3fType* out, const CTreeWiiU::FileVector& source) {
    u32 xy[2] = {source.x, source.y};
    // FAKE: volatile 64-bit load keeps xy on the stack (stp + ldur d0) instead of SROA scalarizing it.
    out->_v = vcombine_f32(*reinterpret_cast<const volatile float32x2_t*>(xy), vcreate_f32(source.z));
}

// Copies a field byte by byte: the file's fields are not aligned.
template <class T>
static inline void ReadBytes(T* dst, const u8* src) {
    u8* out = reinterpret_cast<u8*>(dst);
    for (u32 i = 0; i < sizeof(T); i++) {
        out[i] = src[i];
    }
}

void* CTreeWiiU::Node::operator new[](size_t size) { return mem::g_Manager->Alloc(size, 0x10, 0); }

// 0x710021e384
void CTreeWiiU::Load(const FileHeader* data) {
    if (data == nullptr || m_Root != nullptr || data->version != 0) {
        return;
    }
    u32 nodeCount = data->nodeCount;
    u32 dimension = data->dimension;
    u32 depth = data->depth;
    f32 range = data->range;
    m_Dimension = dimension;
    m_Depth = depth;
    m_NodeCount = nodeCount;
    m_Range = range;
    m_IsOctree = dimension > 2;

    const FileNode* src = data->nodes;
    Node* nodes = nullptr;
    if (nodeCount != 0) {
        nodes = new Node[nodeCount];
        for (u32 i = 0; i < nodeCount; i++) {
            LoadVector(&nodes[i].center, src->center);
            ReadBytes(&nodes[i].size, &src->info[0]);
            ReadBytes(&nodes[i].word, &src->info[4]);
            ReadBytes(&nodes[i].childMask, &src->info[8]);
            ReadBytes(&nodes[i].faceCount, src->faceCount);
            src++;
        }
    }

    u32 childCount = m_IsOctree == 1 ? 8 : 4;
    {
        const Node* cursor = nodes;
        const u32* faces = reinterpret_cast<const u32*>(src);
        if (m_Root == nullptr) {
            m_Root = new CTreeNode;
            s32 nodeIndex = 0;
            ReadNode(&cursor, m_Root, childCount, &nodeIndex);
            ReadFaces(&faces, m_Root, childCount);
        }
    }
    if (nodes != nullptr) {
        delete[] nodes;
    }
}

void CTreeWiiU::ReadNode(const Node** cursor, CTreeNode* node, u32 childCount, s32* nodeIndex) {
    if (node == nullptr) {
        return;
    }
    node->m_Center = (*cursor)->center;
    node->m_Size = (*cursor)->size;
    u32 faceCount = (*cursor)->faceCount;
    if (faceCount != 0 && node->m_Faces.m_Count == 0) {
        node->m_Faces.m_Count = faceCount;
        node->m_Faces.m_Data = new u32[faceCount];
    }
    (*nodeIndex)++;
    u8 childMask = (*cursor)->childMask;
    size_t i = 0;
    do {
        if ((childMask >> i) & 1 && node->m_Children[i] == nullptr) {
            node->m_Children[i] = new CTreeNode;
            (*cursor)++;
            ReadNode(cursor, node->m_Children[i], childCount, nodeIndex);
        }
        i++;
    } while (i != childCount);
}


// ---- the scene's mesh grid ---------------------------------------------------------------------

// The cell coordinates of the box min..max in the grid `lists`: the high and low cell along the first
// axis, then along the second (x and y, z and y, or x and z by the grid's dimension), packed into one
// code. The second axis is read by index. Inlined in BuildFaceLists, GetCellIndex and GetEntries. The
// zero-size checks are `?:` (an `if` lets InstCombine sink the axis-B reads past the checks, but main
// reads them first), and the casts to bytes run maxA, minA, maxB, minB as in main.
static u32 CalcBoxCode(const CCollisionScene::FaceLists* lists, const math::Vec3& min, const math::Vec3& max) {
    math::Vec3 hi = max - lists->m_Min;
    math::Vec3 lo = min - lists->m_Min;
    f32 minA;
    f32 maxA;
    f32 sizeA;
    f32 sizeB;
    s32 axisB;
    if (lists->m_Dimension == 2) {
        maxA = hi.get_z();
        minA = lo.get_z();
        // FAKE (docs/FAKES.md): main reads the size with one `ldr q` and lane moves.
        float32x4_t size = lists->m_Size._v;
        FAKE_KEEP_VECTOR(size);
        sizeA = vgetq_lane_f32(size, 2);
        sizeB = vgetq_lane_f32(size, 1);
        axisB = 1;
    } else if (lists->m_Dimension == 1) {
        maxA = hi.get_x();
        minA = lo.get_x();
        sizeA = lists->m_Size.get_x();
        sizeB = lists->m_Size.get_y();
        axisB = 1;
    } else {
        maxA = hi.get_x();
        minA = lo.get_x();
        sizeA = lists->m_Size.get_x();
        sizeB = lists->m_Size.get_z();
        axisB = 2;
    }
    f32 maxB = hi._v[axisB];
    f32 minB = lo._v[axisB];
    sizeA = sizeA == 0.0f ? 0.01f : sizeA;
    sizeB = sizeB == 0.0f ? 0.01f : sizeB;
    f32 resolution = static_cast<f32>(static_cast<s32>(lists->m_Resolution));
    f32 last = resolution - 1.0f;
    f32 cellMaxA = std::fmin(std::fmax(maxA / sizeA * resolution, 0.0f), last);
    f32 cellMinA = std::fmin(std::fmax(minA / sizeA * resolution, 0.0f), last);
    f32 cellMaxB = std::fmin(std::fmax(maxB / sizeB * resolution, 0.0f), last);
    f32 cellMinB = std::fmin(std::fmax(minB / sizeB * resolution, 0.0f), last);
    u32 codeMaxA = static_cast<u8>(cellMaxA);
    u32 codeMinA = static_cast<u8>(cellMinA);
    u32 codeMaxB = static_cast<u8>(cellMaxB);
    u32 codeMinB = static_cast<u8>(cellMinB);
    return codeMinB << 24 | codeMaxB << 16 | codeMinA << 8 | codeMaxA;
}

// Not a function of its own in main: inlined at link time into CollisionMap::ObjTree::entry. Kept in
// this unit, the code's stack slot never escapes in entry's own unit, so entry's free of the old
// cell buffer stays a tail call as in main.
s32 CCollisionScene::FaceLists::GetCellIndex(const math::Vec3& min, const math::Vec3& max) const {
    u32 code = CalcBoxCode(this, min, max);
    return GetCellIndex(reinterpret_cast<const u8*>(&code));
}

// 0x710021c820
void CCollisionScene::BuildFaceLists() {
    if (m_FaceLists == nullptr) {
        return;
    }
    for (FaceLists::List& list : m_FaceLists->m_Lists) {
        list.clear();
    }
    FaceLists* lists = m_FaceLists;
    u32 count = GetMeshCount();
    for (u32 i = 0; i < count; i++) {
        CMeshWiiU* mesh = GetMesh(i);
        if (mesh->m_Disabled) {
            continue;
        }
        math::Vec3 min;
        math::Vec3 max;
        if (!mesh->m_IsTransformed) {
            min = mesh->m_Min;
            max = mesh->m_Max;
        } else {
            // FAKE: main reads the center with one `ldr q` and lane moves (not three scalar
            // loads), and the radius after it.
            float32x4_t center = mesh->m_WorldCenter._v;
            FAKE_KEEP_VECTOR(center);
            f32 radius = mesh->m_Radius;
            max = math::Vec3(center[0] + radius, center[1] + radius, center[2] + radius);
            min = math::Vec3(center[0] - radius, center[1] - radius, center[2] - radius);
        }
        if (mesh->m_IsScaled) {
            max *= mesh->m_Scale;
            min *= mesh->m_Scale;
        }
        math::Vec3 hi = max + mesh->m_Origin;
        math::Vec3 lo = min + mesh->m_Origin;
        u32 code = CalcBoxCode(lists, lo, hi);
        s32 cell = lists->GetCellIndex(reinterpret_cast<const u8*>(&code));
        lists->m_Lists[cell].push_back(i);
    }
}

// 0x710021db28
CCollisionScene::FaceLists::List CCollisionScene::FaceLists::GetEntries(const math::Vec3& min,
                                                                        const math::Vec3& max) const {
    u32 code = CalcBoxCode(this, min, max);
    Cell cell = GetCell(reinterpret_cast<const u8*>(&code));
    List entries;
    entries.reserve(0x400);
    // The cell and every cell above it, from the deepest level up.
    for (s32 up = cell.m_Level, index = cell.m_Index; up > 0;) {
        up--;
        index >>= 2;
        const List& list = m_Lists[((1 << (up * 2)) - 1) / 3 + index];
        for (u32 face : list) {
            entries.push_back(face);
        }
    }
    // The cell itself.
    {
        const List& list = m_Lists[((1 << (cell.m_Level * 2)) - 1) / 3 + cell.m_Index];
        for (u32 face : list) {
            entries.push_back(face);
        }
    }
    // The cells below it, down to the deepest level.
    s32 start = cell.m_Index;
    s32 level = cell.m_Level;
    if (level < static_cast<s32>(m_Depth)) {
        s32 end = start + 1;
        do {
            start <<= 2;
            level++;
            end <<= 2;
            s32 base = ((1 << (level * 2)) - 1) / 3;
            for (s32 i = start; i < end; i++) {
                const List& list = m_Lists[base + i];
                for (u32 face : list) {
                    entries.push_back(face);
                }
            }
        } while (level < static_cast<s32>(m_Depth));
    }
    return entries;
}

// ---- the debug settings ------------------------------------------------------------------------

// FAKE: nn::util::CosEst written out with `y` hidden from the debug info (docs/FAKES.md): its
// DBG_VALUEs keep the A57 FP load balancing from choosing main's registers in the constructor.
__attribute__((always_inline)) static inline f32 DebugCosEst(f32 radian) {
    f32 sign;
    f32 x = nn::util::detail::ReduceRadian(&sign, radian);
    f32 x2 = x * x;
    __attribute__((nodebug)) f32 y = nn::util::detail::CosCoefficients[0];
    y = nn::util::detail::CosCoefficients[1] - y * x2;
    y = x2 * y - nn::util::detail::CosCoefficients[2];
    y = nn::util::detail::CosCoefficients[3] + x2 * y;
    y = x2 * y - nn::util::detail::CosCoefficients[4];
    y = x2 * y + 1.0f;
    return sign * y;
}

// 0x710021ed30: the static initialiser constructs it.
// The body writes many settings again with their default values, in two runs around the cosines.
// The order comes from main's code: it sets the store merging, the schedule and the registers.
collision::dbg::DebugFlag::DebugFlag() {
    m_198 = 4.0f;
    m_190 = 0.3f;
    m_194 = 0.9f;
    m_19c = 0.45f;
    m_1d4 = 55.0f;
    m_0d9 = true;
    m_0bc = true;
    m_0ec = 3.0f;
    m_0e8 = 1.5f;
    m_121 = false;
    m_122 = true;
    m_HammerHeightScale = 0.5f;
    m_1bc = true;
    m_0c8 = 60.0f;
    m_0e0 = 56.0f;
    m_1d0 = 125.0f;
    m_0b8 = 114.0f;
    m_084 = DebugCosEst(nn::util::DegreeToRadian(m_1d4));
    m_088 = DebugCosEst(nn::util::DegreeToRadian(m_0e0));
    m_08c = DebugCosEst(nn::util::DegreeToRadian(m_0b8));
    m_090 = DebugCosEst(nn::util::DegreeToRadian(m_31c));
    m_IceSpeedCurve = 0;
    m_124 = 0.01f;
    m_18c = true;
    m_1b8 = 40.0f;
    m_SlideInertia = 0.038f;
    m_138 = 1.0f;
    m_IceSpeedFrameScale = 6.0f;
    m_188 = 0.25f;
    m_123 = false;
    m_SlideFriction = 6.0f;
    m_SlideFrictionFast = 14.0f;
    m_174 = 3;
    m_SlideFastSpeed = 0.1f;
    m_MoveHistoryMax = 6;
    m_184 = 30.0f;
    m_12c = 0.4f;
    m_160 = 0.05f;
    m_128 = true;
    m_165 = true;
    m_11c = -1.0f;
    m_0e5 = false;
    m_0e6 = false;
    m_0dd = false;
    m_0da = true;
    m_0db = true;
    m_0d8 = false;
    m_0b4 = true;
    m_0cc = false;
    m_0cd = false;
    m_0d0 = 0;
    m_0d4 = 1.25f;
    m_0f4 = 4;
    m_0f8 = 3.0f;
}

collision::dbg::DebugFlag collision::dbg::g_DebugFlag;

// 0x710021ed18
const char* collision::dbg::DebugFlag::GetName() const {
    return "";
}

// 0x710021ed24
const char* collision::dbg::DebugFlag::GetGroup() const {
    return "";
}

// The bounds the loader keeps of every face of the scene's mesh (CCollisionScene::m_FaceWork).
struct FaceBounds {
    f32 m_Min[4];
    f32 m_Max[4];
};

// The little-endian word at `cursor` (unaligned).
// 0x710021cbe4
// TODO: not byte-identical (3488 bytes of 3692): the original keeps the version word as four
// separate byte values and rebuilds the part count from them at each use, builds the per-face
// bounds with vector selects, and calls the model's slots through its vtable.
void CCollisionSceneWiiU::Load(const void* data) {
    if (m_Parts.m_NameOffsets != nullptr) {
        return;
    }
    CCollisionReader reader;
    reader.m_Start = static_cast<const u8*>(data);
    reader.m_Cursor = static_cast<const u8*>(data);
    m_ShapeData.Load(&reader);

    // The parts: a version (0x10001 or 0x10002) and the count, or the count alone. The Wii U
    // files of the version 0x10002 keep each part's collision kinds as a 64-bit mask (the first
    // word is its low half), the older ones as 32 bits.
    u32 version;
    reader.Read(&version);
    u32 count = version;
    if (count == 0x2000100 || count == 0x1000100) {
        m_Marked = true;
        version = 0;
    } else if (count - 0x10001 < 2) {
        reader.Read(&count);
    } else {
        version = 0;
    }
    m_Parts.m_Count = count;
    m_Parts.m_NameOffsets = static_cast<u32*>(mem::g_Manager->Alloc(count * sizeof(u32), 0x10, 0));
    m_Parts.m_FaceStarts = static_cast<u32*>(mem::g_Manager->Alloc((count + 1) * sizeof(u32), 0x10, 0));
    m_Parts.m_FaceStarts[count] = 0;
    m_Parts.m_Words = static_cast<u32*>(mem::g_Manager->Alloc(count * sizeof(u32), 0x10, 0));
    m_Parts.m_Attributes = static_cast<u64*>(mem::g_Manager->Alloc(count * sizeof(u64), 0x10, 0));
    m_Parts.m_Flags = static_cast<u32*>(mem::g_Manager->Alloc(count * sizeof(u32), 0x10, 0));
    m_Parts.m_Disabled = static_cast<u32*>(mem::g_Manager->Alloc(count * sizeof(u32), 0x10, 0));
    m_Parts.m_Groups = static_cast<u16*>(mem::g_Manager->Alloc(count * sizeof(u16), 0x10, 0));
    for (u32 i = 0; i < count; i++) {
        reader.Read(&m_Parts.m_NameOffsets[i]);
    }
    for (u32 i = 0; i < count; i++) {
        reader.Read(&m_Parts.m_FaceStarts[i]);
    }
    for (u32 i = 0; i < count; i++) {
        reader.Read(&m_Parts.m_Words[i]);
    }

    // Version 0x10002 keeps the attributes as u64; the others as u32.
    if (version == 0x10002) {
        for (u32 i = 0; i < count; i++) {
            reader.Read(&m_Parts.m_Attributes[i]);
        }
    } else {
        u32* attributes = static_cast<u32*>(mem::g_Manager->Alloc(count * sizeof(u32), 0x10, 0));
        for (u32 i = 0; i < count; i++) {
            reader.Read(&attributes[i]);
        }
        for (u32 i = 0; i < count; i++) {
            m_Parts.m_Attributes[i] = attributes[i];
        }
        mem::g_Manager->Free(attributes);
    }

    // The flag words of the parts (the surface material in the version 0x10002 files): read as
    // they come, through a temporary array in 0x10001, and cleared in the older files.
    if (version == 0x10001) {
        u32* flags = static_cast<u32*>(mem::g_Manager->Alloc(count * sizeof(u32), 0x10, 0));
        for (u32 i = 0; i < count; i++) {
            reader.Read(&flags[i]);
        }
        for (u32 i = 0; i < count; i++) {
            m_Parts.m_Flags[i] = flags[i];
        }
        mem::g_Manager->Free(flags);
    } else if (version == 0x10002) {
        for (u32 i = 0; i < count; i++) {
            reader.Read(&m_Parts.m_Flags[i]);
        }
    } else {
        memset(m_Parts.m_Flags, 0, count * sizeof(u32));
    }
    for (u32 i = 0; i < count; i++) {
        reader.Read(&m_Parts.m_Disabled[i]);
    }
    for (u32 i = 0; i < count; i++) {
        reader.Read(&m_Parts.m_Groups[i]);
    }

    // The pool of the parts' names.
    reader.Read(&m_Parts.m_NamePoolSize);
    u32 poolSize = m_Parts.m_NamePoolSize;
    m_Parts.m_NamePool = static_cast<char*>(mem::g_Manager->Alloc(poolSize, 0x10, 0));
    for (u32 i = 0; i < poolSize; i++) {
        reader.Read(&m_Parts.m_NamePool[i]);
    }

    // The collision group table.
    reader.Read(&m_GroupNodeCount);
    if (m_GroupNodeCount == 0) {
        m_GroupNodes = nullptr;
    } else {
        m_GroupNodes = static_cast<GroupNode*>(mem::g_Manager->Alloc(m_GroupNodeCount * sizeof(GroupNode), 0x10, 0));
        for (u32 i = 0; i < m_GroupNodeCount; i++) {
            reader.Read(&m_GroupNodes[i]);
        }
    }

    // The scene's mesh, then the model's: a header of 0x24 bytes with the mesh count at 8.
    m_Mesh.Load(&reader);
    m_Parts.m_FaceStarts[count] = m_Mesh.m_FaceCount;
    reader.Skip(8);
    u32 meshCount;
    reader.Read(&meshCount);
    reader.Skip(0x24 - 0xc);
    // Through a pointer: main calls the model's and its meshes' methods through their vtables.
    CModelWiiU* model = &m_Model;
    model->Allocate(meshCount);
    for (u32 i = 0; i < model->m_MeshCount; i++) {
        model->m_Meshes[i].Load(&reader);
    }
    model->CalcCounts();

    // One word per part, cleared through the member (main rereads it for every store).
    m_FaceInfo = static_cast<u8*>(mem::g_Manager->Alloc(count * sizeof(u32), 0x10, 0));
    for (u32 i = 0; i < count; i++) {
        reinterpret_cast<u32*>(m_FaceInfo)[i] = 0;
    }

    // The part of every face, and the bounds of every face.
    u32 faceCount = m_Mesh.m_FaceCount;
    if (faceCount == 0) {
        m_FaceWork = nullptr;
    } else {
        u16* words = static_cast<u16*>(mem::g_Manager->Alloc(faceCount * sizeof(u16), 0x10, 0));
        if (m_Parts.m_Count < 2) {
            memset(words, 0, faceCount * sizeof(u16));
        } else {
            u32 part = 0;
            for (u32 face = 0; face < faceCount; face++) {
                while (part < m_Parts.m_Count - 1 && m_Parts.m_FaceStarts[part + 1] <= face) {
                    part++;
                }
                words[face] = part;
            }
        }
        m_FaceWords = words;

        FaceBounds* bounds = static_cast<FaceBounds*>(mem::g_Manager->Alloc(faceCount * sizeof(FaceBounds), 0x10, 0));
        memset(bounds, 0, faceCount * sizeof(FaceBounds));
        for (u32 face = 0; face < faceCount; face++) {
            const CMeshT::Face& source = m_Mesh.m_Faces[face];
            const CMeshT::Vertex& a = m_Mesh.m_Vertices[source.m_Indices[0]];
            const CMeshT::Vertex& b = m_Mesh.m_Vertices[source.m_Indices[1]];
            const CMeshT::Vertex& c = m_Mesh.m_Vertices[source.m_Indices[2]];
            for (u32 axis = 0; axis < 3; axis++) {
                bounds[face].m_Min[axis] = std::min(std::min(a.m_Pos[axis], b.m_Pos[axis]), c.m_Pos[axis]);
                bounds[face].m_Max[axis] = std::max(std::max(a.m_Pos[axis], b.m_Pos[axis]), c.m_Pos[axis]);
            }
        }
        m_FaceWork = reinterpret_cast<u8*>(bounds);
    }

    // The CRC-32 of every group node's name.
    m_Buffer.resize(m_GroupNodeCount);
    for (u32 i = 0; i < m_GroupNodeCount; i++) {
        const char* name = GetGroupName(m_GroupNodes[i], true);
        if (name != nullptr) {
            m_Buffer[i] = crc32(0, name, strlen(name));
        }
    }
}
