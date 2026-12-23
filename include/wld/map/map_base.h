#pragma once

// The base of the field's and the battle's maps as characters (RTTI wld::map::MapBase, a
// wld::chr::Chr; vtable 0x7100ed42c8). wld::fld::gmap::Gmap and wld::btl::map::Map derive from it.

#include "types.h"
#include "wld/chr/chr.h"

namespace fs {
class File;
class ElfFile;
}  // namespace fs

namespace wld {
namespace map {

// The road camera table of a map ("data::fld::roadcam::data" in its .cam module; 0x140 bytes).
struct RoadCameraData {
    u8 pad_0[0x140];
};
static_assert(sizeof(RoadCameraData) == 0x140, "wld::map::RoadCameraData layout");

// The map's road camera: its .cam module and a copy of the table it holds (the object at
// MapBase + 0xf30).
struct RoadCamera {
    // Takes a copy of the module's table once the module is loaded.
    void setup();
    ~RoadCamera();

    bool m_Loaded;                  // 0x00
    const RoadCameraData* m_Data;   // 0x08: in the module
    RoadCameraData* m_Copy;         // 0x10
    fs::ElfFile* m_File;            // 0x18

    RoadCamera() : m_Loaded(false), m_Data(nullptr), m_Copy(nullptr), m_File(nullptr) {}
    // FAKE: class operator delete keeps the m_File / m_Loaded clears before the free (same
    // precedent as sys::proc::Proc).
    static void operator delete(void* ptr) { ::operator delete(ptr); }
    // FAKE: class operator new: a plain new-expression lets clang drop the MapBase vtable store
    // made before the allocation, which main keeps.
    static void* operator new(size_t size) { return ::operator new(size); }
};
static_assert(sizeof(RoadCamera) == 0x20, "RoadCamera layout");
static_assert(offsetof(RoadCamera, m_File) == 0x18, "RoadCamera layout");

class MapBase : public chr::Chr {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<MapBase, chr::Chr>(); }

    // Inlined into the derived constructors (Gmap's, 0x7100513b1c).
    explicit MapBase(chr::Owner* owner)
        : Chr(owner, nullptr), m_CsbFile(nullptr), m_CtbFile(nullptr) {
        // Allocated in the body: main stores MapBase's vtable before the allocation.
        m_RoadCamera = new RoadCamera();
    }
    ~MapBase() override;  // 0x710054387c
    // The map only runs the base updates while m_UpdateEnabled is set.
    void updateVisibility() override;  // 0x71005439e4
    void updateBefore() override;      // 0x71005439f4
    void updateMove() override;        // 0x7100543a14
    void updateHit() override;         // 0x7100543a24
    void updateChildren() override;    // 0x7100543a04
    void* getDefaultParam() override;  // 0x7100544898: the type node (GetStaticType)

    // Starts loading the field map `model` from "contents:/<dir>/" with its collision (.csb, .ctb)
    // and road camera (.cam) (0x7100543a34).
    void load(const char* name, const char* dir, const char* model, const char* variant, const char* extra);
    // The same for a battle map (0x71005444a8).
    void loadBattle(const char* name, const char* dir, const char* model, const char* variant);
    // Finishes the loads started by loadBattle once every file is ready; true when done
    // (0x7100544628).
    bool updateLoad();

    fs::File* m_CsbFile;        // 0xf20: the collision mesh
    fs::File* m_CtbFile;        // 0xf28: the collision tree
    RoadCamera* m_RoadCamera;   // 0xf30
};
static_assert(sizeof(MapBase) == 0xf40, "MapBase layout");
static_assert(offsetof(MapBase, m_CsbFile) == 0xf20, "MapBase layout");
static_assert(offsetof(MapBase, m_RoadCamera) == 0xf30, "MapBase layout");

}  // namespace map
}  // namespace wld

// Kept (possibly original): the node is instantiated in one file only (see wld::chr::StaticChrType).
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::map::MapBase, wld::chr::Chr>();
