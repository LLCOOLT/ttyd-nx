#pragma once

// gfx::RenderObj, the base of everything the renderer updates and draws (RTTI: 73 classes derive
// from it). An object can run its update and its drawing as worker tasks; drawing records into
// the object's own command buffer. Member and method names are invented except where noted
// (NAME_PROVENANCE.md).

#include <cstring>

#include "gfx/command_buffer.h"
#include "gfx/task.h"
#include "nn/util/util_StringUtil.h"
#include "types.h"

namespace gfx {

class Manager;
class ParamArchive;

// The part of an object that the manager's delayed deletion refers to.
class DelayDelete {
public:
    s64 m_Serial = -1;  // -1 until the object is queued for deletion
};

class RenderObj : public DelayDelete {
public:
    // How the update runs.
    enum UpdateMode {
        UPDATE_MODE_TASK = 0,            // as a task
        UPDATE_MODE_EXCLUSIVE_TASK = 1,  // as an exclusive task
        UPDATE_MODE_NONE = 2,            // not as a task (the default)
    };

    explicit RenderObj(Manager& manager);
    // The same with the object's name, "<noname>" for none (inlined into the model objects'
    // constructors).
    RenderObj(Manager& manager, const char* name) : m_Manager(&manager) {
        nn::util::Strlcpy(m_Name, name != nullptr ? name : "<noname>", static_cast<int>(sizeof(m_Name)));
    }
    virtual ~RenderObj();  // 0x71003580b8
    // Queues the object for deletion by the manager (slot 2).
    virtual bool destroy() = 0;
    // The per-frame update (slot 3); the update task calls it.
    virtual void calc() = 0;
    // Slot 4, empty in the base (0x7100255fd8); its callers are not traced.
    virtual void calcPost() {}
    virtual void makeUpdateTask();  // 0x71003580f8
    // Waits for the update tasks (0x71003583f8).
    virtual void waitUpdateTask();
    virtual void draw(CommandBuffer& buffer) = 0;
    // Called for each object before the draw tasks are made (slot 8, empty in the base).
    virtual void prepareDraw() {}
    // Records the object's drawing; `taskIndex` is the worker's, -1 outside a task. True when
    // something was drawn (slot 9).
    virtual bool drawMain(CommandBuffer& buffer, int taskIndex) { return false; }
    // Called by the renderer after it has played the commands a draw task recorded (slot 10,
    // empty in the base; provisional name).
    virtual void drawPost(CommandBuffer& buffer) {}
    // Called by the renderer instead of draw for an object not shown whose m_SkipsHidden is
    // clear (slot 11, empty in the base; provisional name).
    virtual void drawHidden(CommandBuffer& buffer) {}
    // Slot 12: empty, overridden by no class, and not called by the renderer.
    virtual void reserved() {}
    // An event the renderer passes to every object (0x710034d214), with its argument; true when
    // the object handled it (slot 13).
    virtual bool onEvent(s32 event, const void* arg) { return false; }
    // Reads or writes the object's parameters through `archive` (slot 14).
    virtual void exchangeParams(ParamArchive& archive) {}

    // Records drawMain into the next of the object's command buffers, as a task (0x710035823c).
    void makeDrawTask();

    // Hide flag 0: a script switched the object off (the gfx natives' Disable* of the fog, depth
    // of field and bloom).
    static const u32 HIDE_BY_SCRIPT = 1 << 0;
    // Hide flag 1: the "visible" parameter is off.
    static const u32 HIDE_BY_PARAMS = 1 << 1;
    // Hide flag 2: the ui::Layer that owns the model hid it (Layer::refresh, hideLocator).
    static const u32 HIDE_BY_LAYER = 1 << 2;
    void setHiddenByScript(bool hidden) { m_HideFlags = (m_HideFlags & ~HIDE_BY_SCRIPT) | hidden; }
    bool isHiddenByParams() const { return (m_HideFlags & HIDE_BY_PARAMS) != 0; }
    void setHiddenByParams(bool hidden) { m_HideFlags = (m_HideFlags & ~HIDE_BY_PARAMS) | (hidden << 1); }
    // Any of the three hide flags is set.
    bool isHidden() const { return (m_HideFlags & 7) != 0; }
    // Exchanges the "visible" parameter as hide flag 1; true when the object is visible.
    bool exchangeVisible(ParamArchive& archive);

    // Queues every task that holds a function.
    void startTasks() {
        for (s32 i = 0; i < m_TaskCount; i++) {
            Task& task = m_Tasks[i];
            if (task.hasFunction()) {
                task.reset();
                g_TaskManager->push(&task);
            }
        }
    }

    char m_Name[0x40];   // 0x10: "<noname>" until named
    Manager* m_Manager;  // 0x50
    // Reasons to hide the object, bits 0-2; the renderer shows only objects with none set.
    u32 m_HideFlags = 0;            // 0x58
    bool m_IsVisible = true;        // 0x5c: "visible" in the debug menu
    bool m_IsShown = false;         // 0x5d: no hide flag set, refreshed by the renderer each frame
    bool m_IsPaused = false;        // 0x5e: the renderer skips the update
    bool m_SkipsHidden = true;      // 0x5f: clear to have drawHidden called while not shown
    s32 m_UpdateMode = UPDATE_MODE_NONE;  // 0x60
    u8 pad_64[0x70 - 0x64];
    TaskArray m_Tasks;   // 0x70
    s32 m_TaskCount = 0;  // 0x570
    u8 pad_574[0x580 - 0x574];
    bool m_UsesUpdateTasks = false;  // 0x580: the last update ran as tasks
    bool m_IsUpdateDone = true;      // 0x581: cleared by the renderer while the update runs
    CommandBuffer* m_CommandBuffer = nullptr;  // 0x588
    bool m_IsDrawn = false;      // 0x590: what the last draw task's drawMain returned
    bool m_IsDrawDone = false;   // 0x591: set by the renderer once the object is drawn
    bool m_NoDrawTask = false;   // 0x592: drawn by draw directly, without a draw task
    u8 pad_593[0x598 - 0x593];
};
static_assert(sizeof(RenderObj) == 0x5a0, "RenderObj layout");
static_assert(offsetof(RenderObj, m_Name) == 0x10, "RenderObj layout");
static_assert(offsetof(RenderObj, m_TaskCount) == 0x570, "RenderObj layout");
static_assert(offsetof(RenderObj, m_NoDrawTask) == 0x592, "RenderObj layout");

}  // namespace gfx
