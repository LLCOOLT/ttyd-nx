// The field's map links (wld::fld::maplink::LinkNode, wld::fld::maplink::Manager).

#include <string.h>

#include "as/string.h"
#include "script/game.h"
#include "wld/fld/manager.h"
#include "wld/handle.h"

namespace wld {
namespace fld {
namespace maplink {

f32 LinkNode::getDirection() {
    const char* kind = m_Kind.c_str();
    if (strcmp(kind, "土管：上") == 0) {
        return m_Angle;
    }
    if (strcmp(kind, "セーブ") == 0) {
        return m_Angle;
    }
    f32 angle = m_Angle;
    // The angle measured the other way round, from the side: brought into [0, 360), turned by -90
    // into [-180, 180), then mirrored about 90.
    f32 wrapped = angle - static_cast<f32>(static_cast<s32>(angle / 360.0f)) * 360.0f;
    if (wrapped < 0.0f) {
        wrapped += 360.0f;
    }
    f32 side = wrapped - 90.0f;
    if (side >= 180.0f) {
        side -= 360.0f;
    }
    f32 direction = 90.0f - side;
    if (direction < 0.0f) {
        direction += 360.0f;
    }
    if (strcmp(kind, "土管：下") == 0 || strcmp(kind, "背景土管：下") == 0) {
        if (angle < 0.0f) {
            return angle;
        }
    }
    return direction;
}

s32 Manager::getLinkType(const char* kind) {
    if (strncmp(kind, "ベロ", strlen("ベロ")) == 0) {
        return LINK_TYPE_BERO;
    }
    if (strncmp(kind, "背景ベロ", strlen("背景ベロ")) == 0) {
        return LINK_TYPE_BERO_BG;
    }
    if (strncmp(kind, "背景ドアベロ", strlen("背景ドアベロ")) == 0) {
        return LINK_TYPE_BERO_DOOR_BG;
    }
    if (strncmp(kind, "土管", strlen("土管")) == 0) {
        return LINK_TYPE_DOKAN;
    }
    if (strncmp(kind, "背景土管", strlen("背景土管")) == 0) {
        return LINK_TYPE_DOKAN_BG;
    }
    if (strncmp(kind, "ドア", strlen("ドア")) == 0) {
        return LINK_TYPE_DOOR;
    }
    if (strncmp(kind, "ゴール", strlen("ゴール")) == 0) {
        return LINK_TYPE_GOAL;
    }
    if (strncmp(kind, "セーブ", strlen("セーブ")) == 0) {
        return LINK_TYPE_SAVE;
    }
    if (strncmp(kind, "イベント", strlen("イベント")) == 0) {
        return LINK_TYPE_EVENT;
    }
    if (strncmp(kind, "落とし穴", strlen("落とし穴")) == 0) {
        return LINK_TYPE_PITFALL;
    }
    if (strncmp(kind, "背景落とし穴", strlen("背景落とし穴")) == 0) {
        return LINK_TYPE_PITFALL_BG;
    }
    if (strncmp(kind, "階段：上り", strlen("階段：上り")) == 0) {
        return LINK_TYPE_STAIR_UP;
    }
    if (strncmp(kind, "階段：下り", strlen("階段：下り")) == 0) {
        return LINK_TYPE_STAIR_DOWN;
    }
    return -1;
}

// FAKE: noinline (see FAKES.md): the gmap natives call these two.
__attribute__((noinline)) const char* Manager::getExitFadeOut(const char* name) {
    LinkNode* link = find(name);
    if (link == nullptr) {
        return nullptr;
    }
    const char* fade = link->m_ExitFadeOut.c_str();
    return *fade != 0 ? fade : nullptr;
}

__attribute__((noinline)) const char* Manager::getNextFadeIn(const char* name) {
    LinkNode* link = find(name);
    if (link == nullptr) {
        return nullptr;
    }
    const char* fade = link->m_NextFadeIn.c_str();
    return *fade != 0 ? fade : nullptr;
}

void Manager::selectSameLocateLink(const char* name) {
    if (name == nullptr) {
        return;
    }
    LinkNode* link = find(name);
    if (link == nullptr) {
        return;
    }
    wld::Handle<LinkNode> handle(link);
    const char* locate = link->locateOrNull();
    if (locate == nullptr) {
        return;
    }
    // Cancels the exit cases of every link at the same locator, then takes back the link's own.
    for (size_t i = 0; i < m_Count; i++) {
        LinkNode* other = m_Links[i];
        const char* otherLocate = other->locateOrNull();
        if (otherLocate != nullptr && strcmp(otherLocate, locate) == 0) {
            const char* otherName = other->nameOrNull();
            const char* func = other->getExitFunc();
            g_Manager->m_CasesManager->cancel(otherName, nullptr, func);
        }
    }
    LinkNode* self = handle.get();
    const char* selfName = self->nameOrNull();
    const char* func = self->getExitFunc();
    g_Manager->m_CasesManager->uncancel(selfName, nullptr, func);
}

}  // namespace maplink
}  // namespace fld
}  // namespace wld

// FAKE: an explicit instantiation of as::basic_string::append(const char*, size_t) (0x710055a538),
// whose copy in the game belongs to this unit. Explicit, it prevails over dbg's implicit copy, so
// the dbg natives call it without knowing that it returns its string; with dbg's own copy
// prevailing, the optimiser knows it.
template as::basic_string& as::basic_string::append(const char* s, size_t n);
