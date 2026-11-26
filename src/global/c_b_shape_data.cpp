// CBShapeData, the bounding shapes of the collision data (0x7100208958-0x710020a684).

#include "global/c_b_shape_data.h"

#include "global/c_collision_scene.h"

CBShapeData* CBShapeDataWiiU::GetDefault() {
    static CBShapeDataWiiU s_Default;
    return &s_Default;
}

CBShapeData::~CBShapeData() {
    m_Obbs.Free();
    m_Aabbs.Free();
    m_Hulls.Free();
    delete[] m_NameOffsets;
    delete[] m_Attributes;
    delete[] m_Groups;
    m_NamePoolSize = 0;
    delete[] m_NamePool;
}

ConvexHull::~ConvexHull() {
    delete[] m_Planes;
    delete[] m_Points;
    m_Planes = nullptr;
    m_Points = nullptr;
}

void SetDisableMeshCollision(const char* name, CCollisionScene* scene, bool disable, bool withGroup) {
    u16* group;
    s32 index = scene->m_Parts.Find(name);
    if (index >= 0) {
        scene->m_Parts.m_Disabled[index] = disable;
        group = &scene->m_Parts.m_Groups[index];
    } else if ((index = scene->FindMesh(name)) >= 0) {
        scene->GetMesh(index)->m_Disabled = disable;
        if (index >= (s32)scene->m_Model.m_MeshCount) {
            return;
        }
        group = &scene->GetMesh(index)->m_Group;
    } else {
        CBShapeData& data = scene->m_ShapeData;
        if (data.m_NameOffsets == nullptr) {
            return;
        }
        if ((index = data.FindAabb(name)) >= 0) {
            data.m_Aabbs.SetDisable(index, disable);
        } else if ((index = data.FindObb(name)) >= 0) {
            data.m_Obbs.SetDisable(index, disable);
        } else if ((index = data.FindHull(name)) >= 0) {
            data.m_Hulls.SetDisable(index, disable);
        } else {
            return;
        }
        group = &data.m_Groups[index];
    }
    if (!withGroup) {
        return;
    }
    for (u32 node = 0; node < scene->m_GroupNodeCount; node++) {
        if (scene->m_GroupNodes[node].m_Group != *group) {
            continue;
        }
        u32 count = scene->m_GroupNodes[node].m_MemberCount;
        for (u32 i = 0; i < count; i++) {
            u32 member = node + i + 1;
            u16 id = scene->m_GroupNodes[member].m_Group;
            s32 found;
            if ((found = scene->m_Parts.FindGroup(id)) >= 0) {
                scene->m_Parts.m_Disabled[found] = disable;
            } else if ((found = scene->FindMeshGroup(id)) >= 0) {
                scene->GetMesh(found)->m_Disabled = disable;
            } else {
                CBShapeData& data = scene->m_ShapeData;
                if (data.m_Groups != nullptr) {
                    if ((found = data.FindAabbGroup(id)) >= 0) {
                        data.m_Aabbs.SetDisable(found, disable);
                    } else if ((found = data.FindObbGroup(id)) >= 0) {
                        data.m_Obbs.SetDisable(found, disable);
                    } else if ((found = data.FindHullGroup(id)) >= 0) {
                        data.m_Hulls.SetDisable(found, disable);
                    }
                }
            }
            count += scene->m_GroupNodes[member].m_MemberCount;
        }
        return;
    }
}

CBShapeData::Shape CBShapeData::GetAabb(u64 index) const {
    if (index < m_Aabbs.m_Count) {
        Shape shape;
        shape.m_Aabb = &m_Aabbs.m_Items[index];
        shape.m_Mark = &m_Aabbs.m_Marks[index];
        shape.m_Index = index;
        shape.m_Attribute = &m_Attributes[(u32)index];
        shape.m_Group = &m_Groups[(u32)index];
        if (m_Name == "") {
            shape.m_Name = GetShapeName(index);
        } else {
            shape.m_Name = m_Name + "/" + GetShapeName(index);
        }
        return shape;
    }
    index -= m_Aabbs.m_Count;
    for (u64 i = 0; i < m_Children.size(); i++) {
        u64 count = m_Children[i]->CountAabbs();
        if (index < count) {
            return m_Children[i]->GetAabb(index);
        }
        index -= count;
    }
    return Shape();
}

CBShapeData::Shape CBShapeData::GetObb(u64 index) const {
    if (index < m_Obbs.m_Count) {
        Shape shape;
        shape.m_Obb = &m_Obbs.m_Items[index];
        shape.m_Mark = &m_Obbs.m_Marks[index];
        u32 shapeIndex = m_Aabbs.m_Count + index;
        shape.m_Index = shapeIndex;
        shape.m_Attribute = &m_Attributes[shapeIndex];
        shape.m_Group = &m_Groups[shapeIndex];
        if (m_Name == "") {
            shape.m_Name = GetShapeName(shapeIndex);
        } else {
            shape.m_Name = m_Name + "/" + GetShapeName(shapeIndex);
        }
        return shape;
    }
    index -= m_Obbs.m_Count;
    for (u64 i = 0; i < m_Children.size(); i++) {
        u64 count = m_Children[i]->CountObbs();
        if (index < count) {
            return m_Children[i]->GetObb(index);
        }
        index -= count;
    }
    return Shape();
}

CBShapeData::Shape CBShapeData::GetHull(u64 index) const {
    if (index < m_Hulls.m_Count) {
        Shape shape;
        shape.m_Hull = &m_Hulls.m_Items[index];
        shape.m_Mark = &m_Hulls.m_Marks[index];
        u32 shapeIndex = m_Aabbs.m_Count + index + m_Obbs.m_Count;
        shape.m_Index = shapeIndex;
        shape.m_Attribute = &m_Attributes[shapeIndex];
        shape.m_Group = &m_Groups[shapeIndex];
        if (m_Name == "") {
            shape.m_Name = GetShapeName(shapeIndex);
        } else {
            shape.m_Name = m_Name + "/" + GetShapeName(shapeIndex);
        }
        return shape;
    }
    index -= m_Hulls.m_Count;
    for (u64 i = 0; i < m_Children.size(); i++) {
        u64 count = m_Children[i]->CountHulls();
        if (index < count) {
            return m_Children[i]->GetHull(index);
        }
        index -= count;
    }
    return Shape();
}

std::string CCollisionScene::GetShapeName(const ShapeRef& ref) const {
    const CBShapeData& data = m_ShapeData;
    std::string name;
    switch (ref.m_Kind) {
    case SHAPE_AABB:
        name = data.GetAabb(ref.m_Index).m_Name.c_str();
        break;
    case SHAPE_OBB:
        name = data.GetObb(ref.m_Index).m_Name.c_str();
        break;
    case SHAPE_HULL:
        name = data.GetHull(ref.m_Index).m_Name.c_str();
        break;
    }
    return name;
}
