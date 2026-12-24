// gfx::GridLightProbe (declared in gfx/manager.h): the light probes of the map, a stack of levels loaded
// from "%s/%s.probe.header" and "%s/%s.probe.bntx" under the search paths, and the sub probe sets. The
// unit also holds the fs::Manager::open<fs::File> and openNow<fs::File> instances, which come from
// fs/manager.h.

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "fake.h"
#include "fs/file.h"
#include "fs/gfx_file.h"
#include "fs/manager.h"
#include "gfx/grid_light_probe.h"
#include "gfx/manager.h"
#include "nn/gfx/gfx_ResTexture.h"
#include "fs/memory.h"

namespace gfx {

namespace {

/** The slot of the texture `name` of `file` (a ResTextureFile), invalid when it has none. */
nn::gfx::DescriptorSlot FindTextureSlot(const void* file, const char* name) {
    if (file == nullptr) {
        return nn::gfx::DescriptorSlot();
    }
    const nn::gfx::ResTextureFile* textures = static_cast<const nn::gfx::ResTextureFile*>(file);
    s32 index = textures->GetTextureDic()->FindIndex(name);
    if (index == -1) {
        return nn::gfx::DescriptorSlot();
    }
    return textures->GetResTexture(index)->GetUserDescriptorSlot();
}

/** Releases `file` to its manager. */
void ReleaseFile(fs::File* file) {
    file->m_Manager->release(file);
}

}  // namespace

GridLightProbe::~GridLightProbe() {
    while (m_Depth > 0) {
        pop();
    }
    reset(false);
}

/** Drops the probes pushed last. */
void GridLightProbe::pop() {
    // FAKE: the level's files released inside an immediately called lambda (a helper boundary: the
    // vector loop and clear are inlined as one function, as in main).
    [&] {
        for (fs::File* file : m_LevelFiles[m_Depth]) {
            ReleaseFile(file);
        }
        m_LevelFiles[m_Depth].clear();
    }();
    m_LevelNames[m_Depth].clear();
    m_LevelIds[m_Depth].clear();
    m_Depth = m_Depth < 1 ? 0 : m_Depth - 1;
}

/**
 * The search loop ends on a flag, not a return: with the pushes inside the loop, LICM hoists their
 * vector and string addresses into its preheader.
 */
bool GridLightProbe::push(const char* name) {
    auto& files = m_LevelFiles[m_Depth];
    std::vector<std::string>& names = m_LevelNames[m_Depth];
    for (const std::string& loaded : names) {
        if (loaded == name) {
            return false;
        }
    }
    char path[0x100];
    bool loaded = false;
    for (auto dir = m_SearchPaths.begin(), end = m_SearchPaths.end(); dir != end && !loaded; ++dir) {
        snprintf(path, sizeof(path), "%s/%s.probe.header", dir->c_str(), name);
        if (!fs::g_Manager->exists(path)) {
            continue;
        }
        files.push_back(fs::g_Manager->open<fs::File>(path, &fs::g_Memory));
        names.push_back(name);
        snprintf(path, sizeof(path), "%s/%s.probe.bntx", dir->c_str(), name);
        if (fs::g_Manager->exists(path)) {
            files.push_back(fs::g_Manager->open<fs::BntxFile>(path, &fs::g_Memory));
        }
        loaded = true;
    }
    return loaded;
}

/**
 * The ".probe.header" file read by load: 0x60 header bytes, then one 0x50-byte entry per probe
 * (every shipped file has exactly one, named "default"). Header: +0x00 version 100, +0x04 = 4
 * (the basis textures axis0..axis3), +0x08 entry count, +0x0c/+0x10/+0x14 grid cells along x, y, z,
 * +0x18 grid origin, +0x24 cell size, +0x30 baked sun colour, +0x40/+0x44 scale and divisor of the
 * dynamic light colours (1 and 160 when no probes are loaded), +0x50 1.0 (0.0: no baked sun).
 * Entry: name, +0x44 sun azimuth and +0x48 altitude in degrees, +0x4e "has a sun". The textures
 * of the ".probe.bntx" are axis0..axis3 (R11G11B10F volumes, x by z by y texels), totalLight and
 * shadowLight (R16F volumes) and yoffsets (R16F, x by z).
 * Loads the probes `name`: the header from the first search path that has it (else the id the
 * current level was pushed for), its probes, the sub probe sets `subProbes` (without
 * `keepLevels`), the textures, and, without `keepLevels`, pushes a level for `name`. False when no
 * header could be opened.
 */
bool GridLightProbe::load(bool keepLevels, const char* name, const std::vector<std::string>& subProbes) {
    reset(keepLevels);
    char path[0x100];
    char base[0x100];
    char subPath[0x100];
    for (;;) {
        bool found = false;
        for (const std::string& dir : m_SearchPaths) {
            snprintf(path, sizeof(path), "%s/%s.probe.header", dir.c_str(), name);
            if (fs::g_Manager->exists(path)) {
                found = true;
                break;
            }
        }
        if (found) {
            break;
        }
        // Not found: fall back on the id of the current level, unless it is this name.
        const std::string& id = m_LevelIds[m_Depth];
        if (id.empty() || id == name) {
            return false;
        }
        name = id.c_str();
    }
    m_Name = name;
    m_HeaderFile = fs::g_Manager->openNow<fs::File>(path, &fs::g_Memory);
    if (m_HeaderFile == nullptr) {
        return false;
    }
    if (!m_HeaderFile->isFlag(fs::File::FLAG_READY)) {
        return false;
    }
    m_Header = reinterpret_cast<Header*>(m_HeaderFile->getData());
    // The probes follow the header (0x60 bytes), 0x50 bytes each.
    const Probe* probes = reinterpret_cast<const Probe*>(m_Header + 1);
    for (u32 i = 0; i < static_cast<u32>(m_Header->m_ProbeCount); i++, probes++) {
        ProbeRef ref = {probes, probes->m_IsEnabled != 0};
        m_Probes.emplace_back(ref);
    }

    // The sub probe sets: "<dir>/<name><sub>.probe.header", from the first search path that has it.
    if (!keepLevels) {
        for (const std::string& sub : subProbes) {
            if (sub.empty()) {
                continue;
            }
            for (const std::string& dir : m_SearchPaths) {
                snprintf(base, sizeof(base), "%s/%s%s.probe", dir.c_str(), name, sub.c_str());
                snprintf(subPath, sizeof(subPath), "%s.header", base);
                if (!fs::g_Manager->exists(subPath)) {
                    continue;
                }
                SubProbe probe = {};
                probe.m_Name = sub;
                probe.m_Path = base;
                probe.m_HeaderFile = fs::g_Manager->openNow<fs::File>(subPath, &fs::g_Memory);
                probe.m_Header = reinterpret_cast<Header*>(probe.m_HeaderFile->getData());
                m_SubProbes.push_back(probe);
                break;
            }
        }
    }

    // The textures: "<dir>/<name>.probe.bntx".
    for (const std::string& dir : m_SearchPaths) {
        snprintf(base, sizeof(base), "%s/%s.probe.bntx", dir.c_str(), name);
        if (!fs::g_Manager->exists(base)) {
            m_TextureFile = nullptr;
            m_Textures = nullptr;
            continue;
        }
        m_TextureFile = fs::g_Manager->openNow<fs::BntxFile>(base, &fs::g_Memory);
        if (m_TextureFile != nullptr) {
            m_Textures = nn::gfx::ResTextureFile::ResCast(m_TextureFile->getData());
            break;
        }
    }
    if (keepLevels) {
        m_UsesGiVolumeYOffset = m_Header->m_YOffsetFlagValue < 1.1920929e-07f;
        return true;
    }
    // The sub probe sets' textures: "<dir>/<name><sub>.probe.bntx".
    for (SubProbe& probe : m_SubProbes) {
        snprintf(subPath, sizeof(subPath), "%s.bntx", probe.m_Path.c_str());
        if (!fs::g_Manager->exists(subPath)) {
            continue;
        }
        probe.m_TextureFile = fs::g_Manager->openNow<fs::BntxFile>(subPath, &fs::g_Memory);
        if (probe.m_TextureFile != nullptr) {
            probe.m_Textures = nn::gfx::ResTextureFile::ResCast(probe.m_TextureFile->getData());
        }
    }
    m_UsesGiVolumeYOffset = m_Header->m_YOffsetFlagValue < 1.1920929e-07f;
    push(name);
    return true;
}

/** Loads the light probes `name` without sub probes. */
// FAKE: load with no sub probes. The callers in other files call this and ThinLTO inlines it there;
// in this file load's sub probes are known readonly, so the empty list's destructor is gone
// before the import, as in the original callers.
bool LoadGridLightProbe(GridLightProbe& probes, bool keepLevels, const char* name) {
    return probes.load(keepLevels, name, std::vector<std::string>());
}

/** Resets the probes; without `keepLevels` also drops the files of the top level and the sub probes. */
void GridLightProbe::reset(bool keepLevels) {
    if (!keepLevels) {
        for (fs::File* file : m_LevelFiles[m_Depth]) {
            ReleaseFile(file);
        }
        m_LevelFiles[m_Depth].clear();
        m_LevelNames[m_Depth].clear();
    }
    m_Header = nullptr;
    m_Name.clear();
    m_Probes.clear();
    if (m_HeaderFile != nullptr) {
        ReleaseFile(m_HeaderFile);
        m_HeaderFile = nullptr;
    }
    m_Textures = nullptr;
    if (m_TextureFile != nullptr) {
        ReleaseFile(m_TextureFile);
        m_TextureFile = nullptr;
    }
    if (!keepLevels) {
        for (SubProbe& sub : m_SubProbes) {
            sub.m_Name = "";
            sub.m_Path = "";
            if (sub.m_HeaderFile != nullptr) {
                ReleaseFile(sub.m_HeaderFile);
                sub.m_HeaderFile = nullptr;
            }
            sub.m_Header = nullptr;
            if (sub.m_TextureFile != nullptr) {
                ReleaseFile(sub.m_TextureFile);
                sub.m_TextureFile = nullptr;
            }
            sub.m_Textures = nullptr;
        }
        m_SubProbes.clear();
    }
}

/** Adds a directory the probes are looked for in. */
void GridLightProbe::addSearchPath(const char* path) {
    m_SearchPaths.emplace_back(path);
}

// FAKE: ClearProbeSearchPaths and UnloadProbes are invented out-of-line helpers for GfxObj::finalize
// Left as calls before link, JumpThreading splits finalize's shared_ptr copy on the null control block,
// and ThinLTO inlines them into both copies.
void ClearProbeSearchPaths(GridLightProbe* probes) { probes->m_SearchPaths.clear(); }

/** Drops the probes of every map on the stack. */
void UnloadProbes(GridLightProbe* probes) {
    while (probes->m_Depth >= 1) {
        probes->pop();
    }
    probes->reset(false);
}

// FAKE: another one, for wld::fld::StateBattle::update: the id of the current level.
void SetProbeLevelId(GridLightProbe* probes, const char* id) { probes->m_LevelIds[probes->m_Depth] = id; }

// FAKE: HasProbeHeader is an invented out-of-line helper for Renderer::calc, as the two above for
// GfxObj::finalize: whether one of the search paths has the header of the probes `name`.
bool HasProbeHeader(const GridLightProbe& probes, const char* name) {
    char path[0x100];
    for (const std::string& dir : probes.m_SearchPaths) {
        snprintf(path, sizeof(path), "%s/%s.probe.header", dir.c_str(), name);
        if (fs::g_Manager->exists(path)) {
            return true;
        }
    }
    return false;
}

/** The slot of the base probes' texture `name`, invalid if none. */
nn::gfx::DescriptorSlot GridLightProbe::findTexture(const char* name) const {
    return FindTextureSlot(m_Textures, name);
}

/**
 * The slot of the probes' texture `name`, invalid if none (which data/functions.csv names
 * gfx::GridLightProbe::findLevelTexture).
 */
nn::gfx::DescriptorSlot GridLightProbe::findLevelTexture(const char* name) const {
    size_t index = m_SubProbeIndex - 1;
    const void* textures = m_Textures;
    if (index < m_SubProbes.size()) {
        textures = m_SubProbes[index].m_Textures;
    }
    return FindTextureSlot(textures, name);
}

// FAKE: the reads of gfx/grid_light_probe.h: main has only inlined copies, made at the link.
bool IsProbeHeaderLoaded(const GridLightProbe& probes) { return probes.m_Header != nullptr; }

/** Whether the probes have their header and textures loaded. */
bool AreProbesLoaded(const GridLightProbe& probes) {
    return (probes.m_Header != nullptr) & (probes.m_Textures != nullptr);
}

/** The header in use, for the two reads below. */
static inline const GridLightProbe::Header* SelectHeader(const GridLightProbe& probes) {
    size_t index = probes.m_SubProbeIndex - 1;
    const GridLightProbe::Header* header;
    if (index < probes.m_SubProbes.size()) {
        header = probes.m_SubProbes[index].m_Header;
        FAKE_BARRIER();  // FAKE: keeps the two arms' loads apart, as main has them
    } else {
        header = probes.m_Header;
    }
    return header;
}

/**
 * The grid's origin, moved by m_BaseOffset, and its cell size: of the sub probe set in use, else of the
 * probes.
 */
nn::util::Vector3fType GetProbeOrigin(const GridLightProbe& probes) {
    nn::util::Vector3fType origin = {vdupq_n_f32(0.0f)};
    FAKE_VALUE_FP(origin._v);  // FAKE: zeroed before the header is chosen, as in main
    const GridLightProbe::Header* header = SelectHeader(probes);
    origin._v = vld1q_lane_f32(&header->m_Origin[0], origin._v, 0);
    origin._v = vld1q_lane_f32(&header->m_Origin[1], origin._v, 1);
    origin._v = vld1q_lane_f32(&header->m_Origin[2], origin._v, 2);
    origin._v = vaddq_f32(origin._v, probes.m_BaseOffset._v);
    return origin;
}

/** The distance between two probes along each axis. */
nn::util::Vector3fType GetProbeSpacing(const GridLightProbe& probes) {
    const GridLightProbe::Header* header = SelectHeader(probes);
    nn::util::Vector3fType spacing;
    nn::util::VectorLoad(&spacing, *reinterpret_cast<const nn::util::Float3*>(header->m_Spacing));
    return spacing;
}

/** The name of the sub probe set in use, empty without one. */
std::string GetSubProbeName(const GridLightProbe& probes) {
    size_t index = probes.m_SubProbeIndex - 1;
    if (index < probes.m_SubProbes.size()) {
        return probes.m_SubProbes[index].m_Name;
    }
    return std::string();
}

/** Whether the probes carry the baked shadow of the sun ("shadowLight"). */
bool HasProbeShadowLight(const GridLightProbe& probes) {
    return probes.m_Header != nullptr && probes.findTexture("shadowLight").IsValid();
}

/** Uses the sub probe set called `name`, or none. */
void GridLightProbe::selectSubProbe(const char* name) {
    m_SubProbeIndex = 0;
    for (s32 i = 0; i < static_cast<s32>(m_SubProbes.size()); i++) {
        if (m_SubProbes[i].m_Name == name) {
            m_SubProbeIndex = i + 1;
            break;
        }
    }
}

/** The header of the sub probe set in use, else of the probes. */
const GridLightProbe::Header* GridLightProbe::getSunHeader() const {
    if (m_Header == nullptr) {
        return nullptr;
    }
    size_t index = m_SubProbeIndex - 1;
    if (index < m_SubProbes.size()) {
        return m_SubProbes[index].m_Header;
    }
    return m_Header;
}

/** The colour of the sun the probes were baked with; unchanged when none are loaded. */
void GridLightProbe::getSunColor(f32& red, f32& green, f32& blue) const {
    if (m_Header == nullptr) {
        return;
    }
    const Header* header = m_Header;
    size_t index = m_SubProbeIndex - 1;
    if (index < m_SubProbes.size()) {
        header = m_SubProbes[index].m_Header;
    }
    red = header->m_SunColor[0];
    green = header->m_SunColor[1];
    blue = header->m_SunColor[2];
}

/**
 * The two numbers the lights' colours are scaled by, from the header getSunHeader gives. False, writing
 * nothing, without a header.
 */
bool GridLightProbe::getLightScale(f32& scale, f32& reference) const {
    const Header* header = m_Header;
    bool hasHeader = header != nullptr;
    if (hasHeader) {
        size_t index = m_SubProbeIndex - 1;
        if (index < m_SubProbes.size()) {
            const Header* sub = m_SubProbes[index].m_Header;
            scale = sub->m_LightScale;
            reference = sub->m_LightReference;
            // FAKE: keeps the two arms' loads apart until this is inlined, where the assume folds away (main has
            // both arms in one of TileBasedObj::calcPost's two copies)
            __builtin_assume(&scale != &reference);
        } else {
            scale = header->m_LightScale;
            reference = header->m_LightReference;
        }
    }
    return hasHeader;
}

/**
 * The baked sun of the probes: its colour from the header, its direction from the first probe that has
 * one. Writes nothing without a header.
 */
void GridLightProbe::getBakeSun(f32& azimuth, f32& altitude, f32& red, f32& green, f32& blue) const {
    const Header* header = m_Header;
    if (header == nullptr) {
        return;
    }
    red = header->m_SunColor[0];
    green = header->m_SunColor[1];
    blue = header->m_SunColor[2];
    for (s32 i = 0; i < header->m_ProbeCount; i++) {
        const Probe* probe = m_Probes[i].get();
        if (probe->m_HasSun != 0) {
            azimuth = probe->m_SunAzimuth;
            altitude = probe->m_SunAltitude;
            return;
        }
    }
}

}  // namespace gfx
