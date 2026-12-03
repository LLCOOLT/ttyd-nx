#pragma once

// gfx::DecalComponent (RTTI name, derived from gfx::ModelComponent): the model component that
// receives the decals. Only what the gfx natives call is declared; the names are invented
// (NAME_PROVENANCE.md).

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class DecalComponent : public ModelComponent {
public:
    // The plain part of a decal (0x94 bytes: the copy constructor copies exactly these; the base
    // class form is how main's copy stops short of the vectors' padding).
    struct DecalData {
        // The samplers addShape looks the material up for, by name (m_Samplers).
        enum Sampler : s32 {
            SAMPLER_ALPHA = 0,     // "_a0"
            SAMPLER_NORMAL = 1,    // "_n0"
            SAMPLER_DETAIL = 2,    // "_d0"
            SAMPLER_MATERIAL = 3,  // "_m0"
            SAMPLER_P0 = 4,        // "_p0"
            SAMPLER_COUNT = 5,
        };
        s32 m_ShapeIndex = 0;  // 0x00: the shape whose bone holds the decal
        u8 pad_04[0x10 - 0x04];
        // DecalParams 1-7 (the order of 1-3 is main's: 1, 3, 2).
        f32 m_Params[8];  // 0x10
        // DecalParams 9; 1 for the "base", "occlusion" and "dark_flame" shaders.
        f32 m_Intensity = 0.0f;   // 0x30 (chr::SetDecalIntensity)
        f32 m_Params2[3] = {};    // 0x34: DecalParams 10, 12, 13
        u8 pad_40[0x58 - 0x40];
        s32 m_Param8 = 0;      // 0x58: DecalParams 8, as an integer
        s32 m_Kind = 0;        // 0x5c: DecalParams 11, as an integer
        u8 m_Hidden = 0;       // 0x60 (chr::SetDecalVisible)
        bool m_ExcludesMap = false;    // 0x61: "Decal_Exclude_Map"
        bool m_ExcludesObj = false;    // 0x62: "Decal_Exclude_Obj"
        bool m_ExcludesChara = false;  // 0x63: "Decal_Exclude_Chara"
        bool m_TargetsReceiver = false;           // 0x64: "Decal_Target_Receiver"
        bool m_TargetsReceiverOnForward = false;  // 0x65: "Decal_Target_ReceiverOnForward"
        u8 pad_66[0x68 - 0x66];
        // The index of the material's sampler of each Sampler name, -1 for none.
        s32 m_Samplers[SAMPLER_COUNT] = {};  // 0x68
        // The "detail" shader's options of these names.
        bool m_UsesAlbedo = false;       // 0x7c: "use_albedo"
        bool m_UsesNormal = false;       // 0x7d: "use_normal"
        bool m_UsesDetail = false;       // 0x7e: "use_detail"
        bool m_AppliesEmission = false;  // 0x7f: "apply_emission"
        s32 m_LightParam = 0;            // 0x80: DecalParams 14, as an integer ("light" decals only)
        bool m_UsesDistanceAtten = false;  // 0x84: the "decal" shaders' option "use_distance_atten"
        u8 pad_85[0x88 - 0x85];
        // How much of each index applies (setApplyRateWithTag); 1 by default.
        f32 m_ApplyRates[2] = {1.0f, 1.0f};  // 0x88
        s32 m_Pass = 0;           // 0x90: a Pass ("Decal_DrawPass")
    };
    // One decal of the model (0xe0 bytes), read by addShape from the "DecalParams"
    // and "Decal_*" user data of the shape's bone and its material's shader (the names follow the
    // user data; NAME_PROVENANCE.md). Its copy
    // constructor (0x71003a9888) and destructor (0x71003a96fc) are the implicit ones.
    struct Decal : DecalData {
        // The "Decal_DrawPass" values (DecalComponent::changePass).
        enum Pass : s32 {
            PASS_DEFAULT = 0,
            PASS_AFTER_GRASS = 1,
            PASS_POST_REFLECTION = 2,
        };
        // The DecalParams kind whose decals read the exclusion flags.
        static const s32 KIND_EXCLUSIVE = 5;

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
    ~DecalComponent() override;  // 0x71003a7b28

    // Adds the decals of shape `shapeIndex` of `model`, from its material's user data; the first
    // call binds the component to the model (0x71003a7c8c).
    void addShape(models::DefaultObj* model, s32 shapeIndex);

    // Sets how much of `index` applies to the decals tagged `tag`; `filter`, if set, picks the
    // decal kinds the rate is for (0x71003a93f4).
    void setApplyRateWithTag(s32 index, std::string tag, std::function<bool(const std::string&)> filter,
                             f32 rate);
    // Moves the decals to the pass called `pass` (0x71003a95e4; chr::ChangeDecalPass).
    void changePass(std::string_view pass);

    models::DefaultObj* m_Model = nullptr;  // 0x08
    std::vector<Decal> m_Decals;                   // 0x10
    std::map<std::string, s32> m_DecalIndices;     // 0x28: m_Decals' index of each decal name (its bone's)
    // The decals are placed again on the next update (set by gfx::models::ExtObj::calc;
    // provisional name).
    bool m_NeedsUpdate = false;  // 0x40
};

}  // namespace gfx
