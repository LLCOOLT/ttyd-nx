// The script namespace `housedoor`: house doors, their fades and what they show or hide.

#include <cstring>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/manager.h"
#include "wld/res/res.h"

#define HIDDEN __attribute__((visibility("hidden")))

// The script type housedoor::HouseDoorData: a record of the field's house door table
// (wld::fld::data::s_data, 0x60 bytes each); the script reaches its fields by offset.
struct HouseDoorData {
    const char* houseId;
    u8 pad_8[0x60 - 0x8];
};

// The record of the house `house_id`, or the first one.
static HouseDoorData* FindHouseDoorData(as::string house_id) {
    fs::ElfFile* file = g_Wld->m_HouseDoorData.getAs<wld::res::ResElf>()->m_File;
    const s32* num = static_cast<const s32*>(file->getSymbol("wld::fld::data::s_data_num"));
    HouseDoorData* data = static_cast<HouseDoorData*>(file->getSymbol("wld::fld::data::s_data"));
    HouseDoorData* house = data;
    for (s32 i = 0; i < *num; i++, house++) {
        if (std::strcmp(house->houseId, house_id.c_str()) == 0) {
            return house;
        }
    }
    return data;
}

// FAKE: natives not decompiled yet, declared for their registration records.
HIDDEN void MaskFromGfxFilterHouseFollow(wld::fld::mobj::MobjHandle, const as::string&);
HIDDEN void UnmaskFromGfxFilterHouseFollow(wld::fld::mobj::MobjHandle, const as::string&);
HIDDEN void HideHouseExcept(const as::string&, wld::fld::mobj::MobjHandle);
HIDDEN void HideHouseOnly(const as::string&, wld::fld::mobj::MobjHandle);
HIDDEN void ShowHouseExcept(const as::string&, bool);
HIDDEN void ShowHouseOnly(const as::string&);
HIDDEN void HideHouseFollow(wld::fld::mobj::MobjHandle, as::string);
HIDDEN void ShowHouseFollow(wld::fld::mobj::MobjHandle, as::string);
HIDDEN void SetLightAnimAndIntensitySubMulAll(const as::string&, const as::string&, f32);

// Masks or unmasks every dispos of a house from the graphics filter (0x7100aa1cb0).
HIDDEN void SetMaskFromGfxFilterAllDispos(const as::string& houseId, bool mask);
// Sets the intensity of a house's light (0x7100aa24d0); an empty light name stands for all of them.
HIDDEN void lightSetting(const as::string& houseId, const as::string& lightName, f32 intensity);

static void MaskFromGfxFilterAllDispos(const as::string& houseId) {
    SetMaskFromGfxFilterAllDispos(houseId, true);
    as::Context::current()->done();
}

static void UnmaskFromGfxFilterAllDispos(const as::string& houseId) {
    SetMaskFromGfxFilterAllDispos(houseId, false);
    as::Context::current()->done();
}

static void SetLightIntensitySubMul(const as::string& houseId, const as::string& light_name, f32 intensity) {
    lightSetting(houseId, light_name, intensity);
    as::Context::current()->done();
}

static void SetLightIntensitySubMulAll(const as::string& houseId, f32 intensity) {
    lightSetting(houseId, as::string(""), intensity);
    as::Context::current()->done();
}

static as::RegisterObjectType s_Type_HouseDoorData("housedoor", "HouseDoorData", 0x0, 0x40001);
static as::RegisterObjectBehaviour s_HouseDoorData_FindHouseDoorData("housedoor", "HouseDoorData", asFUNCTION(FindHouseDoorData), "HouseDoorData@ f(string house_id)", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectProperty s_HouseDoorData_open_is_bg_fast_fade("housedoor", "HouseDoorData", "bool open_is_bg_fast_fade", 0x8);
static as::RegisterObjectProperty s_HouseDoorData_open_bg_fade_play("housedoor", "HouseDoorData", "int open_bg_fade_play", 0xc);
static as::RegisterObjectProperty s_HouseDoorData_open_bg_alpha_play("housedoor", "HouseDoorData", "int open_bg_alpha_play", 0x10);
static as::RegisterObjectProperty s_HouseDoorData_open_subparam_wait("housedoor", "HouseDoorData", "int open_subparam_wait", 0x14);
static as::RegisterObjectProperty s_HouseDoorData_open_subparam_play("housedoor", "HouseDoorData", "int open_subparam_play", 0x18);
static as::RegisterObjectProperty s_HouseDoorData_open_pointlight_wait("housedoor", "HouseDoorData", "int open_pointlight_wait", 0x1c);
static as::RegisterObjectProperty s_HouseDoorData_open_pointlight_play("housedoor", "HouseDoorData", "int open_pointlight_play", 0x20);
static as::RegisterObjectProperty s_HouseDoorData_open_mm1step_wait("housedoor", "HouseDoorData", "int open_mm1step_wait", 0x24);
static as::RegisterObjectProperty s_HouseDoorData_open_mm1step_play("housedoor", "HouseDoorData", "int open_mm1step_play", 0x28);
static as::RegisterObjectProperty s_HouseDoorData_open_mm1step_fade("housedoor", "HouseDoorData", "float open_mm1step_fade", 0x2c);
static as::RegisterObjectProperty s_HouseDoorData_open_mm2step_wait("housedoor", "HouseDoorData", "int open_mm2step_wait", 0x30);
static as::RegisterObjectProperty s_HouseDoorData_open_mm2step_play("housedoor", "HouseDoorData", "int open_mm2step_play", 0x34);
static as::RegisterObjectProperty s_HouseDoorData_open_mm2step_fade("housedoor", "HouseDoorData", "float open_mm2step_fade", 0x38);
static as::RegisterObjectProperty s_HouseDoorData_open_ibl_wait("housedoor", "HouseDoorData", "int open_ibl_wait", 0x3c);
static as::RegisterObjectProperty s_HouseDoorData_close_subparam_wait("housedoor", "HouseDoorData", "int close_subparam_wait", 0x40);
static as::RegisterObjectProperty s_HouseDoorData_close_subbparam_play("housedoor", "HouseDoorData", "int close_subbparam_play", 0x44);
static as::RegisterObjectProperty s_HouseDoorData_close_pointlight_wait("housedoor", "HouseDoorData", "int close_pointlight_wait", 0x48);
static as::RegisterObjectProperty s_HouseDoorData_close_pointlight_play("housedoor", "HouseDoorData", "int close_pointlight_play", 0x4c);
static as::RegisterObjectProperty s_HouseDoorData_close_mm_wait("housedoor", "HouseDoorData", "int close_mm_wait", 0x50);
static as::RegisterObjectProperty s_HouseDoorData_close_mm_play("housedoor", "HouseDoorData", "int close_mm_play", 0x54);
static as::RegisterObjectProperty s_HouseDoorData_close_ibl_wait("housedoor", "HouseDoorData", "int close_ibl_wait", 0x58);
static as::RegisterGlobalFunction s_MaskFromGfxFilterAllDispos("housedoor", asFUNCTION(MaskFromGfxFilterAllDispos), "void MaskFromGfxFilterAllDispos(const string& houseId)");
static as::RegisterGlobalFunction s_UnmaskFromGfxFilterAllDispos("housedoor", asFUNCTION(UnmaskFromGfxFilterAllDispos), "void UnmaskFromGfxFilterAllDispos(const string& houseId)");
static as::RegisterGlobalFunction s_MaskFromGfxFilterHouseFollow("housedoor", asFUNCTION(MaskFromGfxFilterHouseFollow), "void MaskFromGfxFilterHouseFollow(mobj::Handle root, const string& group)");
static as::RegisterGlobalFunction s_UnmaskFromGfxFilterHouseFollow("housedoor", asFUNCTION(UnmaskFromGfxFilterHouseFollow), "void UnmaskFromGfxFilterHouseFollow(mobj::Handle root, const string& group)");
static as::RegisterGlobalFunction s_HideHouseExcept("housedoor", asFUNCTION(HideHouseExcept), "void HideHouseExcept(const string& houseId, mobj::Handle house)");
static as::RegisterGlobalFunction s_HideHouseOnly("housedoor", asFUNCTION(HideHouseOnly), "void HideHouseOnly(const string& houseId, mobj::Handle house)");
static as::RegisterGlobalFunction s_ShowHouseExcept("housedoor", asFUNCTION(ShowHouseExcept), "void ShowHouseExcept(const string& houseId, bool gobj_show)");
static as::RegisterGlobalFunction s_ShowHouseOnly("housedoor", asFUNCTION(ShowHouseOnly), "void ShowHouseOnly(const string& houseId)");
static as::RegisterGlobalFunction s_HideHouseFollow("housedoor", asFUNCTION(HideHouseFollow), "void HideHouseFollow(mobj::Handle root, string group)");
static as::RegisterGlobalFunction s_ShowHouseFollow("housedoor", asFUNCTION(ShowHouseFollow), "void ShowHouseFollow(mobj::Handle root, string group)");
static as::RegisterGlobalFunction s_SetLightAnimAndIntensitySubMulAll("housedoor", asFUNCTION(SetLightAnimAndIntensitySubMulAll), "void SetLightAnimAndIntensitySubMulAll(const string& houseId, const string& light_anm_name, float intensity )");
static as::RegisterGlobalFunction s_SetLightIntensitySubMul("housedoor", asFUNCTION(SetLightIntensitySubMul), "void SetLightIntensitySubMul(const string& houseId, const string& light_name, float intensity)");
static as::RegisterGlobalFunction s_SetLightIntensitySubMulAll("housedoor", asFUNCTION(SetLightIntensitySubMulAll), "void SetLightIntensitySubMulAll(const string& houseId, float intensity)");
