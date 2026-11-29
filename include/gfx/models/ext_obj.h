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
        ModelAnimSet* m_AnimSet;    // 0x00: the set's animation (nannpc::SetupWithCount plays it)
        UniformBuffer* m_Matrices;  // 0x08: one 0x40-byte matrix per instance
        u8 pad_10[0x4c - 0x10];
        s32 m_First;                // 0x4c: the first instance of the set in m_Matrices
        s32 m_Count;                // 0x50
        u8 pad_54[0x60 - 0x54];
        nn::g3d::Sphere m_Bounds;   // 0x60: around one instance, in the instance's space
        bool m_PlayAnime;           // 0x80: nannpc::SetEntryAnimePlay
        u8 pad_81[0x90 - 0x81];
    };

    // One instance drawn this frame (0x50 bytes; wld::base::extMain fills them).
    struct Instance {
        math::Mtx44 m_Mtx;  // 0x00
        s32 m_Set;          // 0x40: the InstanceSet
        bool m_Visible;     // 0x44
        u8 pad_45[0x48 - 0x45];
        f32 m_Alpha;        // 0x48
        u8 pad_4c[0x50 - 0x4c];
    };

    // What nannpc::SetupWithCount makes one from (names invented).
    struct InitArg {
        const char* m_Name;    // 0x00: the character
        fs::ResFile* m_File;   // 0x08
        u8 pad_10[0x28 - 0x10];
        s32 m_InstanceMax;     // 0x28: the poses of the crowd
        s32 m_SetCount;        // 0x2c: the instance sets (the character's distinct entries)
        bool m_IsLot;          // 0x30: a "_Lot" or paper model
    };

    // 0x710093df7c (not decompiled yet; the argument before the scene is the scene's + 0x50).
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
    void drawInstances(CommandBuffer& buffer, ModelShaderType shaderType);
    // Binds the textures and samplers of shape `shapeIndex`'s material that `set` replaces
    // (0x7100942ab4).
    void bindInstanceTextures(CommandBuffer& buffer, s32 shapeIndex, const InstanceSet* set) const;
    // Draws every shape with shader `shaderType` (0x7100942cc4).
    void drawShapes(CommandBuffer& buffer, ModelShaderType shaderType) const;
    // Draws shape `shapeIndex` of instance `index` of `set` (0x7100943074).
    void drawInstance(CommandBuffer& buffer, s32 shapeIndex, const InstanceSet* set, s32 index) const;

    u8 pad_938[0xa18 - 0x938];
    Instance* m_Instances;                    // 0xa18
    u8 pad_a20[0xa28 - 0xa20];
    std::vector<InstanceSet> m_InstanceSets;  // 0xa28
    u8 pad_a40[0xa48 - 0xa40];
    s32 m_InstanceCount;                      // 0xa48: those of m_Instances filled this frame
};

}  // namespace models
}  // namespace gfx
