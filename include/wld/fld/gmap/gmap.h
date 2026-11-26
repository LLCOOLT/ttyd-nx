#pragma once

// The field's map as a character (RTTI wld::fld::gmap::Gmap, derived from wld::map::MapBase;
// constructor 0x7100513b1c). Only what the natives use is mapped.

#include "nn/util/util_Color.h"
#include "types.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/fld/handles.h"
#include "wld/handle.h"
#include "wld/res/res.h"

namespace wld {
namespace fld {
namespace gmap {

// The map's entry in the field's data table (the array `wld::fld::data::s_data`, 0x98-byte
// entries found by name; 0x710051569c).
struct MapData {
    const char* m_Name;
    u8 pad_8[0x10 - 0x8];
    const char* m_MapId;     // 0x10 (gmap::GetMapId)
    const char* m_CourseId;  // 0x18 (gmap::GetCourseId)
};

class GmapStateManager;

class Gmap : public chr::Chr {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Gmap, chr::Chr>(); }

    // Declared first so that it stays the key function: the vtable is not emitted until the
    // destructor is written.
    ~Gmap() override;  // 0x7100513ccc
    void* getDefaultParam() override;  // 0x71005153fc: the type node (GetStaticType)
    void updateVisibility() override;  // 0x7100513f64
    void updateBefore() override;      // 0x7100513fc4
    void updateMove() override;        // 0x7100513fe4
    void updateHit() override;         // 0x7100513ff4
    void updateChildren() override;    // 0x7100513fd4

    // The model nodes called `name` (gmap::HideNode, ShowNode, IsHideNode, IsShowNode; 0x7100514940,
    // 0x7100514b28, 0x7100514d10, 0x7100514e20).
    void hideNode(const char* name, bool copyToChildren);
    void showNode(const char* name, bool copyToChildren);
    bool isHideNode(const char* name);
    bool isShowNode(const char* name);
    // The collision of the mesh `mesh` (0x71005151b0, 0x710051527c, 0x710051533c).
    void setDisableMeshCollision(const char* mesh, bool ignore, bool copyToChildren);
    void enableMeshCollision(const char* mesh, bool copyToChildren);
    void disableMeshCollision(const char* mesh, bool copyToChildren);

    u8 pad_chr[0xf50 - sizeof(chr::Chr)];
    // The colours blended over the map (gmap::SetBlendColor, SetBlendColor2).
    nn::util::Color4u8 m_BlendColor;   // 0xf50
    nn::util::Color4u8 m_BlendColor2;  // 0xf54
    const MapData* m_Data;             // 0xf58
    GmapStateManager* m_StateManager;  // 0xf60
    res::ResHandle m_ScriptRes;        // 0xf68: the map's script (the last place a partner's action is looked up)
    u8 pad_f88[0x10d8 - 0xf88];
    // Set while the map's Prepare state runs (0x71005138c0, 0x7100513974).
    bool m_Preparing;  // 0x10d8
    // The map's action 2 has been run on leaving the map (once: maplink::Manager::update and the
    // field's map change both test it).
    bool m_ExitActionRun;  // 0x10d9
};

// The script type gmap::Handle: wld/fld/handles.h. Its constructors:
inline GmapHandle::GmapHandle(Gmap* gmap) : Handle<Gmap>(gmap) {}
inline GmapHandle::GmapHandle(const GmapHandle& h) : Handle<Gmap>(h.get()) {}
inline GmapHandle::GmapHandle(const chr::ChrHandle& h) : Handle<Gmap>(chr::DynamicCast<Gmap>(h.get())) {}

}  // namespace gmap
}  // namespace fld
}  // namespace wld

// FAKE: see wld::chr::StaticChrType.
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::gmap::Gmap, wld::chr::Chr>();
