#pragma once

// gfx::models::BatchObj (RTTI; derived from gfx::ModelObj): a model drawn as a batch of
// instances of another model, with the instances' matrices and materials in two uniform buffers.
// Member names are invented (NAME_PROVENANCE.md).

#include <memory>
#include <vector>

#include "gfx/model_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "nn/util/util_Vector.h"
#include "types.h"
#include "util/ptr_holder.h"

namespace gfx {

struct GpuMemory;

namespace models {

class BatchObj : public ModelObj {
public:
    // Instances one frame can draw: the uniform blocks hold this many.
    static const s32 INSTANCE_MAX = 0x200;

    // A run of instances of one shape of the source model (0x14 bytes).
    struct Group {
        s32 m_Shape;             // 0x00: of m_Source
        s32 m_Count;             // 0x04: instances in the run
        bool m_CullsBehind;      // 0x08: drops instances behind the camera (set when added)
        bool m_CullsByDistance;  // 0x09: drops instances farther than m_CullDistance
        f32 m_CullDistance;      // 0x0c
        bool m_Flag;             // 0x10: setGroupFlag (its reader is not traced)
    };

    // One instance (0xb0 bytes).
    struct Instance {
        nn::util::MatrixRowMajor4x3fType m_Matrix;  // 0x00: relative to the shape's bone
        s32 m_Group;                                // 0x40: index into m_Groups
        // The instance's three rows of the materials block (zero when added).
        f32 m_Material[12];                         // 0x44
        u8 pad_74[0x80 - 0x74];
        nn::util::Vector4fType m_UserData;          // 0x80: from addInstance; its reader is not traced
        // Added to the position, scaled by m_SwayScale; with m_TiltsBySway the instance also
        // leans along it.
        nn::util::Vector4fType m_Sway;              // 0x90
        bool m_IsVisible;                           // 0xa0
    };

    BatchObj(Manager& manager, ::util::PtrHolder<SceneObj> scene, const ModelObj::InitArg& arg);  // 0x7100388aec
    ~BatchObj() override;  // 0x71003890fc

    // Writes the matrices and materials of the instances that pass the culling (slot 4).
    void calcWorld() override;  // 0x7100389300
    // Adds the batch's one draw element for collect type 9 (slot 6).
    bool collect(element::Manager& manager, CollectType type) const override;  // 0x7100389c94

    // Slots 14 and 15: those of the model drawn, 0 without one.
    u32 getDrawFlags() const override;   // 0x710038a570
    s32 getShapeCount() const override;  // 0x710038a588

    // Starts a new frame with no instances (slot 18; thunk slot 3, 0x71003892f8).
    void calc() override;  // 0x71003892f0
    // Draws the instances added this frame (slot 19; thunk slot 7, 0x7100389b38).
    void draw(CommandBuffer& buffer) override;  // 0x71003899dc

    // Adds an instance of shape `shape`, in the run of the last group when that group has the
    // same shape, else in a new group (0x7100389d5c).
    void addInstance(s32 shape, const nn::util::MatrixRowMajor4x3fType& matrix,
                     const nn::util::Vector4fType& userData, const nn::util::Vector4fType& sway);
    // Instance `index`, and the store of its three rows of the materials block. Only copies inlined
    // at link time exist (GrassDrawObj::calc; the names are invented).
    Instance& getInstance(s32 index);
    void setInstanceMaterial(s32 index, const f32* material);
    // Gives every group whose shape's bone name starts with `bonePrefix` a cull distance; with
    // `opaqueOnly` only when the source model is opaque (0x710038a140).
    void setCullDistance(const char* bonePrefix, f32 distance, bool opaqueOnly);
    // Sets Group::m_Flag of the groups whose bone name starts with `bonePrefix` (0x710038a368).
    void setGroupFlag(const char* bonePrefix, bool flag);

    bool m_Reserved;      // 0x5d0: cleared by ModelObj's constructor; nothing else reads it
    GpuMemory* m_Memory;  // 0x5d8: holds the uniform buffers ("Pool_BatchObj")
    // The model whose shapes the groups name: bone names, matrices, visibility and bounds.
    ModelObj* m_Source;   // 0x5e0
    ModelObj* m_Model;    // 0x5e8: the model drawn for each instance
    f32 m_Radius;         // 0x5f0: of the sphere each instance is frustum-tested with (1)
    u8 pad_5f4[0x5f8 - 0x5f4];
    std::vector<Group> m_Groups;        // 0x5f8
    std::vector<Instance> m_Instances;  // 0x610
    s32 m_InstanceCount;  // 0x628: instances to draw this frame
    std::shared_ptr<Shader> m_Shader;  // 0x630: loaded before drawing, if any
    UniformBuffer m_Matrices;   // 0x640: bound at slot 9 (0xc000 bytes)
    UniformBuffer m_Materials;  // 0x6e0: bound at slot 10 (0x6000 bytes)
    bool m_TiltsBySway;   // 0x780
    f32 m_SwayScale;      // 0x784: 0.01
    u8 pad_788[0x790 - 0x788];
    nn::util::Vector4fType m_Offset;  // 0x790: added to every instance's position
    s32 m_CollectType;    // 0x7a0: of the draw element (1)
};
static_assert(sizeof(BatchObj) == 0x7b0, "BatchObj layout");
static_assert(offsetof(BatchObj, m_Memory) == 0x5d8, "BatchObj layout");
static_assert(offsetof(BatchObj, m_InstanceCount) == 0x628, "BatchObj layout");
static_assert(offsetof(BatchObj, m_CollectType) == 0x7a0, "BatchObj layout");
static_assert(sizeof(BatchObj::Group) == 0x14, "BatchObj::Group layout");
static_assert(offsetof(BatchObj::Group, m_Flag) == 0x10, "BatchObj::Group layout");
static_assert(sizeof(BatchObj::Instance) == 0xb0, "BatchObj::Instance layout");
static_assert(offsetof(BatchObj::Instance, m_IsVisible) == 0xa0, "BatchObj::Instance layout");

}  // namespace models
}  // namespace gfx
