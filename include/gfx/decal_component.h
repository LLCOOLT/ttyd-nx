#pragma once

// gfx::DecalComponent: the decals of a model, for gfx::DecalRenderer.

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "gfx/model_component.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

/** The decals of one model, read from the user data of its bones. gfx::DecalRenderer draws them. */
class DecalComponent : public ModelComponent {
public:
    /**
     * One decal of the model (0xe0 bytes), read by addShape from the "DecalParams" and "Decal_*" user data of
     * the shape's bone and its material's shader; the names follow the user data.
     */
    struct Decal {
        /** The "Decal_DrawPass" values (DecalComponent::changePass). */
        enum Pass : s32 {
            PASS_DEFAULT = 0,
            PASS_AFTER_GRASS = 1,
            PASS_POST_REFLECTION = 2,
        };
        /**
         * The surfaces a decal is drawn on (m_Kind, DecalParams 11). The names are invented after what
         * DecalRenderer::calc makes of each value.
         */
        enum Kind : s32 {
            KIND_MAP = 0,                  // only the map
            KIND_RECEIVER = 1,             // only the models of RENDER_CATEGORY_DECAL_RECEIVER
            KIND_RECEIVER_ON_FORWARD = 2,  // only those of RENDER_CATEGORY_DECAL_RECEIVER_ON_FORWARD
            KIND_ALL = 3,                  // everything, the forward receivers too
            KIND_NOT_MAP = 4,              // everything but the map
            KIND_EXCLUSIVE = 5,            // as the decal's own "Decal_Exclude_*" and "Decal_Target_*" say
        };

        /** The samplers addShape looks the material up for, by name (m_Samplers). */
        enum Sampler : s32 {
            SAMPLER_ALPHA = 0,     // "_a0"
            SAMPLER_NORMAL = 1,    // "_n0"
            SAMPLER_DETAIL = 2,    // "_d0"
            SAMPLER_MATERIAL = 3,  // "_m0"
            SAMPLER_P0 = 4,        // "_p0"
            SAMPLER_COUNT = 5,
        };
        s32 m_ShapeIndex = 0;  // 0x00: the shape whose bone holds the decal
        // The box's size: DecalParams 1, 3 and 2.
        nn::util::Vector4f m_Size;  // 0x10
        nn::util::Vector4f m_TexRange;  // 0x20: DecalParams 4-7
        // x is DecalParams 9, the intensity (1 for the "base", "occlusion" and "dark_flame" shaders;
        // chr::SetDecalIntensity); y, z and w are DecalParams 10, 12 and 13.
        nn::util::Vector4f m_ShaderParams;  // 0x30
        u8 pad_40[0x58 - 0x40];
        s32 m_PasteType = 0;   // 0x58: DecalParams 8, the "paste_type" option of the shaders
        s32 m_Kind = KIND_MAP;  // 0x5c: DecalParams 11, a KIND_*
        u8 m_Hidden = 0;       // 0x60 (chr::SetDecalVisible)
        bool m_ExcludesMap = false;    // 0x61: "Decal_Exclude_Map"
        bool m_ExcludesObj = false;    // 0x62: "Decal_Exclude_Obj"
        bool m_ExcludesChara = false;  // 0x63: "Decal_Exclude_Chara"
        bool m_TargetsReceiver = false;           // 0x64: "Decal_Target_Receiver"
        bool m_TargetsReceiverOnForward = false;  // 0x65: "Decal_Target_ReceiverOnForward"
        // The index of the material's sampler of each Sampler name, -1 for none.
        s32 m_Samplers[SAMPLER_COUNT] = {};  // 0x68
        // The "detail" shader's options of these names.
        bool m_UsesAlbedo = false;       // 0x7c: "use_albedo"
        bool m_UsesNormal = false;       // 0x7d: "use_normal"
        bool m_UsesDetail = false;       // 0x7e: "use_detail"
        bool m_AppliesEmission = false;  // 0x7f: "apply_emission"
        s32 m_LightParam = 0;            // 0x80: DecalParams 14, as an integer ("light" decals only)
        bool m_UsesDistanceAtten = false;  // 0x84: the "decal" shaders' option "use_distance_atten"
        // How much of each index applies (setApplyRateWithTag); 1 by default.
        f32 m_ApplyRates[2] = {1.0f, 1.0f};  // 0x88
        s32 m_Pass = 0;           // 0x90: a Pass ("Decal_DrawPass")
        std::vector<std::string> m_Tags;     // 0x98: "Decal_Tag"
        std::vector<std::string> m_Shields;  // 0xb0: "Decal_Shield"
        // The shading model of the shape's material (the decal's kind name: "base", "light",
        // ...), empty when the material has no "_a0" sampler. The decal's own name, the key of
        // m_DecalIndices, is its bone's.
        std::string m_Name;                  // 0xc8
    };

    // The key of the component in gfx::ModelObj::m_Components.
    static const u16 KIND = 2;

    DecalComponent();
    ~DecalComponent() override;

    /**
     * Adds the decals of shape `shapeIndex` of `model`, from its material's user data; the first call binds
     * the component to the model.
     */
    void addShape(models::DefaultObj* model, s32 shapeIndex);

    /**
     * Sets how much of `index` applies to the decals tagged `tag`; `filter`, if set, picks the decal kinds
     * the rate is for.
     */
    void setApplyRateWithTag(s32 index, std::string tag, std::function<bool(const std::string&)> filter,
                             f32 rate);
    /** Moves the decals to the pass called `pass` (chr::ChangeDecalPass). */
    void changePass(std::string_view pass);

    models::DefaultObj* m_Model = nullptr;  // 0x08
    std::vector<Decal> m_Decals;                   // 0x10
    std::map<std::string, s32> m_DecalIndices;     // 0x28: m_Decals' index of each decal name (its bone's)
    // The decals are placed again on the next update (set by gfx::models::ExtObj::calc).
    bool m_NeedsUpdate = false;  // 0x40
};
static_assert(sizeof(DecalComponent) == 0x48, "DecalComponent layout");
static_assert(offsetof(DecalComponent, m_Model) == 0x8, "DecalComponent layout");
static_assert(offsetof(DecalComponent, m_NeedsUpdate) == 0x40, "DecalComponent layout");
static_assert(sizeof(DecalComponent::Decal) == 0xe0, "DecalComponent::Decal layout");
static_assert(offsetof(DecalComponent::Decal, m_ExcludesObj) == 0x62, "DecalComponent::Decal layout");
static_assert(offsetof(DecalComponent::Decal, m_UsesAlbedo) == 0x7c, "DecalComponent::Decal layout");
static_assert(offsetof(DecalComponent::Decal, m_Name) == 0xc8, "DecalComponent::Decal layout");

}  // namespace gfx
