// scene::Manager: runs the top-level scenes and replaces them on request.

#include "scene/manager.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "nn/os/os_Tick.h"
#include "scene/scene.h"
#include "sys/time/manager.h"

namespace scene {

// 0x7100313d00
Manager::~Manager() { m_Params.reset(); }

// 0x7100313e64
bool Manager::exec() {
    if (m_ChangeRequest) {
        m_Scene = nullptr;
    }
    const s64 SECOND = 1000000000;
    s64 tickVal = m_Tick + sys::time::g_TimeManager->m_DeltaTick;
    while (true) {
        m_Tick = tickVal;
        nn::os::Tick tick = {tickVal};
        if (nn::os::ConvertToTimeSpan(tick).m_NanoSeconds < SECOND) {
            break;
        }
        nn::TimeSpan second = {SECOND};
        tickVal = m_Tick - nn::os::ConvertToTick(second).m_Value;
    }

    bool hasNextEntry = m_HasNextEntry;
    bool changeRequest = m_ChangeRequest;
    for (;;) {
        const SceneEntry* next;
        if (m_HasNextEntry) {
            next = m_NextEntry;
        } else if (m_ChangeRequest) {
            if (m_CurrentEntry == nullptr) {
                next = findEntry("A_Boot", 0);
            } else {
                // The scene the current scene's menu pairs with the label.
                const char* const* menu = m_CurrentEntry->menu;
                s32 i = 0;
                while (strcmp(menu[i * 2], m_NextLabel) != 0) {
                    i++;
                }
                next = findEntry(menu[i * 2 + 1], 0);
            }
        } else {
            break;
        }
        m_PrevEntry = m_CurrentEntry;
        m_CurrentEntry = next;
        m_ChangeRequest = false;
        m_HasNextEntry = false;
        m_NextLabel = "<unknown>";
        m_LabelSet = false;
        m_Scene = next->create(this, next->name);
    }
    if (hasNextEntry || changeRequest) {
        Params* params = m_Params.get();
        for (s32 i = 0; i < Params::RECORD_COUNT; i++) {
            params->m_Records[i].name[0] = '\0';
        }
    }
    return true;
}

// 0x710031404c
const SceneEntry* Manager::findEntry(const char* name, size_t length) {
    if (length == 0) {
        length = strlen(name);
    }
    if (strncmp(name, "<exit>", length) == 0) {
        // Leaving the game from the scene menu is not supported: it hangs.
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

// 0x7100314114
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

// 0x71003146dc
const char* Params::get(const char* name) {
    for (s32 i = 0; i < RECORD_COUNT; i++) {
        if (strcmp(name, m_Records[i].name) == 0) {
            return m_Records[i].value;
        }
    }
    return "";
}

}  // namespace scene
