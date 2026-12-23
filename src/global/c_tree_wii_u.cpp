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

/** Deletes `node` and everything below it. */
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

/** Fills the face lists of `node` and its children. */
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


/** nn::util::VectorLoad for a 3-vector: x and y as one pair, z with w = 0. */
static inline void LoadVector(nn::util::Vector3fType* out, const CTreeWiiU::FileVector& source) {
    u32 xy[2] = {source.x, source.y};
    // FAKE: volatile 64-bit load keeps xy on the stack (stp + ldur d0) instead of SROA scalarizing it.
    out->_v = vcombine_f32(*reinterpret_cast<const volatile float32x2_t*>(xy), vcreate_f32(source.z));
}

/** Copies a field byte by byte: the file's fields are not aligned. */
template <class T>
static inline void ReadBytes(T* dst, const u8* src) {
    u8* out = reinterpret_cast<u8*>(dst);
    for (u32 i = 0; i < sizeof(T); i++) {
        out[i] = src[i];
    }
}

void* CTreeWiiU::Node::operator new[](size_t size) { return mem::g_Manager->Alloc(size, 0x10, 0); }

/** Builds the tree from the collision file's tree block. */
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

/** Fills `node` and its children from consecutive file nodes. */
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

/**
 * The cell coordinates of the box min..max in the grid `lists`: the high and low cell along the first
 * axis, then along the second (x and y, z and y, or x and z by the grid's dimension), packed into one
 * code. The second axis is read by index. The zero-size checks are `?:`, and the casts to bytes run
 * maxA, minA, maxB, minB.
 */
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
        // FAKE: main reads the size with one `ldr q` and lane moves.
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

/** The cell index of the box from `min` to `max`. */
s32 CCollisionScene::FaceLists::GetCellIndex(const math::Vec3& min, const math::Vec3& max) const {
    u32 code = CalcBoxCode(this, min, max);
    return GetCellIndex(reinterpret_cast<const u8*>(&code));
}

/** Files every mesh of the model in the cell of its bounds. */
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
            // FAKE: main reads the center with one `ldr q` and lane moves (not three scalar loads), and the
            // radius after it.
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

/** The meshes of every cell the box from `min` to `max` touches. */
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

// FAKE: nn::util::CosEst written out with `y` hidden from the debug info: its DBG_VALUEs keep the A57 FP load
// balancing from choosing main's registers in the constructor.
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

/**
 * The static initialiser constructs it. The body writes many settings again with their default values,
 * in two runs around the cosines.
 */
collision::dbg::DebugFlag::DebugFlag() {
    m_StepGrowTime = 4.0f;
    m_StepScaleMin = 0.3f;
    m_StepScaleMax = 0.9f;
    m_StepBottom = 0.45f;
    m_SlopeAngleMin = 55.0f;
    m_UseMeshGrid = true;
    reserved_bc = true;
    m_HammerGrassRadius = 3.0f;
    m_HammerCrushRadius = 1.5f;
    reserved_121 = false;
    reserved_122 = true;
    m_HammerHeightScale = 0.5f;
    m_UpdateMeshSphere = true;
    reserved_c8 = 60.0f;
    m_WalkFloorAngle = 56.0f;
    m_SlopeAngleMax = 125.0f;
    m_UpperFaceAngle = 114.0f;
    m_FloorNormalY = DebugCosEst(nn::util::DegreeToRadian(m_SlopeAngleMin));
    m_WalkFloorNormalY = DebugCosEst(nn::util::DegreeToRadian(m_WalkFloorAngle));
    m_UpperFaceNormalY = DebugCosEst(nn::util::DegreeToRadian(m_UpperFaceAngle));
    m_WallMinNormalY = DebugCosEst(nn::util::DegreeToRadian(m_WallMinAngle));
    m_IceSpeedCurve = 0;
    reserved_124 = 0.01f;
    reserved_18c = true;
    reserved_1b8 = 40.0f;
    m_SlideInertia = 0.038f;
    m_HammerHitMargin = 1.0f;
    m_IceSpeedFrameScale = 6.0f;
    reserved_188 = 0.25f;
    reserved_123 = false;
    m_SlideFriction = 6.0f;
    m_SlideFrictionFast = 14.0f;
    m_SlideHistoryMax = 3;
    m_SlideFastSpeed = 0.1f;
    m_MoveHistoryMax = 6;
    reserved_184 = 30.0f;
    reserved_12c = 0.4f;
    m_FloorSlopeTolerance = 0.05f;
    reserved_128 = true;
    m_FollowMovingGround = true;
    reserved_11c = -1.0f;
    reserved_e5 = false;
    reserved_e6 = false;
    reserved_dd = false;
    m_EnemyHammerCollide = true;
    reserved_db = true;
    reserved_d8 = false;
    m_NoFloorOffset = true;
    reserved_cc = false;
    reserved_cd = false;
    reserved_d0 = 0;
    reserved_d4 = 1.25f;
    m_HammerDamageTime = 4;
    m_HammerDamageDiameter = 3.0f;
}

collision::dbg::DebugFlag collision::dbg::g_DebugFlag;

/** The names for the debug menu; both are empty. */
const char* collision::dbg::DebugFlag::GetName() const {
    return "";
}

/** The debug menu group the flags are listed in: none. */
const char* collision::dbg::DebugFlag::GetGroup() const {
    return "";
}

/** The bounds the loader keeps of every face of the scene's mesh (CCollisionScene::m_FaceWork). */
struct FaceBounds {
    math::Vec3 m_Min;
    math::Vec3 m_Max;
};

/** Lowers the corner `min` / raises the corner `max` of a box to hold `pos`. */
static inline void ExtendMin(math::Vec3* min, const math::Vec3& pos) {
    min->set_x((min->get_x() > pos.get_x() ? pos : *min).get_x());
    min->set_y((min->get_y() > pos.get_y() ? pos : *min).get_y());
    min->set_z((min->get_z() > pos.get_z() ? pos : *min).get_z());
}
static inline void ExtendMax(math::Vec3* max, const math::Vec3& pos) {
    max->set_x((max->get_x() < pos.get_x() ? pos : *max).get_x());
    max->set_y((max->get_y() < pos.get_y() ? pos : *max).get_y());
    max->set_z((max->get_z() < pos.get_z() ? pos : *max).get_z());
}

/** A little-endian word of the file, kept as its bytes. */
struct FileWord {
    u8 m_Bytes[4];

    // FAKE: the annotations keep main's or-tree, ((b3 << 24 | b2 << 16) | b1 << 8) | b0 (lsl, bfi, bfi, orr), and one
    // tree per use (as CMeshWiiU::Load's version).
    u32 Get() const {
        u32 hi = __builtin_annotation(
            (static_cast<u32>(m_Bytes[3]) << 24) | (static_cast<u32>(m_Bytes[2]) << 16), "fake");
        return __builtin_annotation(hi | (static_cast<u32>(m_Bytes[1]) << 8), "fake") | static_cast<u32>(m_Bytes[0]);
    }

    // FAKE: the same value with the partial results hidden (the masks change nothing): it lengthens the live
    // range of byte 3 by two instructions, so that it is spilled before byte 2, as in main.
    u32 GetVersion() const {
        u32 value = static_cast<u32>(m_Bytes[2]) << 16;
        FAKE_VALUE(value);
        value = (value & 0xffffff) | (static_cast<u32>(m_Bytes[3]) << 24);
        FAKE_VALUE(value);
        value = (value & 0xffff00ff) | (static_cast<u32>(m_Bytes[1]) << 8);
        return value | m_Bytes[0];
    }
};

/** Reads `count` values into `values`. */
template <typename T>
static inline void ReadArray(CCollisionReader& reader, T* values, u64 count) {
    for (u64 i = 0; i < count; i++) {
        reader.Read(&values[i]);
    }
}

/** ReadArray for a count that is not 0. */
template <typename T>
static inline void ReadItems(CCollisionReader& reader, T* values, u64 count) {
    u64 i = 0;
    do {
        reader.Read(&values[i]);
        i++;
    } while (i != count);
}

/** Memory for `count` values of type T. */
template <typename T>
static inline T* AllocArray(u64 count) {
    return static_cast<T*>(mem::g_Manager->Alloc(count * sizeof(T), 0x10, 0));
}

/** The part of every face: the last one whose first face is not after it. */
static inline void FindFaceParts(u16* words, u32 faceCount, const u32* starts, u32 parts) {
    if (parts < 2) {
        memset(words, 0, faceCount * sizeof(u16));
        return;
    }
    u32 part = 0;
    for (u32 face = 0; face < faceCount; face++) {
        u32 last = parts - 1;
        for (u32 next = part; next < parts - 1; next++) {
            if (starts[next + 1] > face) {
                last = next;
                break;
            }
        }
        part = last;
        words[face] = part;
    }
}

/** Whether the box of the scene's face `face` meets the box from `min` to `max` in x and z. */
bool CCollisionScene::IsFaceNear(u32 face, const math::Vec3& min, const math::Vec3& max) const {
    const FaceBox& box = m_FaceBoxes[face];
    if (box.m_Min.get_x() > max.get_x() || min.get_x() > box.m_Max.get_x() || box.m_Min.get_z() > max.get_z() ||
        min.get_z() > box.m_Max.get_z()) {
        return false;
    }
    return true;
}

/** The lowest and highest point of the scene's face `face`, moved up with its part `part`. */
f32 CCollisionScene::GetFaceBottom(u32 part, u32 face) const {
    return m_PartOffsetY[part] + reinterpret_cast<const nn::util::Float3&>(m_FaceBoxes[face].m_Min).y;
}

/** The height of the highest point of a face of part `part`. */
f32 CCollisionScene::GetFaceTop(u32 part, u32 face) const {
    return m_PartOffsetY[part] + m_FaceBoxes[face].m_Max.get_y();
}

/** Reads the scene from the collision file. */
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
    FileWord partCount;
    reader.Read(&partCount);
    FileWord version = partCount;
    u32 count = partCount.Get();
    if (count == 0x2000100 || count == 0x1000100) {
        m_Marked = true;
        version = {};
    } else if (count - 0x10001 < 2) {
        reader.Read(&partCount);
        count = partCount.Get();
    } else {
        version = {};
    }
    m_Parts.m_Count = count;
    u32* nameOffsets = AllocArray<u32>(count);
    m_Parts.m_NameOffsets = nameOffsets;
    m_Parts.m_FaceStarts = AllocArray<u32>(count + 1);
    m_Parts.m_FaceStarts[count] = 0;
    m_Parts.m_Words = AllocArray<u32>(count);
    m_Parts.m_Attributes = AllocArray<u64>(count);
    m_Parts.m_Flags = AllocArray<u32>(count);
    m_Parts.m_Disabled = AllocArray<u32>(count);
    m_Parts.m_Groups = AllocArray<u16>(count);
    if (count != 0) {
        ReadArray(reader, nameOffsets, count);
        count = partCount.Get();
        ReadArray(reader, m_Parts.m_FaceStarts, count);
        ReadArray(reader, m_Parts.m_Words, count);
    }

    // Version 0x10002 keeps the attributes as u64; the others as u32.
    u32 kind = version.GetVersion();
    u64 total;
    if (kind == 0x10002) {
        u64* masks = m_Parts.m_Attributes;
        u64 words = partCount.Get();
        // FAKE: main tests the low word and leaves for the names at once (no parts, nothing to read).
        FAKE_VALUE(words);
        if (static_cast<u32>(words) == 0) {
            goto noParts;
        }
        ReadItems(reader, masks, words);
    } else {
        count = partCount.Get();
        u32* attributes = AllocArray<u32>(count);
        ReadArray(reader, attributes, count);
        for (u32 i = 0; i < count; i++) {
            m_Parts.m_Attributes[i] = attributes[i];
        }
        delete[] attributes;
    }

    // The flag words of the parts (the surface material in the version 0x10002 files): read as they
    // come, through a temporary array in 0x10001, and cleared in the older files.
    // FAKE: the version test below is made again after the attributes, as in main (jump threading joins the
    // two otherwise).
    FAKE_VALUE(kind);
    if (kind != 0x10001) {
        if (kind == 0x10002) {
            count = partCount.Get();
            ReadArray(reader, m_Parts.m_Flags, count);
            total = count;
        } else {
            count = partCount.Get();
            total = 0;
            if (count != 0) {
                total = count;
                memset(m_Parts.m_Flags, 0, total * sizeof(u32));
            }
        }
    } else {
        count = partCount.Get();
        u32* flags = AllocArray<u32>(count);
        ReadArray(reader, flags, count);
        for (u32 i = 0; i < count; i++) {
            m_Parts.m_Flags[i] = flags[i];
        }
        delete[] flags;
        // FAKE: keeps one copy of the release (jump threading makes a second for no parts).
        FAKE_BARRIER();
        total = count;
    }
    if (count != 0) {
        ReadItems(reader, m_Parts.m_Disabled, total);
        ReadItems(reader, m_Parts.m_Groups, total);
    }

noParts:
    // The pool of the parts' names.
    reader.Read(&m_Parts.m_NamePoolSize);
    u32 poolSize = m_Parts.m_NamePoolSize;
    char* names = AllocArray<char>(poolSize);
    m_Parts.m_NamePool = names;
    ReadArray(reader, names, poolSize);

    // The collision group table.
    reader.Read(&m_GroupNodeCount);
    if (m_GroupNodeCount == 0) {
        m_GroupNodes = nullptr;
    } else {
        u32 nodeCount = m_GroupNodeCount;
        GroupNode* nodes = AllocArray<GroupNode>(nodeCount);
        m_GroupNodes = nodes;
        ReadArray(reader, nodes, nodeCount);
    }

    // The scene's mesh, then the model's: a header of 0x24 bytes with the mesh count at 8.
    m_Mesh.Load(&reader);
    m_Parts.m_FaceStarts[count = partCount.Get()] = m_Mesh.m_FaceCount;
    reader.Skip(8);
    u32 meshCount;
    reader.Read(&meshCount);
    reader.Skip(0x24 - 0xc);
    CModelWiiU* model = &m_Model;
    model->Allocate(meshCount);
    for (u32 i = 0; i < model->m_MeshCount; i++) {
        model->m_Meshes[i].Load(&reader);
    }
    model->CalcCounts();

    m_FaceInfo = static_cast<u8*>(mem::g_Manager->Alloc(count * sizeof(u32), 0x10, 0));
    for (u32 i = 0; i < count; i++) {
        reinterpret_cast<u32*>(m_FaceInfo)[i] = 0;
    }

    // The part of every face, and the bounds of every face.
    u32 faceCount = m_Mesh.m_FaceCount;
    if (faceCount == 0) {
        m_FaceWork = nullptr;
        // FAKE: keeps the store of m_FaceWork in each arm.
        FAKE_BARRIER();
    } else {
        u16* words = static_cast<u16*>(mem::g_Manager->Alloc(faceCount * sizeof(u16), 0x10, 0));
        u32 parts = m_Parts.m_Count;
        FindFaceParts(words, faceCount, m_Parts.m_FaceStarts, parts);
        m_FaceWords = words;

        FaceBounds* bounds = static_cast<FaceBounds*>(mem::g_Manager->Alloc(faceCount * sizeof(FaceBounds), 0x10, 0));
        memset(bounds, 0, faceCount * sizeof(FaceBounds));
        const CMeshT::Face* faces = m_Mesh.m_Faces;
        const CMeshT::Vertex* vertices = m_Mesh.m_Vertices;
        for (u64 face = 0; face != faceCount; face++) {
            const CMeshT::Face& source = faces[face];
            const math::Vec3& a = *reinterpret_cast<const math::Vec3*>(vertices[source.m_Indices[0]].m_Pos);
            const math::Vec3& b = *reinterpret_cast<const math::Vec3*>(vertices[source.m_Indices[1]].m_Pos);
            const math::Vec3& c = *reinterpret_cast<const math::Vec3*>(vertices[source.m_Indices[2]].m_Pos);
            math::Vec3 min;
            math::Vec3 max;
            min = a;
            max = a;
            ExtendMin(&min, b);
            ExtendMin(&min, c);
            ExtendMax(&max, b);
            ExtendMax(&max, c);
            bounds[face].m_Min = min;
            // FAKE: main clears the w lane of the minimum once more.
            bounds[face].m_Min = bounds[face].m_Min;
            bounds[face].m_Max = max;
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
