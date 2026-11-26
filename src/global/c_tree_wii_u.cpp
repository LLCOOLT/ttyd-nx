#include "global/c_tree_wii_u.h"

#include "global/c_collision_scene.h"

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
    out->_v = vcombine_f32(vld1_f32(reinterpret_cast<const f32*>(xy)), vcreate_f32(source.z));
}

// Copies a field byte by byte: the file's fields are not aligned.
template <class T>
static inline void ReadBytes(T* dst, const u8* src) {
    u8* out = reinterpret_cast<u8*>(dst);
    for (u32 i = 0; i < sizeof(T); i++) {
        out[i] = src[i];
    }
}

void CTreeWiiU::Load(const FileHeader* data) {
    if (data == nullptr || m_Root != nullptr || data->version != 0) {
        return;
    }
    u32 nodeCount = data->nodeCount;
    m_Dimension = data->dimension;
    m_Depth = data->depth;
    m_NodeCount = nodeCount;
    m_Range = data->range;
    m_IsOctree = m_Dimension > 2;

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
    const Node* cursor = nodes;
    const u32* faces = reinterpret_cast<const u32*>(src);
    if (m_Root == nullptr) {
        m_Root = new CTreeNode;
        s32 nodeIndex = 0;
        ReadNode(&cursor, m_Root, childCount, &nodeIndex);
        ReadFaces(&faces, m_Root, childCount);
    }
    delete[] nodes;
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

