#pragma once

// gfx::Manager, the renderer's owner of the nn::gfx device and the shared resources (RTTI names
// the class; its layout is only mapped where decompiled code reads it).

#include <array>
#include <cstring>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "gfx/cam/viewproj.h"
#include "fs/archive_property_file.h"
#include "gfx/command_buffer.h"
#include "fs/gfx_file.h"
#include "gfx/light_base.h"
#include "nn/g3d/g3d_ResShader.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/gfx/gfx_Texture.h"
#include "gfx/render_params.h"
#include "gfx/uniform_buffer_class.h"
#include "mem/manager.h"

#include "nn/gfx/gfx_DescriptorPool.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Device.h"
#include "nn/gfx/gfx_Enum.h"
#include "nn/gfx/gfx_Initialize.h"
#include "nn/gfx/gfx_Sampler.h"
#include "nn/g3d/g3d_Bounding.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/gfx/gfx_State.h"
#include "nn/gfx/gfx_Queue.h"
#include "nn/gfx/gfx_SwapChain.h"
#include "nn/gfx/gfx_ResTexture.h"
#include "nn/os/os_Mutex.h"
#include "nn/os/os_Thread.h"
#include "nn/util/util_BitArray.h"
#include "nn/util/util_StringUtil.h"
#include "nn/vi/vi_Api.h"
#include "nn/util/util_MathTypes.h"
#include "types.h"

namespace nn {
namespace g3d {
class MaterialObj;
class ResShaderArchive;
struct TextureRef;
}  // namespace g3d
namespace gfx {
class ResTextureFile;
template <class TTarget>
class TDevice;
}  // namespace gfx
}  // namespace nn
namespace fs {
class File;
}  // namespace fs
struct NVNsampler;

namespace gfx {
namespace filters {
class Silhouette;
}  // namespace filters

class Camera;
class ColorBuffer;
class TaskManager;
class FrameBuffer;
class DepthBuffer;
namespace models {
class BatchObj;
class DefaultObj;
}
class CommandBuffer;
class UniformBuffer;
class DelayDelete;
class LightGroup;
class ExtraMaterials;
class Manager;
class RenderObj;
class Shader;
struct GpuMemory;
struct TextureInitArg;

// The textures the game's resource archives provide (the manager keeps one at 0x5a78). The name
// is invented.
class TextureLibrary {
public:
    // An archive's textures (0x30 bytes).
    struct Entry {
        fs::BntxFile* m_File = nullptr;  // 0x00
        nn::gfx::ResTextureFile* m_Archive = nullptr;  // 0x08: set by update once the file is ready
        std::string m_Path;              // 0x10
        s32 m_Group;                     // 0x28: what findTexture is asked for (8: the defaults)
        bool m_IsLoaded = false;         // 0x2c
    };

    // What find looks for: archives of `*m_Group` holding the texture `*m_Prefix + *m_Name`.
    struct FindArg {
        const s32* m_Group;
        const std::string* m_Prefix;
        const std::string* m_Name;
    };

    // The descriptor slot of texture `name` in group `group`, invalid if none (0x710024bf2c).
    nn::gfx::DescriptorSlot findTexture(s32 group, const char* name);
    // The same, or the first default texture (group 8) when there is none (0x710024b5f0).
    nn::g3d::TextureRef findTextureOrDefault(s32 group, const char* name);
    // Texture `prefix + name` of group `group`, or no texture (0x710024b9a4).
    nn::g3d::TextureRef findTexture(s32 group, const std::string& prefix, const std::string& name);
    // The texture `arg` asks for among the loaded entries of [begin, end), or null (0x710024ba40).
    static nn::gfx::ResTexture* find(const FindArg& arg, const Entry* begin, const Entry* end);

    // Loads the start-up textures (0x710024a9f0; provisional name).
    void loadStartup();
    ~TextureLibrary();  // 0x7100310b74
    // Opens the archive `path` into group `group` of the map's or the display positions'
    // textures unless it is there already (0x710024b104, 0x710024b4a8; provisional names).
    void loadMap(s32 group, const char* path);
    void loadDispos(s32 group, const char* path);
    // Takes the archive of each entry whose file has become ready (0x710024a8f4).
    void update();

    // Whether every start-up archive is loaded.
    bool isStartupLoaded() const {
        for (const Entry& entry : m_Entries) {
            if (!entry.m_IsLoaded) {
                return false;
            }
        }
        return !m_Entries.empty();
    }

    explicit TextureLibrary(Manager* manager) : m_Manager(manager) {}

    Manager* m_Manager;                  // 0x00
    std::vector<Entry> m_Entries;        // 0x08: the start-up archives
    std::vector<Entry> m_MapEntries;     // 0x20
    std::vector<Entry> m_DisposEntries;  // 0x38
};
static_assert(sizeof(TextureLibrary) == 0x50, "TextureLibrary layout");
static_assert(sizeof(TextureLibrary::Entry) == 0x30, "TextureLibrary::Entry layout");
static_assert(offsetof(TextureLibrary::Entry, m_IsLoaded) == 0x2c, "TextureLibrary::Entry layout");

// The shader archives ("contents:/shaders/%s.bfsha"), by name (the manager keeps one at 0x5a70).
// The name is invented.
class ShaderLibrary {
public:
    // Opens the archive `name`, or every archive of the game's list when null, and adds it
    // (0x710024c2c8).
    void load(const char* name);
    // The archive called `name`, or null (0x710024fcbc).
    nn::g3d::ResShaderArchive* find(const char* name);

    // The archives' user pointers hold their files.
    std::unordered_map<std::string, nn::g3d::ResShaderArchive*> m_Archives;  // 0x00
};
static_assert(sizeof(ShaderLibrary) == 0x28, "ShaderLibrary layout");
// The same object under the name some callers use.
using ShaderArchiveSet = ShaderLibrary;

// The light probes of the map (gfx::GridLightProbe, named by the RTTI of its shared pointer's
// control block; the manager keeps one at 0x7460). A stack of probe levels, each loaded from
// "%s/%s.probe.header" and ".probe.bntx" under the search paths (src/unknown/71003b9134.cpp).
// Member names are invented.
class GridLightProbe {
public:
    // The header of the loaded probes: the baked sun's colour.
    struct Header {
        u8 pad_0[0x8];
        s32 m_ProbeCount;   // 0x08
        // The grid: probes along x, y and z, the origin and the spacing (EnvObj::apply).
        s32 m_CountX;       // 0x0c
        s32 m_CountY;       // 0x10
        s32 m_CountZ;       // 0x14
        f32 m_Origin[3];    // 0x18: before GridLightProbe::m_BaseOffset is added
        f32 m_Spacing[3];   // 0x24
        f32 m_SunColor[3];  // 0x30
        u8 pad_3c[0x40 - 0x3c];
        // The scale the lights' colours are multiplied by over the reference brightness (the
        // ratio SceneObjAfterPP::calc applies; provisional names).
        f32 m_LightScale;      // 0x40
        f32 m_LightReference;  // 0x44
        u8 pad_48[0x50 - 0x48];
        f32 m_YOffsetFlagValue;  // 0x50: 1.0 in every file but tik_05 (0.0); below FLT_EPSILON sets GridLightProbe::m_UsesGiVolumeYOffset
        u8 pad_54[0x60 - 0x54];
        // The probes (Probe, m_ProbeCount of them) follow.
    };
    // One loaded probe: the baked sun's direction, when it has one.
    struct Probe {
        u8 pad_0[0x44];
        f32 m_SunAzimuth;   // 0x44
        f32 m_SunAltitude;  // 0x48
        u16 m_HasSun;       // 0x4c: set in the sets with a baked sun of their own
        u16 m_IsEnabled;    // 0x4e: set in every shipped file (ProbeRef::m_HasSun)
    };
    static_assert(sizeof(Header) == 0x60, "GridLightProbe::Header");
    static_assert(sizeof(Probe) == 0x50, "GridLightProbe::Probe");

    explicit GridLightProbe(Manager* manager) : m_Manager(manager) {}

    // Loads the probes `name` with the sub probes `subProbes` (0x71003b9e78).
    // False when no header could be opened.
    bool load(bool keepLevels, const char* name, const std::vector<std::string>& subProbes);
    // Drops the probes pushed last (0x71003b9504).
    void pop();
    // Resets the probes; without `keepLevels` also drops the files of the top level and the sub
    // probes (0x71003ba638).
    void reset(bool keepLevels);
    // Pushes a level of the probes `name`, from the first search path that has its header
    // (0x71003b9628).
    bool push(const char* name);
    // Adds a directory the probes are looked for in (0x71003baab0).
    void addSearchPath(const char* path);
    // The slot of the base probes' texture `name`, invalid if none (0x71003bad74).
    nn::gfx::DescriptorSlot findTexture(const char* name) const;
    ~GridLightProbe();  // 0x71003b9134
    // The slot of the probes' texture `name`, invalid if none (0x71003bae90, which data/functions.csv
    // names gfx::GridLightProbe::findLevelTexture).
    nn::gfx::DescriptorSlot findLevelTexture(const char* name) const;

    // A probe of the header and whether it has a sun (16 bytes).
    struct ProbeRef {
        const Probe* m_Probe;  // 0x00: in the header's entries (0x50 bytes each, from +0x60)
        bool m_HasSun;         // 0x08: the entry's u16 at +0x4e is set
        const Probe* get() const { return m_Probe; }
    };
    // The levels push and pop keep.
    static const s32 LEVEL_COUNT = 2;

    Manager* m_Manager;  // 0x00
    s32 m_Depth = 0;  // 0x08: pushes not popped yet
    std::vector<std::string> m_SearchPaths;  // 0x10 (addSearchPath)
    std::string m_Name;                      // 0x28: of the base probes (load)
    fs::File* m_HeaderFile = nullptr;        // 0x40: "%s/%s.probe.header"
    Header* m_Header = nullptr;  // 0x48
    s32 pad_50 = 0;
    std::vector<ProbeRef> m_Probes;  // 0x58: m_Header's probes
    fs::File* m_TextureFile = nullptr;  // 0x70: "%s/%s.probe.bntx"
    // The probes' textures ("yoffsets", "shadowLight"; GIVolumes::applyProbeShadow).
    void* m_Textures = nullptr;  // 0x78
    // Per level: the files pushed, the names of the sets, and the id the level was pushed for.
    // FAKE: an allocator that declares construct() keeps libc++'s element-by-element relocation
    // when a level's vector grows (main's push has the loop, not a memcpy).
    template <class T>
    struct LevelAllocator : std::allocator<T> {
        template <class U>
        struct rebind {
            typedef LevelAllocator<U> other;
        };
        LevelAllocator() {}
        template <class U>
        LevelAllocator(const LevelAllocator<U>&) {}
        void construct(T* p, const T& v) { ::new (static_cast<void*>(p)) T(v); }
    };
    std::vector<fs::File*, LevelAllocator<fs::File*> > m_LevelFiles[LEVEL_COUNT];  // 0x80
    std::vector<std::string> m_LevelNames[LEVEL_COUNT];  // 0xb0
    std::string m_LevelIds[LEVEL_COUNT];                 // 0xe0
    bool m_UsesGiVolumeYOffset = true;                            // 0x110: header +0x50 < FLT_EPSILON; the use_gi_volumes_yoffset shader option (only tik_05)
    // A sub probe set of the map (0x50 bytes).
    struct SubProbe {
        std::string m_Name;      // 0x00
        std::string m_Path;      // 0x18
        fs::File* m_HeaderFile;  // 0x30
        Header* m_Header;        // 0x38
        fs::File* m_TextureFile; // 0x40
        void* m_Textures;        // 0x48
    };
    std::vector<SubProbe> m_SubProbes;  // 0x118
    s32 m_SubProbeIndex = 0;            // 0x130: one past the sub probe in use, or 0
    u8 pad_134[0x140 - 0x134];
    nn::util::Vector3fType m_BaseOffset = {nn::util::neon::VectorZero()};  // 0x140: where the probes are sampled from

    // Uses the sub probe set called `name`, or none (only inlined copies exist).
    void selectSubProbe(const char* name);
    // The header of the sub probe set in use, else of the probes, for loaded probes (only inlined
    // copies exist).
    const Header* getLevelHeader() const {
        size_t index = m_SubProbeIndex - 1;
        if (index < m_SubProbes.size()) {
            return m_SubProbes[index].m_Header;
        }
        return m_Header;
    }
    // The header of the sub probe set in use, else of the probes (only inlined copies exist).
    const Header* getSunHeader() const;
    void getSunColor(f32& red, f32& green, f32& blue) const;
    // The two numbers the lights' colours are scaled by, from the header getSunHeader gives. False,
    // writing nothing, without a header (inlined at link time into TileBasedObj::calcPost; the name is
    // invented).
    bool getLightScale(f32& scale, f32& reference) const;
    // The baked sun of the probes: its colour from the header, its direction from the first probe
    // that has one. Writes nothing without a header (inlined at link time into Renderer::sendEvent).
    void getBakeSun(f32& azimuth, f32& altitude, f32& red, f32& green, f32& blue) const;
};
static_assert(offsetof(GridLightProbe, m_TextureFile) == 0x70, "GridLightProbe layout");
static_assert(offsetof(GridLightProbe, m_BaseOffset) == 0x140, "GridLightProbe layout");
static_assert(sizeof(GridLightProbe::ProbeRef) == 0x10, "GridLightProbe::ProbeRef layout");
static_assert(offsetof(GridLightProbe::ProbeRef, m_HasSun) == 0x8, "GridLightProbe::ProbeRef layout");
static_assert(sizeof(GridLightProbe::SubProbe) == 0x50, "GridLightProbe::SubProbe layout");
static_assert(offsetof(GridLightProbe::SubProbe, m_Textures) == 0x48, "GridLightProbe::SubProbe layout");
// The name the renderer's code uses.
using LightProbeManager = GridLightProbe;

// The effect render parameters (the renderer keeps one at 0x378). The name is invented.
class EffectParamsSet {
public:
    // Switches to the effect parameters `id` (0x71009ecf0c).
    bool change(const char* id, size_t length, bool immediate, bool tryOther);

    // The defaults renderer initialization starts the effect parameters from: member initializers
    // (main value-initializes the set, clearing all 0x60 bytes first).
    u8 pad_0[0x20] = {};  // cleared by change
    nn::util::Vector3fType m_MetalIBLIntensity = {nn::util::neon::VectorSet(1.0f, 1.0f, 1.0f, 0.0f)};  // 0x20: "metalIBLIntensity"
    s32 m_NonMetalBeautyLightingRatio = 100;  // 0x30: "nonMetalBeautyLightingRatio"
    f32 m_NonMetalExposureOnUnlit = 0.0f;     // 0x34: "nonMetalExposureOnUnlit"
    s32 m_MetalIBLToGray = 0;                 // 0x38: "metalIBLToGray"
    bool m_ReduceSceneEV = false;             // 0x3c: "reduceSceneEV"
    std::string m_Id;  // 0x40: of the parameters in use
};
static_assert(sizeof(EffectParamsSet) == 0x60, "EffectParamsSet layout");
static_assert(offsetof(EffectParamsSet, m_Id) == 0x40, "EffectParamsSet layout");

struct ModelAnimSet;

// The gobj data among a model archive's files (8 bytes): found through the archive's ELF modules
// ("wld::fld::data::data"). DefaultObj's constructor makes one per model of the archive; the
// name is invented.
class GobjFile {
public:
    // Looks the data up in `blocks`' archive (0x7100925e74).
    explicit GobjFile(fs::ResFile::BlockTable* blocks);

    // One instance record of a group's shape, version 2 (0x40 bytes). Later versions use Point.
    struct PointV2 {
        f32 m_Matrix[3][3];  // 0x00: the three rows of the rotation and scale
        f32 m_Position[3];   // 0x24
        // 0x30: unsigned numbers the batch keeps as floats in the instance's user data: the
        // variant (GrassDrawObj::calc: the albedo texture-array layer), the sway phase, the size
        // in percent, and a running id.
        u32 m_User[4];
    };
    // One instance record of a group's shape, the layout of every version but 2 (0x50 bytes).
    struct Point {
        f32 m_Matrix[3][3];  // 0x00
        f32 m_Position[3];   // 0x24
        u32 m_User[4];       // 0x30: as in PointV2
        // 0x40: the instance's sway vector, taken only when m_SwayFlag is 1 (else the batch uses
        // (0, 1, 0, 0)).
        f32 m_Sway[3];
        f32 m_SwayFlag;  // 0x4c
    };
    // One run of instances of one shape (0x20 bytes; the rest is not mapped).
    struct GroupShape {
        // Into GobjManager::m_Groups; createBatchObj gives its entry the last shape's.
        u32 m_GroupIndex;  // 0x00
        u8 pad_4[0x8 - 0x4];
        u32 m_ShapeIndex;  // 0x08: of the model
        u8 pad_c[0x14 - 0xc];
        u32 m_PointCount;     // 0x14
        const void* m_Points;  // 0x18: PointV2 records in version 2, else Point
    };
    // One group of the data (0x18 bytes).
    struct Group {
        u32 m_Id;  // 0x00: the data_GobjRes group number (1.. in usu_00)
        u8 pad_4[0x8 - 0x4];
        // createBatchObj adds every shape of the group, so a group can hold several runs.
        const GroupShape* m_Shapes;  // 0x08
        u32 m_ShapeCount;            // 0x10
        u8 pad_14[0x18 - 0x14];
    };
    // The header m_Data points at ("wld::fld::data::data"); each count comes before its pointer.
    struct Header {
        u32 m_Version;  // 0x00: 2 for the 0x40-byte instance record, any other for 0x50
        u32 m_PointCount;  // 0x04
        const void* m_Points;  // 0x08
        u32 m_DisposCount;     // 0x10
        u8 pad_14[0x18 - 0x14];
        const void* m_Dispos;  // 0x18
        u32 m_EmitterCount;    // 0x20
        u8 pad_24[0x28 - 0x24];
        const void* m_Emitters;  // 0x28
        u32 m_GroupCount;        // 0x30
        u8 pad_34[0x38 - 0x34];
        const Group* m_Groups;  // 0x38
    };
    const Header* getHeader() const { return reinterpret_cast<const Header*>(m_Data); }

    // Its header.
    const s32* m_Data;  // 0x00
};
static_assert(sizeof(GobjFile) == 0x8, "GobjFile layout");
static_assert(sizeof(GobjFile::PointV2) == 0x40, "GobjFile::PointV2 layout");
static_assert(offsetof(GobjFile::PointV2, m_User) == 0x30, "GobjFile::PointV2 layout");
static_assert(sizeof(GobjFile::Point) == 0x50, "GobjFile::Point layout");
static_assert(offsetof(GobjFile::Point, m_SwayFlag) == 0x4c, "GobjFile::Point layout");
static_assert(sizeof(GobjFile::GroupShape) == 0x20, "GobjFile::GroupShape layout");
static_assert(offsetof(GobjFile::GroupShape, m_Points) == 0x18, "GobjFile::GroupShape layout");
static_assert(sizeof(GobjFile::Group) == 0x18, "GobjFile::Group layout");
static_assert(offsetof(GobjFile::Group, m_ShapeCount) == 0x10, "GobjFile::Group layout");

// The data of a group of graphics objects. Only the grass pass is mapped; the name is invented.
class GobjGroup {
public:
    // What snd::Gobj takes the touch radius of an instance from (not mapped further).
    struct Shape {
        u8 pad_0[0x10];
        f32 m_Radius;  // 0x10
    };
    // An instance state that snd::Gobj waits for after a crush: grown back.
    static const s32 INSTANCE_STATE_GROWN = 3;

    // The animation slots a crush and the growing back play through, in turn.
    static const s32 SLOT_COUNT = 7;
    // An instance state set when a slot plays the crush.
    static const s32 INSTANCE_STATE_CRUSHED = 1;

    virtual ~GobjGroup();
    virtual void vfunc2();
    virtual void finalize();

    u8 pad_8[0x650 - 8];
    Shape* m_Shape;  // 0x650
    u8 pad_658[0x958 - 0x658];
    // The animations of each slot ("C1_H_Hit_C2" crushes, "C2_H_Return_C1" grows back).
    ModelAnimSet* m_SlotAnims[SLOT_COUNT];  // 0x958
    // The eighth set: the crushed pose that waiting instances hold.
    ModelAnimSet* m_HeldAnims;  // 0x990
    // The state of each slot, by ModelEntry::m_StateSlots.
    s32 m_InstanceStates[SLOT_COUNT];  // 0x998
    s32 m_HeldState;                   // 0x9b4
    // How strongly each slot's pose (and the held one) counts.
    f32 m_SlotWeights[SLOT_COUNT + 1];  // 0x9b8
    s32 m_NextSlot;    // 0x9d8: the slot the next crush or growing back takes
    s32 m_HitSlot;     // 0x9dc: the slot of this frame's crush, or -1
    s32 m_ReturnSlot;  // 0x9e0: the slot of this frame's growing back, or -1
    u8 pad_9e4[0xb00 - 0x9e4];
    // The bounding box of the group's model, if it has one (then one radius covers every
    // instance).
    math::Vec3 m_BoundingMax;  // 0xb00
    math::Vec3 m_BoundingMin;  // 0xb10
    bool m_HasBoundingBox;     // 0xb20
    u8 pad_b21[0xc4c - 0xb21];
    s32 m_GrassPass;  // 0xc4c: the GrassDrawObj::Pass its grass models are drawn in
};
static_assert(offsetof(GobjGroup, m_NextSlot) == 0x9d8, "GobjGroup layout");
static_assert(offsetof(GobjGroup, m_GrassPass) == 0xc4c, "GobjGroup layout");
static_assert(sizeof(GobjGroup::Shape) == 0x14, "GobjGroup::Shape layout");
static_assert(offsetof(GobjGroup::Shape, m_Radius) == 0x10, "GobjGroup::Shape layout");

// The graphics objects (gobj) of the map (the manager keeps one at 0x5a80). Only the switches
// the gfx natives set are mapped; the name is invented.
class GobjManager {
public:
    // Removes `obj` from the batched models (0x7100926b34; DefaultObj::destroy hands back each
    // model it was given; provisional name).
    void removeBatchObj(models::BatchObj* obj);
    ~GobjManager();  // 0x7100310628

    // One group of graphics objects (0x38 bytes; GrassDrawObj reads only its data).
    // The group's name ("...Grass...", "...Wheat...": snd::Gobj picks its sounds by it) comes
    // first; snd::Gobj reads both through ModelEntry::m_Owner.
    struct Group {
        char m_Name[0x20];     // 0x00
        // The group's files, released by releaseMap (provisional names).
        fs::File* m_ModelFile = nullptr;  // 0x20
        fs::File* m_DataFile = nullptr;   // 0x28
        std::unique_ptr<GobjGroup> m_Data;  // 0x30: null for an unused group
    };
    // A model of a group (0x48 bytes; the grass draws walk them).
    struct ModelEntry {
        ModelEntry() = default;
        ModelEntry(const ModelEntry& other);
        ModelEntry(ModelEntry&&) = default;
        ModelEntry& operator=(const ModelEntry&) = default;
        ModelEntry& operator=(ModelEntry&& other) {
            m_Owner = other.m_Owner;
            m_Model = other.m_Model;
            m_GroupIndex = other.m_GroupIndex;
            m_StateSlots = std::move(other.m_StateSlots);
            m_Timers = std::move(other.m_Timers);
            return *this;
        }

        GobjManager* m_Owner;         // 0x00
        // FIXME: snd::Gobj reads it as a models::BatchObj (its m_Source, m_Groups and
        // m_Instances); the grass draws as a DefaultObj.
        models::DefaultObj* m_Model;  // 0x08
        s32 m_GroupIndex;             // 0x10: into m_Groups
        // Per instance of m_Model, its slot in m_Data's instance states (-1: none; SLOT_COUNT:
        // crushed and waiting).
        std::vector<s32> m_StateSlots;  // 0x18
        // Per instance, the game frames it has waited since its crush (provisional name).
        std::vector<f32> m_Timers;      // 0x30

        // Crushes instance `instance`: starts a crush slot of the group this frame unless one
        // was started already (0x7100927240; provisional name).
        void crushInstance(s32 instance);
        // Grows instance `instance` back the same way (0x7100927400; GrassDrawObj::calc).
        void restoreInstance(s32 instance);
        // The state slot of instance `instance` (-1: none), and whether the group's animation of that
        // slot is in state `state`. Only copies inlined at link time exist (GrassDrawObj::calc; the
        // names are invented).
        s32 getStateSlot(s32 instance) const;
        bool isInstanceState(s32 instance, s32 state) const;
    };

    explicit GobjManager(Manager* manager) : m_Manager(manager) {}

    Manager* m_Manager;  // 0x00: whose renderer holds the "Grass" object (GobjInfluencerComponent::calc)
    Group m_Groups[16];  // 0x08
    std::vector<ModelEntry> m_Models;  // 0x388
    s32 m_DrawPass = 0;  // 0x3a0: set by the grass draws (0 drawGrass, 1 drawShadowCaster)
    s32 pad_3a4 = 0;     // 0x3a4: cleared by the grass draws
    // Frames a crushed instance waits before it grows back (GrassDrawObj::calc; provisional name).
    s32 m_RestoreFrames;  // 0x3a8
    // What the grass influence map is filled with where nothing touches it: the first value is
    // used while m_InfluenceMode is not 1 (GrassDrawObj::calc; provisional names).
    f32 m_InfluenceFill[2];  // 0x3ac
    // The batched models lean along their sway, and the sway's scale (BatchObj::m_TiltsBySway and
    // m_SwayScale, handed on by GrassDrawObj::calc; provisional names).
    bool m_TiltsBySway;  // 0x3b4
    u8 pad_3b5[0x3b8 - 0x3b5];
    f32 m_SwayScale;     // 0x3b8
    f32 m_BatchRadius;   // 0x3bc: of the batched models' frustum test (provisional name)
    bool m_IsAnimePaused;  // 0x3c0
    u8 pad_3c1[0x3c4 - 0x3c1];
    // The frames each gfx::grass::GrassModel animation set runs ahead of the one before
    // (provisional name).
    f32 m_AnimFrameOffset;  // 0x3c4
    // The map's batched object settings: 1.5 each, then the map's wld::fld::data::GobjParam
    // (all but the second; wld::fld::Manager::disposMap). Their readers are not traced
    // (provisional name).
    f32 m_MapParams[9];  // 0x3c8
    // How far above or below an influencer the grass still bends (GrassDrawObj::calc writes it
    // to the grass constants; provisional name).
    f32 m_InfluenceReach;  // 0x3ec
    // Handed to every GrassModel animation set (ModelAnimSet + 0x68; provisional name).
    void* m_AnimClock = nullptr;     // 0x3f0
    // 1 picks the second of m_InfluenceFill (provisional name).
    s32 m_InfluenceMode = 0;   // 0x3f8
    bool m_DrawsModel = false;     // 0x3fc
    u8 pad_3fd[0x400 - 0x3fd];
    // The grass programs GrassModel::drawShapes loads, by its option bits: the main pass, the
    // fit programs ("GobjFitShader") and the shadow pass (provisional names). One struct: main
    // clears all three at once (the constructor inlined into Manager::initialize).
    struct GrassShaders {
        std::shared_ptr<Shader> m_Main[0x1000];          // 0x00000
        std::shared_ptr<Shader> m_Fit[0x1000];           // 0x10000
        std::array<std::shared_ptr<Shader>, 8> m_Shadow; // 0x20000
    };
    GrassShaders m_Shaders;  // 0x400

    // Creates the batched model of group `group` of the gobj data `data` (a GobjFile::Header) for
    // `model`, adds an instance for every point of the group's shapes, and enters it in m_Models.
    // Returns that new entry; its m_Model is the batch (0x7100926410; DefaultObj's constructor;
    // provisional name).
    ModelEntry* createBatchObj(models::DefaultObj* model, const void* data, s32 group);
    // Creates the grass programs of every option set (0x71009275c0; wld::fld::Manager::enterMap).
    void enterMap();
    // Drops the grass programs (0x7100927a54; wld::fld::Manager::exitMap).
    void exitMap();
    // Releases the map's gobj files (0x7100926e24; wld::fld::Manager::releaseMap).
    void releaseMap();
};
static_assert(sizeof(GobjManager::Group) == 0x38, "GobjManager::Group layout");
static_assert(offsetof(GobjManager::Group, m_Data) == 0x30, "GobjManager::Group layout");
static_assert(sizeof(GobjManager::ModelEntry) == 0x48, "GobjManager::ModelEntry layout");
static_assert(offsetof(GobjManager::ModelEntry, m_Timers) == 0x30, "GobjManager::ModelEntry layout");
static_assert(sizeof(GobjManager::GrassShaders) == 0x20080, "GobjManager::GrassShaders layout");
static_assert(offsetof(GobjManager::GrassShaders, m_Shadow) == 0x20000, "GobjManager::GrassShaders layout");

// The argument of the renderer's events (Renderer::sendEvent): event 12 before a scene that picks
// collect types 2 or 4 draws (the command buffer), event 0 when Manager::main changes the render
// resolution (the size, as floats). Only those members are traced.
struct SceneDrawEvent {
    f32 m_Width = 0.0f;   // 0x00: event 0
    f32 m_Height = 0.0f;  // 0x04
    f32 m_Param0 = 0.0f;  // 0x08: 8 for the menus' dim event
    f32 m_Param1 = 0.0f;  // 0x0c
    f32 m_Param2 = 0.0f;  // 0x10: 0.75 for the menus' dim event
    f32 m_Param3 = 0.0f;  // 0x14: 1 in the setting window's
    u64 pad_18[2] = {};
    s32 m_Arg = 0;        // 0x28: 2 for event 0 (meaning not traced)
    CommandBuffer* m_Buffer = nullptr;  // 0x30
    std::string m_Name;                 // 0x38
};
static_assert(offsetof(SceneDrawEvent, m_Buffer) == 0x30, "SceneDrawEvent layout");
static_assert(offsetof(GobjManager, m_MapParams) == 0x3c8 && offsetof(GobjManager, m_InfluenceReach) == 0x3ec,
              "GobjManager layout");

class Renderer {
public:
    // Binds `material`'s constants of buffer `bufferIndex` for the next draw (0x710034d9f8; not
    // decompiled yet).
    void bindMaterial(CommandBuffer& buffer, nn::g3d::MaterialObj* material, s32 bufferIndex);
    // A render object the renderer draws, by name ("SSAO", "EventFilter", ...), in the order of
    // their priorities.
    struct Entry {
        // The entry of `obj` called `name` (cut to 31 characters), which `deleter` destroys.
        template <class Deleter>
        Entry(const char* name, s32 priority, RenderObj* obj, Deleter&& deleter)
            // FAKE: the name is copied in the initialiser of m_Priority, before m_Obj is made
            // (main copies it before the unique pointer's stores), and m_Obj is moved from a
            // unique pointer of the lambda, whose converting constructor builds the
            // std::function in place (main stores its vtable before its target pointer).
            : m_Priority((nn::util::Strlcpy(m_Name, name, sizeof(m_Name)), priority)),
              m_Obj(std::unique_ptr<RenderObj, Deleter>(obj, static_cast<Deleter&&>(deleter))) {}

        char m_Name[0x20];  // 0x00
        s32 m_Priority;     // 0x20
        std::unique_ptr<RenderObj, std::function<void(RenderObj*)>> m_Obj;  // 0x30
    };

    void setUsesNormalOffset(bool uses) { m_UsesNormalOffset = uses; }
    void setAppliedType(s32 type) { m_AppliedType = type; }
    void setSilhouetteType(s32 type) { m_SilhouetteType = type; }

    // The render object called `name` if it is a T, else null.
    template <class T>
    T* find(const char* name) {
        std::vector<Entry>::iterator it = m_Entries.begin();
        std::vector<Entry>::iterator end = m_Entries.end();
        for (; it != end; ++it) {
            if (strcmp(it->m_Name, name) == 0) {
                break;
            }
        }
        if (it == end) {
            return nullptr;
        }
        return dynamic_cast<T*>(it->m_Obj.get());
    }

    // The pass of m_Views that isVisible tests against m_CullSphere rather than a view volume.
    static const s32 PASS_CULL_SPHERE = 7;
    // The events sendEvent handles itself before passing them on (provisional names).
    enum Event {
        EVENT_RESET_LIGHT_CAST_SHADOW = 1,
        EVENT_LIGHT_PROBES_LOADED = 2,
        // calc sends it to every render object when the sun's azimuth or altitude changed.
        EVENT_SUN_MOVED = 3,
        // A map is set up: wld::fld::Manager::disposMap, and the battle map's init state.
        EVENT_MAP_READY = 6,
        EVENT_TO_TARGET = 8,
        EVENT_STARTUP = 9,
        EVENT_BEGIN_FILTERS = 0x13,
        EVENT_END_FILTERS = 0x14,
    };

    // Runs the render objects' calc and blends the render parameters (0x71003481b4).
    void calc();
    // Draws the render objects in the order of their priorities (0x710034909c).
    void draw(CommandBuffer& buffer);
    // Hands `params` to the lights and render objects that use them (0x710034a574). With `fetch`
    // it goes the other way: `params` is overwritten with what those objects hold now (the
    // "const" is the original's), and with `clearProbes` as well its sub probe and place are
    // cleared, else the sub probe is set to the one in use.
    void applyRenderParams(const RenderParams& params, bool fetch, bool clearProbes);
    // Loads the light probe of `params` (or the default one) (0x710034a38c).
    void applyLightProbe(const RenderParamsEntry& params);
    // Gives the "Environment" object the cube maps of `params` (0x710034a498).
    void applyIblTextures(const RenderParams& params);
    // A new light group called `name`, which the renderer keeps until destroyLightGroup
    // (0x710034d528).
    std::shared_ptr<LightGroup> createLightGroup(const char* name);
    void destroyLightGroup(const std::shared_ptr<LightGroup>& group);  // 0x710034d720
    // Whether `sphere` (and `aabb`) can be seen from pass `pass` (0x710034d8d4, 0x710034d928).
    bool isVisible(u64 pass, const nn::g3d::Sphere& sphere) const;
    bool isVisible(u64 pass, const nn::g3d::Aabb& aabb, const nn::g3d::Sphere& sphere) const;
    // Binds the uniform block of `material` unless the draw thread bound it last (0x710034d9f8).
    void bindMaterialBlock(CommandBuffer& buffer, const nn::g3d::MaterialObj& material, s32 bufferIndex);
    // Binds `block`, a model instance set's own copy of the uniform block of `material`, as the
    // material block of the vertex and pixel stages (only inlined copies exist in main, in
    // gfx::models::ExtObj; defined in renderer.cpp, so the callers' closing tail calls stay).
    void bindMaterialBlock(CommandBuffer& buffer, const nn::g3d::MaterialObj& material, const UniformBuffer& block);
    // Reads the depth prepass flags of `id` from the "optimization" archive (0x710034db24).
    void loadOptimization(const std::string& id);
    // Drops what the last parameters loaded and loads `id` again; whether it loaded (0x710034e04c).
    bool reloadRenderParams(const std::string& id, bool apply, bool resetEnv);
    // Reads or writes the renderer's own "after_ref", "env", "event" and "etc" settings; `reset`
    // puts the defaults back first (0x71003503d0).
    void exchangeEnvParams(fs::ArchiveProperties::Property* property, bool reset);

    // Removes the render object called `name` (0x7100349ee4).
    void remove(const char* name);
    // Whether the object of `entry` takes part in the draw at its priority (inlined into draw; a
    // byte, not a bool: draw tests the value as an integer).
    u8 isDrawnAt(const Entry& entry) const;
    // Puts back the defaults of the character and item settings (inlined into startup,
    // reloadRenderParams and, the character half, changeCharaParams).
    void resetCharaSettings() {
        // This order (not the members') gives main's store schedule in changeCharaParams and
        // reloadRenderParams.
        m_PeraCharaUseSubSetting = false;
        m_PeraCharaSubSettingApplied = false;
        m_PeraCharaDirection = 0.2f;
        m_PeraCharaIndirectIntensity = 0.85f;
        m_PeraCharaEmission = 0.15f;
        m_PeraCharaProbeShadowIntensity = 1.0f;
        m_PeraCharaShadingType = 0.5f;
        m_PeraCharaLightingRatio = 100;
        m_PeraCharaEnableAddColorParam = false;
        m_PeraCharaDirectIntensity = 1.0f;
        m_PeraCharaAddColorParam._v = nn::util::neon::VectorZero();
    }
    void resetItemSettings() {
        struct ItemSettings {
            s32 m_NonMetalBeautyLightingRatio = 100;
            f32 m_NonMetalExposureOnUnlit = 0.0f;
            s32 m_MetalIBLToGray = 0;
            nn::util::Vector3fType m_MetalIBLIntensity{1.0f, 1.0f, 1.0f};
            s32 m_CoatIBLToGray = 0;
            nn::util::Vector3fType m_CoatIBLIntensity{1.0f, 1.0f, 1.0f};
            bool m_ReduceSceneEV = false;
            bool m_UseSubSetting = false;
            nn::util::Vector3fType m_StarstoneIBLIntensity{1.0f, 1.0f, 1.0f};
        };
        static_assert(sizeof(ItemSettings) == 0x60, "ItemSettings size mismatch");
        m_ItemSubSettingApplied = false;
        *reinterpret_cast<ItemSettings*>(&m_ItemNonMetalBeautyLightingRatio) = ItemSettings();
    }
    // The parameters of category `category`, or the current ones (inlined into the
    // changeSubRenderParams functions).
    const RenderParamsEntry* findParams(const char* category) const {
        for (std::vector<RenderParamsEntry>::const_iterator it = m_Params.begin(); it != m_Params.end(); ++it) {
            if (strcmp(it->m_Category, category) == 0) {
                return &*it;
            }
        }
        return m_CurrentParams.get();
    }

    // The render object called `name`, or null (0x710034a1e4).
    RenderObj* findObj(const char* name);

    // Adds `obj` to the objects the renderer draws, as `name`, at draw priority `priority`
    // (0x71003496b0, named by its deleter's lambda). The renderer destroys the object when the
    // entry goes.
    void _addImpl(RenderObj* obj, const char* name, s32 priority);
    void add(RenderObj* obj, const char* name, s32 priority) { _addImpl(obj, name, priority); }
    // Moves the render object called `name` to `priority` (0x710034a248).
    void setDrawPriority(const char* name, s32 priority);
    // Loads the render parameters `id` (a map's name, or "fld_default"): its own settings from
    // render_params.data, its categories from "<id>_Sub" in sub_render_params.data, and (unless
    // `inheritProbe`) the light probes called `id`; `withOptimization` also reads the depth
    // prepass flags of `id` (0x710034e1f0). False when render_params.data has no set `id`.
    bool loadRenderParams(const std::string& id, bool withOptimization, bool inheritProbe);
    // Drops the parameters a "begin other render params" set (0x710035226c).
    void clearOtherRenderParams();
    // What the boot scene calls once the start-up data is loaded (0x710034ddf0; provisional name).
    void startup();
    // gfx::Manager allocates the renderer (0x27c0 bytes), constructs it (0x7100346284), deletes
    // the one before (0x710034681c) and then calls initialize, which creates the lights
    // (0x7100347250; provisional name).
    explicit Renderer(Manager& manager);
    ~Renderer();
    void initialize();

    // Switches to the character, item and other render parameters `id` (0x7100350c78,
    // 0x7100350f40).
    // They return false when `tryOther` is set and the archive has no such parameters.
    bool changeCharaParams(const char* id, size_t length, bool reset, bool tryOther);
    bool changeItemParams(const char* id, size_t length, bool reset, bool other, bool tryOther);
    // Ends BeginOtherRenderParams (0x71003524dc).
    void endOtherRenderParams();
    // Blends towards the sub render parameters `id` over `sec` seconds (0x710035133c), by place
    // (0x7100351be0), or sets the blend rate directly (0x710035181c).
    // They return whether render parameters are loaded.
    // Uses asm label for the legacy ...iif mangled name in data/functions.csv; main declared sec before mode/ease.
    // FAKE: declared with the symbol name of the original as an asm label.
    bool changeSubRenderParams(std::string id, f32 sec, s32 mode, s32 ease)
        __asm__("_ZN3gfx8Renderer21changeSubRenderParamsENSt3__112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEEiif");
    bool changeSubRenderParamsByPlace(std::string place, f32 sec);
    bool changeSubRenderParamsDirect(const std::string& id, f32 rate, bool noFinish);
    // The name of the sub render parameters in use, "Undefined" before any (main inlines it at its link).
    std::string getSubRenderParamsName() const;
    // Switches the grid light probe to `id` (0x7100351fa8).
    void changeGridLightProbe(const char* id, size_t length);
    // Sets the state of the sub settings of `place` (0x7100351e3c).
    void setSubSettingPlaceState(std::string place, s32 state);
    // Passes `event` with `arg` to every render object (0x710034d214).
    void sendEvent(s32 event, const void* arg);

    // Forgets what the calling draw thread bound last, so that the next element drawn binds
    // everything again (0x710034db8c).
    void clearDrawCache();
    // m_DrawCaches entries: the skeleton's matrix palette and the shape's block that
    // DefaultObj::setupShape binds (the other entries are not traced).
    static const s32 DRAW_CACHE_SKELETON = 3;
    static const s32 DRAW_CACHE_SHAPE = 4;
    // Whether the calling draw thread's cache entry `entry` already holds `address`; records it
    // when not, so that the caller binds it. Always false while m_UsesDrawCache is clear. Only
    // inlined copies exist.
    inline bool isCachedConstantBuffer(s32 entry, const nn::gfx::GpuAddress& address);

    Manager* m_Manager;  // 0x00
    std::vector<Entry> m_Entries;  // 0x08
    // The player's position, which the player silhouette is centred above (provisional name).
    math::Vec3 m_PlayerPosition;      // 0x20
    math::Vec3 m_LightCastShadowPos;  // 0x30
    s32 m_LightCastShadowMode = 0;    // 0x40: SetFixedModeForLightCastShadow
    u8 pad_44[0x48 - 0x44];
    std::vector<std::shared_ptr<LightGroup>> m_LightGroups;  // 0x48
    // The renderer's own lights, named by initialize. EnvObj::calc reads them.
    OwnedLight<DirectionalLight> m_GlobalLight;       // 0x60: "Sun Directional Light"
    // In use while m_ManualSunEnable is clear.
    OwnedLight<DirectionalLight> m_BakeSunLight;      // 0x90: "Bake Sun Info"
    OwnedLight<DirectionalLight> m_EventShadowLight;  // 0xc0: "Event Shadow Light"
    OwnedLight<DirectionalLight> m_EffectLight;       // 0xf0: "Effect Directional Light"
    OwnedLight<AmbientLight> m_DiffuseAmbientLight;         // 0x120: "Diffuse Ambient Light"
    OwnedLight<AmbientLight> m_EffectDiffuseAmbientLight;   // 0x150
    OwnedLight<AmbientLight> m_SpecularIblMultiplier;       // 0x180
    OwnedLight<AmbientLight> m_SpecularIblMetalMultiplier;  // 0x1b0
    OwnedLight<AmbientLight> m_DiffuseIblMultiplier;        // 0x1e0
    // The "env" settings (exchangeEnvParams). ExtraMaterials::update reads them by
    // ExtraMaterials::Entry::m_Type % 4, for the materials without their own colour.
    f32 m_SpecularGroupIntensity[4] = {1.0f, 1.0f, 1.0f, 1.0f};  // 0x210
    // FIXME: overlap. ExtraMaterials::update indexes four values here; exchangeEnvParams names
    // two.
    union {
        f32 m_SpecularGroupToGray[2];  // 0x220
        f32 m_MaterialTypeValues[4] = {};   // 0x220
    };
    // FIXME: overlap. The scale of m_BakeSunLight's colour, read by EnvObj::calc as four floats.
    union {
        nn::util::Vector3fType m_BakeSunIntensityMultiplier{1.0f, 1.0f, 1.0f};  // 0x230
        nn::util::Vector4fType m_SunColorScale;               // 0x230
    };
    // The sun's direction calc last told the render objects about (EVENT_SUN_MOVED; the light
    // in use is m_GlobalLight or m_BakeSunLight by m_ManualSunEnable).
    f32 m_LastSunAzimuth = 0.0f;        // 0x240
    f32 m_LastSunAltitude = 0.0f;       // 0x244
    // m_GlobalLight replaces m_BakeSunLight.
    bool m_ManualSunEnable = false;      // 0x248
    bool m_DynamicShadowEnable = false;  // 0x249
    // Cleared at start-up (provisional name).
    bool m_StartupFlags[3] = {};      // 0x24a
    bool m_EnablesDarkFlame = false;       // 0x24d: "darkFrameEnable"
    // gfx::DepthShadowObj draws its cascades only while this is set, with its own switch
    // (provisional name).
    bool m_EnablesDepthShadow = false;     // 0x24e
    bool m_Flag24f = false;  // 0x24f: cleared by Renderer::initialize (not traced further)
    bool m_EventShadowLightEnable = false;  // 0x250: "event/shadowLightEnable"
    // Set together with m_StartupMode when the boot scene starts the renderer (provisional names).
    bool m_StartupSwitches[2] = {};     // 0x251
    u8 pad_253;
    s32 m_StartupMode = 0;             // 0x254
    // The probe lighting of the sub render parameters applied last (applyRenderParams; named
    // after their keys).
    f32 m_IndirectIntensity = 1.0f;              // 0x258: "indirectIntensity"
    f32 m_IndirectSaturation = 0.0f;             // 0x25c: "indirectSaturation"
    f32 m_ProbeShadowIntensity = 1.0f;           // 0x260: "probeShadowIntensity"
    bool m_ProbeShadowIntensityAsBright = false;  // 0x264: "probeShadowIntensityAsBright"
    f32 m_ProbeShadowEnhanceLow = 0.0f;          // 0x268: "probeShadow_EnhanceLow"
    f32 m_ProbeShadowEnhanceHigh = 0.0f;         // 0x26c: "probeShadow_EnhanceHigh"
    // The second event silhouette (wld::GfxObj::initialize sets it; DefaultObj::collect gives the shapes of the second silhouette pair their elements while it is shown).
    filters::Silhouette* m_EventSilhouette2 = nullptr;  // 0x270
    u8 pad_278 = 0;
    // The character parameters (changeCharaParams; named after their keys).
    bool m_PeraCharaUseSubSetting = false;      // 0x279
    bool m_PeraCharaSubSettingApplied = false;  // 0x27a
    f32 m_PeraCharaIndirectIntensity = 1.0f;   // 0x27c
    f32 m_PeraCharaEmission = 0.0f;            // 0x280
    // Renderer::calc copies it to the "direction" of the characters' extra materials (slots 14 and 15);
    // a negative value turns off their baked sun shadow (ExtraMaterials::update). Not read from chara.data.
    f32 m_PeraCharaDirection = 0.2f;           // 0x284
    f32 m_PeraCharaShadingType = 1.0f;         // 0x288
    s32 m_PeraCharaLightingRatio = 100;       // 0x28c
    f32 m_SunSpecularScale = 1.0f;             // 0x290
    f32 m_SunDiffuseScale = 1.0f;              // 0x294
    // The w of the environments' metal specular ambient and diffuse IBL constants (EnvObj::apply,
    // Env2dObj::apply; provisional names).
    f32 m_SpecAmbientMetalAlpha = 0.0f;        // 0x298
    f32 m_DiffIblAlpha = 0.0f;                 // 0x29c
    f32 m_PeraCharaMinAmbient = 0.0f;          // 0x2a0
    f32 m_PeraCharaMaxAmbient = 0.0f;          // 0x2a4
    f32 m_PeraCharaProbeShadowIntensity = 0.0f;  // 0x2a8
    // Renderer::calc copies it to the "softness" of the characters' extra materials. Not read from chara.data.
    f32 m_PeraCharaSoftness = 0.0f;              // 0x2ac
    bool m_PeraCharaEnableAddColorParam = false;  // 0x2b0
    nn::util::Vector3fType m_PeraCharaAddColorParam{};  // 0x2c0
    f32 m_PeraCharaDirectIntensity = 1.0f;     // 0x2d0
    f32 m_PeraCharaDirectSpecularScale = 1.0f;  // 0x2d4
    std::string m_CharaParamsId;   // 0x2d8
    std::string m_ItemParamsId;    // 0x2f0
    u8 pad_308[0x310 - 0x308];
    // The item parameters (changeItemParams; named after their keys).
    s32 m_ItemNonMetalBeautyLightingRatio = 100;  // 0x310
    f32 m_ItemNonMetalExposureOnUnlit = 0.0f;      // 0x314
    s32 m_ItemMetalIBLToGray = 0;               // 0x318
    nn::util::Vector3fType m_ItemMetalIBLIntensity{1.0f, 1.0f, 1.0f};  // 0x320
    s32 m_ItemCoatIBLToGray = 0;                // 0x330
    nn::util::Vector3fType m_ItemCoatIBLIntensity{1.0f, 1.0f, 1.0f};   // 0x340
    bool m_ItemReduceSceneEV = false;               // 0x350
    bool m_ItemUseSubSetting = false;               // 0x351
    nn::util::Vector3fType m_ItemStarstoneIBLIntensity{1.0f, 1.0f, 1.0f};  // 0x360
    bool m_ItemSubSettingApplied = false;           // 0x370
    std::unique_ptr<EffectParamsSet> m_EffectParams;  // 0x378
    // The shadow receiver's "normalOffset", "appliedType" and "silhouetteType".
    bool m_UsesNormalOffset = false;   // 0x380
    s32 m_AppliedType = 0;         // 0x384
    s32 m_SilhouetteType = 0;      // 0x388
    // The default collect type gathers only the shapes of node category
    // NODE_CATEGORY_GFX_FILTER_MASK, besides models masked from the filters (DefaultObj::collect;
    // provisional name).
    bool m_GfxFilterMaskOnly = false;  // 0x38c
    u8 pad_38d[0x390 - 0x38d];
    // "env/probeBaseOffsetFollowFlag": bits 0, 1 and 2 make the probes follow
    // m_ProbeFollowPosition along x, y and z.
    u64 m_ProbeFollowFlags = 0;  // 0x390
    // 0: the probes follow nothing (m_ProbeFollowPosition stays zero); 1: they follow the
    // locator a ProbeTranslateComponent names.
    s32 m_ProbeFollowMode = 0;  // 0x398
    nn::util::Vector3fType m_ProbeFollowPosition{};  // 0x3a0
    nn::util::Vector3fType m_LightProbeBaseOffset{};  // 0x3b0
    // The parameters of each category, and the copy clearOtherRenderParams keeps of them.
    std::vector<RenderParamsEntry> m_Params;       // 0x3c0: twelve
    std::vector<RenderParamsEntry> m_SavedParams;  // 0x3d8
    std::unique_ptr<RenderParamsEntry> m_CurrentParams;       // 0x3f0
    std::unique_ptr<RenderParamsEntry> m_SavedCurrentParams;  // 0x3f8
    // The sub render parameters blended from and to (changeSubRenderParams; provisional names).
    const RenderParamsEntry* m_SubParamsFrom = nullptr;     // 0x400
    const RenderParamsEntry* m_SubParamsTo = nullptr;       // 0x408
    const RenderParamsEntry* m_SavedSubParamsTo = nullptr;  // 0x410
    f32 m_SubBlendFrame = 0.0f;    // 0x418
    f32 m_SubBlendFrames = 0.0f;   // 0x41c: of the blend, at 60 a second
    s32 m_SubBlendEase = 0;     // 0x420
    bool m_SubBlendFlags[2] = {};  // 0x424 (provisional name)
    u8 pad_426[0x430 - 0x426];
    // Where the free "param3f" and "param4f" parameters come from and go to: applyRenderParams
    // reads them with the getters and hands them to the setters (provisional names; their users
    // are not traced).
    std::function<nn::util::Vector3fType()> m_GetParam3f;              // 0x430
    std::function<void(const nn::util::Vector3fType&)> m_SetParam3f;  // 0x460
    std::function<nn::util::Vector4fType()> m_GetParam4f;              // 0x490
    std::function<void(const nn::util::Vector4fType&)> m_SetParam4f;  // 0x4c0
    // The sub setting state of each place (setSubSettingPlaceState) and the saved copy.
    std::map<std::string, s32> m_SubSettingPlaceStates;       // 0x4f0
    std::map<std::string, s32> m_SavedSubSettingPlaceStates;  // 0x508
    s32 m_SubBlendState = 0;  // 0x520: cleared by changeSubRenderParams (provisional name)
    u8 pad_524[0x530 - 0x524];
    // The views of the scenes, by pass (SceneObj::m_Pass; the count is not traced: they end
    // before the cull sphere).
    cam::RenderView m_Views[25];  // 0x530 (0xf0 bytes each)
    u8 pad_1ca0[0x1d80 - 0x1ca0];
    // What isVisible tests pass PASS_CULL_SPHERE against (provisional name).
    nn::g3d::Sphere m_CullSphere;  // 0x1d80
    u8 pad_1da0[0x1fc0 - 0x1da0];
    // Cleared by gfx::DepthShadowObj::draw while the draw thread waits for the cascades
    // recorded on their threads (provisional name).
    bool m_UsesDrawCache[3] = {true};  // 0x1fc0: by Manager::getDrawThreadIndex
    u8 pad_1fc3[0x1fc8 - 0x1fc3];
    // What a draw thread bound last (six pointers; not traced further).
    struct DrawCache {
        const void* m_Bound[6];
    };
    DrawCache m_DrawCaches[3] = {};  // 0x1fc8: by Manager::getDrawThreadIndex
    // The renderer's own constants (slot 1 of every stage): the buffer, then the 0x400 bytes Renderer::calc copies
    // into it, up to m_EventTarget. Main has both in one struct (calc forms the buffer's address, then the data's
    // from it); only the first member of the data is in it here.
    struct {
        UniformBuffer m_Constants;  // 0x2058
        // The sun shadow's constants, written by gfx::DepthShadowObj::calc (provisional names).
        nn::util::Float4 m_SunShadowColor;  // 0x20f8: the shadow light's colour (white or the event shadow light's), w 1
    };
    // Of each cascade. Separate members: main addresses each from the renderer.
    nn::util::FloatColumnMajor4x4 m_SunShadowViewProj0;  // 0x2108
    nn::util::FloatColumnMajor4x4 m_SunShadowViewProj1;  // 0x2148
    u8 pad_2188[0x2248 - 0x2188];
    // The cascades' split distances: their nearer ends, then the fade-out band.
    nn::util::Float4 m_SunShadowSplits;  // 0x2248
    f32 m_SunShadowTexelSize[3];         // 0x2258: one over each cascade's map side
    u8 pad_2264[0x2268 - 0x2264];
    f32 m_SunShadowBias[3];              // 0x2268: "bias3" xyz
    // The omni shadows' constants (gfx::OmniShadow::calc). The matrices are inside a struct that starts before
    // them: main's code adds their offset in two steps (where the struct starts is a guess).
    struct {
        u8 pad_00[0x04];
        nn::util::FloatColumnMajor4x3 m_ViewMatrices[2];  // 0x04
    } m_OmniPoints;  // 0x2274
    nn::util::FloatColumnMajor4x4 m_OmniSpotViewProj[2];       // 0x22d8
    struct {
        f32 m_Near;
        f32 m_InverseDepthRange;
    } m_OmniPointDepth[2];                                     // 0x2358
    f32 m_OmniShadowKinds[2];                                  // 0x2368
    u8 pad_2370[0x23e8 - 0x2370];
    // ShadowReceiver::calc copies its normal offset scales here (provisional name).
    f32 m_NormalOffsetScale[2];  // 0x23e8
    u8 pad_23f0[0x23f8 - 0x23f0];
    // "cascadeBorderBlendBand", once per cascade (gfx::DepthShadowObj::calc; provisional name).
    f32 m_SunShadowBorderBlendBand[3];  // 0x23f8
    // 1 less the receiver's sun shadow darkness, 0 to 1 (ShadowReceiver::calc; provisional name).
    f32 m_SunShadowStrength;  // 0x2404
    // The drop shadow's light, as gfx::OffScreenShadowObj::calc leaves it (provisional names).
    f32 m_DropShadowViewProj[4][4];    // 0x2408: the off-screen view and projection, by column
    // The inverses of m_SunShadowViewProj0/1 (gfx::DepthShadowObj::calc; provisional names).
    nn::util::FloatColumnMajor4x4 m_SunShadowInvViewProj0;  // 0x2448
    nn::util::FloatColumnMajor4x4 m_SunShadowInvViewProj1;  // 0x2488
    f32 m_DropShadowLightDir[3];       // 0x24c8
    f32 m_DropShadowLightingBlendRate; // 0x24d4
    f32 m_DropShadowDarkness;          // 0x24d8
    f32 m_DropShadowAmount;            // 0x24dc
    // More of the sun shadow's constants (gfx::DepthShadowObj::calc; provisional names).
    f32 m_SunShadowDarknessThresholdMin;  // 0x24e0: at most the maximum less 0.001, at least 0
    f32 m_SunShadowDarknessThresholdMax;  // 0x24e4
    f32 m_SunShadowExtNewMethod;          // 0x24e8: 1 with "extNewMethod", else 0
    f32 m_SunShadowExtBias;               // 0x24ec: "extShadowBias"
    f32 m_SunShadowCloseReceiverOffset;   // 0x24f0: "shadowCloseReceiverOffset" / 2000
    f32 m_SunShadowDepthCorrection;       // 0x24f4: "depthDiffDarknessDepthCorrection"
    // The render object every event reaches first (provisional name).
    std::unique_ptr<RenderObj> m_EventTarget;  // 0x24f8
    // The extra material constants the scenes' pixel shaders read (RTTI name, from its lambda).
    std::unique_ptr<ExtraMaterials> m_ExtraMaterials;  // 0x2500
    u8 pad_2508[0x2510 - 0x2508];
    std::function<void()> m_Unk2510;  // 0x2510
    bool m_HasRenderParams = false;        // 0x2540: loadRenderParams found the parameters
    std::string m_OptimizationId;  // 0x2548
    std::string m_RenderParamsId;  // 0x2560
    std::string m_LightProbeName;         // 0x2578: of the probes loaded
    std::string m_DefaultLightProbeName;  // 0x2590
    // What clearOtherRenderParams keeps for endOtherRenderParams; m_SavedOptimizationId is only
    // set between the two (provisional names).
    std::unique_ptr<fs::ArchiveProperties::Property> m_SavedEnvParams;  // 0x25a8
    std::string m_SavedOptimizationId;         // 0x25b0
    std::string m_SavedRenderParamsId;         // 0x25c8
    std::string m_SavedLightProbeName;         // 0x25e0
    std::string m_SavedDefaultLightProbeName;  // 0x25f8
    // The sub probes the loaded categories name, each once.
    std::vector<std::string> m_SubProbeNames;  // 0x2610
    s32 m_ParamsFileIndex = 0;                    // 0x2628: which of m_ParamsFiles is in use
    // FAKE: the same construct()-declaring allocator as GridLightProbe's levels keeps libc++'s
    // element-by-element relocation in reserve (main's ctor has the loop).
    std::vector<fs::File*, GridLightProbe::LevelAllocator<fs::File*> > m_ParamsFiles[2];  // 0x2630
    std::set<std::string> m_LoadedNames;      // 0x2660 (provisional name)
    // Bit 0 (docked) and bit 1 (handheld) let a scene draw its depth first; bit 3 (docked) and
    // bit 4 (handheld) lower the screen size (provisional name).
    u64 m_DepthPrepassFlags = 0;  // 0x2678
    // Lets m_DepthPrepassFlags' bit 2 make gfx::TileBasedObj draw after the depth (provisional name).
    bool m_EnablesDepthPrepass = true;  // 0x2680
    // "etc/disablePlayerSil"; the silhouettes skip their update while set. FIXME: two names for
    // one byte until the users agree.
    union {
        bool m_DisablePlayerSil = false;  // 0x2681
        bool m_IsCalcPaused;
    };
    u8 pad_2682[0x2684 - 0x2682];
    // The visible share of the silhouette's source model (DefaultObj::updateQueryResults).
    f32 m_SilhouetteVisibility = 1.0f;    // 0x2684
    bool m_DistributeEffectFixPreModel = false;  // 0x2688: "etc/distributeEffectFixPreModel"
    u8 pad_2689[0x268c - 0x2689];
    s32 m_FirstDrawPriority = 0;  // 0x268c: draw skips the objects below it (EVENT_BEGIN_FILTERS)
    s32 m_StartDrawPriority = 0xe0;       // 0x2690: where the filters start (SetStartDrawPriotiryTo*)
    // Set by gfx::DepthShadowObj after its draw: something was drawn into a cascade's map, and
    // something of the second (non-base) pass was (provisional names).
    bool m_HasDepthShadow = false;         // 0x2694
    bool m_HasDepthShadowNonBase = false;  // 0x2695
    // The paper shadows are drawn this frame (provisional name; ExtObj::calcView tests it).
    bool m_HasPeraShadow = false;  // 0x2696
    // Set by SsaoObj::drawEx once the occlusion is drawn, with whether it was for the characters
    // only (provisional names).
    // FIXME: two names for the same two bytes; draw clears them as m_DrawFlags.
    union {
        struct {
            bool m_HasSsao;           // 0x2697
            bool m_HasSsaoCharaOnly;  // 0x2698
        };
        bool m_DrawFlags[2] = {};  // 0x2697: cleared by draw (provisional name)
    };
    // SceneObjAfterReflection draws only while this is set.
    bool m_EnablesAfterReflection = false;  // 0x2699: "after_ref/enable"
    bool m_AfterReflectionSsrImageShading = false;  // 0x269a
    // Set when that scene picked something to draw (provisional name).
    bool m_HasAfterReflection = false;  // 0x269b
    // "after_ref/category/player", "npc", "item" and "other".
    bool m_AfterReflectionCategories[4];  // 0x269c
    // What draw binds to every texture slot first, and the target it clears once (provisional
    // names; laid out as util::TextureSet).
    std::unique_ptr<ColorBuffer> m_DummyTarget;  // 0x26a0
    nn::gfx::Sampler m_Sampler;  // 0x26a8
    u8 pad_26a8_end[0x2720 - 0x26a8 - sizeof(nn::gfx::Sampler)];
    nn::gfx::DescriptorSlot m_DummyTextureSlot;  // 0x2720
    nn::gfx::DescriptorSlot m_DummyTextureSamplerSlot;  // 0x2728
    s32 m_DummyTextureWidth = 0;                 // 0x2730
    s32 m_DummyTextureHeight = 0;                // 0x2734
    nn::gfx::Sampler m_DummySampler;  // 0x2738
    u8 pad_2738_end[0x27b0 - 0x2738 - sizeof(nn::gfx::Sampler)];
    nn::gfx::DescriptorSlot m_DummySamplerSlot;  // 0x27b0
    bool m_IsDummyTargetCleared = false;  // 0x27b8
    u8 pad_27b9[0x27bc - 0x27b9];
    // Set by filters::Silhouette::draw around its second element draw, where
    // models::DefaultObj::drawShape picks another program; calc clears it (provisional name).
    s32 m_SilhouetteDrawPass = 0;  // 0x27bc
};
static_assert(offsetof(Renderer, m_SilhouetteDrawPass) == 0x27bc, "Renderer layout");
static_assert(sizeof(Renderer) == 0x27c0, "Renderer size");
static_assert(offsetof(Renderer, m_LightGroups) == 0x48, "Renderer layout");
static_assert(offsetof(GridLightProbe::Header, m_LightReference) == 0x44, "GridLightProbe::Header layout");
static_assert(offsetof(GridLightProbe::Header, m_YOffsetFlagValue) == 0x50, "GridLightProbe::Header layout");
static_assert(offsetof(Renderer, m_GlobalLight) == 0x60, "Renderer layout");
static_assert(offsetof(Renderer, m_SpecularGroupIntensity) == 0x210, "Renderer layout");
static_assert(offsetof(Renderer, m_ManualSunEnable) == 0x248, "Renderer layout");
static_assert(offsetof(Renderer, m_IndirectIntensity) == 0x258, "Renderer layout");
static_assert(offsetof(Renderer, m_GetParam3f) == 0x430, "Renderer layout");
static_assert(offsetof(Renderer, m_SetParam4f) == 0x4c0, "Renderer layout");
static_assert(offsetof(Renderer, m_SubSettingPlaceStates) == 0x4f0, "Renderer layout");
static_assert(offsetof(Renderer, m_EventSilhouette2) == 0x270, "Renderer layout");
static_assert(offsetof(Renderer, m_GfxFilterMaskOnly) == 0x38c, "Renderer layout");
static_assert(sizeof(Renderer::Entry) == 0x70, "Renderer::Entry layout");
static_assert(offsetof(Renderer::Entry, m_Obj) == 0x30, "Renderer::Entry layout");

// Makes the manager the one in use (g_Manager) before its members are made.
struct ManagerSelf {
    explicit ManagerSelf(Manager* manager);
};

class Manager : private ManagerSelf {
public:
    // The heap the delayed work and the graphics objects' own allocations come from.
    static const s32 HEAP = 3;
    // Frames the manager waits before running delayed work (the GPU may still use the object).
    static const s32 DELAY_FRAMES = 2;

    // Takes `camera` off the manager's cameras (0x710030b8a4; not decompiled yet).
    void removeCamera(Camera* camera);

    // Work run a few frames later (RTTI gfx::Manager::Delay). Subclasses: fs::FileDeleter,
    // destroyColorBuffer's DelayCleanup and delayDelete's DelayT.
    class Delay {
    public:
        virtual ~Delay() {}  // 0x71002594c4 (one copy for every subclass)
        virtual void exec() = 0;

        static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, HEAP); }
        static void operator delete(void* ptr) { mem::g_Manager->GetAllocator(HEAP)->Free(ptr); }

        s32 m_Frames = DELAY_FRAMES;      // 0x08
        DelayDelete* m_Target = nullptr;  // 0x10
        s64 m_Serial = -1;                // 0x18: the manager's count when the work was queued
    };

    // The delayed deletion's target: the object's DelayDelete part, or the object itself for a type
    // without one (gfx::MemoryPoolSet, whose DelayT stores the object's own address).
    static DelayDelete* toDelayTarget(DelayDelete* obj) { return obj; }
    static DelayDelete* toDelayTarget(void* obj) { return static_cast<DelayDelete*>(obj); }

    // Deletes `obj` once the GPU can no longer be using it. Only inlined copies exist; each
    // instance has its own DelayT (RTTI `gfx::Manager::delayDelete<gfx::Camera>(gfx::Camera*)::DelayT`).
    template <class T>
    void delayDelete(T* obj) {
        class DelayT : public Delay {
        public:
            explicit DelayT(T* obj) : m_Obj(obj) {}
            void exec() override { delete m_Obj; }

            T* m_Obj;  // 0x20
        };
        // FAKE: for a Camera (null-checked cast to the DelayDelete base) main forms the target after the
        // allocation; the other types (this pointers) keep it first.
        constexpr bool lateTarget = std::is_same<T, Camera>::value;
        DelayDelete* target = nullptr;
        if (!lateTarget) {
            target = toDelayTarget(obj);
        }
        DelayQueue& queue = m_DelayQueue;
        s64 serial = queue.m_Serial++;
        if (queue.m_Serial < 0) {
            queue.m_Serial = 0;
        }
        Delay* delay = new DelayT(obj);
        if (lateTarget) {
            target = toDelayTarget(obj);
        }
        delay->m_Target = target;
        delay->m_Serial = serial;
        queue.m_List.push_back(std::unique_ptr<Delay>(delay));
    }

    Manager();  // 0x7100309780
    // Creates the GPU memories, the descriptor pools, the general buffers and the renderer
    // (0x7100309eac; inlines _initializeGeneralBuffer).
    void initialize();
    // The shared colour and depth buffers that follow the screen size (inlined into initialize).
    void _initializeGeneralBuffer();
    // Makes a descriptor pool of `slotCount` slots in m_BufferMemory (inline in initialize).
    void InitializeDescriptorPool(nn::gfx::DescriptorPool& pool, nn::gfx::DescriptorPoolType type, s32 slotCount);
    // Runs the delayed work, updates the cameras and the renderer (0x710030d924), records and
    // submits the frame (0x710030da9c) and applies a new screen size (0x710030e190).
    void calc();
    void draw();
    void main();
    // The next screen size, from the operation mode (0x710030eb0c, 0x710030ebf8).
    void setHandheldMode();
    void setDockedMode();
    // Calls the resize function of every general buffer (0x710030e5a4, 0x710030e938).
    void resizeGeneralColorBuffers(s32 width, s32 height, bool skipFirst);
    void resizeGeneralDepthBuffers(s32 width, s32 height);
    // Makes the scene's frame buffer the render target with the screen's viewport (0x710030efa0).
    void setFrameBufferView(CommandBuffer& buffer);
    // Destroys the shared colour buffer `name` once the GPU is done with it (0x710030f0c8).
    void destroyColorBuffer(const char* name);

    // Save and restore the offsets of the three GPU memories (wld::GfxObj::initialize and
    // finalize; 0x7100309bb0, 0x7100309cec).
    void pushMemoryOffsets();
    void popMemoryOffsets();

    // The manager's lists of GPU memories and command buffers (0x710030b654, 0x710030ba00,
    // 0x7100310458, 0x710030b77c).
    void addGpuMemory(GpuMemory* memory);
    void removeGpuMemory(GpuMemory* memory);
    GpuMemory* createGpuMemory(const GpuMemory::InitArg& arg);
    void addCommandBuffer(CommandBuffer* buffer);

    // Descriptor slots: a sampler built from `sampler` (0x710030c9f8), a texture view as a
    // texture (0x710030cd80) or as an image (0x710030d804), every texture of a BNTX file
    // (0x710030d528), and the release of the last two (0x710030d43c, 0x710030d6c8).
    nn::gfx::DescriptorSlot registerNvnSampler(NVNsampler* sampler);
    nn::gfx::DescriptorSlot registerTextureView(nn::gfx::TextureView* view);
    nn::gfx::DescriptorSlot registerImage(nn::gfx::TextureView* view);
    void unregisterTextureView(nn::gfx::TextureView* view);
    void registerTextureFile(nn::gfx::ResTextureFile* file);
    void unregisterTextureFile(nn::gfx::ResTextureFile* file);

    // Calls calcPost of every render object that is not hidden (0x710030da4c, provisional name).
    void calcPostRenderObjs();

    // Sets the viewport and the scissor rectangle of the screen (0x710030e064; provisional name).
    void setScreenViewport(CommandBuffer& buffer);
    // Sets the viewport of the size scenes are drawn at (0x710030f958; provisional name).
    void setSceneViewport(CommandBuffer& buffer);
    // Makes the shared frame buffer the render targets and sets the screen's viewport (0x710030ee90;
    // provisional name).
    void setSharedFrameBufferView(CommandBuffer& buffer);
    // Which of the three draw threads the caller runs on; 0 on any other thread. Only inlined
    // copies exist.
    size_t getDrawThreadIndex() const {
        nn::os::ThreadType* thread = nn::os::GetCurrentThread();
        if (m_DrawThreads[0] == thread) {
            return 0;
        }
        if (m_DrawThreads[1] == thread) {
            return 1;
        }
        return m_DrawThreads[2] == thread ? 2 : 0;
    }

    // Sets a viewport and a scissor rectangle of `width` x `height` at the origin. Only inlined
    // copies exist.
    inline void setViewport(CommandBuffer& buffer, f32 width, f32 height);

    // addGpuMemory and addCommandBuffer (0x710030b654, 0x710030b77c) are declared above.
    // Removes the command buffer from the manager's list and deletes it (0x710030bb00).
    void destroyCommandBuffer(CommandBuffer* buffer);

    // Gives the sampler a slot in the sampler descriptor pool, or the slot of an equal sampler
    // already there (0x710030c0e8).
    nn::gfx::DescriptorSlot registerSampler(const nn::gfx::Sampler* sampler);
    // The font files' inline form of registerTextureView and unregisterTextureView: takes the first free slot of the texture pool's
    // bitmap under its lock and writes `view` into it (inline in 0x7100233714 and 0x7100233d80),
    // and clears the slot of `slot` again (inline in 0x7100233690 and 0x7100233ce0).
    s32 allocTextureSlot(const nn::gfx::TTextureView<nn::gfx::DefaultApi>& view, nn::gfx::DescriptorSlot* slot) {
        s32 index;
        {
            std::lock_guard<nn::os::Mutex> lock(m_DescriptorMutex);
            index = m_TextureSlotBits.acquire(m_TextureSlotBase);
        }
        m_TexturePool.BeginUpdate();
        m_TexturePool.SetTextureView(index, &view);
        m_TexturePool.EndUpdate();
        m_TexturePool.GetDescriptorSlot(slot, index);
        return index;
    }
    void freeTextureSlot(const nn::gfx::DescriptorSlot& slot) {
        s32 index = m_TexturePool.GetDescriptorSlotIndex(slot);
        std::lock_guard<nn::os::Mutex> lock(m_DescriptorMutex);
        m_TextureSlotBits.release(index - m_TextureSlotBase);
    }
    // The device the font and effect resources are set up on: the manager's own address (the
    // device is its first member).
    nn::gfx::TDevice<nn::gfx::DefaultApi>* getDevice() { return &m_Device; }
    // Takes a slot of registerImage back (inlined into Texture::finalize; name invented).
    void unregisterImage(const nn::gfx::DescriptorSlot& slot);
    // Adds `camera` to the manager's camera list (0x710030b52c; name invented).
    void addCamera(class Camera* camera);

    // Creates the shared colour buffer `name`. `resize` is called when the screen size changes,
    // `setup` adjusts the texture before it is created and `copy` copies it (wld::GfxObj's
    // capture buffers) (0x710030bc00).
    bool createColorBuffer(const char* name, s32 width, s32 height, nn::gfx::ImageFormat format,
                           const std::function<void(ColorBuffer*, s32, s32)>& resize,
                           const std::function<void(TextureInitArg&)>& setup,
                           const std::function<bool(ColorBuffer*, s32, s32, CommandBuffer&, s32)>& copy);
    // The shared colour buffer called `name` ("pre_hud", "full_r11g11b10", ...) (0x710030f408).
    ColorBuffer* findColorBuffer(const char* name);
    // The shared depth buffer called `name` ("full_d24s8", ...), or null (0x710030f6b0).
    DepthBuffer* findDepthBuffer(const char* name);

    nn::gfx::Device m_Device;  // 0x0000
    // FIXME: overlap. The shared GPU memories, by TextureInitArg::m_MemoryIndex, and the same
    // three under their own names.
    union {
        struct {
            // The GPU memory the render objects' constant buffers are carved from.
            GpuMemory* m_BufferMemory;     // 0x3018
            GpuMemory* m_CachedMemory;     // 0x3020
            GpuMemory* m_InvisibleMemory;  // 0x3028
        };
        GpuMemory* m_Memories[3];  // 0x3018
    };
    // The frame buffer a scene drawing into the shared targets uses when it draws alone
    // (provisional name).
    std::shared_ptr<FrameBuffer> m_SharedFrameBuffer;  // 0x3030
    // The frame buffer the scene is drawn into (gfx::TracingPaperObj lights its layers into it).
    std::shared_ptr<FrameBuffer> m_FrameBuffer;  // 0x3040
    // The deferred shading's frame buffer: colour 0-2 and the depth the screen-space passes read
    // (SsaoObj, TileBasedObj, PreHUD; provisional name).
    std::shared_ptr<FrameBuffer> m_GBuffer;  // 0x3050
    // The frame buffer the other scenes drawing into the shared targets use (provisional name).
    std::shared_ptr<FrameBuffer> m_SceneFrameBuffer;  // 0x3060
    // The command buffer draw records the frame into (initialize: "main", 1 MB of commands).
    CommandBuffer* m_CommandBuffer = nullptr;  // 0x3070
    nn::vi::Display* m_Display = nullptr;  // 0x3078: the default display
    nn::vi::Layer* m_Layer = nullptr;      // 0x3080: the layer the swap chain shows on
    s32 m_Width = 1600;   // 0x3088: of the screen the render objects draw to
    s32 m_Height = 900;  // 0x308c
    // The screen size main applies next (setHandheldMode, setDockedMode).
    s32 m_RequestedWidth = 1600;   // 0x3090
    s32 m_RequestedHeight = 900;  // 0x3094
    bool m_ShadowMapSizeSetChanged = false;  // 0x3098: the set in use is not the one the shadow maps were built with
    s32 m_ShadowMapSizeSet = 11;          // 0x309c: the depth shadow's map size preset when docked
    s32 m_ShadowMapSizeSetMobile = 11;    // 0x30a0: the same, undocked
    u8 pad_30a4[0x30a8 - 0x30a4];
    // The display's two scan buffers (initialize: 1920x1080, R8G8B8A8).
    nn::gfx::SwapChain m_SwapChain;  // 0x30a8
    u8 pad_3240[0x36c8 - 0x30a8 - sizeof(nn::gfx::SwapChain)];
    // The swap chain's scan buffers and their colour target views, and the one draw acquired.
    nn::gfx::Texture* m_ScanBuffers[2];                 // 0x36c8
    nn::gfx::ColorTargetView* m_ScanBufferViews[2];     // 0x36d8
    nn::gfx::Texture* m_ScanBuffer = nullptr;           // 0x36e8
    // The colour target of the display, which gfx::FinalObj draws the finished frame into
    // (provisional name).
    nn::gfx::ColorTargetView* m_DisplayTarget = nullptr;  // 0x36f0
    // The queue every command buffer is submitted to.
    nn::gfx::Queue m_Queue;  // 0x36f8
    void* m_QueueMemory = nullptr;  // 0x5720: from heap 3
    // Per frame (m_FrameIndex): the fence and the semaphore the swap chain signals once the scan
    // buffer is free, and the fence the queue signals once the frame's commands have run.
    nn::gfx::Fence m_AcquireFences[2];          // 0x5728
    nn::gfx::Semaphore m_AcquireSemaphores[2];  // 0x57d8
    nn::gfx::Fence m_SubmitFences[2];           // 0x5888
    nn::TimeSpan m_FenceTimeout = {};           // 0x5938: how long draw waits for a fence
    s32 m_FrameIndex = 0;                       // 0x5940: 0 or 1, flipped by draw
    // A frame was submitted before, so draw also waits for the previous frame's fence.
    bool m_HasSubmittedFrame = false;           // 0x5944
    u8 pad_5945[0x5950 - 0x5945];
    nn::util::Vector3fType m_ClearColor;  // 0x5950
    // Cleared by calc each frame (provisional name; not traced further).
    bool m_HasScreenCapture = false;  // 0x5960
    u8 pad_5961[0x5968 - 0x5961];
    // The viewport and scissor rectangle a draw thread set last.
    struct ViewportState {
        u8 pad_00[0x08];
        nn::gfx::ViewportScissorState m_State;  // 0x08
    };
    ViewportState m_ViewportStates[3];  // 0x5968: by getDrawThreadIndex
    nn::os::ThreadType* m_DrawThreads[3];  // 0x5a58: the threads that fill command buffers
    // The loaded shader archives, which gfx::Shader looks its archive up in.
    // FIXME: one member under two names.
    union {
        ShaderArchiveSet* m_ShaderArchives = nullptr;  // 0x5a70
        ShaderLibrary* m_ShaderLibrary;
    };
    TextureLibrary* m_TextureLibrary = nullptr;  // 0x5a78
    GobjManager* m_GobjManager = nullptr;        // 0x5a80
    Renderer* m_Renderer = nullptr;              // 0x5a88
    std::unique_ptr<TaskManager> m_TaskManager;  // 0x5a90: made and started by the constructor
    u8 pad_5a98[0x5aa0 - 0x5a98];
    // A shared render target that follows the screen size (createColorBuffer).
    template <class T>
    struct GeneralBuffer {
        std::string m_Name;                                // 0x00
        std::unique_ptr<T> m_Buffer;                       // 0x18
        std::function<void(T*, s32, s32)> m_Resize;        // 0x20
        std::function<bool(T*, s32, s32, CommandBuffer&, s32)> m_Copy;  // 0x50
    };
    static const s32 GENERAL_BUFFER_COUNT = 8;
    GeneralBuffer<ColorBuffer> m_GeneralColorBuffers[GENERAL_BUFFER_COUNT];  // 0x5aa0
    GeneralBuffer<DepthBuffer> m_GeneralDepthBuffers[GENERAL_BUFFER_COUNT];  // 0x5ea0
    // Which descriptor slots are taken, one bit each.
    struct SlotBits {
        // A free slot, marked taken; 0 when every slot is taken.
        bool tryAcquire(s32* out) {
            bool found = false;
            for (s32 i = 0; i < m_Count; i++) {
                if ((m_Words[i >> 6] & (1ull << (i & 63))) == 0) {
                    m_Words[i >> 6] |= 1ull << (i & 63);
                    *out = i;
                    found = true;
                    break;
                }
            }
            return found;
        }
        s32 acquire() {
            s32 index = 0;
            return tryAcquire(&index) ? index : 0;
        }
        s32 acquire(const s32& base) {
            s32 index;
            return tryAcquire(&index) ? base + index : base;
        }
        void release(s32 index) { m_Words[index >> 6] &= ~(1ull << (index & 63)); }
        void reset() { reinterpret_cast<nn::util::BitArray*>(this)->reset(); }

        u64* m_Words = nullptr;  // 0x00
        s32 m_Count = 0;         // 0x08
    };
    SlotBits m_SamplerSlotBits;  // 0x62a0
    SlotBits m_TextureSlotBits;  // 0x62b0
    // The descriptor slot of each registered sampler and texture view.
    std::unordered_map<NVNsampler*, s32> m_SamplerSlots;                    // 0x62c0
    std::unordered_map<nn::gfx::TextureView*, s32> m_TextureViewSlots;      // 0x62e8
    // The words of the two slot bit arrays: 256 sampler slots and 32768 texture slots.
    static const s32 SAMPLER_SLOT_COUNT = 0x100;
    static const s32 TEXTURE_SLOT_COUNT = 0x8000;
    u64 m_SamplerSlotWords[SAMPLER_SLOT_COUNT / 64];  // 0x6310
    u64 m_TextureSlotWords[TEXTURE_SLOT_COUNT / 64];  // 0x6330
    s32 m_SamplerSlotBase = 0;              // 0x7330: the first slot of the pool the manager gives out
    s32 m_TextureSlotBase = 0;              // 0x7334
    nn::gfx::DescriptorPool m_SamplerPool;  // 0x7338
    nn::gfx::DescriptorPool m_TexturePool;  // 0x7378
    // Guards the slot bits, the maps and the pools.
    nn::os::Mutex m_DescriptorMutex;        // 0x73b8
    std::vector<Camera*> m_Cameras;  // 0x73d8: every camera created
    std::vector<GpuMemory*> m_GpuMemories;  // 0x73f0: every GPU memory block created
    std::vector<CommandBuffer*> m_CommandBuffers;  // 0x7408: every command buffer created
    // The delayed work and the count of works queued.
    struct DelayQueue {
        std::list<std::unique_ptr<Delay>> m_List;  // 0x00
        s64 m_Serial = 0;                          // 0x18
    };

    DelayQueue m_DelayQueue;                       // 0x7420
    // What the boot scene calls last when the start-up data is loaded (0x710030ece8; provisional
    // name).
    void startup();
    bool m_RunsDelay = false;  // 0x7440: set while calc runs the delayed work
    // Set while wld::GfxObj::finalize tears the scene down (provisional name).
    bool m_IsFinalizing = false;  // 0x7441
    u8 pad_7442[0x7444 - 0x7442];
    // The boot scene sets it to 0xf before it starts the renderer (provisional name).
    s32 m_StartupMask = 0xf;  // 0x7444
    // The vertical syncs each frame stays on screen (the queue's Present).
    s32 m_PresentInterval = 2;  // 0x7448
    u8 pad_744c[0x7450 - 0x744c];
    // Switches of the scenes' update (provisional name): bit 0 keeps it serial, bits 2 and 3 run
    // the objects' calc and the models' calcWorld on the worker pool, bit 11 skips the
    // calcWorld of hidden models.
    u64 m_UpdateFlags = 0x7fff;  // 0x7450
    // The screen is 1920x1080 rather than 1280x720 (provisional name; Fxaa::calc picks its texel size by it).
    bool m_IsDocked = false;  // 0x7458
    std::shared_ptr<LightProbeManager> m_LightProbes;  // 0x7460

    // The map size preset of the depth shadow for the screen in use. Only inlined copies exist.
    s32 getShadowMapSizeSet() const { return m_IsDocked ? m_ShadowMapSizeSet : m_ShadowMapSizeSetMobile; }
    void setShadowMapSizeSet(s32 set) {
        if (getShadowMapSizeSet() != set) {
            m_ShadowMapSizeSetChanged = true;
        }
        m_ShadowMapSizeSet = set;
    }
    void setShadowMapSizeSetMobile(s32 set) {
        if (getShadowMapSizeSet() != set) {
            m_ShadowMapSizeSetChanged = true;
        }
        m_ShadowMapSizeSetMobile = set;
    }

    // The size scenes are drawn at: 3840x2160 when the screen has that size, else 1920x1080 or
    // 1280x720. Only inlined copies exist.
    s32 getScreenWidth() const {
        s32 screenWidth = m_Width;
        s32 screenHeight = m_Height;
        bool is4k = screenWidth == 3840 && screenHeight == 2160;
        s32 width = m_IsDocked ? 1920 : 1280;
        if (is4k) {
            width = 3840;
        }
        return width;
    }
    s32 getScreenHeight() const {
        s32 screenWidth = m_Width;
        s32 screenHeight = m_Height;
        bool is4k = screenWidth == 3840 && screenHeight == 2160;
        s32 height = m_IsDocked ? 1080 : 720;
        if (is4k) {
            height = 2160;
        }
        return height;
    }
};
static_assert(offsetof(Manager, m_CommandBuffer) == 0x3070, "Manager layout");
static_assert(offsetof(Manager, m_SwapChain) == 0x30a8, "Manager layout");
static_assert(offsetof(Manager, m_ScanBuffers) == 0x36c8, "Manager layout");
static_assert(offsetof(Manager, m_DisplayTarget) == 0x36f0, "Manager layout");
static_assert(offsetof(Manager, m_AcquireFences) == 0x5728, "Manager layout");
static_assert(offsetof(Manager, m_AcquireSemaphores) == 0x57d8, "Manager layout");
static_assert(offsetof(Manager, m_SubmitFences) == 0x5888, "Manager layout");
static_assert(offsetof(Manager, m_FenceTimeout) == 0x5938, "Manager layout");
static_assert(offsetof(Manager, m_FrameIndex) == 0x5940, "Manager layout");
static_assert(offsetof(Manager, m_ClearColor) == 0x5950, "Manager layout");
static_assert(offsetof(Manager, m_GeneralColorBuffers) == 0x5aa0, "Manager layout");
static_assert(offsetof(Manager, m_PresentInterval) == 0x7448, "Manager layout");
static_assert(offsetof(Manager, m_LightProbes) == 0x7460, "Manager layout");
static_assert(sizeof(Manager::Delay) == 0x20, "Manager::Delay layout");
static_assert(offsetof(Manager::Delay, m_Serial) == 0x18, "Manager::Delay layout");
static_assert(sizeof(Manager::ViewportState) == 0x50, "Manager::ViewportState layout");
static_assert(offsetof(Manager::ViewportState, m_State) == 0x8, "Manager::ViewportState layout");
static_assert(sizeof(Manager::SlotBits) == 0x10, "Manager::SlotBits layout");
static_assert(offsetof(Manager::SlotBits, m_Count) == 0x8, "Manager::SlotBits layout");
static_assert(sizeof(Manager::DelayQueue) == 0x20, "Manager::DelayQueue layout");
static_assert(offsetof(Manager::DelayQueue, m_Serial) == 0x18, "Manager::DelayQueue layout");

// The manager in use (0x7102504d88). Defined in a unit not decompiled yet.
extern Manager* g_Manager;

void Manager::setViewport(CommandBuffer& buffer, f32 width, f32 height) {
    nn::gfx::ViewportScissorState& state = m_ViewportStates[getDrawThreadIndex()].m_State;
    nn::gfx::ViewportScissorState::Data* data = state.ToData();
    data->viewport[0] = 0.0f;
    data->viewport[1] = 0.0f;
    data->viewport[2] = width;
    data->viewport[3] = height;
    data->depthRange[0] = 0.0;
    data->depthRange[1] = 1.0;
    data->scissor[0] = 0;
    data->scissor[1] = 0;
    data->scissor[2] = static_cast<s32>(width);
    data->scissor[3] = static_cast<s32>(height);
    buffer.current().SetViewportScissorState(&state);
}

void CommandBuffer::reset() {
    m_Current = (m_Current + 1) % BUFFER_COUNT;
    current().Reset();
    Memory& memory = m_Memory[m_Current];
    memory.m_Used[0] = 0;
    memory.m_Used[1] = 0;
    size_t alignment = nn::gfx::CommandBuffer::GetCommandMemoryAlignment(&m_Manager->m_Device);
    GpuMemory* command = m_Memory[m_Current].m_Commands[0];
    ptrdiff_t offset = (command->m_Offset + alignment - 1) & -alignment;
    current().AddCommandMemory(&command->m_Pool, offset, command->m_Size);
    void* control = m_Memory[m_Current].m_Controls[0].get();
    current().AddControlMemory(control, m_ControlSize);
}

bool Renderer::isCachedConstantBuffer(s32 entry, const nn::gfx::GpuAddress& address) {
    size_t thread = m_Manager->getDrawThreadIndex();
    if (!m_UsesDrawCache[thread]) {
        return false;
    }
    const void* bound = reinterpret_cast<const void*>(address.ToData()->value);
    if (m_DrawCaches[thread].m_Bound[entry] == bound) {
        return true;
    }
    m_DrawCaches[thread].m_Bound[entry] = bound;
    return false;
}

}  // namespace gfx
