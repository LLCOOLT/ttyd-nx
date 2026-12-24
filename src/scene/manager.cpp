// scene::Manager: runs the top-level scenes and replaces them on request.

#include "scene/manager.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "nn/os/os_Tick.h"
#include "scene/scene.h"
#include "sys/time/manager.h"

namespace scene {

Manager::Manager()
    : m_Entries(g_SceneEntries), m_ChangeRequest(true), m_HasNextEntry(false), m_NextEntry(nullptr),
      m_CurrentEntry(nullptr), m_PrevEntry(nullptr), m_Scene(nullptr), m_NextLabel(nullptr), m_LabelSet(false),
      m_Tick(0), m_Params(new Params) {}

/** Frees the parameters. */
Manager::~Manager() { m_Params.reset(); }

/** A label and the scene it names, as the menus pair them. */
struct MenuPair {
    const char* label;
    const char* scene;
};

/**
 * Replaces the scene when one asked (m_ChangeRequest, m_HasNextEntry) and keeps the tick count below a
 * second.
 */
bool Manager::exec() {
    if (m_ChangeRequest) {
        m_Scene = nullptr;
    }
    const s64 SECOND = 1000000000;
    m_Tick += sys::time::g_TimeManager->m_DeltaTick;
    for (;;) {
        nn::os::Tick tick = {m_Tick};
        if (nn::os::ConvertToTimeSpan(tick).m_NanoSeconds < SECOND) {
            break;
        }
        nn::TimeSpan second = {SECOND};
        m_Tick -= nn::os::ConvertToTick(second).m_Value;
    }

    bool changeRequest = m_ChangeRequest;
    bool hasNextEntry = m_HasNextEntry;
    for (;;) {
        const SceneEntry* next;
        bool useNext;
        if (m_ChangeRequest) {
            useNext = m_HasNextEntry;
        } else {
            if (!m_HasNextEntry) {
                break;
            }
            useNext = true;
        }
        if (useNext) {
            next = m_NextEntry;
        } else {
            const char* name;
            if (m_CurrentEntry == nullptr) {
                name = "A_Boot";
            } else {
                // The scene the current scene's menu pairs with the label.
                const MenuPair* menu = reinterpret_cast<const MenuPair*>(m_CurrentEntry->menu);
                s32 i = 0;
                while (strcmp(menu[i].label, m_NextLabel) != 0) {
                    i++;
                }
                name = menu[i].scene;
            }
            next = findEntry(name, 0);
        }
        m_PrevEntry = m_CurrentEntry;
        m_CurrentEntry = next;
        m_ChangeRequest = false;
        m_HasNextEntry = false;
        m_NextLabel = "<unknown>";
        m_LabelSet = false;
        m_Scene = next->create(this, next->name);
    }
    if (changeRequest || hasNextEntry) {
        Params* params = m_Params.get();
        for (s32 i = 0; i < Params::RECORD_COUNT; i++) {
            params->m_Records[i].name[0] = '\0';
        }
    }
    return true;
}

/**
 * The registered scene called `name` (`length` characters; all of it when 0), the running scene's for
 * "<restart>" or the one before it for "<prev>"; null if none.
 */
const SceneEntry* Manager::findEntry(const char* name, size_t length) {
    if (length == 0) {
        length = strlen(name);
    }
    if (strncmp(name, "<exit>", length) == 0) {
        // The game cannot be left from the scene menu: it stops here.
        for (;;) {
        }
    }
    if (strncmp(name, "<restart>", length) == 0) {
        return m_CurrentEntry;
    }
    if (strncmp(name, "<prev>", length) == 0) {
        return m_PrevEntry;
    }
    for (const SceneEntry* const* entry = m_Entries; *entry != nullptr; entry++) {
        if (strncmp((*entry)->name, name, length) == 0) {
            return *entry;
        }
    }
    return nullptr;
}

/**
 * Sets the text named `name` (or the first empty record) from a printf format; with no record free,
 * nothing happens.
 */
void Params::set(const char* name, const char* format, ...) {
    s32 i;
    for (i = 0; i < RECORD_COUNT; i++) {
        if (strcmp(name, m_Records[i].name) == 0) {
            break;
        }
    }
    if (i == RECORD_COUNT) {
        for (i = 0; i < RECORD_COUNT; i++) {
            if (m_Records[i].name[0] == '\0') {
                break;
            }
        }
        if (i == RECORD_COUNT) {
            return;
        }
    }
    va_list args;
    va_start(args, format);
    Record& record = m_Records[i];
    strcpy(record.name, name);
    vsnprintf(record.value, sizeof(record.value) - 1, format, args);
    va_end(args);
    record.value[sizeof(record.value) - 1] = '\0';
}

/** The text named `name`, or "". */
const char* Params::get(const char* name) {
    for (s32 i = 0; i < RECORD_COUNT; i++) {
        if (strcmp(name, m_Records[i].name) == 0) {
            return m_Records[i].value;
        }
    }
    return "";
}

}  // namespace scene
