#pragma once

// gfx::models::ExtObj (RTTI; derived from gfx::models::DefaultObj): a model that is also drawn
// as instances (one constant buffer of matrices per instance set) and with extra shader passes
// of its own. Only what collect's lambdas use is mapped so far; the names are invented
// (NAME_PROVENANCE.md).

#include <vector>

#include "gfx/models/default_obj.h"
#include "math/matrix.h"
#include "nn/g3d/g3d_Bounding.h"
#include "types.h"

namespace fs {
class ResFile;
}

namespace gfx {

class UniformBuffer;
class SceneObj;
struct ModelAnimSet;

namespace models {

class ExtObj : public DefaultObj {
public:
    // A set of instances of the model (0x90 bytes).
    struct InstanceSet {
        InstanceSet() = default;
        InstanceSet(InstanceSet&&) = default;
        ~InstanceSet();

        std::unique_ptr<ModelAnimSet> m_AnimSet;          // 0x00: the set's animation (nannpc::SetupWithCount plays it)
        std::unique_ptr<UniformBuffer> m_Matrices;        // 0x08: one 0x40-byte matrix per instance
        std::unique_ptr<UniformBuffer> m_SkeletonBlock;   // 0x10
        std::unique_ptr<UniformBuffer[]> m_ShapeBlocks;   // 0x18: one per shape
        std::unique_ptr<nn::util::Float4[]> m_ShapeBounds; // 0x20: one per shape
        std::unique_ptr<UniformBuffer[]> m_MaterialBlocks; // 0x28: one per material
        std::unique_ptr<bool[]> m_ShapeVisible;            // 0x30: one per shape
        std::unique_ptr<std::vector<nn::g3d::TextureRef>[]> m_Textures;  // 0x38: one per material
        struct SamplerRef {
            const nn::gfx::Sampler* m_Sampler;
            nn::gfx::DescriptorSlot m_Slot;
        };
        std::unique_ptr<std::vector<SamplerRef>[]> m_Samplers;  // 0x40: one per material
        s32 m_ShadowCount;               // 0x48
        s32 m_First;                     // 0x4c: the first instance of the set in m_Matrices
        s32 m_Count;                     // 0x50
        u8 pad_54[0x60 - 0x54];
        nn::g3d::Sphere m_Bounds;        // 0x60: around one instance, in the instance's space
        bool m_PlayAnime;                // 0x80: nannpc::SetEntryAnimePlay
    };

    // One instance drawn this frame (0x50 bytes; wld::base::extMain fills them).
    struct Instance {
        // A matrix with the empty constructor the SDK's class has (ours only on MatrixRowMajor4x4f): with it,
        // `new Instance[n]()` clears the instances one by one, as in main.
        struct Matrix : nn::util::MatrixRowMajor4x3f {
            Matrix() {}
            using nn::util::MatrixRowMajor4x3f::operator=;
        };

        Matrix m_Mtx;                        // 0x00
        s32 m_Set;                           // 0x40: the InstanceSet
        bool m_Visible;     // 0x44
        u8 pad_45[0x48 - 0x45];
        f32 m_Alpha;        // 0x48
        u8 pad_4c[0x50 - 0x4c];
    };

    // What nannpc::SetupWithCount makes one from (names invented).
    struct InitArg {
        const char* m_Name = nullptr;   // 0x00: the character
        fs::ResFile* m_File = nullptr;  // 0x08
        u64 pad_10 = 0;
        u32 pad_18 = 0;
        u8 pad_1c[0x20 - 0x1c];
        u64 pad_20 = 0;
        s32 m_InstanceMax = 0;     // 0x28: the poses of the crowd
        s32 m_SetCount = 1;        // 0x2c: the instance sets (the character's distinct entries)
        bool m_IsLot = false;      // 0x30: a "_Lot" or paper model
    };

    // Makes the crowd's instance sets and its "ext" shaders (0x710093df7c); `sceneData` is the graphics
    // manager (the scene's m_Manager), and `arg` starts with DefaultObj's description.
    ExtObj(void* sceneData, SceneObj* scene, const InitArg& arg);
    ~ExtObj() override;  // 0x7100940260

    // Adds the model's elements: the normal draw, one element per visible instance and shape,
    // and the extra passes (0x7100941844).
    bool collect(element::Manager& manager, CollectType type) const override;
    void draw(CommandBuffer& buffer) override;  // 0x710094216c
    // Marks the decals to be placed again (0x7100940828).
    void calc() override;
    // Places the instances of every set and updates their animations and matrices
    // (0x71009408c8).
    void calcWorld() override;
    // Adds the boxes of the visible instances to a bounds query (0x7100941fd4).
    void calcView(const void* view) override;
    // The instances are drawn with their own shape setup and materials: nothing here
    // (0x7100943414, 0x7100943418).
    void setupShape(CommandBuffer& buffer, CollectType type, s32 shapeIndex) override;
    void bindMaterial(CommandBuffer& buffer, CollectType type, s32 shapeIndex) override;

    // Draws every visible instance with shader `shaderType` (0x710094265c).
    void drawInstances(CommandBuffer& buffer, u32 shaderType);
    // Binds the textures and samplers of shape `shapeIndex`'s material that `set` replaces
    // (0x7100942ab4).
    void bindInstanceTextures(CommandBuffer& buffer, s32 shapeIndex, const InstanceSet* set) const;
    // Draws every shape with shader `shaderType` (0x7100942cc4).
    void drawShapes(CommandBuffer& buffer, ModelShaderType shaderType) const;
    // Draws shape `shapeIndex` of instance `index` of `set` (0x7100943074).
    void drawInstance(CommandBuffer& buffer, s32 shapeIndex, const InstanceSet* set, s32 index) const;

    nn::gfx::RasterizerState m_CullBackRasterizer;          // 0x934
    nn::gfx::RasterizerState m_CullNoneRasterizer;          // 0x964
    u8 pad_994[0x998 - 0x994];
    std::shared_ptr<Shader> m_ShadowShader;                 // 0x998
    std::shared_ptr<Shader> m_PeraShadowShader;             // 0x9a8
    std::vector<std::shared_ptr<Shader>> m_BaseShaders;     // 0x9b8
    std::vector<std::shared_ptr<Shader>> m_InstanceShaders; // 0x9d0
    std::vector<std::shared_ptr<Shader>> m_AltShaders;      // 0x9e8
    std::vector<std::shared_ptr<Shader>> m_ExtraShaders;    // 0xa00 (provisional name)
    std::unique_ptr<Instance[]> m_Instances;                // 0xa18
    GpuMemory* m_InstanceMemory;              // 0xa20
    std::vector<InstanceSet> m_InstanceSets;  // 0xa28
    s32 m_InstanceMax;                        // 0xa40
    s32 m_SetCount;                           // 0xa44
    s32 m_InstanceCount;                      // 0xa48: those of m_Instances filled this frame
    u8 pad_a4c[0xa50 - 0xa4c];
    u64 m_OpaqueMaterials;                    // 0xa50
    u64 m_HiddenMaterials;                    // 0xa58
    bool m_IsLot;                             // 0xa60
    u8 pad_a61[0xa64 - 0xa61];
    f32 m_EmissionScale;                      // 0xa64
};
static_assert(sizeof(ExtObj) == 0xa70, "ExtObj layout");
static_assert(offsetof(ExtObj, m_CullBackRasterizer) == 0x934, "ExtObj layout");
static_assert(offsetof(ExtObj, m_InstanceMemory) == 0xa20, "ExtObj layout");
static_assert(offsetof(ExtObj, m_EmissionScale) == 0xa64, "ExtObj layout");
static_assert(sizeof(ExtObj::InstanceSet) == 0x90, "ExtObj::InstanceSet layout");
static_assert(offsetof(ExtObj::InstanceSet, m_Textures) == 0x38, "ExtObj::InstanceSet layout");
static_assert(offsetof(ExtObj::InstanceSet, m_PlayAnime) == 0x80, "ExtObj::InstanceSet layout");
static_assert(sizeof(ExtObj::Instance) == 0x50, "ExtObj::Instance layout");
static_assert(offsetof(ExtObj::Instance, m_Alpha) == 0x48, "ExtObj::Instance layout");
static_assert(sizeof(ExtObj::InitArg) == 0x38, "ExtObj::InitArg layout");
static_assert(offsetof(ExtObj::InitArg, m_IsLot) == 0x30, "ExtObj::InitArg layout");

}  // namespace models
}  // namespace gfx
