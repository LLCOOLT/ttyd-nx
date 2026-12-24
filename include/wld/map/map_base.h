#pragma once

// The base of the field's and the battle's maps, which are characters too (RTTI wld::map::MapBase).
// wld::fld::gmap::Gmap and wld::btl::map::Map derive from it.

#include "types.h"
#include "wld/chr/chr.h"

namespace fs {
class File;
class ElfFile;
}  // namespace fs

namespace wld {
namespace cam {
class RoadData;
}  // namespace cam
namespace map {

/**
 * The map's road camera: its .cam module and a copy of the table it holds (the object at
 * MapBase + 0xf30).
 */
struct RoadCamera {
    /** Takes a copy of the module's table once the module is loaded. */
    void setup();
    ~RoadCamera();

    bool m_Loaded;                  // 0x00
    const cam::RoadData* m_Data;    // 0x08: "data::fld::roadcam::data" in the module
    cam::RoadData* m_Copy;          // 0x10
    fs::ElfFile* m_File;            // 0x18

    RoadCamera() : m_Loaded(false), m_Data(nullptr), m_Copy(nullptr), m_File(nullptr) {}
    // FAKE: the class has its own operator delete, so that the destructor's last stores stay, as in sys::proc::Proc.
    static void operator delete(void* ptr) { ::operator delete(ptr); }
    // FAKE: the class has its own operator new, so that MapBase's vtable is stored before the memory is taken.
    static void* operator new(size_t size) { return ::operator new(size); }
};
static_assert(sizeof(RoadCamera) == 0x20, "RoadCamera layout");
static_assert(offsetof(RoadCamera, m_File) == 0x18, "RoadCamera layout");

class MapBase : public chr::Chr {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<MapBase, chr::Chr>(); }

    explicit MapBase(chr::Owner* owner)
        : Chr(owner, nullptr), m_CsbFile(nullptr), m_CtbFile(nullptr) {
        // Allocated in the body and not in the initialisers, as in the original.
        m_RoadCamera = new RoadCamera();
    }
    ~MapBase() override;
    /** The character's updates, which only run once the map has loaded (m_UpdateEnabled). */
    void update() override;
    void updateBefore() override;
    void updateMove() override;
    void updateHit() override;
    void updateModel() override;
    void* getChrType() override;

    /**
     * Starts loading the field map `model` from "contents:/<dir>/" with its collision (.csb, .ctb)
     * and road camera (.cam).
     */
    void load(const char* name, const char* dir, const char* model, const char* variant, const char* extra);
    /** Starts loading the battle map `model` from "contents:/<dir>/"; updateLoad finishes it. */
    void loadBattle(const char* name, const char* dir, const char* model, const char* variant);
    /** Finishes what loadBattle started once every file is ready; true when done. */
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
