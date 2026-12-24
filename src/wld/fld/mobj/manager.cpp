// The field's map object manager (wld::fld::mobj::Manager) and the dbg::mobj flag and switch
// lookups of the map objects.

#include "wld/fld/mobj/manager.h"

#include <ctype.h>
#include <string.h>

#include <algorithm>
#include <list>
#include <string>

#include "dbg/draw_manager.h"
#include "dbg/mobj_key.h"
#include "gfx/cam/viewproj.h"
#include "gfx/scene_obj.h"
#include "pouch/switch.h"
#include "wld/fld/mobj/mobj.h"

namespace wld {
namespace fld {
namespace mobj {

Manager::Manager(cam::RoadData* road)
    : chr::Manager(road), reserved_50(0), m_DrawDebugInfo(false), m_AccessFromPartyDisabled(false) {
    m_MobjAlloc.Initialize(0x400, 0x20);
}

Manager::~Manager() {
    m_MobjAlloc.Finalize();
}

chr::ChrHandle MobjHandle::toChrHandle() const {
    return chr::ChrHandle(get());
}

void Manager::remove(chr::Chr* chr) {
    m_ChrList.erase(m_ChrList.iterator_to(*chr));
    Mobj* mobj = chr::DynamicCast<Mobj>(chr);
    mobj->~Mobj();
    m_MobjAlloc.Free(mobj);
}

/** Whether the chr is in the scene and ready (not removed). */
static inline bool IsLive(const chr::Chr& obj) {
    return obj.m_ExistState != chr::EXIST_STATE_REMOVED && obj.m_StateReady;
}

/** The live map objects of `chrs`, in order. */
template <class List>
static inline std::list<Mobj*> GetLiveMobjs(List& chrs) {
    std::list<Mobj*> list;
    for (chr::Chr& chr : chrs) {
        if (IsLive(chr)) {
            list.push_back(chr::DynamicCast<Mobj>(&chr));
        }
    }
    return list;
}

void Manager::runExit() {
    std::list<Mobj*> list;
    for (chr::Chr& chr : m_ChrList) {
        if (IsLive(chr)) {
            list.push_back(chr::DynamicCast<Mobj>(&chr));
        }
    }
    for (Mobj* mobj : list) {
        mobj->runExit();
    }
}

void Manager::update() {
    if (!m_Stopped) {
        for (chr::Chr& chr : m_ChrList) {
            chr.update();
        }
        drawDebugName();
        drawDebugState();
    }
    if (m_DrawDebugInfo) {
        dbg::g_DrawManager->m_Style2D->m_Mode = 0;
        dbg::g_DrawManager->m_Style2D->m_Color = math::Vec4(0.0f, 0.0f, 0.0f, 0.8f);
        std::list<Mobj*> list;
        for (chr::Chr& chr : m_ChrList) {
            list.push_back(chr::DynamicCast<Mobj>(&chr));
        }
        for (Mobj* mobj : list) {
            mobj->drawDebugInfo();
        }
    }
}

void Manager::drawDebugName() {
    if (m_DrawDebugName <= 0) {
        return;
    }
    dbg::g_DrawManager->m_Style2D->m_Mode = 0;
    dbg::g_DrawManager->m_Style2D->m_Color = math::Vec4(0.0f, 0.0f, 0.0f, 0.8f);
    std::list<Mobj*> mobjs = GetLiveMobjs(m_ChrList);
    // The map objects in range, grouped by place: one within a unit of a group's first joins
    // it. Mode 3 takes only the map objects with m_ItemCountGlobal, mode 2 only those without.
    std::list<std::list<Mobj*>> groups;
    for (Mobj*& mobj : mobjs) {
        {
            math::Vec3 pos = mobj->m_Position;
            if (!isDebugDrawRange(pos) || !isDebugDrawTarget(mobj)) {
                continue;
            }
        }
        if (m_DrawDebugName == 2) {
            if (mobj->m_ItemCountGlobal) {
                continue;
            }
        } else if (m_DrawDebugName == 3) {
            if (!mobj->m_ItemCountGlobal) {
                continue;
            }
        }
        bool joined = false;
        for (std::list<Mobj*>& group : groups) {
            math::Vec3 d = group.front()->m_Position - mobj->m_Position;
            if (d.LengthSquared() <= 1.0f) {
                group.push_back(mobj);
                joined = true;
                break;
            }
        }
        if (!joined) {
            std::list<Mobj*> group;
            group.push_back(mobj);
            groups.push_back(group);
        }
    }
    for (std::list<Mobj*>& group : groups) {
        // The group's screen position (the text drawn at it is left out of the release build).
        {
            nn::util::Vector3f screen;
            math::Vec3 world = group.front()->m_Position;
            group.front()->m_ModelLoads.m_Model->m_Scene->m_Camera->calcScreenPos(
                static_cast<math::Vec3*>(&screen), world);
        }
        for (Mobj*& mobj : group) {
            std::string text;
            {
                std::string state = "";
                if (!mobj->m_ModelLoads.m_Model->m_Visible) {
                    state += "Hide";
                }
                if (state != "") {
                    state = " - " + state;
                }
                const char* id = mobj->getId();
                text = std::string(mobj->m_Name) + (id != nullptr ? "  [" + std::string(id) + "]" : "") + state;
            }
            (void)text;
        }
    }
}

}  // namespace mobj
}  // namespace fld
}  // namespace wld

namespace dbg {
namespace mobj {

namespace {

/** `name` in upper case. */
inline std::string ToUpper(std::string name) {
    for (char& c : name) {
        c = static_cast<char>(toupper(c));
    }
    return name;
}

/** Whether the name `group` of a flag or a switch starts with `prefix`. */
inline bool HasGroupPrefix(const char* group, const char* prefix) {
    return strncmp(group, prefix, strlen(prefix)) == 0;
}

}  // namespace

/** "GSWF_<MAP>_$$<name>": the global flag of the map object `name` of `map`. */
std::string MakeFlagName(const std::string& map, const std::string& name) {
    std::string upper(map);
    std::transform(map.begin(), map.end(), upper.begin(), ::toupper);
    return "GSWF_" + upper + "_$$" + name;
}

/** "GSW_<MAP>_$$<name>": its global word. */
std::string MakeSwitchName(const std::string& map, const std::string& name) {
    std::string upper(map);
    std::transform(map.begin(), map.end(), upper.begin(), ::toupper);
    return "GSW_" + upper + "_$$" + name;
}

/** Sets the flag of a placed object: its own GSWF or LSWF, else the one named after the map and the object. */
void SetFlag(const wld::fld::data::DisposMobj* key, bool value) {
    // The map's name in upper case is made first and not used.
    std::string map(key->mapId);
    for (char& c : map) {
        c = static_cast<char>(toupper(c));
    }
    std::string unused = "GSWF_" + map + "_$$" + key->disposId;
    (void)unused;
    const char* group = key->flagGroupId;
    if (group != nullptr) {
        if (HasGroupPrefix(group, "GSWF_")) {
            pouch::g_Switch->setGswf(group, value);
        } else if (HasGroupPrefix(group, "LSWF_")) {
            pouch::g_Switch->setLswf("COURCE", group, value);
        }
        return;
    }
    pouch::g_Switch->setGswf(
        MakeFlagName(std::string(key->mapId), std::string(key->disposId)).c_str(), value);
}

/** The flag of a placed object (see SetFlag). */
bool GetFlag(const wld::fld::data::DisposMobj* key) {
    const char* group = key->flagGroupId;
    if (group != nullptr) {
        if (HasGroupPrefix(group, "GSWF_")) {
            return pouch::g_Switch->getGswf(group);
        }
        if (HasGroupPrefix(group, "LSWF_")) {
            return pouch::g_Switch->getLswf("COURCE", group);
        }
        return false;
    }
    return pouch::g_Switch->getGswf(
        MakeFlagName(std::string(key->mapId), std::string(key->disposId)).c_str());
}

/** A flag group also takes a switch: the flag is set when the value is not zero. */
void SetSwitch(const wld::fld::data::DisposMobj* key, s32 value) {
    const char* group = key->flagGroupId;
    if (group != nullptr) {
        if (HasGroupPrefix(group, "GSW_")) {
            pouch::g_Switch->setGsw(group, value);
            return;
        }
        if (HasGroupPrefix(group, "LSW_")) {
            pouch::g_Switch->setLsw("COURCE", group, value);
            return;
        }
        if (HasGroupPrefix(group, "GSWF_")) {
            pouch::g_Switch->setGswf(group, value != 0);
            return;
        }
        if (HasGroupPrefix(group, "LSWF_")) {
            // BUG: this sets the number of that name; setLswf would set the flag, which GetFlag reads.
            pouch::g_Switch->setLsw("COURCE", group, value != 0);
        }
        return;
    }
    pouch::g_Switch->setGsw(
        MakeSwitchName(std::string(key->mapId), std::string(key->disposId)).c_str(), value);
}

/** The number kept for a placed object: its own GSW or LSW, else the one named after the map and the object. */
s32 GetSwitch(const wld::fld::data::DisposMobj* key) {
    std::string unused;
    unused.append(key->mapId);
    unused.append("_");
    unused.append(key->disposId);
    const char* group = key->flagGroupId;
    if (group != nullptr) {
        if (strncmp(group, "GSW", 3) == 0) {
            return pouch::g_Switch->getGsw(group);
        }
        if (strncmp(group, "LSW", 3) == 0) {
            return pouch::g_Switch->getLsw("COURCE", group);
        }
        return 0;
    }
    return pouch::g_Switch->getGsw(
        MakeSwitchName(std::string(key->mapId), std::string(key->disposId)).c_str());
}

}  // namespace mobj
}  // namespace dbg
