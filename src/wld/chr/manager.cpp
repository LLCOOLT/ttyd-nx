// The base of the field's character managers (wld::chr::Manager).

#include <math.h>

#include <list>
#include <string>
#include <unordered_map>

#include "as/string.h"
#include "dbg/draw_manager.h"
#include "gfx/cam/viewproj.h"
#include "math/angle.h"
#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"
#include "wld/chr/manager.h"
#include "wld/chr/style_mode.h"
#include "wld/chr/wind.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "gfx/scene_obj.h"

namespace wld {
namespace chr {

// FAKE: noinline, so that it stays a call, as in main.
__attribute__((noinline)) std::list<Chr*> Manager::getChrList() {
    std::list<Chr*> list;
    for (Chr& chr : m_ChrList) {
        bool active = chr.m_ExistState != EXIST_STATE_REMOVED && chr.m_StateReady;
        if (active) {
            const ChrType* type = static_cast<const ChrType*>(chr.getDefaultParam());
            Chr* found = &chr;
            if (!type->isKindOf(Chr::GetStaticType())) {
                found = nullptr;
            }
            list.push_back(found);
        }
    }
    return list;
}

// 0x710041fd2c
Manager::~Manager() {}

// 0x710041fd58
void Manager::update() {
    if (m_Stopped) {
        return;
    }
    for (Chr& chr : m_ChrList) {
        chr.updateVisibility();
    }
    drawDebugName();
    drawDebugState();
}

// 0x710041fddc
void Manager::updateBefore() {
    if (m_Stopped) {
        return;
    }
    if (m_ChrList.empty()) {
        return;
    }
    for (Chr& chr : m_ChrList) {
        chr.updateBefore();
    }
    // Lets go of the characters being removed (slot 2 hands them to their owner).
    for (auto it = m_ChrList.begin(); it != m_ChrList.end();) {
        Chr& chr = *it++;
        if (chr.m_ExistState == EXIST_STATE_REMOVED || (chr.m_StatusFlags & STATUS_REMOVABLE) != 0) {
            chr.attach();
        }
    }
}

// 0x710041fe7c
void Manager::remove(Chr* chr) {
    // The node is taken in place: passing `chr` to a reference parameter (erase(T&), iterator_to)
    // marks it non-null, and the delete below loses the null test main keeps.
    m_ChrList.erase(decltype(m_ChrList)::iterator(&static_cast<nn::util::IntrusiveListNode&>(*chr)));
    delete chr;
}

// 0x710041fec4
bool Manager::isDebugDrawRange(const math::Vec3& pos) {
    if (fld::g_Manager == nullptr || !fld::g_Manager->m_DebugDrawNearOnly) {
        return true;
    }
    fld::player::Player* mario = fld::player::GetMario();
    math::Vec3 d = pos - mario->m_Position;
    return d.Dot(d) <= 18.0f * 18.0f;
}

// 0x710041ff40
bool Manager::isDebugDrawTarget(Chr* chr) {
    if (fld::g_Manager == nullptr || !fld::g_Manager->m_DebugDrawVisibleOnly || chr == nullptr) {
        return true;
    }
    return chr->m_ModelLoads.m_Model->m_Visible;
}

// 0x710041ffa0
void Manager::drawDebugName() {
    if (m_DrawDebugName <= 0) {
        return;
    }
    dbg::g_DrawManager->m_Style2D->m_Mode = 0;
    dbg::g_DrawManager->m_Style2D->m_Color = math::Vec4(0.0f, 0.0f, 0.0f, 0.8f);
    // The characters to label, gathered into groups less than a unit apart; each group's labels
    // are stacked at the position of its first character.
    std::list<Chr*> chrs = getChrList();
    std::list<std::list<Chr*>> groups;
    for (Chr*& chr : chrs) {
        {
            math::Vec3 pos = chr->m_Position;
            if (!isDebugDrawRange(pos) || !isDebugDrawTarget(chr)) {
                continue;
            }
        }
        bool grouped = false;
        for (std::list<Chr*>& group : groups) {
            math::Vec3 d = group.front()->m_Position - chr->m_Position;
            if (d.Dot(d) <= 1.0f) {
                group.push_back(chr);
                grouped = true;
                break;
            }
        }
        if (!grouped) {
            std::list<Chr*> group;
            group.push_back(chr);
            groups.push_back(group);
        }
    }
    for (std::list<Chr*>& group : groups) {
        // The group's screen position (the text drawn at it is left out of the release build).
        {
            nn::util::Vector3f screen;  // not zeroed (main stores nothing to it before the call)
            math::Vec3 world = group.front()->m_Position;
            group.front()->m_ModelLoads.m_Model->m_Scene->m_Camera->calcScreenPos(static_cast<math::Vec3*>(&screen), world);
        }
        for (Chr*& chr : group) {
            // The text: the name, the script id in brackets and the state (the state string's scope
            // ends before the text's, as main frees it first). The release build draws nothing with it.
            std::string text;
            {
                std::string state = "";
                if (!chr->m_ModelLoads.m_Model->m_Visible) {
                    state += "Hide";
                }
                if (state != "") {
                    state = " - " + state;
                }
                const char* id = chr->getId();
                text = std::string(chr->m_Name) + (id != nullptr ? "  [" + std::string(id) + "]" : "") + state;
            }
            (void)text;
        }
    }
}

// 0x7100420968
void Manager::drawDebugState() {
    if (!m_DrawDebugState) {
        return;
    }
    dbg::g_DrawManager->m_Style2D->m_Mode = 0;
    dbg::g_DrawManager->m_Style2D->m_Color = math::Vec4(0.0f, 0.0f, 0.0f, 0.8f);
    // The characters to label, gathered into groups less than a unit apart; each group's labels
    // are stacked at the position of its first character.
    std::list<Chr*> chrs = getChrList();
    std::list<std::list<Chr*>> groups;
    for (Chr*& chr : chrs) {
        {
            math::Vec3 pos = chr->m_Position;
            if (!isDebugDrawRange(pos) || !isDebugDrawTarget(chr)) {
                continue;
            }
        }
        bool grouped = false;
        for (std::list<Chr*>& group : groups) {
            math::Vec3 d = group.front()->m_Position - chr->m_Position;
            if (d.Dot(d) <= 1.0f) {
                group.push_back(chr);
                grouped = true;
                break;
            }
        }
        if (!grouped) {
            std::list<Chr*> group;
            group.push_back(chr);
            groups.push_back(group);
        }
    }
    for (std::list<Chr*>& group : groups) {
        // The group's screen position (the text drawn at it is left out of the release build).
        {
            nn::util::Vector3f screen;  // not zeroed (main stores nothing to it before the call)
            math::Vec3 world = group.front()->m_Position;
            group.front()->m_ModelLoads.m_Model->m_Scene->m_Camera->calcScreenPos(static_cast<math::Vec3*>(&screen), world);
        }
        for (Chr*& chr : group) {
            as::basic_string text = as::string(chr->m_Name) + "  [" + chr->m_ModelLoads.m_AnimeNames[0].c_str() + "]";
            (void)text;
        }
    }
}

}  // namespace chr
}  // namespace wld
