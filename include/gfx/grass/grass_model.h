#pragma once

// gfx::grass::GrassModel: a model of the map's graphics objects (gobj) that sways. Each of its animation sets
// runs the shared "C1" animation at a frame offset, and the bones' matrices of every set (and of the frame
// before) go to the vertex shader in one uniform buffer. Member names are invented.

#include <memory>
#include <vector>

#include "gfx/models/default_obj.h"
#include "gfx/anim/anim_set.h"
#include "gfx/uniform_buffer.h"
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

struct GpuMemory;
struct ModelAnimSet;

namespace grass {

/** A swaying model of the map's graphics objects, drawn as many instances. */
class GrassModel : public models::DefaultObj {
public:
    // Animation sets the model keeps; ANIMATED_SET_COUNT of them run "C1" (each one frame step
    // further on).
    // The first ANIMATED_SET_COUNT sets sway; the next SLOT_COUNT + 1 are the crush slots' and the
    // held pose's.
    static const s32 ANIM_SET_COUNT = 12;
    static const s32 ANIMATED_SET_COUNT = 4;
    static const s32 SLOT_COUNT = 7;
    /** The states of a slot. */
    enum SlotState {
        STATE_CRUSHED = 1,     // the crush animation is playing
        STATE_CRUSH_OVER = 2,  // the crushed pose is held
        STATE_RETURNING = 3,   // the growing back animation is playing
        STATE_RETURNED = 4,    // it has played
    };
    // A bank is the pose of every bone matrix; a set keeps the last BANKS_PER_SET of them.
    static const s32 BONES_PER_BANK = 8;
    static const s32 BANKS_PER_SET = 4;
    static const s32 BONES_PER_SET = BONES_PER_BANK * BANKS_PER_SET;
    // Bone matrices in the uniform buffer: 0x20 per animation set, the second half of each the
    // frame before.
    static const s32 BONE_MATRIX_COUNT = 0xc0;

    /**
     * The texture a material ("Mt_<name>") takes from the texture file setMaterialTextures was given (0x10
     * bytes).
     */
    struct MaterialParam {
        nn::gfx::DescriptorSlot m_Texture;  // 0x00: -1 for none
        u32 m_Format;  // 0x08: of the texture
        u8 pad_0c[0x10 - 0x0c];
    };

    /** What the vertex shader reads at slot 5 (0x3000 bytes). */
    struct BonesBlock {
        /** A bone's matrix and its colour. */
        struct Bone {
            nn::util::FloatColumnMajor4x3 m_Matrix;  // 0x00
            nn::util::Float4 m_Color;                // 0x30
        };
        Bone m_Bones[BONE_MATRIX_COUNT];
    };

    GrassModel(Manager& manager, SceneObj* scene, const models::DefaultObj::CreateArg& arg);
    ~GrassModel() override;

    /** Steps the animation sets and works out each set's bone matrices. */
    void calc() override;
    /** Calculates the materials of the g3d model, then writes the bone matrices into the uniform buffer. */
    void calcWorld() override;
    /**
     * Draws every shape the graphics-object manager's visibility set shows, with the grass program its
     * material picks.
     */
    void drawShapes(CommandBuffer& buffer, s32 count) override;
    /** Binds the textures DefaultObj does, then the material's texture and the "detail" texture. */
    void bindTextures(CommandBuffer& buffer, CollectType type, s32 shapeIndex) override;

    /** Gives each material whose name the texture file has ("Mt_" names) that texture. */
    void setMaterialTextures(const void* textureFile);

    std::unique_ptr<ModelAnimSet> m_AnimSets[ANIM_SET_COUNT];  // 0x938
    // The state of each crush slot (GobjManager::ModelEntry::m_StateSlots names one per instance) and how
    // strongly its pose counts; the last of each is the held pose's. Cleared by the constructor.
    s32 m_InstanceStates[SLOT_COUNT + 1];  // 0x998
    f32 m_SlotWeights[SLOT_COUNT + 1];     // 0x9b8
    s32 m_NextSlot;   // 0x9d8: the slot the next crush takes
    s32 m_HitSlot;    // 0x9dc: this frame's crush slot, or -1
    s32 m_ReturnSlot;  // 0x9e0: this frame's growing back slot, or -1
    u8 pad_9e4[0x9e8 - 0x9e4];
    const void* m_TextureFile;  // 0x9e8: setMaterialTextures's
    std::vector<MaterialParam> m_MaterialParams;  // 0x9f0: one per material
    // Per material, from its shader options: "use_occlusion_map", "use_normal_map",
    // "use_pattern_map" and "use_edgearea_map" (1 or 0).
    std::vector<s32> m_UsesOcclusionMap;  // 0xa08
    std::vector<s32> m_UsesNormalMap;     // 0xa20
    std::vector<s32> m_UsesPatternMap;    // 0xa38
    std::vector<s32> m_UsesEdgeAreaMap;   // 0xa50
    // Always empty: nothing in the game writes it (the destructor frees it), so option bit 0x40
    // (albedo_rgb_pattern) is never set and instance rows 8..11 stay 0.
    std::vector<nn::util::Vector4fType> m_List68;  // 0xa68: per variant, a colour (x, y, z)
    // Always empty like m_List68: option bit 4 (detail_pattern) is never set.
    std::vector<s32> m_DetailLayers;      // 0xa80
    std::vector<nn::util::MatrixRowMajor4x4f> m_BoneMatrices;      // 0xa98: BONE_MATRIX_COUNT
    std::vector<nn::util::Vector4f> m_BoneColors;                  // 0xab0: BONE_MATRIX_COUNT
    // The shapes each visibility set of the graphics-object manager shows (non-zero: drawn).
    std::vector<std::vector<s32>> m_ShapeVisibility;  // 0xac8
    // The bones whose "GobjFitJoint" user data is 1.
    std::vector<bool> m_FitJoints;        // 0xae0
    u8 pad_af8[0xb00 - 0xaf8];
    // The "BoundingBox" user data of the first bone that has one.
    nn::util::Vector3f m_BoundingMin;     // 0xb00
    nn::util::Vector3f m_BoundingMax;     // 0xb10
    bool m_HasBoundingBox;                // 0xb20
    u8 pad_b21[0xb30 - 0xb21];
    // "GobjRotationFlag": two switches and a bend strength (the third value / 100, only when the
    // user data has three values).
    s32 m_RotationFlags[2];               // 0xb30: 1, 1
    // Not a size: GrassDrawObj::calc stores max(0, this - percent / 100) in instance row 3, which
    // the vertex stage applies only to the bend and lean, never to the position.
    f32 m_BendStrength;                   // 0xb38: 1
    u8 pad_b3c[0xb40 - 0xb3c];
    GpuMemory* m_Memory;                  // 0xb40: "Pool_GrassModel"
    UniformBuffer m_Bones;                // 0xb48: a BonesBlock
    nn::gfx::RasterizerState m_CullRasterizer;    // 0xbe8: back faces culled
    nn::gfx::RasterizerState m_NoCullRasterizer;  // 0xc18
    // Bit 0 of m_Behavior: the hammer does not crush the instances.
    static const u32 BEHAVIOR_NO_CRUSH = 1 << 0;
    // "GobjBehavior": bit 1 picks the second program set, bit 3 lets the normal map count.
    u32 m_Behavior;                       // 0xc48
    // "GobjFitShader": 1 draws with the fit programs.
    s32 m_FitShader;                      // 0xc4c
};
static_assert(sizeof(GrassModel) == 0xc50, "GrassModel layout");
static_assert(offsetof(GrassModel, m_AnimSets) == 0x938, "GrassModel layout");
static_assert(offsetof(GrassModel, m_UsesNormalMap) == 0xa20, "GrassModel layout");
static_assert(offsetof(GrassModel, m_BoundingMax) == 0xb10, "GrassModel layout");
static_assert(offsetof(GrassModel, m_FitShader) == 0xc4c, "GrassModel layout");
static_assert(sizeof(GrassModel::MaterialParam) == 0x10, "GrassModel::MaterialParam layout");
static_assert(offsetof(GrassModel::MaterialParam, m_Format) == 0x8, "GrassModel::MaterialParam layout");
static_assert(sizeof(GrassModel::BonesBlock) == 0x3000, "GrassModel::BonesBlock layout");
static_assert(sizeof(GrassModel::BonesBlock::Bone) == 0x40, "GrassModel::BonesBlock::Bone layout");
static_assert(offsetof(GrassModel::BonesBlock::Bone, m_Color) == 0x30, "GrassModel::BonesBlock::Bone layout");

}  // namespace grass
}  // namespace gfx
