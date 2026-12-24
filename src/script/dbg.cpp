// The script API of namespace `dbg` and its sub-namespaces: the debug menu (dbg::DebugWindow),
// debug graphs (dbg::Graph), debug input and the debug cheats. In the release build most natives
// only end the call: they report "off" (false, 0, an empty string) and do nothing. The input
// natives read the game's pad, and the natives that press a button for a number of frames
// still wait out that count.

#include <math.h>

#include <algorithm>
#include <list>
#include <vector>

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/manager.h"
#include "as/register.h"
#include "as/string.h"
#include "dbg/debug_window.h"
#include "dbg/draw_manager.h"
#include "dbg/graph.h"
#include "dbg/mobj_key.h"
#include "math/vector.h"
#include "script/game.h"

namespace dbg {

/**
 * Runs a getter script function in a new context of `script` until the context ends. G is the script's
 * return type: a value (nothing runs without a script) or a pointer to one.
 */
template <class G>
struct Getter {
    template <class T>
    static T Call(asIScriptFunction* getter, const as::ScriptHandle& script);
};

template <class G>
struct Getter<G*> {
    template <class T>
    static T Call(asIScriptFunction* getter, const as::ScriptHandle& script);
};

/** Calls a script getter that returns a G and gives its value as a T, 0 when the script is gone. */
template <class G>
template <class T>
T Getter<G>::Call(asIScriptFunction* getter, const as::ScriptHandle& script) {
    G value = G();
    if (script.get() == nullptr) {
        return value;
    }
    const char* decl = getter->GetDeclaration(true, true, false);
    as::ContextHandle handle = as::g_Manager->createContext(script.get()->m_Name, script, decl, getter,
                                                            0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
    as::g_Manager->executeContext(handle, &value);
    for (;;) {
        as::Context* context = handle.get();
        if (context == nullptr || context->m_State != as::Context::STATE_RUNNING) {
            break;
        }
        as::g_Manager->update();
        as::g_Manager->updateEnd();
    }
    return value;
}

/** Runs the script function `getter` to its end and gives the value it returns. */
// FAKE: always_inline; the game has every pointer getter inlined in its lambda, where a plain inline function
// stays a call.
template <class G>
template <class T>
__attribute__((always_inline)) inline T Getter<G*>::Call(asIScriptFunction* getter, const as::ScriptHandle& script) {
    G* value = nullptr;
    const char* decl = getter->GetDeclaration(true, true, false);
    as::ContextHandle handle = as::g_Manager->createContext(script.get()->m_Name, script, decl, getter,
                                                            0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
    as::g_Manager->executeContext(handle, &value);
    for (;;) {
        as::Context* context = handle.get();
        if (context == nullptr || context->m_State != as::Context::STATE_RUNNING) {
            break;
        }
        as::g_Manager->update();
        as::g_Manager->updateEnd();
    }
    return *value;
}

/** The script engine's own context behind `handle`. */
// FAKE: the context is looked up through three handle table reads without a test, as the game does; probably a
// function of as::Context.
inline asIScriptContext* ArgScriptContext(const as::ContextHandle& handle) {
    as::HandlePtr* ptr = as::g_HandleTable[handle.m_Index].ptr;
    ptr = as::g_HandleTable[ptr->m_HandleIndex].ptr;
    ptr = as::g_HandleTable[ptr->m_HandleIndex].ptr;
    return static_cast<as::Context*>(ptr)->m_ScriptContext;
}

/** The setter's argument, by the value type. */
inline void SetArg(asIScriptContext* context, bool value) {
    context->SetArgByte(0, value);
}

/** Hands a new value to a script setter, as its first argument. */
inline void SetArg(asIScriptContext* context, s32 value) {
    context->SetArgDWord(0, value);
}

inline void SetArg(asIScriptContext* context, f32 value) {
    context->SetArgFloat(0, value);
}

inline void SetArg(asIScriptContext* context, const math::Vec3& value) {
    context->SetArgObject(0, const_cast<math::Vec3*>(&value));
}

/**
 * Runs `setter` with `value` in a new context of `script` until the context ends (S is the script's
 * parameter type); nothing runs without a script.
 */
// FAKE: always_inline; the game inlines every setter into its lambda.
template <class T, class S>
__attribute__((always_inline)) inline void CallSetter(asIScriptFunction* setter, const as::ScriptHandle& script, const T& value) {
    if (script.get() == nullptr) {
        return;
    }
    const char* decl = setter->GetDeclaration(true, true, false);
    as::ContextHandle handle = as::g_Manager->createContext(script.get()->m_Name, script, decl, setter,
                                                            0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
    SetArg(ArgScriptContext(handle), value);
    as::g_Manager->executeContext(handle);
    for (;;) {
        as::Context* context = handle.get();
        if (context == nullptr || context->m_State != as::Context::STATE_RUNNING) {
            break;
        }
        as::g_Manager->update();
        as::g_Manager->updateEnd();
    }
}

/** A vector getter starts from the zero vector. */
template <>
template <>
math::Vec3 Getter<math::Vec3>::Call<math::Vec3>(asIScriptFunction* getter, const as::ScriptHandle& script) {
    math::Vec3 value = math::Vec3Static::Zero();
    if (script.get() != nullptr) {
        const char* decl = getter->GetDeclaration(true, true, false);
        as::ContextHandle handle = as::g_Manager->createContext(script.get()->m_Name, script, decl, getter,
                                                                0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
        as::g_Manager->executeContext(handle, &value);
        for (;;) {
            as::Context* context = handle.get();
            if (context == nullptr || context->m_State != as::Context::STATE_RUNNING) {
                break;
            }
            as::g_Manager->update();
            as::g_Manager->updateEnd();
        }
    }
    return math::Vec3(value._v);
}

/** A script string's copy as a C++ string. */
static inline std::string ToStdString(as::string str) {
    as::string text = str;
    return std::string(text.data(), text.size());
}

/** A script string getter's value as the C++ string the watch shows. */
template <>
template <>
std::string Getter<as::string>::Call<std::string>(asIScriptFunction* getter, const as::ScriptHandle& script) {
    as::string value = "";
    if (script.get() != nullptr) {
        const char* decl = getter->GetDeclaration(true, true, false);
        as::ContextHandle handle =
            as::g_Manager->createContext(script.get()->m_Name, script, decl, getter,
                                         0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
        as::g_Manager->executeContext(handle, &value);
        for (;;) {
            as::Context* context = handle.get();
            if (context == nullptr || context->m_State != as::Context::STATE_RUNNING) {
                break;
            }
            as::g_Manager->update();
            as::g_Manager->updateEnd();
        }
    }
    return ToStdString(value);
}

/** Runs the script function `getter` to its end and gives the text it returns. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
template <>
template <>
__attribute__((always_inline)) inline std::string Getter<as::string*>::Call<std::string>(asIScriptFunction* getter, const as::ScriptHandle& script) {
    as::string* value = nullptr;
    const char* decl = getter->GetDeclaration(true, true, false);
    as::ContextHandle handle = as::g_Manager->createContext(script.get()->m_Name, script, decl, getter,
                                                            0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
    as::g_Manager->executeContext(handle, &value);
    for (;;) {
        as::Context* context = handle.get();
        if (context == nullptr || context->m_State != as::Context::STATE_RUNNING) {
            break;
        }
        as::g_Manager->update();
        as::g_Manager->updateEnd();
    }
    return std::string(value->data(), value->size());
}

/** Runs the script function `getter`, which returns a G, and gives its value as a T. */
// FAKE: always_inline, as for the pointer getters.
template <class T, class G>
__attribute__((always_inline)) inline T CallGetter(asIScriptFunction* getter, const as::ScriptHandle& script) {
    return Getter<G>::template Call<T>(getter, script);
}

}  // namespace dbg

namespace dbg {

std::vector<GraphData*> g_Graphs;

// The windows and buttons that EntryWindow, EntryButton and EntrySimpleButton add to the system root
// menu: those of the script "dbg_common" and those of the other scripts
// FAKE: the lists' element type is DebugWindow* although the entries are ChildWindows, so the code
// below has to cast them.
static std::list<DebugWindow*> s_CommonEntries;
static std::list<DebugWindow*> s_Entries;

/**
 * The release build keeps only the path of an entry with a function: it builds the path and drops the
 * function.
 */
static void AddButtonEntry(const std::string& path, std::function<void()> func) {}
static void AddLabelEntry(const std::string& path, std::function<void(ui::CanvasRenderer*)> draw) {}
/** Adds a window to the debug menu. Does nothing in the release build. */
static void AddWindowEntry(const std::string& path, const std::string& name, const std::function<void()>& open,
                           std::function<void(ui::Window*)> close) {}

/** Empties the system root menu (wld::fld::Manager::releaseMap calls it). */
void ClearEntries() {
    for (std::list<DebugWindow*>::iterator it = s_CommonEntries.begin(); it != s_CommonEntries.end(); ++it) {
        delete reinterpret_cast<ChildWindow*>(*it);
    }
    s_CommonEntries.clear();
    for (std::list<DebugWindow*>::iterator it = s_Entries.begin(); it != s_Entries.end(); ++it) {
        delete reinterpret_cast<ChildWindow*>(*it);
    }
    s_Entries.clear();
}

/**
 * Runs a child window's function (or its destructor callback) with the window and its argument in a new
 * context of `script`, until the context ends.
 */
void CallWindowFunc(asIScriptFunction* func, const as::ScriptHandle& script, DebugWindow* const& window,
                    CScriptAny* const& arg) {
    if (script.get() == nullptr) {
        return;
    }
    const char* decl = func->GetDeclaration(true, true, false);
    as::ContextHandle handle = as::g_Manager->createContext(script.get()->m_Name, script, decl, func,
                                                            0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
    static_cast<as::Context*>(as::g_HandleTable[handle.m_Index].ptr)->m_ScriptContext->SetArgAddress(0, window);
    static_cast<as::Context*>(as::g_HandleTable[handle.m_Index].ptr)->m_ScriptContext->SetArgObject(1, arg);
    as::g_Manager->executeContext(handle);
    for (;;) {
        as::Context* running = handle.get();
        if (running == nullptr || running->m_State != as::Context::STATE_RUNNING) {
            break;
        }
        as::g_Manager->update();
        as::g_Manager->updateEnd();
    }
}

/** The entry of a window that opens inside `window`; `func` is the script function that fills it. */
ChildWindow::ChildWindow(asIScriptFunction* func, CScriptAny* arg, asIScriptFunction* destructorCallback,
                         ui::ColorType displayColorType, DebugWindow* window, u32 windowId) {
    m_Func = func;
    m_Arg = arg;
    m_DestructorCallback = destructorCallback;
    m_DisplayColorType = displayColorType;
    m_Window = window;
    m_WindowId = windowId;
    m_Name = "";
    m_Func->AddRef();
    if (m_Arg != nullptr) {
        m_Arg->AddRef();
    }
    if (m_DestructorCallback != nullptr) {
        m_DestructorCallback->AddRef();
    }
    m_Window->AddRef();
}

ChildWindow::ChildWindow(asIScriptFunction* func, CScriptAny* arg, asIScriptFunction* destructorCallback,
                         ui::ColorType displayColorType, DebugWindow* window, const as::string& name, u32 windowId) {
    m_Func = func;
    m_Arg = arg;
    m_DestructorCallback = destructorCallback;
    m_DisplayColorType = displayColorType;
    m_Window = window;
    m_WindowId = windowId;
    m_Name = name;
    m_Func->AddRef();
    if (m_Arg != nullptr) {
        m_Arg->AddRef();
    }
    if (m_DestructorCallback != nullptr) {
        m_DestructorCallback->AddRef();
    }
    m_Window->AddRef();
}

ChildWindow::ChildWindow(asIScriptFunction* func, ui::ColorType displayColorType, DebugWindow* window,
                         const as::string& name, u32 windowId) {
    m_Func = func;
    m_Arg = nullptr;
    m_DestructorCallback = nullptr;
    m_DisplayColorType = displayColorType;
    m_Window = window;
    m_WindowId = windowId;
    m_Name = name;
    m_Func->AddRef();
    if (m_DestructorCallback != nullptr) {
        m_DestructorCallback->AddRef();
    }
    m_Window->AddRef();
}

const u32 DebugWindow::ScriptRootWindowID = 0;
const u32 DebugWindow::InvalidWindowID = 0xffffffff;

/** The release build keeps only the entries' paths: each entry builds its path and drops it. */
static void AddEntry(const char* path) {
    std::string entry(path);
}

/** Adds a row that shows a value. */
template <class T>
void _AddWatch(const as::string& path, const as::string& name, const std::function<T()>& getter,
               ui::ColorType displayColorType) {
    AddEntry((path + name).c_str());
}

/** The entry of a vector component; the release build drops it. */
static void AddComponentEntry(const std::string& path, const std::function<f32()>& getter) {}

/** The entry of a colour editor, on the SDK vector type; the release build drops it. */
static void AddColorEditEntry(const std::string& path, std::function<nn::util::Vector3f()> getter,
                              std::function<void(const nn::util::Vector3f&)> setter,
                              std::function<bool()> editable) {}

/** The entries of a colour editor on a vector of the caller's; the release build drops them. */
static void AddColorEditEntry(const std::string& path, nn::util::Vector3f& value,
                              const ui::ColorType& displayColorType, std::function<bool()> editable) {}
/** Adds a row that edits a colour. Does nothing in the release build. */
static void AddColorEditEntry(const std::string& path, nn::util::Vector3f& value,
                              const ui::ColorType& displayColorType) {}

/** The entry of a colour editor that can always be edited; the release build drops it. */
static void AddColorEditEntry(const std::string& path, std::function<nn::util::Vector3f()> getter,
                              std::function<void(const nn::util::Vector3f&)> setter) {}

/** A vector watch also adds an entry for each component, next to the vector's own entry. */
template <>
inline void _AddWatch<math::Vec3>(const as::string& path, const as::string& name,
                           const std::function<math::Vec3()>& getter, ui::ColorType displayColorType) {
    AddEntry((path + name).c_str());
    as::string dir = "";
    size_t slash = name.find_last_of('/');
    if (slash != as::string::npos) {
        dir = name.substr(0, slash + 1);
    }
    AddComponentEntry(std::string((path + dir + "x").c_str()), [getter]() { return getter().get_x(); });
    AddComponentEntry(std::string((path + dir + "y").c_str()), [getter]() { return getter().get_y(); });
    AddComponentEntry(std::string((path + dir + "z").c_str()), [getter]() { return getter().get_z(); });
}

/** What is left of adding a coloured line to the debug menu: only the copy of its path. */
// FAKE: the colour is passed by reference. As a value that nothing reads the compiler would drop it, but the
// game's callers pass it.
static void AddColorEntry(const char* path, const ui::ColorType& displayColorType) {
    std::string entry(path);
}

/** A usage entry also takes the format its value is shown with; the release build reads it and drops it. */
static void AddUsageEntry(const char* path, const as::string& fmt) {
    std::string entry(path);
    fmt.c_str();
}

/** Adds a row that shows how much of a maximum is used. */
void _AddUsage(const as::string& path, const as::string& name, const as::string& fmt,
               const std::function<s32()>& getter, const std::function<s32()>& max_getter,
               ui::ColorType displayColorType) {
    if (fmt != "") {
        AddUsageEntry((path + name).c_str(), fmt);
    } else {
        AddEntry((path + name).c_str());
    }
}

/** A watch or usage entry of a value the script passes by reference. */
template <class T>
inline void _AddWatch(const as::string& path, const as::string& name, T& value, ui::ColorType displayColorType) {
    AddEntry((path + name).c_str());
}

/** A string watch also reads the string. */
template <>
inline void _AddWatch<as::string>(const as::string& path, const as::string& name, as::string& value,
                                  ui::ColorType displayColorType) {
    AddUsageEntry((path + name).c_str(), value);
}

/** Adds a row that shows a vector. */
template <>
inline void _AddWatch<math::Vec3>(const as::string& path, const as::string& name, math::Vec3& value,
                                  ui::ColorType displayColorType) {
    AddEntry((path + name).c_str());
    as::string dir = "";
    size_t slash = name.find_last_of('/');
    if (slash != as::string::npos) {
        dir = name.substr(0, slash + 1);
    }
    AddComponentEntry(std::string((path + dir + "x").c_str()), [&value]() { return value.get_x(); });
    AddComponentEntry(std::string((path + dir + "y").c_str()), [&value]() { return value.get_y(); });
    AddComponentEntry(std::string((path + dir + "z").c_str()), [&value]() { return value.get_z(); });
}

/** Adds a row that shows how much of a maximum is used. */
void _AddUsage(const as::string& path, const as::string& name, const as::string& fmt, s32& value, s32& max_value,
               ui::ColorType displayColorType) {
    if (fmt != "") {
        AddUsageEntry((path + name).c_str(), fmt);
    } else {
        AddEntry((path + name).c_str());
    }
}

/** Adds one of several buttons of which the pressed one sets a number, through functions. */
inline void DebugWindow::AddRadioButton(const as::string& button_name, s32 index,
                                 const std::function<s32()>& getter,
                                 const std::function<void(const s32&)>& setter,
                                 ui::ColorType displayColorType) {
    AddEntry(GetButtonPath(button_name).c_str());
}

/** A window without a name is the root window of a script. */
DebugWindow::DebugWindow() : m_ParentDebugWindow(nullptr) {
    m_WindowId = ScriptRootWindowID;
    m_LastWindowId = 0;
    m_RefCount = 1;
    m_IsDeleted = false;
}

DebugWindow::DebugWindow(const as::string& windowName, u32 windowId)
    : m_ParentDebugWindow(nullptr) {
    m_WindowId = windowId;
    m_WindowName = windowName;
    m_PathName = windowName;
    std::replace(m_PathName.begin(), m_PathName.end(), '/', '_');
    m_LastWindowId = 0;
    m_RefCount = 1;
    m_IsDeleted = false;
}

/** Makes a debug window; the one with a name is a window of its own. */
DebugWindow* DebugWindow::Create() {
    return new DebugWindow();
}

DebugWindow* DebugWindow::Create(const as::string& windowName) {
    return new DebugWindow(windowName, InvalidWindowID);
}

/** Counts one more user. */
void DebugWindow::AddRef() {
    m_RefCount++;
}

/** Gives back the script functions, the argument and the parent window. */
ChildWindow::~ChildWindow() {
    m_Func->Release();
    if (m_Arg != nullptr) {
        m_Arg->Release();
    }
    if (m_DestructorCallback != nullptr) {
        m_DestructorCallback->Release();
    }
    m_Window->Release();
}

/** Counts one user less; the last one deletes the window. */
void DebugWindow::Release() {
    if (--m_RefCount == 0) {
        delete this;
    }
}

/** Does nothing in the release build. */
// FAKE: `used` keeps the empty member, which the game has too, though nothing refers to it.
__attribute__((used)) void DebugWindow::Update() {}

/** Deletes the windows in this one and the script functions of its rows. */
DebugWindow::~DebugWindow() {
    for (std::list<ChildWindow*>::iterator it = m_ChildWindows.begin(); it != m_ChildWindows.end(); ++it) {
        delete *it;
    }
    m_ChildWindows.clear();
    for (CallbackIterator it = m_Callbacks.begin(); it != m_Callbacks.end(); ++it) {
        delete *it;
    }
    m_Callbacks.clear();
    IsCreateWindow();
    AddEntry((GetFullPath() + "_f").c_str());
}

/** Keeps a script function with its argument, for a row of the window. */
DebugWindow::CallbackIterator DebugWindow::AddCallback(const as::string& name, s32 kind, asIScriptFunction* func,
                                                       CScriptAny* arg, ui::ColorType displayColorType) {
    CallbackIterator it = m_Callbacks.begin();
    if (it != m_Callbacks.end()) {
        do {
            if ((*it)->m_Kind == kind && (*it)->m_Name == name) {
                break;
            }
            ++it;
        } while (it != m_Callbacks.end());
    }
    if (it != m_Callbacks.end()) {
        delete *it;
        m_Callbacks.erase(it);
    }
    ScriptCallback* callback = new ScriptCallback(func, arg, displayColorType);
    callback->m_Name = name;
    callback->m_Kind = kind;
    callback->m_Func->AddRef();
    if (callback->m_Arg != nullptr) {
        callback->m_Arg->AddRef();
    }
    m_Callbacks.push_back(callback);
    return --m_Callbacks.end();
}

/** Adds a button that calls a script function with an argument. */
void DebugWindow::AddButton(const as::string& button_name, asIScriptFunction* func, CScriptAny* func_arg,
                            ui::ColorType displayColorType) {
    CallbackIterator button = AddCallback(button_name, 0, func, func_arg, displayColorType);
    as::ScriptHandle* script = &GetScriptRoot()->m_Script;
    // The release build drops the button's function (it would run (*button)->m_Func).
    (void)button;
    (void)script;
    AddEntry(GetButtonPath(button_name).c_str());
    func->Release();
    if (func_arg != nullptr) {
        func_arg->Release();
    }
}

/** Adds a button that calls a script function without arguments. */
inline void DebugWindow::AddSimpleButton(const as::string& button_name, asIScriptFunction* simple_func,
                                         ui::ColorType displayColorType) {
    CallbackIterator button = AddCallback(button_name, 0, simple_func, nullptr, displayColorType);
    // A button whose function still runs is left as it is.
    as::Context* running = (*button)->m_Context.get();
    if (running == nullptr || running->m_State != as::Context::STATE_RUNNING) {
        as::ScriptHandle* script = &GetScriptRoot()->m_Script;
        AddButtonEntry(std::string(GetButtonPath(button_name).c_str()),
                       [button_name, button, script]() {
                           (void)button_name;
                           as::Context* running = (*button)->m_Context.get();
                           if (running != nullptr && running->m_State == as::Context::STATE_RUNNING) {
                               return;
                           }
                           as::ScriptHandle* root = script;
                           // The button's next context: empty unless the script is loaded and its
                           // new context is registered.
                           // FAKE: Handle(T*) written out field by field, without its m_Ptr, which the
                           // assignment below looks up again; both ends share the last store.
                           as::ContextHandle next;
                           if (root->get() != nullptr) {
                               asIScriptFunction* func = (*button)->m_Func;
                               const char* decl = func->GetDeclaration(true, true, false);
                               as::ContextHandle handle = as::g_Manager->createContext(
                                   root->get()->m_Name, *root, decl, func,
                                   0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
                               as::g_Manager->executeContext(handle);
                               as::Context* made = handle.get();
                               if (made != nullptr) {
                                   u32 index = made->m_HandleIndex;
                                   if (index != as::HandlePtr::INVALID_INDEX &&
                                       as::g_HandleTable[index].ptr == made) {
                                       next.m_Index = index;
                                       next.m_Serial = as::g_HandleTable[index].serial;
                                   }
                               }
                           }
                           (*button)->m_Context = next;
                       });
    }
    simple_func->Release();
}

/** The label shows the name's last part, after its last '/'. */
inline void DebugWindow::AddLabelEx(const as::string& button_name, nn::util::Color4f color, f32 scale) {
    as::string label = button_name;
    size_t slash = label.find_last_of('/');
    if (slash != as::string::npos) {
        label = label.substr(slash + 1, -1);
    }
    AddLabelEntry(std::string(GetButtonPath(button_name).c_str()),
                  [color, scale, label](ui::CanvasRenderer* renderer) {
                      (void)renderer;
                      (void)scale;
                      g_DrawManager->m_Style2D->m_Color._v = color.v;
                      label.c_str();
                  });
}

/**
 * Adds (or replaces, keeping its ID) the child window named `window_name`; InvalidWindowID when the window
 * cannot be a child.
 */
inline u32 DebugWindow::AddChildWindow(const as::string& window_name, asIScriptFunction* func, CScriptAny* func_arg,
                                       asIScriptFunction* destructor_callback, ui::ColorType displayColorType) {
    AddEntry((GetFullPath() + "_f").c_str());
    std::list<ChildWindow*>::iterator it =
        std::find_if(m_ChildWindows.begin(), m_ChildWindows.end(), [&window_name](ChildWindow* child) {
            return child->m_Window->GetWindowName() == window_name;
        });
    DebugWindow* window;
    if (it != m_ChildWindows.end()) {
        u32 windowId = (*it)->m_Window->m_WindowId;
        delete *it;
        m_ChildWindows.erase(it);
        window = new DebugWindow(window_name, windowId);
    } else {
        window = new DebugWindow(window_name, InvalidWindowID);
    }
    m_ChildWindows.push_back(new ChildWindow(func, func_arg, destructor_callback, displayColorType, window));
    std::list<ChildWindow*>::iterator child = --m_ChildWindows.end();
    window = (*child)->m_Window;
    if (window->m_WindowId == ScriptRootWindowID || window->m_ParentDebugWindow != nullptr) {
        window->Release();
        delete *child;
        m_ChildWindows.erase(child);
        return InvalidWindowID;
    }
    window->m_ParentDebugWindow = this;
    if (window->m_WindowId == InvalidWindowID) {
        window->m_WindowId = GenerateWindowID();
    }
    as::ScriptHandle* script = &GetScriptRoot()->m_Script;
    std::function<void(ui::Window*)> close =
        (*child)->m_DestructorCallback != nullptr
            ? std::function<void(ui::Window*)>([child, script, this](ui::Window*) {
                  if (!m_ChildWindows.empty()) {
                      CallWindowFunc((*child)->m_DestructorCallback, *script, (*child)->m_Window, (*child)->m_Arg);
                  }
              })
            : std::function<void(ui::Window*)>();
    AddWindowEntry(std::string(GetFullPath().c_str()), std::string((*child)->m_Window->GetWindowName().c_str()),
                   [child, script]() {
                       AddEntry(((*child)->m_Window->GetFullPath() + "_f").c_str());
                       CallWindowFunc((*child)->m_Func, *script, (*child)->m_Window, (*child)->m_Arg);
                   },
                   close);
    func->Release();
    if (func_arg != nullptr) {
        func_arg->Release();
    }
    if (destructor_callback != nullptr) {
        destructor_callback->Release();
    }
    (*child)->m_Window->Release();
    return (*child)->m_Window->m_WindowId;
}

/** The name of the window. */
as::string DebugWindow::GetWindowName() const {
    return m_WindowName;
}

/** Whether this is the scripts' own root window. */
bool DebugWindow::IsScriptRoot() const {
    return m_WindowId == ScriptRootWindowID;
}

/** The path of the window's menu: the path names of its parents and its own, joined by '>'. */
as::string DebugWindow::GetFullPath() const {
    if (m_WindowId == ScriptRootWindowID) {
        return m_PathName;
    }
    return m_ParentDebugWindow->GetFullPath() + ">" + GetPathName();
}

/** The path of the row `button_name` in the debug menu. */
as::string DebugWindow::GetButtonPath(const as::string& button_name) const {
    return GetFullPath() + "/" + button_name;
}

/** The next window ID of the script root, skipping the root's ID and the invalid one. */
u32 DebugWindow::GenerateWindowID() {
    DebugWindow* root = GetScriptRoot();
    u32 id = root->m_LastWindowId;
    do {
        id++;
    } while (id == InvalidWindowID || id == ScriptRootWindowID);
    root->m_LastWindowId = id;
    return id;
}

/** Takes the window out of the debug menu. Does nothing in the release build. */
void DebugWindow::DeleteWindow() {
    AddEntry(GetFullPath().c_str());
}

/** Whether the window is in the debug menu; never in the release build. */
bool DebugWindow::IsCreateWindow() {
    AddEntry(GetFullPath().c_str());
    return false;
}

/** Adds one of several buttons of which the pressed one sets a number, kept in a variable. */
void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, s32& value,
                                 ui::ColorType displayColorType) {
    AddEntry(GetButtonPath(button_name).c_str());
}

/** Adds a line of text. Does nothing in the release build. */
void DebugWindow::AddLabel(const as::string& button_name) {
    AddLabel(button_name, ui::COLOR_TYPE_NUM);
}

void DebugWindow::AddLabel(const as::string& button_name, ui::ColorType displayColorType) {
    AddColorEntry(GetButtonPath(button_name).c_str(), displayColorType);
}

/** Adds a line between rows. Does nothing in the release build. */
void DebugWindow::AddSeparator(const as::string& path_name) {
    AddSeparator(path_name, ui::COLOR_TYPE_NUM);
}

void DebugWindow::AddSeparator(const as::string& path_name, ui::ColorType displayColorType) {
    AddColorEntry(GetButtonPath(path_name).c_str(), displayColorType);
}

/** Adds a long line between rows. Does nothing in the release build. */
void DebugWindow::AddSeparatorLong(const as::string& path_name) {
    AddSeparatorLong(path_name, ui::COLOR_TYPE_NUM);
}

void DebugWindow::AddSeparatorLong(const as::string& path_name, ui::ColorType displayColorType) {
    AddColorEntry(GetButtonPath(path_name).c_str(), displayColorType);
}

/** Starts a new line. Does nothing in the release build. */
void DebugWindow::AddBr(const as::string& path_name) {
    AddBr(path_name, ui::COLOR_TYPE_NUM);
}

void DebugWindow::AddBr(const as::string& path_name, ui::ColorType displayColorType) {
    AddColorEntry(GetButtonPath(path_name).c_str(), displayColorType);
}

/** Adds a row that shows a value, kept in a variable. */
void DebugWindow::AddWatch(const as::string& button_name, bool& value, ui::ColorType displayColorType) {
    _AddWatch(GetButtonPath(""), button_name, value, displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, s32& value, ui::ColorType displayColorType) {
    _AddWatch(GetButtonPath(""), button_name, value, displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, f32& value, ui::ColorType displayColorType) {
    _AddWatch(GetButtonPath(""), button_name, value, displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, math::Vec3& value, ui::ColorType displayColorType) {
    _AddWatch(GetButtonPath(""), button_name, value, displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, as::string& value, ui::ColorType displayColorType) {
    _AddWatch(GetButtonPath(""), button_name, value, displayColorType);
}

/** Adds a row that shows how much of a maximum is used, kept in a variable. */
void DebugWindow::AddUsage(const as::string& button_name, s32& value, s32& max_value,
                           ui::ColorType displayColorType) {
    _AddUsage(GetButtonPath(""), button_name, "", value, max_value, displayColorType);
}

/** Adds a row that shows how much of a maximum is used, in the format `fmt`, kept in a variable. */
void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, s32& value, s32& max_value,
                           ui::ColorType displayColorType) {
    _AddUsage(GetButtonPath(""), button_name, fmt, value, max_value, displayColorType);
}

/** Adds a row that edits a value, kept in a variable. */
void DebugWindow::AddEdit(const as::string& button_name, bool& value, ui::ColorType displayColorType) {
    AddEntry(GetButtonPath(button_name).c_str());
}

void DebugWindow::AddEdit(const as::string& button_name, s32& value, ui::ColorType displayColorType) {
    AddEntry(GetButtonPath(button_name).c_str());
}

void DebugWindow::AddEdit(const as::string& button_name, f32& value, ui::ColorType displayColorType) {
    AddEntry(GetButtonPath(button_name).c_str());
}

void DebugWindow::AddEdit(const as::string& button_name, math::Vec3& value, ui::ColorType displayColorType) {
    AddEntry(GetButtonPath(button_name).c_str());
}

/** Adds a row that edits a value between `min` and `max`, kept in a variable. */
void DebugWindow::AddEdit(const as::string& button_name, s32& value, s32 min, s32 max,
                          ui::ColorType displayColorType) {
    AddEntry(GetButtonPath(button_name).c_str());
}

void DebugWindow::AddEdit(const as::string& button_name, f32& value, f32 min, f32 max,
                          ui::ColorType displayColorType) {
    AddEntry(GetButtonPath(button_name).c_str());
}

void DebugWindow::AddEdit(const as::string& button_name, math::Vec3& value, math::Vec3 min, math::Vec3 max,
                          ui::ColorType displayColorType) {
    AddEntry(GetButtonPath(button_name).c_str());
}

/** The radio buttons behind the script callback overloads. */
template <class G, class S>
void DebugWindow::AddRadioButtonCore(const as::string& button_name, s32 index, asIScriptFunction* getter,
                                     asIScriptFunction* setter, ui::ColorType displayColorType) {
    AddCallback(button_name, CALLBACK_RADIO_GET, getter, nullptr, displayColorType);
    AddCallback(button_name, CALLBACK_RADIO_SET, setter, nullptr, displayColorType);
    as::ScriptHandle* script = &GetScriptRoot()->m_Script;
    (void)script;
    AddEntry(GetButtonPath(button_name).c_str());
    getter->Release();
    setter->Release();
}

/**
 * Adds one of several buttons of which the pressed one sets a number, through script functions. The
 * overloads take each way in which they can hand the value over.
 */
void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, Callback::GetS32* getter, Callback::SetS32* setter, ui::ColorType displayColorType) {
    AddRadioButtonCore<s32, s32>(button_name, index, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, Callback::GetS32* getter, Callback::SetConstS32* setter, ui::ColorType displayColorType) {
    AddRadioButtonCore<s32, s32>(button_name, index, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, Callback::GetS32* getter, Callback::SetPtrS32* setter, ui::ColorType displayColorType) {
    AddRadioButtonCore<s32, s32*>(button_name, index, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, Callback::GetS32* getter, Callback::SetConstPtrS32* setter, ui::ColorType displayColorType) {
    AddRadioButtonCore<s32, s32*>(button_name, index, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, Callback::GetConstS32* getter, Callback::SetS32* setter, ui::ColorType displayColorType) {
    AddRadioButtonCore<s32, s32>(button_name, index, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, Callback::GetConstS32* getter, Callback::SetConstS32* setter, ui::ColorType displayColorType) {
    AddRadioButtonCore<s32, s32>(button_name, index, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, Callback::GetConstS32* getter, Callback::SetPtrS32* setter, ui::ColorType displayColorType) {
    AddRadioButtonCore<s32, s32*>(button_name, index, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, Callback::GetConstS32* getter, Callback::SetConstPtrS32* setter, ui::ColorType displayColorType) {
    AddRadioButtonCore<s32, s32*>(button_name, index, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, Callback::GetPtrS32* getter, Callback::SetS32* setter, ui::ColorType displayColorType) {
    AddRadioButtonCore<s32*, s32>(button_name, index, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, Callback::GetPtrS32* getter, Callback::SetConstS32* setter, ui::ColorType displayColorType) {
    AddRadioButtonCore<s32*, s32>(button_name, index, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, Callback::GetPtrS32* getter, Callback::SetPtrS32* setter, ui::ColorType displayColorType) {
    AddRadioButtonCore<s32*, s32*>(button_name, index, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, Callback::GetPtrS32* getter, Callback::SetConstPtrS32* setter, ui::ColorType displayColorType) {
    AddRadioButtonCore<s32*, s32*>(button_name, index, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, Callback::GetConstPtrS32* getter, Callback::SetS32* setter, ui::ColorType displayColorType) {
    AddRadioButtonCore<s32*, s32>(button_name, index, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, Callback::GetConstPtrS32* getter, Callback::SetConstS32* setter, ui::ColorType displayColorType) {
    AddRadioButtonCore<s32*, s32>(button_name, index, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, Callback::GetConstPtrS32* getter, Callback::SetPtrS32* setter, ui::ColorType displayColorType) {
    AddRadioButtonCore<s32*, s32*>(button_name, index, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddRadioButton(const as::string& button_name, s32 index, Callback::GetConstPtrS32* getter, Callback::SetConstPtrS32* setter, ui::ColorType displayColorType) {
    AddRadioButtonCore<s32*, s32*>(button_name, index, AsFunction(getter), AsFunction(setter), displayColorType);
}

/** Adds a row that shows how much of a maximum is used, through functions. */
void DebugWindow::AddUsage(const as::string& button_name, const std::function<s32()>& getter,
                           const std::function<s32()>& max_getter, ui::ColorType displayColorType) {
    _AddUsage(GetButtonPath(""), button_name, "", getter, max_getter, displayColorType);
}

/** Adds a row that shows how much of a maximum is used, in the format `fmt`, through functions. */
void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, const std::function<s32()>& getter,
                           const std::function<s32()>& max_getter, ui::ColorType displayColorType) {
    _AddUsage(GetButtonPath(""), button_name, fmt, getter, max_getter, displayColorType);
}

/** Adds a row that edits a value, through functions. */
void DebugWindow::AddEdit(const as::string& button_name, const std::function<bool()>& getter,
                          const std::function<void(const bool&)>& setter, ui::ColorType displayColorType) {
    AddEntry(GetButtonPath(button_name).c_str());
}

void DebugWindow::AddEdit(const as::string& button_name, const std::function<s32()>& getter,
                          const std::function<void(const s32&)>& setter, ui::ColorType displayColorType) {
    AddEntry(GetButtonPath(button_name).c_str());
}

void DebugWindow::AddEdit(const as::string& button_name, const std::function<f32()>& getter,
                          const std::function<void(const f32&)>& setter, ui::ColorType displayColorType) {
    AddEntry(GetButtonPath(button_name).c_str());
}

void DebugWindow::AddEdit(const as::string& button_name, const std::function<math::Vec3()>& getter,
                          const std::function<void(const math::Vec3&)>& setter, ui::ColorType displayColorType) {
    AddEntry(GetButtonPath(button_name).c_str());
}

/** Adds a row that edits a value between `min` and `max`, through functions. */
void DebugWindow::AddEdit(const as::string& button_name, const std::function<s32()>& getter,
                          const std::function<void(const s32&)>& setter, s32 min, s32 max,
                          ui::ColorType displayColorType) {
    AddEntry(GetButtonPath(button_name).c_str());
}

void DebugWindow::AddEdit(const as::string& button_name, const std::function<f32()>& getter,
                          const std::function<void(const f32&)>& setter, f32 min, f32 max,
                          ui::ColorType displayColorType) {
    AddEntry(GetButtonPath(button_name).c_str());
}

inline void DebugWindow::AddEdit(const as::string& button_name, const std::function<math::Vec3()>& getter,
                          const std::function<void(const math::Vec3&)>& setter, math::Vec3 min, math::Vec3 max,
                          ui::ColorType displayColorType) {
    AddEntry(GetButtonPath(button_name).c_str());
}

/** Adds a row that edits a colour, through functions. */
inline void DebugWindow::AddFColorEdit(const as::string& button_name, const std::function<math::Vec3()>& getter,
                                       const std::function<void(const math::Vec3&)>& setter,
                                       ui::ColorType displayColorType, bool& is_editable) {
    AddColorEditEntry(std::string(GetButtonPath(button_name).c_str()), getter, setter,
                      [&is_editable]() { return is_editable; });
}

inline void DebugWindow::AddFColorEdit(const as::string& button_name, const std::function<math::Vec3()>& getter,
                                       const std::function<void(const math::Vec3&)>& setter,
                                       ui::ColorType displayColorType, asIScriptFunction* editableChecker) {
    if (editableChecker == nullptr) {
        AddColorEditEntry(std::string(GetButtonPath(button_name).c_str()), getter, setter);
    } else {
        CallbackIterator check =
            AddCallback(button_name, CALLBACK_EDITABLE, editableChecker, nullptr, displayColorType);
        as::ScriptHandle* script = &GetScriptRoot()->m_Script;
        AddColorEditEntry(std::string(GetButtonPath(button_name).c_str()), getter, setter,
                          [check, script]() { return CallGetter<bool, bool>((*check)->m_Func, *script); });
        editableChecker->Release();
    }
}

// The entries behind the script callback overloads. Each registers the script functions in the
// window's callback list and passes lambdas that run them, in the script of the window's root, to the
// entry of the value type.

/** A watch entry for a value read through `getter`. */
template <class T>
inline void DebugWindow::AddWatch(const as::string& button_name, const std::function<T()>& getter,
                                  ui::ColorType displayColorType) {
    _AddWatch<T>(GetButtonPath(""), button_name, getter, displayColorType);
}

/** Adds a row that shows what a script getter returns. */
template <class T, class G>
void DebugWindow::AddWatchCore(const as::string& button_name, asIScriptFunction* getter,
                               ui::ColorType displayColorType) {
    CallbackIterator get = AddCallback(button_name, CALLBACK_WATCH, getter, nullptr, displayColorType);
    as::ScriptHandle* script = &GetScriptRoot()->m_Script;
    // FAKE: the script is read before the callback's function here; the other watches read the function
    // first.
    AddWatch(button_name, std::function<T()>([get, script]() -> T {
                 if constexpr (std::is_same<G, as::string*>::value) {
                     ScriptCallback* callback = *get;
                     const as::ScriptHandle& handle = *script;
                     return CallGetter<T, G>(callback->m_Func, handle);
                 } else {
                     return CallGetter<T, G>((*get)->m_Func, *script);
                 }
             }),
             displayColorType);
    getter->Release();
}

/** Adds a row that shows how much of a maximum is used, from two script getters. */
template <class G, class M>
void DebugWindow::AddUsageCore(const as::string& button_name, asIScriptFunction* getter,
                               asIScriptFunction* max_getter, ui::ColorType displayColorType) {
    CallbackIterator get = AddCallback(button_name, CALLBACK_USAGE, getter, nullptr, displayColorType);
    CallbackIterator getMax = AddCallback(button_name, CALLBACK_USAGE_MAX, max_getter, nullptr, displayColorType);
    as::ScriptHandle* script = &GetScriptRoot()->m_Script;
    AddUsage(
        button_name, [get, script]() -> s32 { return CallGetter<s32, G>((*get)->m_Func, *script); },
        [getMax, script]() -> s32 { return CallGetter<s32, M>((*getMax)->m_Func, *script); }, displayColorType);
    getter->Release();
    max_getter->Release();
}

template <class G, class M>
void DebugWindow::AddUsageCore(const as::string& button_name, const as::string& fmt, asIScriptFunction* getter,
                               asIScriptFunction* max_getter, ui::ColorType displayColorType) {
    CallbackIterator get = AddCallback(button_name, CALLBACK_USAGE, getter, nullptr, displayColorType);
    CallbackIterator getMax = AddCallback(button_name, CALLBACK_USAGE_MAX, max_getter, nullptr, displayColorType);
    as::ScriptHandle* script = &GetScriptRoot()->m_Script;
    AddUsage(
        button_name, fmt, [get, script]() -> s32 { return CallGetter<s32, G>((*get)->m_Func, *script); },
        [getMax, script]() -> s32 { return CallGetter<s32, M>((*getMax)->m_Func, *script); }, displayColorType);
    getter->Release();
    max_getter->Release();
}

/** Adds a line whose value the script reads with `getter` and changes with `setter`. */
// FAKE: the setter lambdas below are always_inline: the game reads what they captured before it copies
// `value`.
template <class T, class G, class S>
void DebugWindow::AddEditCore(const as::string& button_name, asIScriptFunction* getter, asIScriptFunction* setter,
                              ui::ColorType displayColorType) {
    CallbackIterator get = AddCallback(button_name, CALLBACK_EDIT_GET, getter, nullptr, displayColorType);
    CallbackIterator set = AddCallback(button_name, CALLBACK_EDIT_SET, setter, nullptr, displayColorType);
    as::ScriptHandle* script = &GetScriptRoot()->m_Script;
    AddEdit(
        // FAKE: always_inline, so that it is inlined at every use, as in the game.
        button_name, std::function<T()>([get, script]() -> T { return CallGetter<T, G>((*get)->m_Func, *script); }),
        std::function<void(const T&)>([set, script](auto value) __attribute__((always_inline)) { CallSetter<T, S>((*set)->m_Func, *script, value); }), displayColorType);
    getter->Release();
    setter->Release();
}

/** Adds a row that edits a value through a script getter and setter. */
template <class T, class G, class S>
void DebugWindow::AddEditCore(const as::string& button_name, asIScriptFunction* getter, asIScriptFunction* setter,
                              T min, T max, ui::ColorType displayColorType) {
    CallbackIterator get = AddCallback(button_name, CALLBACK_EDIT_GET, getter, nullptr, displayColorType);
    CallbackIterator set = AddCallback(button_name, CALLBACK_EDIT_SET, setter, nullptr, displayColorType);
    as::ScriptHandle* script = &GetScriptRoot()->m_Script;
    AddEdit(
        // FAKE: always_inline, so that it is inlined at every use, as in the game.
        button_name, std::function<T()>([get, script]() -> T { return CallGetter<T, G>((*get)->m_Func, *script); }),
        std::function<void(const T&)>([set, script](auto value) __attribute__((always_inline)) { CallSetter<T, S>((*set)->m_Func, *script, value); }), min, max,
        displayColorType);
    getter->Release();
    setter->Release();
}

/** Adds a row that edits a colour through a script getter and setter. */
template <class T, class G, class S>
void DebugWindow::AddFColorEditCore(const as::string& button_name, asIScriptFunction* getter,
                                    asIScriptFunction* setter, ui::ColorType displayColorType,
                                    asIScriptFunction* editableChecker) {
    CallbackIterator get = AddCallback(button_name, CALLBACK_COLOR_GET, getter, nullptr, displayColorType);
    CallbackIterator set = AddCallback(button_name, CALLBACK_COLOR_SET, setter, nullptr, displayColorType);
    as::ScriptHandle* script = &GetScriptRoot()->m_Script;
    AddFColorEdit(
        // FAKE: always_inline, so that it is inlined at every use, as in the game.
        button_name, [get, script]() -> T { return CallGetter<T, G>((*get)->m_Func, *script); },
        [set, script](auto value) __attribute__((always_inline)) { CallSetter<T, S>((*set)->m_Func, *script, value); }, displayColorType,
        editableChecker);
    getter->Release();
    setter->Release();
}

template <class T, class G, class S>
void DebugWindow::AddFColorEditCore(const as::string& button_name, asIScriptFunction* getter,
                                    asIScriptFunction* setter, ui::ColorType displayColorType, bool& is_editable) {
    CallbackIterator get = AddCallback(button_name, CALLBACK_COLOR_GET, getter, nullptr, displayColorType);
    CallbackIterator set = AddCallback(button_name, CALLBACK_COLOR_SET, setter, nullptr, displayColorType);
    as::ScriptHandle* script = &GetScriptRoot()->m_Script;
    AddFColorEdit(
        // FAKE: always_inline, so that it is inlined at every use, as in the game.
        button_name, [get, script]() -> T { return CallGetter<T, G>((*get)->m_Func, *script); },
        [set, script](auto value) __attribute__((always_inline)) { CallSetter<T, S>((*set)->m_Func, *script, value); }, displayColorType,
        is_editable);
    getter->Release();
    setter->Release();
}

/**
 * Adds a row that shows a bool, through script functions. The overloads take each way in which they can hand
 * the value over.
 */
void DebugWindow::AddWatch(const as::string& button_name, Callback::GetBool* getter, ui::ColorType displayColorType) {
    AddWatchCore<bool, bool>(button_name, AsFunction(getter), displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, Callback::GetConstBool* getter, ui::ColorType displayColorType) {
    AddWatchCore<bool, bool>(button_name, AsFunction(getter), displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, Callback::GetPtrBool* getter, ui::ColorType displayColorType) {
    AddWatchCore<bool, bool*>(button_name, AsFunction(getter), displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, Callback::GetConstPtrBool* getter, ui::ColorType displayColorType) {
    AddWatchCore<bool, bool*>(button_name, AsFunction(getter), displayColorType);
}

/**
 * Adds a row that shows a whole number, through script functions. The overloads take each way in which they
 * can hand the value over.
 */
void DebugWindow::AddWatch(const as::string& button_name, Callback::GetS32* getter, ui::ColorType displayColorType) {
    AddWatchCore<int, int>(button_name, AsFunction(getter), displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, Callback::GetConstS32* getter, ui::ColorType displayColorType) {
    AddWatchCore<int, int>(button_name, AsFunction(getter), displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, Callback::GetPtrS32* getter, ui::ColorType displayColorType) {
    AddWatchCore<int, int*>(button_name, AsFunction(getter), displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, Callback::GetConstPtrS32* getter, ui::ColorType displayColorType) {
    AddWatchCore<int, int*>(button_name, AsFunction(getter), displayColorType);
}

/**
 * Adds a row that shows a number, through script functions. The overloads take each way in which they can
 * hand the value over.
 */
void DebugWindow::AddWatch(const as::string& button_name, Callback::GetF32* getter, ui::ColorType displayColorType) {
    AddWatchCore<f32, f32>(button_name, AsFunction(getter), displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, Callback::GetConstF32* getter, ui::ColorType displayColorType) {
    AddWatchCore<f32, f32>(button_name, AsFunction(getter), displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, Callback::GetPtrF32* getter, ui::ColorType displayColorType) {
    AddWatchCore<f32, f32*>(button_name, AsFunction(getter), displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, Callback::GetConstPtrF32* getter, ui::ColorType displayColorType) {
    AddWatchCore<f32, f32*>(button_name, AsFunction(getter), displayColorType);
}

/**
 * Adds a row that shows a vector, through script functions. The overloads take each way in which they can
 * hand the value over.
 */
void DebugWindow::AddWatch(const as::string& button_name, Callback::GetVec3* getter, ui::ColorType displayColorType) {
    AddWatchCore<math::Vec3, math::Vec3>(button_name, AsFunction(getter), displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, Callback::GetConstVec3* getter, ui::ColorType displayColorType) {
    AddWatchCore<math::Vec3, math::Vec3>(button_name, AsFunction(getter), displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, Callback::GetPtrVec3* getter, ui::ColorType displayColorType) {
    AddWatchCore<math::Vec3, math::Vec3*>(button_name, AsFunction(getter), displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, Callback::GetConstPtrVec3* getter, ui::ColorType displayColorType) {
    AddWatchCore<math::Vec3, math::Vec3*>(button_name, AsFunction(getter), displayColorType);
}

/**
 * Adds a row that shows a text, through script functions. The overloads take each way in which they can hand
 * the value over.
 */
void DebugWindow::AddWatch(const as::string& button_name, Callback::GetString* getter, ui::ColorType displayColorType) {
    AddWatchCore<std::string, as::string>(button_name, AsFunction(getter), displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, Callback::GetConstString* getter, ui::ColorType displayColorType) {
    AddWatchCore<std::string, as::string>(button_name, AsFunction(getter), displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, Callback::GetPtrString* getter, ui::ColorType displayColorType) {
    AddWatchCore<std::string, as::string*>(button_name, AsFunction(getter), displayColorType);
}

void DebugWindow::AddWatch(const as::string& button_name, Callback::GetConstPtrString* getter, ui::ColorType displayColorType) {
    AddWatchCore<std::string, as::string*>(button_name, AsFunction(getter), displayColorType);
}

/**
 * Adds a row that shows how much of a maximum is used, through script functions. The overloads take each way
 * in which they can hand the value over.
 */
void DebugWindow::AddUsage(const as::string& button_name, Callback::GetS32* getter, Callback::GetS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int, int>(button_name, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, Callback::GetS32* getter, Callback::GetConstS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int, int>(button_name, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, Callback::GetS32* getter, Callback::GetPtrS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int, int*>(button_name, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, Callback::GetS32* getter, Callback::GetConstPtrS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int, int*>(button_name, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, Callback::GetConstS32* getter, Callback::GetS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int, int>(button_name, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, Callback::GetConstS32* getter, Callback::GetConstS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int, int>(button_name, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, Callback::GetConstS32* getter, Callback::GetPtrS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int, int*>(button_name, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, Callback::GetConstS32* getter, Callback::GetConstPtrS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int, int*>(button_name, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, Callback::GetPtrS32* getter, Callback::GetS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int*, int>(button_name, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, Callback::GetPtrS32* getter, Callback::GetConstS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int*, int>(button_name, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, Callback::GetPtrS32* getter, Callback::GetPtrS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int*, int*>(button_name, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, Callback::GetPtrS32* getter, Callback::GetConstPtrS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int*, int*>(button_name, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::GetS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int*, int>(button_name, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::GetConstS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int*, int>(button_name, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::GetPtrS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int*, int*>(button_name, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::GetConstPtrS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int*, int*>(button_name, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

/**
 * Adds a row that shows how much of a maximum is used, in the format `fmt`, through script functions. The
 * overloads take each way in which they can hand the value over.
 */
void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetS32* getter, Callback::GetS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int, int>(button_name, fmt, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetS32* getter, Callback::GetConstS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int, int>(button_name, fmt, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetS32* getter, Callback::GetPtrS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int, int*>(button_name, fmt, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetS32* getter, Callback::GetConstPtrS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int, int*>(button_name, fmt, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetConstS32* getter, Callback::GetS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int, int>(button_name, fmt, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetConstS32* getter, Callback::GetConstS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int, int>(button_name, fmt, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetConstS32* getter, Callback::GetPtrS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int, int*>(button_name, fmt, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetConstS32* getter, Callback::GetConstPtrS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int, int*>(button_name, fmt, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetPtrS32* getter, Callback::GetS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int*, int>(button_name, fmt, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetPtrS32* getter, Callback::GetConstS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int*, int>(button_name, fmt, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetPtrS32* getter, Callback::GetPtrS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int*, int*>(button_name, fmt, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetPtrS32* getter, Callback::GetConstPtrS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int*, int*>(button_name, fmt, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetConstPtrS32* getter, Callback::GetS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int*, int>(button_name, fmt, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetConstPtrS32* getter, Callback::GetConstS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int*, int>(button_name, fmt, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetConstPtrS32* getter, Callback::GetPtrS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int*, int*>(button_name, fmt, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

void DebugWindow::AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetConstPtrS32* getter, Callback::GetConstPtrS32* max_getter, ui::ColorType displayColorType) {
    AddUsageCore<int*, int*>(button_name, fmt, AsFunction(getter), AsFunction(max_getter), displayColorType);
}

/**
 * Adds a row that edits a bool, through script functions. The overloads take each way in which they can hand
 * the value over.
 */
void DebugWindow::AddEdit(const as::string& button_name, Callback::GetBool* getter, Callback::SetBool* setter, ui::ColorType displayColorType) {
    AddEditCore<bool, bool, bool>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetBool* getter, Callback::SetConstBool* setter, ui::ColorType displayColorType) {
    AddEditCore<bool, bool, bool>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetBool* getter, Callback::SetPtrBool* setter, ui::ColorType displayColorType) {
    AddEditCore<bool, bool, bool*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetBool* getter, Callback::SetConstPtrBool* setter, ui::ColorType displayColorType) {
    AddEditCore<bool, bool, bool*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstBool* getter, Callback::SetBool* setter, ui::ColorType displayColorType) {
    AddEditCore<bool, bool, bool>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstBool* getter, Callback::SetConstBool* setter, ui::ColorType displayColorType) {
    AddEditCore<bool, bool, bool>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstBool* getter, Callback::SetPtrBool* setter, ui::ColorType displayColorType) {
    AddEditCore<bool, bool, bool*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstBool* getter, Callback::SetConstPtrBool* setter, ui::ColorType displayColorType) {
    AddEditCore<bool, bool, bool*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrBool* getter, Callback::SetBool* setter, ui::ColorType displayColorType) {
    AddEditCore<bool, bool*, bool>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrBool* getter, Callback::SetConstBool* setter, ui::ColorType displayColorType) {
    AddEditCore<bool, bool*, bool>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrBool* getter, Callback::SetPtrBool* setter, ui::ColorType displayColorType) {
    AddEditCore<bool, bool*, bool*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrBool* getter, Callback::SetConstPtrBool* setter, ui::ColorType displayColorType) {
    AddEditCore<bool, bool*, bool*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrBool* getter, Callback::SetBool* setter, ui::ColorType displayColorType) {
    AddEditCore<bool, bool*, bool>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrBool* getter, Callback::SetConstBool* setter, ui::ColorType displayColorType) {
    AddEditCore<bool, bool*, bool>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrBool* getter, Callback::SetPtrBool* setter, ui::ColorType displayColorType) {
    AddEditCore<bool, bool*, bool*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrBool* getter, Callback::SetConstPtrBool* setter, ui::ColorType displayColorType) {
    AddEditCore<bool, bool*, bool*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

/**
 * Adds a row that edits a whole number, through script functions. The overloads take each way in which they
 * can hand the value over.
 */
void DebugWindow::AddEdit(const as::string& button_name, Callback::GetS32* getter, Callback::SetS32* setter, ui::ColorType displayColorType) {
    AddEditCore<int, int, int>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetS32* getter, Callback::SetConstS32* setter, ui::ColorType displayColorType) {
    AddEditCore<int, int, int>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetS32* getter, Callback::SetPtrS32* setter, ui::ColorType displayColorType) {
    AddEditCore<int, int, int*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetS32* getter, Callback::SetConstPtrS32* setter, ui::ColorType displayColorType) {
    AddEditCore<int, int, int*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstS32* getter, Callback::SetS32* setter, ui::ColorType displayColorType) {
    AddEditCore<int, int, int>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstS32* getter, Callback::SetConstS32* setter, ui::ColorType displayColorType) {
    AddEditCore<int, int, int>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstS32* getter, Callback::SetPtrS32* setter, ui::ColorType displayColorType) {
    AddEditCore<int, int, int*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstS32* getter, Callback::SetConstPtrS32* setter, ui::ColorType displayColorType) {
    AddEditCore<int, int, int*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrS32* getter, Callback::SetS32* setter, ui::ColorType displayColorType) {
    AddEditCore<int, int*, int>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrS32* getter, Callback::SetConstS32* setter, ui::ColorType displayColorType) {
    AddEditCore<int, int*, int>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrS32* getter, Callback::SetPtrS32* setter, ui::ColorType displayColorType) {
    AddEditCore<int, int*, int*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrS32* getter, Callback::SetConstPtrS32* setter, ui::ColorType displayColorType) {
    AddEditCore<int, int*, int*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::SetS32* setter, ui::ColorType displayColorType) {
    AddEditCore<int, int*, int>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::SetConstS32* setter, ui::ColorType displayColorType) {
    AddEditCore<int, int*, int>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::SetPtrS32* setter, ui::ColorType displayColorType) {
    AddEditCore<int, int*, int*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::SetConstPtrS32* setter, ui::ColorType displayColorType) {
    AddEditCore<int, int*, int*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

/**
 * Adds a row that edits a number, through script functions. The overloads take each way in which they can
 * hand the value over.
 */
void DebugWindow::AddEdit(const as::string& button_name, Callback::GetF32* getter, Callback::SetF32* setter, ui::ColorType displayColorType) {
    AddEditCore<f32, f32, f32>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetF32* getter, Callback::SetConstF32* setter, ui::ColorType displayColorType) {
    AddEditCore<f32, f32, f32>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetF32* getter, Callback::SetPtrF32* setter, ui::ColorType displayColorType) {
    AddEditCore<f32, f32, f32*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetF32* getter, Callback::SetConstPtrF32* setter, ui::ColorType displayColorType) {
    AddEditCore<f32, f32, f32*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstF32* getter, Callback::SetF32* setter, ui::ColorType displayColorType) {
    AddEditCore<f32, f32, f32>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstF32* getter, Callback::SetConstF32* setter, ui::ColorType displayColorType) {
    AddEditCore<f32, f32, f32>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstF32* getter, Callback::SetPtrF32* setter, ui::ColorType displayColorType) {
    AddEditCore<f32, f32, f32*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstF32* getter, Callback::SetConstPtrF32* setter, ui::ColorType displayColorType) {
    AddEditCore<f32, f32, f32*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrF32* getter, Callback::SetF32* setter, ui::ColorType displayColorType) {
    AddEditCore<f32, f32*, f32>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrF32* getter, Callback::SetConstF32* setter, ui::ColorType displayColorType) {
    AddEditCore<f32, f32*, f32>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrF32* getter, Callback::SetPtrF32* setter, ui::ColorType displayColorType) {
    AddEditCore<f32, f32*, f32*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrF32* getter, Callback::SetConstPtrF32* setter, ui::ColorType displayColorType) {
    AddEditCore<f32, f32*, f32*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrF32* getter, Callback::SetF32* setter, ui::ColorType displayColorType) {
    AddEditCore<f32, f32*, f32>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrF32* getter, Callback::SetConstF32* setter, ui::ColorType displayColorType) {
    AddEditCore<f32, f32*, f32>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrF32* getter, Callback::SetPtrF32* setter, ui::ColorType displayColorType) {
    AddEditCore<f32, f32*, f32*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrF32* getter, Callback::SetConstPtrF32* setter, ui::ColorType displayColorType) {
    AddEditCore<f32, f32*, f32*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

/**
 * Adds a row that edits a vector, through script functions. The overloads take each way in which they can
 * hand the value over.
 */
void DebugWindow::AddEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType);
}

/**
 * Adds a row that edits a whole number between `min` and `max`, through script functions. The overloads take
 * each way in which they can hand the value over.
 */
void DebugWindow::AddEdit(const as::string& button_name, Callback::GetS32* getter, Callback::SetS32* setter, s32 min, s32 max, ui::ColorType displayColorType) {
    AddEditCore<int, int, int>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetS32* getter, Callback::SetConstS32* setter, s32 min, s32 max, ui::ColorType displayColorType) {
    AddEditCore<int, int, int>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetS32* getter, Callback::SetPtrS32* setter, s32 min, s32 max, ui::ColorType displayColorType) {
    AddEditCore<int, int, int*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetS32* getter, Callback::SetConstPtrS32* setter, s32 min, s32 max, ui::ColorType displayColorType) {
    AddEditCore<int, int, int*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstS32* getter, Callback::SetS32* setter, s32 min, s32 max, ui::ColorType displayColorType) {
    AddEditCore<int, int, int>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstS32* getter, Callback::SetConstS32* setter, s32 min, s32 max, ui::ColorType displayColorType) {
    AddEditCore<int, int, int>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstS32* getter, Callback::SetPtrS32* setter, s32 min, s32 max, ui::ColorType displayColorType) {
    AddEditCore<int, int, int*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstS32* getter, Callback::SetConstPtrS32* setter, s32 min, s32 max, ui::ColorType displayColorType) {
    AddEditCore<int, int, int*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrS32* getter, Callback::SetS32* setter, s32 min, s32 max, ui::ColorType displayColorType) {
    AddEditCore<int, int*, int>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrS32* getter, Callback::SetConstS32* setter, s32 min, s32 max, ui::ColorType displayColorType) {
    AddEditCore<int, int*, int>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrS32* getter, Callback::SetPtrS32* setter, s32 min, s32 max, ui::ColorType displayColorType) {
    AddEditCore<int, int*, int*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrS32* getter, Callback::SetConstPtrS32* setter, s32 min, s32 max, ui::ColorType displayColorType) {
    AddEditCore<int, int*, int*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::SetS32* setter, s32 min, s32 max, ui::ColorType displayColorType) {
    AddEditCore<int, int*, int>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::SetConstS32* setter, s32 min, s32 max, ui::ColorType displayColorType) {
    AddEditCore<int, int*, int>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::SetPtrS32* setter, s32 min, s32 max, ui::ColorType displayColorType) {
    AddEditCore<int, int*, int*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::SetConstPtrS32* setter, s32 min, s32 max, ui::ColorType displayColorType) {
    AddEditCore<int, int*, int*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

/**
 * Adds a row that edits a number between `min` and `max`, through script functions. The overloads take each
 * way in which they can hand the value over.
 */
void DebugWindow::AddEdit(const as::string& button_name, Callback::GetF32* getter, Callback::SetF32* setter, f32 min, f32 max, ui::ColorType displayColorType) {
    AddEditCore<f32, f32, f32>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetF32* getter, Callback::SetConstF32* setter, f32 min, f32 max, ui::ColorType displayColorType) {
    AddEditCore<f32, f32, f32>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetF32* getter, Callback::SetPtrF32* setter, f32 min, f32 max, ui::ColorType displayColorType) {
    AddEditCore<f32, f32, f32*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetF32* getter, Callback::SetConstPtrF32* setter, f32 min, f32 max, ui::ColorType displayColorType) {
    AddEditCore<f32, f32, f32*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstF32* getter, Callback::SetF32* setter, f32 min, f32 max, ui::ColorType displayColorType) {
    AddEditCore<f32, f32, f32>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstF32* getter, Callback::SetConstF32* setter, f32 min, f32 max, ui::ColorType displayColorType) {
    AddEditCore<f32, f32, f32>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstF32* getter, Callback::SetPtrF32* setter, f32 min, f32 max, ui::ColorType displayColorType) {
    AddEditCore<f32, f32, f32*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstF32* getter, Callback::SetConstPtrF32* setter, f32 min, f32 max, ui::ColorType displayColorType) {
    AddEditCore<f32, f32, f32*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrF32* getter, Callback::SetF32* setter, f32 min, f32 max, ui::ColorType displayColorType) {
    AddEditCore<f32, f32*, f32>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrF32* getter, Callback::SetConstF32* setter, f32 min, f32 max, ui::ColorType displayColorType) {
    AddEditCore<f32, f32*, f32>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrF32* getter, Callback::SetPtrF32* setter, f32 min, f32 max, ui::ColorType displayColorType) {
    AddEditCore<f32, f32*, f32*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrF32* getter, Callback::SetConstPtrF32* setter, f32 min, f32 max, ui::ColorType displayColorType) {
    AddEditCore<f32, f32*, f32*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrF32* getter, Callback::SetF32* setter, f32 min, f32 max, ui::ColorType displayColorType) {
    AddEditCore<f32, f32*, f32>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrF32* getter, Callback::SetConstF32* setter, f32 min, f32 max, ui::ColorType displayColorType) {
    AddEditCore<f32, f32*, f32>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrF32* getter, Callback::SetPtrF32* setter, f32 min, f32 max, ui::ColorType displayColorType) {
    AddEditCore<f32, f32*, f32*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrF32* getter, Callback::SetConstPtrF32* setter, f32 min, f32 max, ui::ColorType displayColorType) {
    AddEditCore<f32, f32*, f32*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

/**
 * Adds a row that edits a vector between `min` and `max`, through script functions. The overloads take each
 * way in which they can hand the value over.
 */
void DebugWindow::AddEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetPtrVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstPtrVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetPtrVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstPtrVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetPtrVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstPtrVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetPtrVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

void DebugWindow::AddEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstPtrVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType) {
    AddEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), min, max, displayColorType);
}

/** Adds a row that edits a colour, kept in a variable. */
inline void DebugWindow::AddFColorEdit(const as::string& button_name, math::Vec3& value,
                                       ui::ColorType displayColorType, bool& is_editable) {
    AddColorEditEntry(std::string(GetButtonPath(button_name).c_str()), value, displayColorType,
                      [&is_editable]() { return is_editable; });
}

void DebugWindow::AddFColorEdit(const as::string& button_name, math::Vec3& value, bool& is_editable) {
    AddFColorEdit(button_name, value, ui::COLOR_TYPE_NUM, is_editable);
}

inline void DebugWindow::AddFColorEdit(const as::string& button_name, math::Vec3& value,
                                       ui::ColorType displayColorType, asIScriptFunction* editableChecker) {
    if (editableChecker != nullptr) {
        CallbackIterator check =
            AddCallback(button_name, CALLBACK_EDITABLE, editableChecker, nullptr, displayColorType);
        as::ScriptHandle* script = &GetScriptRoot()->m_Script;
        AddColorEditEntry(std::string(GetButtonPath(button_name).c_str()), value, displayColorType,
                          [check, script]() { return CallGetter<bool, bool>((*check)->m_Func, *script); });
        editableChecker->Release();
    } else {
        AddColorEditEntry(std::string(GetButtonPath(button_name).c_str()), value, displayColorType);
    }
}

/**
 * Adds a row that edits a colour, through script functions. The overloads take each way in which they can
 * hand the value over.
 */
void DebugWindow::AddFColorEdit(const as::string& button_name, math::Vec3& value, Callback::GetBool* editableChecker) {
    AddFColorEdit(button_name, value, ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

/**
 * Adds a row that edits a colour, through script functions. The overloads take each way in which they can
 * hand the value over.
 */
void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetVec3* setter, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstVec3* setter, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetPtrVec3* setter, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstPtrVec3* setter, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetVec3* setter, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstVec3* setter, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetPtrVec3* setter, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstPtrVec3* setter, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetVec3* setter, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstVec3* setter, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetPtrVec3* setter, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstPtrVec3* setter, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetVec3* setter, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstVec3* setter, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetPtrVec3* setter, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstPtrVec3* setter, bool& is_editable) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, is_editable);
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetVec3* setter, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstVec3* setter, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetPtrVec3* setter, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstPtrVec3* setter, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetVec3* setter, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstVec3* setter, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetPtrVec3* setter, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstPtrVec3* setter, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetVec3* setter, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstVec3* setter, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetPtrVec3* setter, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstPtrVec3* setter, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetVec3* setter, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstVec3* setter, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetPtrVec3* setter, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), displayColorType, AsFunction(editableChecker));
}

void DebugWindow::AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstPtrVec3* setter, Callback::GetBool* editableChecker) {
    AddFColorEditCore<math::Vec3, math::Vec3*, math::Vec3*>(button_name, AsFunction(getter), AsFunction(setter), ui::COLOR_TYPE_NUM, AsFunction(editableChecker));
}

namespace Spot {

// Script constants dbg::Spot::SpotMode_*.
const s32 SpotMode_Normal = 0;
const s32 SpotMode_Connect = 1;

}  // namespace Spot
}  // namespace dbg

/** Whether enemies start no battles; never in the release build. */
static bool IsNoEncount() {
    as::Context::current()->done();
    return false;
}

/** Whether Mario takes no damage; never in the release build. */
static bool IsNoDamage() {
    as::Context::current()->done();
    return false;
}

/** Whether enemies do not see Mario; never in the release build. */
static bool IsNoEnemyFind() {
    as::Context::current()->done();
    return false;
}

/**
 * The style of Line, with the colour read from the caller's argument at the last store (the arrow head's
 * call reads it after the other three).
 */
static inline void SetLineStyle(const math::Vec4& color) {
    dbg::g_DrawManager->m_Style->m_Enabled = true;
    dbg::g_DrawManager->m_Style->m_Segments = 5;
    dbg::g_DrawManager->m_Style->m_Mode = 1;
    dbg::g_DrawManager->m_Style->m_Color._v = color._v;
}

/** Draws a line in space. The release build only sets its style and draws nothing. */
static void Line(math::Vec3 start, math::Vec3 end, math::Vec4 color) {
    float32x4_t value = color._v;
    dbg::g_DrawManager->m_Style->m_Enabled = true;
    dbg::g_DrawManager->m_Style->m_Segments = 5;
    dbg::g_DrawManager->m_Style->m_Mode = 1;
    dbg::g_DrawManager->m_Style->m_Color._v = value;
}

/** Draws a line on the screen. The release build only sets its style and draws nothing. */
static void Line2D(math::Vec3 start, math::Vec3 end, math::Vec4 color) {
    float32x4_t value = color._v;
    dbg::g_DrawManager->m_Style2D->m_Enabled = false;
    dbg::g_DrawManager->m_Style2D->m_Segments = 3;
    dbg::g_DrawManager->m_Style2D->m_Color._v = value;
}

/**
 * Draws the head of an arrow; false when the arrow has no length. The release build only sets the style of its
 * lines and draws nothing.
 */
static bool ArrowHead(math::Vec3 start, math::Vec3 end, math::Vec4 color, f32 scale, f32 dirDeg) {
    math::Vec3 dir = end - start;
    f32 angle = fmodf(fmodf(dirDeg, 360.0f) + 360.0f, 360.0f);
    (void)angle;
    f32 length = dir.Length();
    bool has = !(length <= 0.0f);
    if (has) {
        SetLineStyle(color);
    }
    return has;
}

/**
 * Adds an entry of the calling script to the system root menu: a new script root window of the script, held by a
 * child window entry that runs `func` with `funcArg`. The entries of the script "dbg_common" go to their own list.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline void AddSystemRootEntry(
    const char* name, const as::string* buttonName, asIScriptFunction* func, CScriptAny* funcArg,
    dbg::ui::ColorType displayColorType, u32 windowId, bool simple = false) {
    as::Context* context = as::g_Manager->getCurrentContext();
    context->done();
    dbg::DebugWindow* window = new dbg::DebugWindow();
    window->m_Script = as::g_Manager->getCurrentContext()->m_Script;
    window->m_IsCommon = strcmp(as::g_Manager->getCurrentContext()->m_Script.get()->m_Name, "dbg_common") == 0;
    window->GetScriptRoot();
    dbg::ChildWindow* entry =
        simple ? new dbg::ChildWindow(func, displayColorType, window, *buttonName, windowId)
        : buttonName != nullptr
            ? new dbg::ChildWindow(func, funcArg, nullptr, displayColorType, window, *buttonName, windowId)
            : new dbg::ChildWindow(func, funcArg, nullptr, displayColorType, window, windowId);
    if (buttonName == nullptr && name != nullptr) {
        entry->m_Name = name;
    }
    if (window->GetScriptRoot()->m_IsCommon) {
        dbg::s_CommonEntries.push_back(reinterpret_cast<dbg::DebugWindow*>(entry));
    } else {
        dbg::s_Entries.push_back(reinterpret_cast<dbg::DebugWindow*>(entry));
    }
    func->Release();
    if (funcArg != nullptr) {
        funcArg->Release();
    }
    window->Release();
}

/** Adds the rows that `func` makes to the root of the debug menu. */
static void EntryWindow(asIScriptFunction* func, CScriptAny* funcArg) {
    AddSystemRootEntry(nullptr, nullptr, func, funcArg, dbg::ui::COLOR_TYPE_NUM, 0);
}

/** Adds a button to the root of the debug menu. */
static void EntryButton(const as::string& buttonName, asIScriptFunction* func, CScriptAny* funcArg,
                        dbg::ui::ColorType displayColorType) {
    AddSystemRootEntry(nullptr, &buttonName, func, funcArg, displayColorType, 1);
}

/** Adds a button without an argument to the root of the debug menu. */
static void EntrySimpleButton(const as::string& buttonName, asIScriptFunction* simpleFunc,
                              dbg::ui::ColorType displayColorType) {
    AddSystemRootEntry(nullptr, &buttonName, simpleFunc, nullptr, displayColorType, 2, true);
}

/** Whether the debug menu shows; never in the release build. */
static bool IsShowSystemRootMenu() {
    as::Context::current()->done();
    return false;
}

/** Shows the debug menu. Does nothing in the release build. */
static void ShowSystemRootMenu() {
    as::Context::current()->done();
}

/** Hides the debug menu. Does nothing in the release build. */
static void HideSystemRootMenu() {
    as::Context::current()->done();
}

/** Goes to a chapter. Does nothing in the release build. */
static void SetChapter() {
    as::Context::current()->done();
}

/** Whether scenes are skipped; never in the release build. */
static bool IsSkip() {
    as::Context::current()->done();
    return false;
}

/** Whether every scene can be skipped; never in the release build. */
static bool IsForceEnableEvtSkip() {
    as::Context::current()->done();
    return false;
}

/** Clears the debug spots. Does nothing in the release build. */
static void Initialize() {
    as::Context::current()->done();
}

/** Adds a debug spot; false in the release build. */
static bool SetPos(math::Vec3 pos) {
    as::Context::current()->done();
    return false;
}

/** Adds debug spots; false in the release build. */
static bool SetPos(const CScriptArray& positions, s32 pos, s32 n) {
    as::Context::current()->done();
    return false;
}

/** Forgets all debug spots. Does nothing in the release build. */
static void ClearAllPos() {
    as::Context::current()->done();
}

/** Sets the mode of the debug spots. Does nothing in the release build. */
static void SetMode(s32 spot_mode) {
    as::Context::current()->done();
}

/** The mode of the debug spots; 0 in the release build. */
static s32 GetMode() {
    as::Context::current()->done();
    return 0;
}

/** Whether A is held. */
static bool IsButtonA() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.a;
}

/** Whether A is held, with key repeat. */
static bool IsRepeatA() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.a;
}

/** Whether A was just pressed. */
static bool IsTrigA() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.a;
}

/** Whether A was just released. */
static bool IsReleaseA() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.a;
}

/** Whether B is held. */
static bool IsButtonB() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.b;
}

/** Whether B is held, with key repeat. */
static bool IsRepeatB() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.b;
}

/** Whether B was just pressed. */
static bool IsTrigB() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.b;
}

/** Whether B was just released. */
static bool IsReleaseB() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.b;
}

/** Whether X is held. */
static bool IsButtonX() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.x;
}

/** Whether X is held, with key repeat. */
static bool IsRepeatX() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.x;
}

/** Whether X was just pressed. */
static bool IsTrigX() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.x;
}

/** Whether X was just released. */
static bool IsReleaseX() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.x;
}

/** Whether Y is held. */
static bool IsButtonY() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.y;
}

/** Whether Y is held, with key repeat. */
static bool IsRepeatY() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.y;
}

/** Whether Y was just pressed. */
static bool IsTrigY() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.y;
}

/** Whether Y was just released. */
static bool IsReleaseY() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.y;
}

/** Whether ZL is held. */
static bool IsButtonZL() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.zL;
}

/** Whether ZL is held, with key repeat. */
static bool IsRepeatZL() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.zL;
}

/** Whether ZL was just pressed. */
static bool IsTrigZL() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.zL;
}

/** Whether ZL was just released. */
static bool IsReleaseZL() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.zL;
}

/** Whether ZR is held. */
static bool IsButtonZR() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.zR;
}

/** Whether ZR is held, with key repeat. */
static bool IsRepeatZR() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.zR;
}

/** Whether ZR was just pressed. */
static bool IsTrigZR() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.zR;
}

/** Whether ZR was just released. */
static bool IsReleaseZR() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.zR;
}

/** Whether L is held. */
static bool IsButtonL() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.l;
}

/** Whether L is held, with key repeat. */
static bool IsRepeatL() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.l;
}

/** Whether L was just pressed. */
static bool IsTrigL() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.l;
}

/** Whether L was just released. */
static bool IsReleaseL() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.l;
}

/** Whether R is held. */
static bool IsButtonR() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.r;
}

/** Whether R is held, with key repeat. */
static bool IsRepeatR() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.r;
}

/** Whether R was just pressed. */
static bool IsTrigR() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.r;
}

/** Whether R was just released. */
static bool IsReleaseR() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.r;
}

/** Whether up on the control pad is held. */
static bool IsButtonUp() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.up;
}

/** Whether up on the control pad is held, with key repeat. */
static bool IsRepeatUp() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.up;
}

/** Whether up on the control pad was just pressed. */
static bool IsTrigUp() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.up;
}

/** Whether up on the control pad was just released. */
static bool IsReleaseUp() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.up;
}

/** Whether down on the control pad is held. */
static bool IsButtonDown() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.down;
}

/** Whether down on the control pad is held, with key repeat. */
static bool IsRepeatDown() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.down;
}

/** Whether down on the control pad was just pressed. */
static bool IsTrigDown() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.down;
}

/** Whether down on the control pad was just released. */
static bool IsReleaseDown() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.down;
}

/** Whether left on the control pad is held. */
static bool IsButtonLeft() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.left;
}

/** Whether left on the control pad is held, with key repeat. */
static bool IsRepeatLeft() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.left;
}

/** Whether left on the control pad was just pressed. */
static bool IsTrigLeft() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.left;
}

/** Whether left on the control pad was just released. */
static bool IsReleaseLeft() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.left;
}

/** Whether right on the control pad is held. */
static bool IsButtonRight() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.right;
}

/** Whether right on the control pad is held, with key repeat. */
static bool IsRepeatRight() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.right;
}

/** Whether right on the control pad was just pressed. */
static bool IsTrigRight() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.right;
}

/** Whether right on the control pad was just released. */
static bool IsReleaseRight() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.right;
}

/** Whether the left stick up is held. */
static bool IsButtonLsUp() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.lsUp;
}

/** Whether the left stick up is held, with key repeat. */
static bool IsRepeatLsUp() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.lsUp;
}

/** Whether the left stick up was just pressed. */
static bool IsTrigLsUp() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.lsUp;
}

/** Whether the left stick up was just released. */
static bool IsReleaseLsUp() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.lsUp;
}

/** Whether the left stick down is held. */
static bool IsButtonLsDown() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.lsDown;
}

/** Whether the left stick down is held, with key repeat. */
static bool IsRepeatLsDown() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.lsDown;
}

/** Whether the left stick down was just pressed. */
static bool IsTrigLsDown() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.lsDown;
}

/** Whether the left stick down was just released. */
static bool IsReleaseLsDown() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.lsDown;
}

/** Whether the left stick to the left is held. */
static bool IsButtonLsLeft() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.lsLeft;
}

/** Whether the left stick to the left is held, with key repeat. */
static bool IsRepeatLsLeft() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.lsLeft;
}

/** Whether the left stick to the left was just pressed. */
static bool IsTrigLsLeft() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.lsLeft;
}

/** Whether the left stick to the left was just released. */
static bool IsReleaseLsLeft() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.lsLeft;
}

/** Whether the left stick to the right is held. */
static bool IsButtonLsRight() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.lsRight;
}

/** Whether the left stick to the right is held, with key repeat. */
static bool IsRepeatLsRight() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.lsRight;
}

/** Whether the left stick to the right was just pressed. */
static bool IsTrigLsRight() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.lsRight;
}

/** Whether the left stick to the right was just released. */
static bool IsReleaseLsRight() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.lsRight;
}

/** Whether the right stick up is held. */
static bool IsButtonRsUp() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.rsUp;
}

/** Whether the right stick up is held, with key repeat. */
static bool IsRepeatRsUp() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.rsUp;
}

/** Whether the right stick up was just pressed. */
static bool IsTrigRsUp() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.rsUp;
}

/** Whether the right stick up was just released. */
static bool IsReleaseRsUp() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.rsUp;
}

/** Whether the right stick down is held. */
static bool IsButtonRsDown() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.rsDown;
}

/** Whether the right stick down is held, with key repeat. */
static bool IsRepeatRsDown() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.rsDown;
}

/** Whether the right stick down was just pressed. */
static bool IsTrigRsDown() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.rsDown;
}

/** Whether the right stick down was just released. */
static bool IsReleaseRsDown() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.rsDown;
}

/** Whether the right stick to the left is held. */
static bool IsButtonRsLeft() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.rsLeft;
}

/** Whether the right stick to the left is held, with key repeat. */
static bool IsRepeatRsLeft() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.rsLeft;
}

/** Whether the right stick to the left was just pressed. */
static bool IsTrigRsLeft() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.rsLeft;
}

/** Whether the right stick to the left was just released. */
static bool IsReleaseRsLeft() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.rsLeft;
}

/** Whether the right stick to the right is held. */
static bool IsButtonRsRight() {
    as::Context::current()->done();
    return hid::g_Manager->m_Hold.rsRight;
}

/** Whether the right stick to the right is held, with key repeat. */
static bool IsRepeatRsRight() {
    as::Context::current()->done();
    return hid::g_Manager->m_Repeat.rsRight;
}

/** Whether the right stick to the right was just pressed. */
static bool IsTrigRsRight() {
    as::Context::current()->done();
    return hid::g_Manager->m_Trigger.rsRight;
}

/** Whether the right stick to the right was just released. */
static bool IsReleaseRsRight() {
    as::Context::current()->done();
    return hid::g_Manager->m_Release.rsRight;
}

namespace dbg {

/** Makes a graph and adds it to those that are drawn. */
Graph* Graph::Create() {
    Graph* graph = new Graph;
    graph->m_Data = new GraphData;
    graph->Initialize();
    graph->m_RefCount = 0;
    if (graph->m_Data != nullptr &&
        std::find(g_Graphs.begin(), g_Graphs.end(), graph->m_Data) == g_Graphs.end()) {
        g_Graphs.push_back(graph->m_Data);
    }
    graph->AddRef();
    return graph;
}

/** Counts one more user. */
void Graph::AddRef() {
    asAtomicInc(m_RefCount);
}

/** Counts one user less; the last one deletes the graph. */
void Graph::Release() {
    if (asAtomicDec(m_RefCount) != 0) {
        return;
    }
    if (m_Data != nullptr) {
        std::vector<GraphData*>::iterator it = std::find(g_Graphs.begin(), g_Graphs.end(), m_Data);
        if (it != g_Graphs.end()) {
            g_Graphs.erase(it);
        }
    }
    delete this;
}

/** Hides the graph and gives it its default titles, frame, scale and colours, without points. */
// FAKE: weak: otherwise the compiler learns that this function does not touch m_Data, and Graph::Create does
// not read it again afterwards.
__attribute__((weak)) void Graph::Initialize() {
    DispOff();
    ClearTitle();
    SetTimeName("時間");
    SetLevelName("度合");
    SetGraphOutline(300.0f, 200.0f, 1200.0f, 640.0f);
    SetTimeScaleMarks(1000.0f, 5, 0);
    SetLevelScaleMarks(1.0f, 2, 1);
    SetLineColor(nn::util::Color4f::ConstantRed);
    SetTitleColor(nn::util::Color4f::ConstantWhite);
    SetTimeColor(nn::util::Color4f::ConstantWhite);
    SetLevelColor(nn::util::Color4f::ConstantWhite);
    ClearAllPoint();
    SetTimeLimit(0.0f, 3000.0f);
    SetLevelLimit(0.0f, 3.0f);
}

/** Shows the graph. */
void Graph::DispOn() {
    m_Data->m_IsDisp = true;
}

/** Hides the graph. */
void Graph::DispOff() {
    m_Data->m_IsDisp = false;
}

/** Whether the graph shows. */
bool Graph::IsDisp() {
    return m_Data->m_IsDisp;
}

/** Takes the title away. */
void Graph::ClearTitle() {
    m_Data->m_Title = "";
}

/** Sets the title. */
void Graph::SetTitle(as::string title_name) {
    m_Data->m_Title = title_name;
}

/** Takes the name of the time axis away. */
void Graph::ClearTimeName() {
    SetTimeName("");
}

/** Sets the name of the time axis. */
void Graph::SetTimeName(as::string time_name) {
    m_Data->m_TimeName = time_name;
}

/** Takes the name of the value axis away. */
void Graph::ClearLevelName() {
    SetLevelName("");
}

/** Sets the name of the value axis. */
void Graph::SetLevelName(as::string level_name) {
    m_Data->m_LevelName = level_name;
}

/** Sets the place and the size of the graph on the screen. */
void Graph::SetGraphOutline(f32 x, f32 y, f32 width, f32 height) {
    m_Data->m_Pos = math::Vec2(x, y);
    m_Data->m_Size = math::Vec2(width, height);
}

/** Sets the marks of the time axis, their parts and their decimal places. */
void Graph::SetTimeScaleMarks(f32 time_tick, s32 time_tick_divide, s32 time_after_decimal_point) {
    m_Data->m_TimeTick = time_tick;
    m_Data->m_TimeTickDivide = time_tick_divide;
    m_Data->m_TimeAfterDecimalPoint = time_after_decimal_point;
}

/** Sets the marks of the value axis, their parts and their decimal places. */
void Graph::SetLevelScaleMarks(f32 level_tick, s32 level_tick_divide, s32 level_after_decimal_point) {
    m_Data->m_LevelTick = level_tick;
    m_Data->m_LevelTickDivide = level_tick_divide;
    m_Data->m_LevelAfterDecimalPoint = level_after_decimal_point;
}

/** The colours are drawn opaque. */
void Graph::SetLineColor(nn::util::Color4f line_color) {
    m_Data->m_LineColor = line_color;
    m_Data->m_LineColor.v[3] = 1.0f;
}

/** Sets the colour of the title. */
void Graph::SetTitleColor(nn::util::Color4f line_color) {
    m_Data->m_TitleColor = line_color;
    m_Data->m_TitleColor.v[3] = 1.0f;
}

/** Sets the colour of the time axis. */
void Graph::SetTimeColor(nn::util::Color4f line_color) {
    m_Data->m_TimeColor = line_color;
    m_Data->m_TimeColor.v[3] = 1.0f;
}

/** Sets the colour of the value axis. */
void Graph::SetLevelColor(nn::util::Color4f line_color) {
    m_Data->m_LevelColor = line_color;
    m_Data->m_LevelColor.v[3] = 1.0f;
}

/** Takes all points out of the graph. */
void Graph::ClearAllPoint() {
    m_Data->m_Points.clear();
}

/** Sets the level at `time`, or adds a point there, keeping the points sorted by time. */
void Graph::AddPoint(f32 time, f32 level) {
    std::vector<std::pair<f32, f32> >& points = m_Data->m_Points;
    std::vector<std::pair<f32, f32> >::iterator it = points.begin();
    for (; it != points.end(); ++it) {
        if (it->first > time) {
            break;
        }
        if (it->first == time) {
            if (it->second != level) {
                it->second = level;
            }
            return;
        }
    }
    points.insert(it, std::pair<f32, f32>(time, level));
}

/** Sets the first and the last time shown. */
void Graph::SetTimeLimit(f32 time_start, f32 time_end) {
    m_Data->m_TimeStart = time_start;
    m_Data->m_TimeEnd = time_end;
}

/** Sets the least and the greatest value shown. */
void Graph::SetLevelLimit(f32 level_start, f32 level_end) {
    m_Data->m_LevelStart = level_start;
    m_Data->m_LevelEnd = level_end;
}

}  // namespace dbg

/** Presses A. Does nothing in the release build. */
static void PressButtonA() {
    as::Context::current()->done();
}

/** Presses A for `tick` frames. The release build only waits that long. */
static void PressButtonA(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of A. Does nothing in the release build. */
static void ReleaseButtonA() {
    as::Context::current()->done();
}

/** Presses B. Does nothing in the release build. */
static void PressButtonB() {
    as::Context::current()->done();
}

/** Presses B for `tick` frames. The release build only waits that long. */
static void PressButtonB(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of B. Does nothing in the release build. */
static void ReleaseButtonB() {
    as::Context::current()->done();
}

/** Presses X. Does nothing in the release build. */
static void PressButtonX() {
    as::Context::current()->done();
}

/** Presses X for `tick` frames. The release build only waits that long. */
static void PressButtonX(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of X. Does nothing in the release build. */
static void ReleaseButtonX() {
    as::Context::current()->done();
}

/** Presses Y. Does nothing in the release build. */
static void PressButtonY() {
    as::Context::current()->done();
}

/** Presses Y for `tick` frames. The release build only waits that long. */
static void PressButtonY(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of Y. Does nothing in the release build. */
static void ReleaseButtonY() {
    as::Context::current()->done();
}

/** Presses L. Does nothing in the release build. */
static void PressButtonL() {
    as::Context::current()->done();
}

/** Presses L for `tick` frames. The release build only waits that long. */
static void PressButtonL(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of L. Does nothing in the release build. */
static void ReleaseButtonL() {
    as::Context::current()->done();
}

/** Presses R. Does nothing in the release build. */
static void PressButtonR() {
    as::Context::current()->done();
}

/** Presses R for `tick` frames. The release build only waits that long. */
static void PressButtonR(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of R. Does nothing in the release build. */
static void ReleaseButtonR() {
    as::Context::current()->done();
}

/** Presses ZL. Does nothing in the release build. */
static void PressButtonZL() {
    as::Context::current()->done();
}

/** Presses ZL for `tick` frames. The release build only waits that long. */
static void PressButtonZL(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of ZL. Does nothing in the release build. */
static void ReleaseButtonZL() {
    as::Context::current()->done();
}

/** Presses ZR. Does nothing in the release build. */
static void PressButtonZR() {
    as::Context::current()->done();
}

/** Presses ZR for `tick` frames. The release build only waits that long. */
static void PressButtonZR(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of ZR. Does nothing in the release build. */
static void ReleaseButtonZR() {
    as::Context::current()->done();
}

/** Presses Minus. Does nothing in the release build. */
static void PressButtonMinus() {
    as::Context::current()->done();
}

/** Presses Minus for `tick` frames. The release build only waits that long. */
static void PressButtonMinus(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of Minus. Does nothing in the release build. */
static void ReleaseButtonMinus() {
    as::Context::current()->done();
}

/** Presses Plus. Does nothing in the release build. */
static void PressButtonPlus() {
    as::Context::current()->done();
}

/** Presses Plus for `tick` frames. The release build only waits that long. */
static void PressButtonPlus(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of Plus. Does nothing in the release build. */
static void ReleaseButtonPlus() {
    as::Context::current()->done();
}

/** Presses up on the control pad. Does nothing in the release build. */
static void PressButtonUp() {
    as::Context::current()->done();
}

/** Presses up on the control pad for `tick` frames. The release build only waits that long. */
static void PressButtonUp(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of up on the control pad. Does nothing in the release build. */
static void ReleaseButtonUp() {
    as::Context::current()->done();
}

/** Presses down on the control pad. Does nothing in the release build. */
static void PressButtonDown() {
    as::Context::current()->done();
}

/** Presses down on the control pad for `tick` frames. The release build only waits that long. */
static void PressButtonDown(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of down on the control pad. Does nothing in the release build. */
static void ReleaseButtonDown() {
    as::Context::current()->done();
}

/** Presses left on the control pad. Does nothing in the release build. */
static void PressButtonLeft() {
    as::Context::current()->done();
}

/** Presses left on the control pad for `tick` frames. The release build only waits that long. */
static void PressButtonLeft(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of left on the control pad. Does nothing in the release build. */
static void ReleaseButtonLeft() {
    as::Context::current()->done();
}

/** Presses right on the control pad. Does nothing in the release build. */
static void PressButtonRight() {
    as::Context::current()->done();
}

/** Presses right on the control pad for `tick` frames. The release build only waits that long. */
static void PressButtonRight(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of right on the control pad. Does nothing in the release build. */
static void ReleaseButtonRight() {
    as::Context::current()->done();
}

/** Presses the left stick up. Does nothing in the release build. */
static void PressButtonLsUp() {
    as::Context::current()->done();
}

/** Presses the left stick up for `tick` frames. The release build only waits that long. */
static void PressButtonLsUp(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of the left stick up. Does nothing in the release build. */
static void ReleaseButtonLsUp() {
    as::Context::current()->done();
}

/** Presses the left stick down. Does nothing in the release build. */
static void PressButtonLsDown() {
    as::Context::current()->done();
}

/** Presses the left stick down for `tick` frames. The release build only waits that long. */
static void PressButtonLsDown(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of the left stick down. Does nothing in the release build. */
static void ReleaseButtonLsDown() {
    as::Context::current()->done();
}

/** Presses the left stick to the left. Does nothing in the release build. */
static void PressButtonLsLeft() {
    as::Context::current()->done();
}

/** Presses the left stick to the left for `tick` frames. The release build only waits that long. */
static void PressButtonLsLeft(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of the left stick to the left. Does nothing in the release build. */
static void ReleaseButtonLsLeft() {
    as::Context::current()->done();
}

/** Presses the left stick to the right. Does nothing in the release build. */
static void PressButtonLsRight() {
    as::Context::current()->done();
}

/** Presses the left stick to the right for `tick` frames. The release build only waits that long. */
static void PressButtonLsRight(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of the left stick to the right. Does nothing in the release build. */
static void ReleaseButtonLsRight() {
    as::Context::current()->done();
}

/** Presses the right stick up. Does nothing in the release build. */
static void PressButtonRsUp() {
    as::Context::current()->done();
}

/** Presses the right stick up for `tick` frames. The release build only waits that long. */
static void PressButtonRsUp(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of the right stick up. Does nothing in the release build. */
static void ReleaseButtonRsUp() {
    as::Context::current()->done();
}

/** Presses the right stick down. Does nothing in the release build. */
static void PressButtonRsDown() {
    as::Context::current()->done();
}

/** Presses the right stick down for `tick` frames. The release build only waits that long. */
static void PressButtonRsDown(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of the right stick down. Does nothing in the release build. */
static void ReleaseButtonRsDown() {
    as::Context::current()->done();
}

/** Presses the right stick to the left. Does nothing in the release build. */
static void PressButtonRsLeft() {
    as::Context::current()->done();
}

/** Presses the right stick to the left for `tick` frames. The release build only waits that long. */
static void PressButtonRsLeft(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of the right stick to the left. Does nothing in the release build. */
static void ReleaseButtonRsLeft() {
    as::Context::current()->done();
}

/** Presses the right stick to the right. Does nothing in the release build. */
static void PressButtonRsRight() {
    as::Context::current()->done();
}

/** Presses the right stick to the right for `tick` frames. The release build only waits that long. */
static void PressButtonRsRight(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of the right stick to the right. Does nothing in the release build. */
static void ReleaseButtonRsRight() {
    as::Context::current()->done();
}

/** Presses A of the debug pad. Does nothing in the release build. */
static void PressDbgButtonA() {
    as::Context::current()->done();
}

/** Presses A of the debug pad for `tick` frames. The release build only waits that long. */
static void PressDbgButtonA(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of A of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonA() {
    as::Context::current()->done();
}

/** Presses B of the debug pad. Does nothing in the release build. */
static void PressDbgButtonB() {
    as::Context::current()->done();
}

/** Presses B of the debug pad for `tick` frames. The release build only waits that long. */
static void PressDbgButtonB(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of B of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonB() {
    as::Context::current()->done();
}

/** Presses X of the debug pad. Does nothing in the release build. */
static void PressDbgButtonX() {
    as::Context::current()->done();
}

/** Presses X of the debug pad for `tick` frames. The release build only waits that long. */
static void PressDbgButtonX(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of X of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonX() {
    as::Context::current()->done();
}

/** Presses Y of the debug pad. Does nothing in the release build. */
static void PressDbgButtonY() {
    as::Context::current()->done();
}

/** Presses Y of the debug pad for `tick` frames. The release build only waits that long. */
static void PressDbgButtonY(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of Y of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonY() {
    as::Context::current()->done();
}

/** Presses L of the debug pad. Does nothing in the release build. */
static void PressDbgButtonL() {
    as::Context::current()->done();
}

/** Presses L of the debug pad for `tick` frames. The release build only waits that long. */
static void PressDbgButtonL(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of L of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonL() {
    as::Context::current()->done();
}

/** Presses R of the debug pad. Does nothing in the release build. */
static void PressDbgButtonR() {
    as::Context::current()->done();
}

/** Presses R of the debug pad for `tick` frames. The release build only waits that long. */
static void PressDbgButtonR(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of R of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonR() {
    as::Context::current()->done();
}

/** Presses ZL of the debug pad. Does nothing in the release build. */
static void PressDbgButtonZL() {
    as::Context::current()->done();
}

/** Presses ZL of the debug pad for `tick` frames. The release build only waits that long. */
static void PressDbgButtonZL(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of ZL of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonZL() {
    as::Context::current()->done();
}

/** Presses ZR of the debug pad. Does nothing in the release build. */
static void PressDbgButtonZR() {
    as::Context::current()->done();
}

/** Presses ZR of the debug pad for `tick` frames. The release build only waits that long. */
static void PressDbgButtonZR(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of ZR of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonZR() {
    as::Context::current()->done();
}

/** Presses Select of the debug pad. Does nothing in the release build. */
static void PressDbgButtonSelect() {
    as::Context::current()->done();
}

/** Presses Select of the debug pad for `tick` frames. The release build only waits that long. */
static void PressDbgButtonSelect(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of Select of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonSelect() {
    as::Context::current()->done();
}

/** Presses Start of the debug pad. Does nothing in the release build. */
static void PressDbgButtonStart() {
    as::Context::current()->done();
}

/** Presses Start of the debug pad for `tick` frames. The release build only waits that long. */
static void PressDbgButtonStart(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of Start of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonStart() {
    as::Context::current()->done();
}

/** Presses up on the control pad of the debug pad. Does nothing in the release build. */
static void PressDbgButtonUp() {
    as::Context::current()->done();
}

/**
 * Presses up on the control pad of the debug pad for `tick` frames. The release build only waits that long.
 */
static void PressDbgButtonUp(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of up on the control pad of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonUp() {
    as::Context::current()->done();
}

/** Presses down on the control pad of the debug pad. Does nothing in the release build. */
static void PressDbgButtonDown() {
    as::Context::current()->done();
}

/**
 * Presses down on the control pad of the debug pad for `tick` frames. The release build only waits that
 * long.
 */
static void PressDbgButtonDown(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of down on the control pad of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonDown() {
    as::Context::current()->done();
}

/** Presses left on the control pad of the debug pad. Does nothing in the release build. */
static void PressDbgButtonLeft() {
    as::Context::current()->done();
}

/**
 * Presses left on the control pad of the debug pad for `tick` frames. The release build only waits that
 * long.
 */
static void PressDbgButtonLeft(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of left on the control pad of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonLeft() {
    as::Context::current()->done();
}

/** Presses right on the control pad of the debug pad. Does nothing in the release build. */
static void PressDbgButtonRight() {
    as::Context::current()->done();
}

/**
 * Presses right on the control pad of the debug pad for `tick` frames. The release build only waits that
 * long.
 */
static void PressDbgButtonRight(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of right on the control pad of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonRight() {
    as::Context::current()->done();
}

/** Presses the left stick up of the debug pad. Does nothing in the release build. */
static void PressDbgButtonLsUp() {
    as::Context::current()->done();
}

/** Presses the left stick up of the debug pad for `tick` frames. The release build only waits that long. */
static void PressDbgButtonLsUp(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of the left stick up of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonLsUp() {
    as::Context::current()->done();
}

/** Presses the left stick down of the debug pad. Does nothing in the release build. */
static void PressDbgButtonLsDown() {
    as::Context::current()->done();
}

/** Presses the left stick down of the debug pad for `tick` frames. The release build only waits that long. */
static void PressDbgButtonLsDown(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of the left stick down of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonLsDown() {
    as::Context::current()->done();
}

/** Presses the left stick to the left of the debug pad. Does nothing in the release build. */
static void PressDbgButtonLsLeft() {
    as::Context::current()->done();
}

/**
 * Presses the left stick to the left of the debug pad for `tick` frames. The release build only waits that
 * long.
 */
static void PressDbgButtonLsLeft(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of the left stick to the left of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonLsLeft() {
    as::Context::current()->done();
}

/** Presses the left stick to the right of the debug pad. Does nothing in the release build. */
static void PressDbgButtonLsRight() {
    as::Context::current()->done();
}

/**
 * Presses the left stick to the right of the debug pad for `tick` frames. The release build only waits that
 * long.
 */
static void PressDbgButtonLsRight(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of the left stick to the right of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonLsRight() {
    as::Context::current()->done();
}

/** Presses the right stick up of the debug pad. Does nothing in the release build. */
static void PressDbgButtonRsUp() {
    as::Context::current()->done();
}

/** Presses the right stick up of the debug pad for `tick` frames. The release build only waits that long. */
static void PressDbgButtonRsUp(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of the right stick up of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonRsUp() {
    as::Context::current()->done();
}

/** Presses the right stick down of the debug pad. Does nothing in the release build. */
static void PressDbgButtonRsDown() {
    as::Context::current()->done();
}

/**
 * Presses the right stick down of the debug pad for `tick` frames. The release build only waits that long.
 */
static void PressDbgButtonRsDown(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of the right stick down of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonRsDown() {
    as::Context::current()->done();
}

/** Presses the right stick to the left of the debug pad. Does nothing in the release build. */
static void PressDbgButtonRsLeft() {
    as::Context::current()->done();
}

/**
 * Presses the right stick to the left of the debug pad for `tick` frames. The release build only waits that
 * long.
 */
static void PressDbgButtonRsLeft(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of the right stick to the left of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonRsLeft() {
    as::Context::current()->done();
}

/** Presses the right stick to the right of the debug pad. Does nothing in the release build. */
static void PressDbgButtonRsRight() {
    as::Context::current()->done();
}

/**
 * Presses the right stick to the right of the debug pad for `tick` frames. The release build only waits that
 * long.
 */
static void PressDbgButtonRsRight(s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of the right stick to the right of the debug pad. Does nothing in the release build. */
static void ReleaseDbgButtonRsRight() {
    as::Context::current()->done();
}

/** Moves the left stick for `tick` frames. The release build only waits that long. */
static void Stick(f32 x, f32 y) {
    as::Context::current()->done();
}

/** Moves the left stick of the debug pad for `tick` frames. The release build only waits that long. */
static void DbgStick(f32 x, f32 y) {
    as::Context::current()->done();
}

/** Moves the left stick for `tick` frames. The release build only waits that long. */
static void Stick(f32 x, f32 y, s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Moves the left stick of the debug pad for `tick` frames. The release build only waits that long. */
static void DbgStick(f32 x, f32 y, s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Moves the right stick for `tick` frames. The release build only waits that long. */
static void RightStick(f32 x, f32 y) {
    as::Context::current()->done();
}

/** Moves the right stick of the debug pad for `tick` frames. The release build only waits that long. */
static void DbgRightStick(f32 x, f32 y) {
    as::Context::current()->done();
}

/** Moves the right stick for `tick` frames. The release build only waits that long. */
static void RightStick(f32 x, f32 y, s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Moves the right stick of the debug pad for `tick` frames. The release build only waits that long. */
static void DbgRightStick(f32 x, f32 y, s32 tick) {
    if (as::Context::running()->isFirstCall()) {
        as::Context::current()->m_NativeWork.setInt(tick);
        as::Context::running()->wait();
        return;
    }
    s32 rest = as::Context::current()->m_NativeWork.getInt() - 1;
    if (rest >= 0) {
        as::Context::current()->m_NativeWork.setInt(rest);
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Lets go of every button the scripts press. Does nothing in the release build. */
static void ClearInput() {
    as::Context::current()->done();
}

/** Lets go of every button of the debug pad the scripts press. Does nothing in the release build. */
static void ClearDbgInput() {
    as::Context::current()->done();
}

/** The key of a map object's flags: its map, its id and, if there is one, its flag group. */
static void FillKey(wld::fld::data::DisposMobj& key, const as::string& mapId, const as::string& disposId, const as::string& flagGroupId) {
    key.mapId = mapId.c_str();
    key.disposId = disposId.c_str();
    key.flagGroupId = flagGroupId.length() != 0 ? flagGroupId.c_str() : nullptr;
}

/** Whether a map object's flag is set. */
static bool CheckFlag(as::string mapId, as::string disposId, as::string flagGroupId) {
    as::Context::current()->done();
    wld::fld::data::DisposMobj key;
    FillKey(key, mapId, disposId, flagGroupId);
    return dbg::mobj::GetFlag(&key);
}

/** Sets a map object's flag. */
static void SetFlag(as::string mapId, as::string disposId, as::string flagGroupId) {
    as::Context::current()->done();
    wld::fld::data::DisposMobj key;
    FillKey(key, mapId, disposId, flagGroupId);
    dbg::mobj::SetFlag(&key, true);
}

/** Clears a map object's flag. */
static void ResetFlag(as::string mapId, as::string disposId, as::string flagGroupId) {
    as::Context::current()->done();
    wld::fld::data::DisposMobj key;
    FillKey(key, mapId, disposId, flagGroupId);
    dbg::mobj::SetFlag(&key, false);
}

/** The number saved for a map object. */
static s32 CheckSwitch(as::string mapId, as::string disposId, as::string flagGroupId) {
    as::Context::current()->done();
    wld::fld::data::DisposMobj key;
    FillKey(key, mapId, disposId, flagGroupId);
    return dbg::mobj::GetSwitch(&key);
}

/** Saves a number for a map object. */
static void SetSwitch(as::string mapId, as::string disposId, as::string flagGroupId, s32 value) {
    wld::fld::data::DisposMobj key;
    FillKey(key, mapId, disposId, flagGroupId);
    dbg::mobj::SetSwitch(&key, value);
    as::Context::current()->done();
}

/** Sets the number saved for a map object to 0. */
static void ResetSwitch(as::string mapId, as::string disposId, as::string flagGroupId) {
    wld::fld::data::DisposMobj key;
    FillKey(key, mapId, disposId, flagGroupId);
    dbg::mobj::SetSwitch(&key, 0);
    as::Context::current()->done();
}

/** Marks a map object as collected. */
static void Collected(as::string mapId, as::string disposId, as::string flagGroupId) {
    as::Context::current()->done();
    dbg::mobj::CollectKey key;
    key.mapId = mapId.c_str();
    key.disposId = disposId.c_str();
    key.flagGroupId = flagGroupId.length() != 0 ? flagGroupId.c_str() : nullptr;
    dbg::mobj::g_CollectedManager->collect(&key);
}

/** Notes the house whose door is open. Does nothing in the release build. */
static void SetHouseDoorId(const as::string& id) {
    as::Context::current()->done();
}

/** Forgets that house. Does nothing in the release build. */
static void ResetHouseDoorId() {
    as::Context::current()->done();
}

/** The id of that house; "" in the release build. */
static as::string GetHouseDoorId() {
    as::string id("");
    as::Context::current()->done();
    return id;
}

/** Loads a debug picture. Does nothing in the release build. */
static void Create(as::string dbgImageName, as::string dbgFilePath) {
    as::Context::current()->done();
}

/** Deletes a debug picture. Does nothing in the release build. */
static void Destroy(as::string dbgImageName) {
    as::Context::current()->done();
}

/** Deletes all debug pictures. Does nothing in the release build. */
static void DestroyAll() {
    as::Context::current()->done();
}

/** Moves a debug picture. Does nothing in the release build. */
static void SetPos(as::string dbgImageName, math::Vec3 pos) {
    as::Context::current()->done();
}

/** Shows a debug picture. Does nothing in the release build. */
static void Show(as::string dbgImageName) {
    as::Context::current()->done();
}

/** Hides a debug picture. Does nothing in the release build. */
static void Hide(as::string dbgImageName) {
    as::Context::current()->done();
}

/** Sets the size of a debug picture. Does nothing in the release build. */
static void SetScale(as::string dbgImageName, f32 scale) {
    as::Context::current()->done();
}

/** Sets how solid a debug picture is. Does nothing in the release build. */
static void SetAlpha(as::string dbgImageName, f32 alpha) {
    as::Context::current()->done();
}

/** Whether the debug menu gives everything; never in the release build. */
static bool IsComplete() {
    return false;
}

/** The Yoshi colour set in the debug menu; 0 in the release build. */
static s32 GetYoshiColor() {
    return 0;
}

/** Gives everything, with a Yoshi of this colour. Does nothing in the release build. */
static void EnableComplete(s32 yoshi_color) {
    as::Context::current()->done();
}

/** Ends EnableComplete. Does nothing in the release build. */
static void DisableComplete() {
    as::Context::current()->done();
}

/** The script API. */
static as::RegisterGlobalFunction s_IsNoEncount("dbg", asFUNCTION(IsNoEncount), "bool IsNoEncount()");
static as::RegisterGlobalFunction s_IsNoDamage("dbg", asFUNCTION(IsNoDamage), "bool IsNoDamage()");
static as::RegisterGlobalFunction s_IsNoEnemyFind("dbg", asFUNCTION(IsNoEnemyFind), "bool IsNoEnemyFind()");
static as::RegisterGlobalFunction s_Line("dbg", asFUNCTION(Line), "void Line(math::Vec3 start, math::Vec3 end, math::Vec4 color)");
static as::RegisterGlobalFunction s_Line2D("dbg", asFUNCTION(Line2D), "void Line2D(math::Vec3 start, math::Vec3 end, math::Vec4 color)");
static as::RegisterGlobalFunction s_ArrowHead("dbg", asFUNCTION(ArrowHead), "bool ArrowHead(math::Vec3 start, math::Vec3 end, math::Vec4 color, f32 scale=1.0f, f32 dir_deg=0.0f)");
static as::RegisterGlobalProperty s_ColorType_Default("dbg::ui", "const as_s32 ColorType_Default", &dbg::ui::ColorType_Default);
static as::RegisterGlobalProperty s_ColorType_Weak("dbg::ui", "const as_s32 ColorType_Weak", &dbg::ui::ColorType_Weak);
static as::RegisterGlobalProperty s_ColorType_WeakYellow("dbg::ui", "const as_s32 ColorType_WeakYellow", &dbg::ui::ColorType_WeakYellow);
static as::RegisterGlobalProperty s_ColorType_Inactive("dbg::ui", "const as_s32 ColorType_Inactive", &dbg::ui::ColorType_Inactive);
static as::RegisterGlobalProperty s_ColorType_Red("dbg::ui", "const as_s32 ColorType_Red", &dbg::ui::ColorType_Red);
static as::RegisterGlobalProperty s_ColorType_Orange("dbg::ui", "const as_s32 ColorType_Orange", &dbg::ui::ColorType_Orange);
static as::RegisterGlobalProperty s_ColorType_Yellow("dbg::ui", "const as_s32 ColorType_Yellow", &dbg::ui::ColorType_Yellow);
static as::RegisterGlobalProperty s_ColorType_Green("dbg::ui", "const as_s32 ColorType_Green", &dbg::ui::ColorType_Green);
static as::RegisterGlobalProperty s_ColorType_Blue("dbg::ui", "const as_s32 ColorType_Blue", &dbg::ui::ColorType_Blue);
static as::RegisterGlobalProperty s_ColorType_Purple("dbg::ui", "const as_s32 ColorType_Purple", &dbg::ui::ColorType_Purple);
static as::RegisterGlobalProperty s_ColorType_Pink("dbg::ui", "const as_s32 ColorType_Pink", &dbg::ui::ColorType_Pink);
static as::RegisterGlobalProperty s_ColorType_DarkGreen("dbg::ui", "const as_s32 ColorType_DarkGreen", &dbg::ui::ColorType_DarkGreen);
static as::RegisterGlobalProperty s_ColorType_num("dbg::ui", "const as_s32 ColorType_num", &dbg::ui::ColorType_num);
static as::RegisterObjectType s_DebugWindow("dbg", "DebugWindow", 0x0, 0x1);
static as::RegisterObjectBehaviour s_DebugWindow_factory("dbg", "DebugWindow", asFUNCTIONPR(dbg::DebugWindow::Create, (), dbg::DebugWindow*), "DebugWindow@ f()", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_DebugWindow_factory2("dbg", "DebugWindow", asFUNCTIONPR(dbg::DebugWindow::Create, (const as::string&), dbg::DebugWindow*), "DebugWindow@ f(const string& window_name)", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_DebugWindow_addref("dbg", "DebugWindow", asMETHOD(dbg::DebugWindow, AddRef), "void f()", asBEHAVE_ADDREF, asCALL_THISCALL);
static as::RegisterObjectBehaviour s_DebugWindow_release("dbg", "DebugWindow", asMETHOD(dbg::DebugWindow, Release), "void f()", asBEHAVE_RELEASE, asCALL_THISCALL);
static as::RegisterGlobalProperty s_ScriptRootWindowID("dbg::DebugWindow", "as_u32 ScriptRootWindowID", &dbg::DebugWindow::ScriptRootWindowID);
static as::RegisterGlobalProperty s_InvalidWindowID("dbg::DebugWindow", "as_u32 InvalidWindowID", &dbg::DebugWindow::InvalidWindowID);
static as::RegisterObjectProperty s_DebugWindow_m_WindowId("dbg", "DebugWindow", "u32 m_WindowId", 0x4);
static as::RegisterObjectProperty s_DebugWindow_m_parent_debug_window("dbg", "DebugWindow", "DebugWindow& m_parent_debug_window", 0x30);
static as::RegisterObjectMethod s_DebugWindow_GetWindowName("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, GetWindowName, () const, as::string), "string GetWindowName() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddButton("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddButton, (const as::string&, asIScriptFunction*, CScriptAny*, dbg::ui::ColorType), void), "void AddButton(const string& button_name, dbg::Callback::Normal ref func, any ref func_arg = null, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddSimpleButton("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddSimpleButton, (const as::string&, asIScriptFunction*, dbg::ui::ColorType), void), "void AddSimpleButton(const string& button_name, dbg::Callback::Simple ref simple_func, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, s32&, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, s32& value, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton2("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, dbg::Callback::GetS32*, dbg::Callback::SetS32*, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, dbg::Callback::GetS32 ref getter, dbg::Callback::SetS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton3("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, dbg::Callback::GetS32*, dbg::Callback::SetConstS32*, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, dbg::Callback::GetS32 ref getter, dbg::Callback::SetConstS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton4("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, dbg::Callback::GetS32*, dbg::Callback::SetPtrS32*, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, dbg::Callback::GetS32 ref getter, dbg::Callback::SetPtrS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton5("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, dbg::Callback::GetS32*, dbg::Callback::SetConstPtrS32*, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, dbg::Callback::GetS32 ref getter, dbg::Callback::SetConstPtrS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton6("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, dbg::Callback::GetConstS32*, dbg::Callback::SetS32*, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, dbg::Callback::GetConstS32 ref getter, dbg::Callback::SetS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton7("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, dbg::Callback::GetConstS32*, dbg::Callback::SetConstS32*, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, dbg::Callback::GetConstS32 ref getter, dbg::Callback::SetConstS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton8("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, dbg::Callback::GetConstS32*, dbg::Callback::SetPtrS32*, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, dbg::Callback::GetConstS32 ref getter, dbg::Callback::SetPtrS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton9("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, dbg::Callback::GetConstS32*, dbg::Callback::SetConstPtrS32*, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, dbg::Callback::GetConstS32 ref getter, dbg::Callback::SetConstPtrS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton10("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, dbg::Callback::GetPtrS32*, dbg::Callback::SetS32*, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::SetS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton11("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, dbg::Callback::GetPtrS32*, dbg::Callback::SetConstS32*, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::SetConstS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton12("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, dbg::Callback::GetPtrS32*, dbg::Callback::SetPtrS32*, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::SetPtrS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton13("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, dbg::Callback::GetPtrS32*, dbg::Callback::SetConstPtrS32*, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::SetConstPtrS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton14("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, dbg::Callback::GetConstPtrS32*, dbg::Callback::SetS32*, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::SetS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton15("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, dbg::Callback::GetConstPtrS32*, dbg::Callback::SetConstS32*, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::SetConstS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton16("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, dbg::Callback::GetConstPtrS32*, dbg::Callback::SetPtrS32*, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::SetPtrS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddRadioButton17("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddRadioButton, (const as::string&, s32, dbg::Callback::GetConstPtrS32*, dbg::Callback::SetConstPtrS32*, dbg::ui::ColorType), void), "void AddRadioButton(const string& button_name, s32 index, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::SetConstPtrS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddLabel("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddLabel, (const as::string&), void), "void AddLabel(const string& button_name)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddLabel2("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddLabel, (const as::string&, dbg::ui::ColorType), void), "void AddLabel(const string& button_name, as_s32 displayColorType)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddLabelEx("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddLabelEx, (const as::string&, nn::util::Color4f, f32), void), "void AddLabelEx(const string& button_name, util::Color4f color=util::Color4f::Gray(), f32 scale = 1.0f)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddSeparator("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddSeparator, (const as::string&), void), "void AddSeparator(const string& path_name = \"\")", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddSeparator2("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddSeparator, (const as::string&, dbg::ui::ColorType), void), "void AddSeparator(const string& path_name, as_s32 displayColorType)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddSeparatorLong("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddSeparatorLong, (const as::string&), void), "void AddSeparatorLong(const string& path_name = \"\")", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddSeparatorLong2("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddSeparatorLong, (const as::string&, dbg::ui::ColorType), void), "void AddSeparatorLong(const string& path_name, as_s32 displayColorType)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddBr("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddBr, (const as::string&), void), "void AddBr(const string& path_name = \"\")", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddBr2("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddBr, (const as::string&, dbg::ui::ColorType), void), "void AddBr(const string& path_name, as_s32 displayColorType)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, bool&, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, bool& value, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch2("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, s32&, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, s32& value, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch3("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, f32&, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, f32& value, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch4("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, math::Vec3&, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, math::Vec3& value, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch5("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, as::string&, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, string& value, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, s32&, s32&, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, s32& value, s32& max_value, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage2("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, s32&, s32&, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, s32& value, s32& max_value, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch6("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetBool*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetBool ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch7("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetConstBool*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetConstBool ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch8("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetPtrBool*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetPtrBool ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch9("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetConstPtrBool*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetConstPtrBool ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch10("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetS32*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetS32 ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch11("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetConstS32*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetConstS32 ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch12("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetPtrS32*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetPtrS32 ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch13("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetConstPtrS32*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetConstPtrS32 ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch14("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetF32*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetF32 ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch15("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetConstF32*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetConstF32 ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch16("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetPtrF32*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetPtrF32 ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch17("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetConstPtrF32*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetConstPtrF32 ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch18("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetVec3*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetVec3 ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch19("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetConstVec3*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetConstVec3 ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch20("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch21("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch22("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetString*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetString ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch23("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetConstString*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetConstString ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch24("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetPtrString*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetPtrString ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddWatch25("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddWatch, (const as::string&, dbg::Callback::GetConstPtrString*, dbg::ui::ColorType), void), "void AddWatch(const string& button_name, dbg::Callback::GetConstPtrString ref getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage3("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, dbg::Callback::GetS32*, dbg::Callback::GetS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, dbg::Callback::GetS32 ref getter, dbg::Callback::GetS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage4("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, dbg::Callback::GetS32*, dbg::Callback::GetConstS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, dbg::Callback::GetS32 ref getter, dbg::Callback::GetConstS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage5("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, dbg::Callback::GetS32*, dbg::Callback::GetPtrS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, dbg::Callback::GetS32 ref getter, dbg::Callback::GetPtrS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage6("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, dbg::Callback::GetS32*, dbg::Callback::GetConstPtrS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, dbg::Callback::GetS32 ref getter, dbg::Callback::GetConstPtrS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage7("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, dbg::Callback::GetConstS32*, dbg::Callback::GetS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, dbg::Callback::GetConstS32 ref getter, dbg::Callback::GetS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage8("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, dbg::Callback::GetConstS32*, dbg::Callback::GetConstS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, dbg::Callback::GetConstS32 ref getter, dbg::Callback::GetConstS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage9("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, dbg::Callback::GetConstS32*, dbg::Callback::GetPtrS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, dbg::Callback::GetConstS32 ref getter, dbg::Callback::GetPtrS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage10("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, dbg::Callback::GetConstS32*, dbg::Callback::GetConstPtrS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, dbg::Callback::GetConstS32 ref getter, dbg::Callback::GetConstPtrS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage11("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, dbg::Callback::GetPtrS32*, dbg::Callback::GetS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::GetS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage12("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, dbg::Callback::GetPtrS32*, dbg::Callback::GetConstS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::GetConstS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage13("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, dbg::Callback::GetPtrS32*, dbg::Callback::GetPtrS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::GetPtrS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage14("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, dbg::Callback::GetPtrS32*, dbg::Callback::GetConstPtrS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::GetConstPtrS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage15("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, dbg::Callback::GetConstPtrS32*, dbg::Callback::GetS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::GetS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage16("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, dbg::Callback::GetConstPtrS32*, dbg::Callback::GetConstS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::GetConstS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage17("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, dbg::Callback::GetConstPtrS32*, dbg::Callback::GetPtrS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::GetPtrS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage18("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, dbg::Callback::GetConstPtrS32*, dbg::Callback::GetConstPtrS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::GetConstPtrS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage19("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, dbg::Callback::GetS32*, dbg::Callback::GetS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, dbg::Callback::GetS32 ref getter, dbg::Callback::GetS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage20("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, dbg::Callback::GetS32*, dbg::Callback::GetConstS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, dbg::Callback::GetS32 ref getter, dbg::Callback::GetConstS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage21("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, dbg::Callback::GetS32*, dbg::Callback::GetPtrS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, dbg::Callback::GetS32 ref getter, dbg::Callback::GetPtrS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage22("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, dbg::Callback::GetS32*, dbg::Callback::GetConstPtrS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, dbg::Callback::GetS32 ref getter, dbg::Callback::GetConstPtrS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage23("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, dbg::Callback::GetConstS32*, dbg::Callback::GetS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, dbg::Callback::GetConstS32 ref getter, dbg::Callback::GetS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage24("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, dbg::Callback::GetConstS32*, dbg::Callback::GetConstS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, dbg::Callback::GetConstS32 ref getter, dbg::Callback::GetConstS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage25("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, dbg::Callback::GetConstS32*, dbg::Callback::GetPtrS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, dbg::Callback::GetConstS32 ref getter, dbg::Callback::GetPtrS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage26("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, dbg::Callback::GetConstS32*, dbg::Callback::GetConstPtrS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, dbg::Callback::GetConstS32 ref getter, dbg::Callback::GetConstPtrS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage27("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, dbg::Callback::GetPtrS32*, dbg::Callback::GetS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::GetS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage28("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, dbg::Callback::GetPtrS32*, dbg::Callback::GetConstS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::GetConstS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage29("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, dbg::Callback::GetPtrS32*, dbg::Callback::GetPtrS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::GetPtrS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage30("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, dbg::Callback::GetPtrS32*, dbg::Callback::GetConstPtrS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::GetConstPtrS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage31("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, dbg::Callback::GetConstPtrS32*, dbg::Callback::GetS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::GetS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage32("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, dbg::Callback::GetConstPtrS32*, dbg::Callback::GetConstS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::GetConstS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage33("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, dbg::Callback::GetConstPtrS32*, dbg::Callback::GetPtrS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::GetPtrS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddUsage34("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddUsage, (const as::string&, const as::string&, dbg::Callback::GetConstPtrS32*, dbg::Callback::GetConstPtrS32*, dbg::ui::ColorType), void), "void AddUsage(const string& button_name, const string& fmt, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::GetConstPtrS32 ref max_getter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, bool&, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, bool& value, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit2("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, s32&, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, s32& value, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit3("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, f32&, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, f32& value, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit4("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, math::Vec3&, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, math::Vec3& value, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit5("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, s32&, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, s32& value, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit6("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, f32&, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, f32& value, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit7("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, math::Vec3&, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, math::Vec3& value, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit8("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetBool*, dbg::Callback::SetBool*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetBool ref getter, dbg::Callback::SetBool ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit9("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetBool*, dbg::Callback::SetConstBool*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetBool ref getter, dbg::Callback::SetConstBool ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit10("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetBool*, dbg::Callback::SetPtrBool*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetBool ref getter, dbg::Callback::SetPtrBool ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit11("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetBool*, dbg::Callback::SetConstPtrBool*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetBool ref getter, dbg::Callback::SetConstPtrBool ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit12("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstBool*, dbg::Callback::SetBool*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstBool ref getter, dbg::Callback::SetBool ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit13("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstBool*, dbg::Callback::SetConstBool*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstBool ref getter, dbg::Callback::SetConstBool ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit14("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstBool*, dbg::Callback::SetPtrBool*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstBool ref getter, dbg::Callback::SetPtrBool ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit15("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstBool*, dbg::Callback::SetConstPtrBool*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstBool ref getter, dbg::Callback::SetConstPtrBool ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit16("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrBool*, dbg::Callback::SetBool*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrBool ref getter, dbg::Callback::SetBool ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit17("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrBool*, dbg::Callback::SetConstBool*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrBool ref getter, dbg::Callback::SetConstBool ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit18("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrBool*, dbg::Callback::SetPtrBool*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrBool ref getter, dbg::Callback::SetPtrBool ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit19("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrBool*, dbg::Callback::SetConstPtrBool*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrBool ref getter, dbg::Callback::SetConstPtrBool ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit20("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrBool*, dbg::Callback::SetBool*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrBool ref getter, dbg::Callback::SetBool ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit21("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrBool*, dbg::Callback::SetConstBool*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrBool ref getter, dbg::Callback::SetConstBool ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit22("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrBool*, dbg::Callback::SetPtrBool*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrBool ref getter, dbg::Callback::SetPtrBool ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit23("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrBool*, dbg::Callback::SetConstPtrBool*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrBool ref getter, dbg::Callback::SetConstPtrBool ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit24("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetS32*, dbg::Callback::SetS32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetS32 ref getter, dbg::Callback::SetS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit25("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetS32*, dbg::Callback::SetConstS32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetS32 ref getter, dbg::Callback::SetConstS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit26("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetS32*, dbg::Callback::SetPtrS32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetS32 ref getter, dbg::Callback::SetPtrS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit27("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetS32*, dbg::Callback::SetConstPtrS32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetS32 ref getter, dbg::Callback::SetConstPtrS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit28("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstS32*, dbg::Callback::SetS32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstS32 ref getter, dbg::Callback::SetS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit29("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstS32*, dbg::Callback::SetConstS32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstS32 ref getter, dbg::Callback::SetConstS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit30("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstS32*, dbg::Callback::SetPtrS32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstS32 ref getter, dbg::Callback::SetPtrS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit31("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstS32*, dbg::Callback::SetConstPtrS32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstS32 ref getter, dbg::Callback::SetConstPtrS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit32("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrS32*, dbg::Callback::SetS32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::SetS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit33("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrS32*, dbg::Callback::SetConstS32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::SetConstS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit34("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrS32*, dbg::Callback::SetPtrS32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::SetPtrS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit35("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrS32*, dbg::Callback::SetConstPtrS32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::SetConstPtrS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit36("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrS32*, dbg::Callback::SetS32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::SetS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit37("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrS32*, dbg::Callback::SetConstS32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::SetConstS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit38("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrS32*, dbg::Callback::SetPtrS32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::SetPtrS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit39("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrS32*, dbg::Callback::SetConstPtrS32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::SetConstPtrS32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit40("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetF32*, dbg::Callback::SetF32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetF32 ref getter, dbg::Callback::SetF32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit41("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetF32*, dbg::Callback::SetConstF32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetF32 ref getter, dbg::Callback::SetConstF32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit42("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetF32*, dbg::Callback::SetPtrF32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetF32 ref getter, dbg::Callback::SetPtrF32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit43("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetF32*, dbg::Callback::SetConstPtrF32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetF32 ref getter, dbg::Callback::SetConstPtrF32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit44("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstF32*, dbg::Callback::SetF32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstF32 ref getter, dbg::Callback::SetF32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit45("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstF32*, dbg::Callback::SetConstF32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstF32 ref getter, dbg::Callback::SetConstF32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit46("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstF32*, dbg::Callback::SetPtrF32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstF32 ref getter, dbg::Callback::SetPtrF32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit47("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstF32*, dbg::Callback::SetConstPtrF32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstF32 ref getter, dbg::Callback::SetConstPtrF32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit48("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrF32*, dbg::Callback::SetF32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrF32 ref getter, dbg::Callback::SetF32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit49("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrF32*, dbg::Callback::SetConstF32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrF32 ref getter, dbg::Callback::SetConstF32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit50("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrF32*, dbg::Callback::SetPtrF32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrF32 ref getter, dbg::Callback::SetPtrF32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit51("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrF32*, dbg::Callback::SetConstPtrF32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrF32 ref getter, dbg::Callback::SetConstPtrF32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit52("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrF32*, dbg::Callback::SetF32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrF32 ref getter, dbg::Callback::SetF32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit53("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrF32*, dbg::Callback::SetConstF32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrF32 ref getter, dbg::Callback::SetConstF32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit54("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrF32*, dbg::Callback::SetPtrF32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrF32 ref getter, dbg::Callback::SetPtrF32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit55("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrF32*, dbg::Callback::SetConstPtrF32*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrF32 ref getter, dbg::Callback::SetConstPtrF32 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit56("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetVec3*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetVec3 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit57("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetConstVec3*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit58("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetPtrVec3*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit59("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetConstPtrVec3*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit60("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetVec3*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetVec3 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit61("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetConstVec3*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit62("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetPtrVec3*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit63("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetConstPtrVec3*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit64("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetVec3*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetVec3 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit65("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetConstVec3*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit66("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetPtrVec3*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit67("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetConstPtrVec3*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit68("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetVec3*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetVec3 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit69("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetConstVec3*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit70("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetPtrVec3*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit71("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetConstPtrVec3*, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit72("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetS32*, dbg::Callback::SetS32*, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetS32 ref getter, dbg::Callback::SetS32 ref setter, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit73("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetS32*, dbg::Callback::SetConstS32*, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetS32 ref getter, dbg::Callback::SetConstS32 ref setter, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit74("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetS32*, dbg::Callback::SetPtrS32*, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetS32 ref getter, dbg::Callback::SetPtrS32 ref setter, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit75("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetS32*, dbg::Callback::SetConstPtrS32*, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetS32 ref getter, dbg::Callback::SetConstPtrS32 ref setter, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit76("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstS32*, dbg::Callback::SetS32*, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstS32 ref getter, dbg::Callback::SetS32 ref setter, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit77("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstS32*, dbg::Callback::SetConstS32*, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstS32 ref getter, dbg::Callback::SetConstS32 ref setter, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit78("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstS32*, dbg::Callback::SetPtrS32*, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstS32 ref getter, dbg::Callback::SetPtrS32 ref setter, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit79("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstS32*, dbg::Callback::SetConstPtrS32*, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstS32 ref getter, dbg::Callback::SetConstPtrS32 ref setter, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit80("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrS32*, dbg::Callback::SetS32*, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::SetS32 ref setter, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit81("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrS32*, dbg::Callback::SetConstS32*, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::SetConstS32 ref setter, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit82("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrS32*, dbg::Callback::SetPtrS32*, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::SetPtrS32 ref setter, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit83("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrS32*, dbg::Callback::SetConstPtrS32*, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrS32 ref getter, dbg::Callback::SetConstPtrS32 ref setter, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit84("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrS32*, dbg::Callback::SetS32*, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::SetS32 ref setter, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit85("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrS32*, dbg::Callback::SetConstS32*, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::SetConstS32 ref setter, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit86("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrS32*, dbg::Callback::SetPtrS32*, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::SetPtrS32 ref setter, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit87("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrS32*, dbg::Callback::SetConstPtrS32*, s32, s32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrS32 ref getter, dbg::Callback::SetConstPtrS32 ref setter, s32 min, s32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit88("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetF32*, dbg::Callback::SetF32*, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetF32 ref getter, dbg::Callback::SetF32 ref setter, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit89("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetF32*, dbg::Callback::SetConstF32*, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetF32 ref getter, dbg::Callback::SetConstF32 ref setter, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit90("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetF32*, dbg::Callback::SetPtrF32*, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetF32 ref getter, dbg::Callback::SetPtrF32 ref setter, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit91("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetF32*, dbg::Callback::SetConstPtrF32*, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetF32 ref getter, dbg::Callback::SetConstPtrF32 ref setter, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit92("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstF32*, dbg::Callback::SetF32*, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstF32 ref getter, dbg::Callback::SetF32 ref setter, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit93("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstF32*, dbg::Callback::SetConstF32*, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstF32 ref getter, dbg::Callback::SetConstF32 ref setter, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit94("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstF32*, dbg::Callback::SetPtrF32*, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstF32 ref getter, dbg::Callback::SetPtrF32 ref setter, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit95("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstF32*, dbg::Callback::SetConstPtrF32*, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstF32 ref getter, dbg::Callback::SetConstPtrF32 ref setter, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit96("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrF32*, dbg::Callback::SetF32*, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrF32 ref getter, dbg::Callback::SetF32 ref setter, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit97("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrF32*, dbg::Callback::SetConstF32*, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrF32 ref getter, dbg::Callback::SetConstF32 ref setter, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit98("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrF32*, dbg::Callback::SetPtrF32*, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrF32 ref getter, dbg::Callback::SetPtrF32 ref setter, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit99("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrF32*, dbg::Callback::SetConstPtrF32*, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrF32 ref getter, dbg::Callback::SetConstPtrF32 ref setter, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit100("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrF32*, dbg::Callback::SetF32*, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrF32 ref getter, dbg::Callback::SetF32 ref setter, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit101("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrF32*, dbg::Callback::SetConstF32*, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrF32 ref getter, dbg::Callback::SetConstF32 ref setter, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit102("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrF32*, dbg::Callback::SetPtrF32*, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrF32 ref getter, dbg::Callback::SetPtrF32 ref setter, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit103("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrF32*, dbg::Callback::SetConstPtrF32*, f32, f32, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrF32 ref getter, dbg::Callback::SetConstPtrF32 ref setter, f32 min, f32 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit104("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetVec3*, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetVec3 ref setter, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit105("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetConstVec3*, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit106("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetPtrVec3*, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit107("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetConstPtrVec3*, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit108("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetVec3*, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetVec3 ref setter, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit109("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetConstVec3*, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit110("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetPtrVec3*, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit111("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetConstPtrVec3*, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit112("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetVec3*, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetVec3 ref setter, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit113("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetConstVec3*, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit114("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetPtrVec3*, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit115("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetConstPtrVec3*, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit116("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetVec3*, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetVec3 ref setter, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit117("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetConstVec3*, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit118("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetPtrVec3*, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddEdit119("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetConstPtrVec3*, math::Vec3, math::Vec3, dbg::ui::ColorType), void), "void AddEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, math::Vec3 min, math::Vec3 max, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, math::Vec3&, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, math::Vec3& value, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit2("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, math::Vec3&, bool&), void), "void AddFColorEdit(const string& button_name, math::Vec3& value, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit3("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, math::Vec3&, dbg::ui::ColorType, asIScriptFunction*), void), "void AddFColorEdit(const string& button_name, math::Vec3& value, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit4("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, math::Vec3&, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, math::Vec3& value, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit5("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetVec3*, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetVec3 ref setter, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit6("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetVec3*, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetVec3 ref setter, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit7("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetConstVec3*, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit8("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetConstVec3*, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit9("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetPtrVec3*, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit10("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetPtrVec3*, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit11("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetConstPtrVec3*, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit12("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetConstPtrVec3*, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit13("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetVec3*, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetVec3 ref setter, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit14("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetVec3*, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetVec3 ref setter, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit15("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetConstVec3*, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit16("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetConstVec3*, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit17("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetPtrVec3*, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit18("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetPtrVec3*, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit19("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetConstPtrVec3*, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit20("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetConstPtrVec3*, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit21("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetVec3*, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetVec3 ref setter, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit22("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetVec3*, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetVec3 ref setter, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit23("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetConstVec3*, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit24("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetConstVec3*, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit25("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetPtrVec3*, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit26("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetPtrVec3*, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit27("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetConstPtrVec3*, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit28("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetConstPtrVec3*, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit29("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetVec3*, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetVec3 ref setter, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit30("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetVec3*, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetVec3 ref setter, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit31("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetConstVec3*, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit32("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetConstVec3*, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit33("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetPtrVec3*, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit34("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetPtrVec3*, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit35("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetConstPtrVec3*, dbg::ui::ColorType, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, as_s32 displayColorType, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit36("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetConstPtrVec3*, bool&), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, bool& is_editable)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit37("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetVec3*, dbg::ui::ColorType, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetVec3 ref setter, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit38("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetVec3*, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetVec3 ref setter, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit39("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetConstVec3*, dbg::ui::ColorType, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit40("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetConstVec3*, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit41("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetPtrVec3*, dbg::ui::ColorType, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit42("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetPtrVec3*, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit43("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetConstPtrVec3*, dbg::ui::ColorType, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit44("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetVec3*, dbg::Callback::SetConstPtrVec3*, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit45("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetVec3*, dbg::ui::ColorType, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetVec3 ref setter, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit46("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetVec3*, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetVec3 ref setter, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit47("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetConstVec3*, dbg::ui::ColorType, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit48("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetConstVec3*, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit49("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetPtrVec3*, dbg::ui::ColorType, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit50("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetPtrVec3*, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit51("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetConstPtrVec3*, dbg::ui::ColorType, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit52("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstVec3*, dbg::Callback::SetConstPtrVec3*, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit53("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetVec3*, dbg::ui::ColorType, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetVec3 ref setter, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit54("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetVec3*, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetVec3 ref setter, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit55("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetConstVec3*, dbg::ui::ColorType, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit56("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetConstVec3*, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit57("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetPtrVec3*, dbg::ui::ColorType, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit58("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetPtrVec3*, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit59("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetConstPtrVec3*, dbg::ui::ColorType, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit60("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetPtrVec3*, dbg::Callback::SetConstPtrVec3*, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetPtrVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit61("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetVec3*, dbg::ui::ColorType, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetVec3 ref setter, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit62("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetVec3*, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetVec3 ref setter, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit63("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetConstVec3*, dbg::ui::ColorType, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit64("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetConstVec3*, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetConstVec3 ref setter, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit65("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetPtrVec3*, dbg::ui::ColorType, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit66("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetPtrVec3*, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetPtrVec3 ref setter, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit67("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetConstPtrVec3*, dbg::ui::ColorType, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, as_s32 displayColorType, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddFColorEdit68("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddFColorEdit, (const as::string&, dbg::Callback::GetConstPtrVec3*, dbg::Callback::SetConstPtrVec3*, dbg::Callback::GetBool*), void), "void AddFColorEdit(const string& button_name, dbg::Callback::GetConstPtrVec3 ref getter, dbg::Callback::SetConstPtrVec3 ref setter, dbg::Callback::GetBool ref editableChecker = null)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_AddChildWindow("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, AddChildWindow, (const as::string&, asIScriptFunction*, CScriptAny*, asIScriptFunction*, dbg::ui::ColorType), u32), "as_u32 AddChildWindow(const string& window_name, dbg::Callback::Normal ref func, any ref func_arg = null, dbg::Callback::Normal ref destructor_callback = null, as_s32 displayColorType = dbg::ui::ColorType_num)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_DeleteWindow("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, DeleteWindow, (), void), "void DeleteWindow()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_IsCreateWindow("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, IsCreateWindow, (), bool), "bool IsCreateWindow()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_GetFullPath("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, GetFullPath, () const, as::string), "string GetFullPath() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_GetButtonPath("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, GetButtonPath, (const as::string&) const, as::string), "string GetButtonPath(const string& button_name) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_GenerateWindowID("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, GenerateWindowID, (), u32), "u32 GenerateWindowID()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DebugWindow_IsScriptRoot("dbg", "DebugWindow", asMETHODPR(dbg::DebugWindow, IsScriptRoot, () const, bool), "bool IsScriptRoot() const", asCALL_THISCALL);
static as::RegisterFuncdef s_GetBool("dbg::Callback", "bool GetBool()");
static as::RegisterFuncdef s_GetConstBool("dbg::Callback", "const bool GetConstBool()");
static as::RegisterFuncdef s_GetPtrBool("dbg::Callback", "bool &GetPtrBool()");
static as::RegisterFuncdef s_GetConstPtrBool("dbg::Callback", "const bool &GetConstPtrBool()");
static as::RegisterFuncdef s_GetS32("dbg::Callback", "as_s32 GetS32()");
static as::RegisterFuncdef s_GetConstS32("dbg::Callback", "const as_s32 GetConstS32()");
static as::RegisterFuncdef s_GetPtrS32("dbg::Callback", "as_s32 &GetPtrS32()");
static as::RegisterFuncdef s_GetConstPtrS32("dbg::Callback", "const as_s32 &GetConstPtrS32()");
static as::RegisterFuncdef s_GetF32("dbg::Callback", "as_f32 GetF32()");
static as::RegisterFuncdef s_GetConstF32("dbg::Callback", "const as_f32 GetConstF32()");
static as::RegisterFuncdef s_GetPtrF32("dbg::Callback", "as_f32 &GetPtrF32()");
static as::RegisterFuncdef s_GetConstPtrF32("dbg::Callback", "const as_f32 &GetConstPtrF32()");
static as::RegisterFuncdef s_GetVec3("dbg::Callback", "math::Vec3 GetVec3()");
static as::RegisterFuncdef s_GetConstVec3("dbg::Callback", "const math::Vec3 GetConstVec3()");
static as::RegisterFuncdef s_GetPtrVec3("dbg::Callback", "math::Vec3 &GetPtrVec3()");
static as::RegisterFuncdef s_GetConstPtrVec3("dbg::Callback", "const math::Vec3 &GetConstPtrVec3()");
static as::RegisterFuncdef s_GetString("dbg::Callback", "string GetString()");
static as::RegisterFuncdef s_GetConstString("dbg::Callback", "const string GetConstString()");
static as::RegisterFuncdef s_GetPtrString("dbg::Callback", "string &GetPtrString()");
static as::RegisterFuncdef s_GetConstPtrString("dbg::Callback", "const string &GetConstPtrString()");
static as::RegisterFuncdef s_SetBool("dbg::Callback", "void SetBool(bool value)");
static as::RegisterFuncdef s_SetConstBool("dbg::Callback", "void SetConstBool(const bool value)");
static as::RegisterFuncdef s_SetPtrBool("dbg::Callback", "void SetPtrBool(bool &value)");
static as::RegisterFuncdef s_SetConstPtrBool("dbg::Callback", "void SetConstPtrBool(const bool &value)");
static as::RegisterFuncdef s_SetS32("dbg::Callback", "void SetS32(as_s32 value)");
static as::RegisterFuncdef s_SetConstS32("dbg::Callback", "void SetConstS32(const as_s32 value)");
static as::RegisterFuncdef s_SetPtrS32("dbg::Callback", "void SetPtrS32(as_s32 &value)");
static as::RegisterFuncdef s_SetConstPtrS32("dbg::Callback", "void SetConstPtrS32(const as_s32 &value)");
static as::RegisterFuncdef s_SetF32("dbg::Callback", "void SetF32(as_f32 value)");
static as::RegisterFuncdef s_SetConstF32("dbg::Callback", "void SetConstF32(const as_f32 value)");
static as::RegisterFuncdef s_SetPtrF32("dbg::Callback", "void SetPtrF32(as_f32 &value)");
static as::RegisterFuncdef s_SetConstPtrF32("dbg::Callback", "void SetConstPtrF32(const as_f32 &value)");
static as::RegisterFuncdef s_SetVec3("dbg::Callback", "void SetVec3(math::Vec3 value)");
static as::RegisterFuncdef s_SetConstVec3("dbg::Callback", "void SetConstVec3(const math::Vec3 value)");
static as::RegisterFuncdef s_SetPtrVec3("dbg::Callback", "void SetPtrVec3(math::Vec3 &value)");
static as::RegisterFuncdef s_SetConstPtrVec3("dbg::Callback", "void SetConstPtrVec3(const math::Vec3 &value)");
static as::RegisterFuncdef s_Normal("dbg::Callback", "void Normal(DebugWindow& debug_window, any ref func_arg = null)");
static as::RegisterFuncdef s_Simple("dbg::Callback", "void Simple()");
static as::RegisterGlobalFunction s_EntryWindow("dbg", asFUNCTION(EntryWindow), "void EntryWindow(dbg::Callback::Normal ref func, any ref func_arg = null)");
static as::RegisterGlobalFunction s_EntryButton("dbg", asFUNCTION(EntryButton), "void EntryButton(const string& button_name, dbg::Callback::Normal ref func, any ref func_arg = null, as_s32 displayColorType = dbg::ui::ColorType_num)");
static as::RegisterGlobalFunction s_EntrySimpleButton("dbg", asFUNCTION(EntrySimpleButton), "void EntrySimpleButton(const string& button_name, dbg::Callback::Simple ref simple_func, as_s32 displayColorType = dbg::ui::ColorType_num)");
static as::RegisterGlobalFunction s_IsShowSystemRootMenu("dbg", asFUNCTION(IsShowSystemRootMenu), "bool IsShowSystemRootMenu()");
static as::RegisterGlobalFunction s_ShowSystemRootMenu("dbg", asFUNCTION(ShowSystemRootMenu), "void ShowSystemRootMenu()");
static as::RegisterGlobalFunction s_HideSystemRootMenu("dbg", asFUNCTION(HideSystemRootMenu), "void HideSystemRootMenu()");
static as::RegisterGlobalFunction s_SetChapter("dbg::Skip", asFUNCTION(SetChapter), "void SetChapter()");
static as::RegisterGlobalFunction s_IsSkip("dbg::Skip", asFUNCTION(IsSkip), "bool IsSkip()");
static as::RegisterGlobalFunction s_IsForceEnableEvtSkip("dbg::EvtSkip", asFUNCTION(IsForceEnableEvtSkip), "bool IsForceEnableEvtSkip()");
static as::RegisterGlobalProperty s_SpotMode_Normal("dbg::Spot", "const as_s32 SpotMode_Normal", &dbg::Spot::SpotMode_Normal);
static as::RegisterGlobalProperty s_SpotMode_Connect("dbg::Spot", "const as_s32 SpotMode_Connect", &dbg::Spot::SpotMode_Connect);
static as::RegisterGlobalFunction s_Initialize("dbg::Spot", asFUNCTION(Initialize), "void Initialize()");
static as::RegisterGlobalFunction s_SetPos("dbg::Spot", asFUNCTIONPR(SetPos, (math::Vec3), bool), "bool SetPos(math::Vec3 pos)");
static as::RegisterGlobalFunction s_SetPos2("dbg::Spot", asFUNCTIONPR(SetPos, (const CScriptArray&, s32, s32), bool), "bool SetPos(const array<math::Vec3>& pos_array, as_s32 pos = 0, as_s32 n = -1)");
static as::RegisterGlobalFunction s_ClearAllPos("dbg::Spot", asFUNCTION(ClearAllPos), "void ClearAllPos()");
static as::RegisterGlobalFunction s_SetMode("dbg::Spot", asFUNCTION(SetMode), "void SetMode(as_s32 spot_mode)");
static as::RegisterGlobalFunction s_GetMode("dbg::Spot", asFUNCTION(GetMode), "as_s32 GetMode()");
static as::RegisterGlobalFunction s_IsButtonA("dbg::hid", asFUNCTION(IsButtonA), "bool IsButtonA()");
static as::RegisterGlobalFunction s_IsRepeatA("dbg::hid", asFUNCTION(IsRepeatA), "bool IsRepeatA()");
static as::RegisterGlobalFunction s_IsTrigA("dbg::hid", asFUNCTION(IsTrigA), "bool IsTrigA()");
static as::RegisterGlobalFunction s_IsReleaseA("dbg::hid", asFUNCTION(IsReleaseA), "bool IsReleaseA()");
static as::RegisterGlobalFunction s_IsButtonB("dbg::hid", asFUNCTION(IsButtonB), "bool IsButtonB()");
static as::RegisterGlobalFunction s_IsRepeatB("dbg::hid", asFUNCTION(IsRepeatB), "bool IsRepeatB()");
static as::RegisterGlobalFunction s_IsTrigB("dbg::hid", asFUNCTION(IsTrigB), "bool IsTrigB()");
static as::RegisterGlobalFunction s_IsReleaseB("dbg::hid", asFUNCTION(IsReleaseB), "bool IsReleaseB()");
static as::RegisterGlobalFunction s_IsButtonX("dbg::hid", asFUNCTION(IsButtonX), "bool IsButtonX()");
static as::RegisterGlobalFunction s_IsRepeatX("dbg::hid", asFUNCTION(IsRepeatX), "bool IsRepeatX()");
static as::RegisterGlobalFunction s_IsTrigX("dbg::hid", asFUNCTION(IsTrigX), "bool IsTrigX()");
static as::RegisterGlobalFunction s_IsReleaseX("dbg::hid", asFUNCTION(IsReleaseX), "bool IsReleaseX()");
static as::RegisterGlobalFunction s_IsButtonY("dbg::hid", asFUNCTION(IsButtonY), "bool IsButtonY()");
static as::RegisterGlobalFunction s_IsRepeatY("dbg::hid", asFUNCTION(IsRepeatY), "bool IsRepeatY()");
static as::RegisterGlobalFunction s_IsTrigY("dbg::hid", asFUNCTION(IsTrigY), "bool IsTrigY()");
static as::RegisterGlobalFunction s_IsReleaseY("dbg::hid", asFUNCTION(IsReleaseY), "bool IsReleaseY()");
static as::RegisterGlobalFunction s_IsButtonZL("dbg::hid", asFUNCTION(IsButtonZL), "bool IsButtonZL()");
static as::RegisterGlobalFunction s_IsRepeatZL("dbg::hid", asFUNCTION(IsRepeatZL), "bool IsRepeatZL()");
static as::RegisterGlobalFunction s_IsTrigZL("dbg::hid", asFUNCTION(IsTrigZL), "bool IsTrigZL()");
static as::RegisterGlobalFunction s_IsReleaseZL("dbg::hid", asFUNCTION(IsReleaseZL), "bool IsReleaseZL()");
static as::RegisterGlobalFunction s_IsButtonZR("dbg::hid", asFUNCTION(IsButtonZR), "bool IsButtonZR()");
static as::RegisterGlobalFunction s_IsRepeatZR("dbg::hid", asFUNCTION(IsRepeatZR), "bool IsRepeatZR()");
static as::RegisterGlobalFunction s_IsTrigZR("dbg::hid", asFUNCTION(IsTrigZR), "bool IsTrigZR()");
static as::RegisterGlobalFunction s_IsReleaseZR("dbg::hid", asFUNCTION(IsReleaseZR), "bool IsReleaseZR()");
static as::RegisterGlobalFunction s_IsButtonL("dbg::hid", asFUNCTION(IsButtonL), "bool IsButtonL()");
static as::RegisterGlobalFunction s_IsRepeatL("dbg::hid", asFUNCTION(IsRepeatL), "bool IsRepeatL()");
static as::RegisterGlobalFunction s_IsTrigL("dbg::hid", asFUNCTION(IsTrigL), "bool IsTrigL()");
static as::RegisterGlobalFunction s_IsReleaseL("dbg::hid", asFUNCTION(IsReleaseL), "bool IsReleaseL()");
static as::RegisterGlobalFunction s_IsButtonR("dbg::hid", asFUNCTION(IsButtonR), "bool IsButtonR()");
static as::RegisterGlobalFunction s_IsRepeatR("dbg::hid", asFUNCTION(IsRepeatR), "bool IsRepeatR()");
static as::RegisterGlobalFunction s_IsTrigR("dbg::hid", asFUNCTION(IsTrigR), "bool IsTrigR()");
static as::RegisterGlobalFunction s_IsReleaseR("dbg::hid", asFUNCTION(IsReleaseR), "bool IsReleaseR()");
static as::RegisterGlobalFunction s_IsButtonUp("dbg::hid", asFUNCTION(IsButtonUp), "bool IsButtonUp()");
static as::RegisterGlobalFunction s_IsRepeatUp("dbg::hid", asFUNCTION(IsRepeatUp), "bool IsRepeatUp()");
static as::RegisterGlobalFunction s_IsTrigUp("dbg::hid", asFUNCTION(IsTrigUp), "bool IsTrigUp()");
static as::RegisterGlobalFunction s_IsReleaseUp("dbg::hid", asFUNCTION(IsReleaseUp), "bool IsReleaseUp()");
static as::RegisterGlobalFunction s_IsButtonDown("dbg::hid", asFUNCTION(IsButtonDown), "bool IsButtonDown()");
static as::RegisterGlobalFunction s_IsRepeatDown("dbg::hid", asFUNCTION(IsRepeatDown), "bool IsRepeatDown()");
static as::RegisterGlobalFunction s_IsTrigDown("dbg::hid", asFUNCTION(IsTrigDown), "bool IsTrigDown()");
static as::RegisterGlobalFunction s_IsReleaseDown("dbg::hid", asFUNCTION(IsReleaseDown), "bool IsReleaseDown()");
static as::RegisterGlobalFunction s_IsButtonLeft("dbg::hid", asFUNCTION(IsButtonLeft), "bool IsButtonLeft()");
static as::RegisterGlobalFunction s_IsRepeatLeft("dbg::hid", asFUNCTION(IsRepeatLeft), "bool IsRepeatLeft()");
static as::RegisterGlobalFunction s_IsTrigLeft("dbg::hid", asFUNCTION(IsTrigLeft), "bool IsTrigLeft()");
static as::RegisterGlobalFunction s_IsReleaseLeft("dbg::hid", asFUNCTION(IsReleaseLeft), "bool IsReleaseLeft()");
static as::RegisterGlobalFunction s_IsButtonRight("dbg::hid", asFUNCTION(IsButtonRight), "bool IsButtonRight()");
static as::RegisterGlobalFunction s_IsRepeatRight("dbg::hid", asFUNCTION(IsRepeatRight), "bool IsRepeatRight()");
static as::RegisterGlobalFunction s_IsTrigRight("dbg::hid", asFUNCTION(IsTrigRight), "bool IsTrigRight()");
static as::RegisterGlobalFunction s_IsReleaseRight("dbg::hid", asFUNCTION(IsReleaseRight), "bool IsReleaseRight()");
static as::RegisterGlobalFunction s_IsButtonLsUp("dbg::hid", asFUNCTION(IsButtonLsUp), "bool IsButtonLsUp()");
static as::RegisterGlobalFunction s_IsRepeatLsUp("dbg::hid", asFUNCTION(IsRepeatLsUp), "bool IsRepeatLsUp()");
static as::RegisterGlobalFunction s_IsTrigLsUp("dbg::hid", asFUNCTION(IsTrigLsUp), "bool IsTrigLsUp()");
static as::RegisterGlobalFunction s_IsReleaseLsUp("dbg::hid", asFUNCTION(IsReleaseLsUp), "bool IsReleaseLsUp()");
static as::RegisterGlobalFunction s_IsButtonLsDown("dbg::hid", asFUNCTION(IsButtonLsDown), "bool IsButtonLsDown()");
static as::RegisterGlobalFunction s_IsRepeatLsDown("dbg::hid", asFUNCTION(IsRepeatLsDown), "bool IsRepeatLsDown()");
static as::RegisterGlobalFunction s_IsTrigLsDown("dbg::hid", asFUNCTION(IsTrigLsDown), "bool IsTrigLsDown()");
static as::RegisterGlobalFunction s_IsReleaseLsDown("dbg::hid", asFUNCTION(IsReleaseLsDown), "bool IsReleaseLsDown()");
static as::RegisterGlobalFunction s_IsButtonLsLeft("dbg::hid", asFUNCTION(IsButtonLsLeft), "bool IsButtonLsLeft()");
static as::RegisterGlobalFunction s_IsRepeatLsLeft("dbg::hid", asFUNCTION(IsRepeatLsLeft), "bool IsRepeatLsLeft()");
static as::RegisterGlobalFunction s_IsTrigLsLeft("dbg::hid", asFUNCTION(IsTrigLsLeft), "bool IsTrigLsLeft()");
static as::RegisterGlobalFunction s_IsReleaseLsLeft("dbg::hid", asFUNCTION(IsReleaseLsLeft), "bool IsReleaseLsLeft()");
static as::RegisterGlobalFunction s_IsButtonLsRight("dbg::hid", asFUNCTION(IsButtonLsRight), "bool IsButtonLsRight()");
static as::RegisterGlobalFunction s_IsRepeatLsRight("dbg::hid", asFUNCTION(IsRepeatLsRight), "bool IsRepeatLsRight()");
static as::RegisterGlobalFunction s_IsTrigLsRight("dbg::hid", asFUNCTION(IsTrigLsRight), "bool IsTrigLsRight()");
static as::RegisterGlobalFunction s_IsReleaseLsRight("dbg::hid", asFUNCTION(IsReleaseLsRight), "bool IsReleaseLsRight()");
static as::RegisterGlobalFunction s_IsButtonRsUp("dbg::hid", asFUNCTION(IsButtonRsUp), "bool IsButtonRsUp()");
static as::RegisterGlobalFunction s_IsRepeatRsUp("dbg::hid", asFUNCTION(IsRepeatRsUp), "bool IsRepeatRsUp()");
static as::RegisterGlobalFunction s_IsTrigRsUp("dbg::hid", asFUNCTION(IsTrigRsUp), "bool IsTrigRsUp()");
static as::RegisterGlobalFunction s_IsReleaseRsUp("dbg::hid", asFUNCTION(IsReleaseRsUp), "bool IsReleaseRsUp()");
static as::RegisterGlobalFunction s_IsButtonRsDown("dbg::hid", asFUNCTION(IsButtonRsDown), "bool IsButtonRsDown()");
static as::RegisterGlobalFunction s_IsRepeatRsDown("dbg::hid", asFUNCTION(IsRepeatRsDown), "bool IsRepeatRsDown()");
static as::RegisterGlobalFunction s_IsTrigRsDown("dbg::hid", asFUNCTION(IsTrigRsDown), "bool IsTrigRsDown()");
static as::RegisterGlobalFunction s_IsReleaseRsDown("dbg::hid", asFUNCTION(IsReleaseRsDown), "bool IsReleaseRsDown()");
static as::RegisterGlobalFunction s_IsButtonRsLeft("dbg::hid", asFUNCTION(IsButtonRsLeft), "bool IsButtonRsLeft()");
static as::RegisterGlobalFunction s_IsRepeatRsLeft("dbg::hid", asFUNCTION(IsRepeatRsLeft), "bool IsRepeatRsLeft()");
static as::RegisterGlobalFunction s_IsTrigRsLeft("dbg::hid", asFUNCTION(IsTrigRsLeft), "bool IsTrigRsLeft()");
static as::RegisterGlobalFunction s_IsReleaseRsLeft("dbg::hid", asFUNCTION(IsReleaseRsLeft), "bool IsReleaseRsLeft()");
static as::RegisterGlobalFunction s_IsButtonRsRight("dbg::hid", asFUNCTION(IsButtonRsRight), "bool IsButtonRsRight()");
static as::RegisterGlobalFunction s_IsRepeatRsRight("dbg::hid", asFUNCTION(IsRepeatRsRight), "bool IsRepeatRsRight()");
static as::RegisterGlobalFunction s_IsTrigRsRight("dbg::hid", asFUNCTION(IsTrigRsRight), "bool IsTrigRsRight()");
static as::RegisterGlobalFunction s_IsReleaseRsRight("dbg::hid", asFUNCTION(IsReleaseRsRight), "bool IsReleaseRsRight()");
static as::RegisterObjectType s_Graph("dbg", "Graph", 0x0, 0x1);
static as::RegisterObjectBehaviour s_Graph_factory("dbg", "Graph", asFUNCTIONPR(dbg::Graph::Create, (), dbg::Graph*), "Graph@ f()", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_Graph_addref("dbg", "Graph", asMETHOD(dbg::Graph, AddRef), "void f()", asBEHAVE_ADDREF, asCALL_THISCALL);
static as::RegisterObjectBehaviour s_Graph_release("dbg", "Graph", asMETHOD(dbg::Graph, Release), "void f()", asBEHAVE_RELEASE, asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_Initialize("dbg", "Graph", asMETHODPR(dbg::Graph, Initialize, (), void), "void Initialize(void)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_DispOn("dbg", "Graph", asMETHODPR(dbg::Graph, DispOn, (), void), "void DispOn(void)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_DispOff("dbg", "Graph", asMETHODPR(dbg::Graph, DispOff, (), void), "void DispOff(void)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_IsDisp("dbg", "Graph", asMETHODPR(dbg::Graph, IsDisp, (), bool), "bool IsDisp(void)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_ClearTitle("dbg", "Graph", asMETHODPR(dbg::Graph, ClearTitle, (), void), "void ClearTitle(void)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_SetTitle("dbg", "Graph", asMETHODPR(dbg::Graph, SetTitle, (as::string), void), "void SetTitle(string title_name)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_ClearTimeName("dbg", "Graph", asMETHODPR(dbg::Graph, ClearTimeName, (), void), "void ClearTimeName(void)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_SetTimeName("dbg", "Graph", asMETHODPR(dbg::Graph, SetTimeName, (as::string), void), "void SetTimeName(string time_name)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_ClearLevelName("dbg", "Graph", asMETHODPR(dbg::Graph, ClearLevelName, (), void), "void ClearLevelName(void)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_SetLevelName("dbg", "Graph", asMETHODPR(dbg::Graph, SetLevelName, (as::string), void), "void SetLevelName(string level_name)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_SetGraphOutline("dbg", "Graph", asMETHODPR(dbg::Graph, SetGraphOutline, (f32, f32, f32, f32), void), "void SetGraphOutline(const float x, const float y, const float width, const float height)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_SetTimeScaleMarks("dbg", "Graph", asMETHODPR(dbg::Graph, SetTimeScaleMarks, (f32, s32, s32), void), "void SetTimeScaleMarks(const float time_tick, const int time_tick_divide = 1, const int time_after_decimal_point = 0)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_SetLevelScaleMarks("dbg", "Graph", asMETHODPR(dbg::Graph, SetLevelScaleMarks, (f32, s32, s32), void), "void SetLevelScaleMarks(const float level_tick, const int level_tick_divide = 1, const int level_after_decimal_point = 0)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_SetLineColor("dbg", "Graph", asMETHODPR(dbg::Graph, SetLineColor, (nn::util::Color4f), void), "void SetLineColor(const util::Color4f line_color)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_SetTitleColor("dbg", "Graph", asMETHODPR(dbg::Graph, SetTitleColor, (nn::util::Color4f), void), "void SetTitleColor(const util::Color4f line_color)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_SetTimeColor("dbg", "Graph", asMETHODPR(dbg::Graph, SetTimeColor, (nn::util::Color4f), void), "void SetTimeColor(const util::Color4f line_color)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_SetLevelColor("dbg", "Graph", asMETHODPR(dbg::Graph, SetLevelColor, (nn::util::Color4f), void), "void SetLevelColor(const util::Color4f line_color)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_ClearAllPoint("dbg", "Graph", asMETHODPR(dbg::Graph, ClearAllPoint, (), void), "void ClearAllPoint(void)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_AddPoint("dbg", "Graph", asMETHODPR(dbg::Graph, AddPoint, (f32, f32), void), "void AddPoint(const float time, const float level)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_SetTimeLimit("dbg", "Graph", asMETHODPR(dbg::Graph, SetTimeLimit, (f32, f32), void), "void SetTimeLimit(const float time_start, const float time_end)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Graph_SetLevelLimit("dbg", "Graph", asMETHODPR(dbg::Graph, SetLevelLimit, (f32, f32), void), "void SetLevelLimit(const float level_start, const float level_end)", asCALL_THISCALL);
static as::RegisterGlobalFunction s_PressButtonA("dbg", asFUNCTIONPR(PressButtonA, (), void), "void PressButtonA()");
static as::RegisterGlobalFunction s_PressButtonA2("dbg", asFUNCTIONPR(PressButtonA, (s32), void), "void PressButtonA(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonA("dbg", asFUNCTION(ReleaseButtonA), "void ReleaseButtonA()");
static as::RegisterGlobalFunction s_PressButtonB("dbg", asFUNCTIONPR(PressButtonB, (), void), "void PressButtonB()");
static as::RegisterGlobalFunction s_PressButtonB2("dbg", asFUNCTIONPR(PressButtonB, (s32), void), "void PressButtonB(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonB("dbg", asFUNCTION(ReleaseButtonB), "void ReleaseButtonB()");
static as::RegisterGlobalFunction s_PressButtonX("dbg", asFUNCTIONPR(PressButtonX, (), void), "void PressButtonX()");
static as::RegisterGlobalFunction s_PressButtonX2("dbg", asFUNCTIONPR(PressButtonX, (s32), void), "void PressButtonX(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonX("dbg", asFUNCTION(ReleaseButtonX), "void ReleaseButtonX()");
static as::RegisterGlobalFunction s_PressButtonY("dbg", asFUNCTIONPR(PressButtonY, (), void), "void PressButtonY()");
static as::RegisterGlobalFunction s_PressButtonY2("dbg", asFUNCTIONPR(PressButtonY, (s32), void), "void PressButtonY(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonY("dbg", asFUNCTION(ReleaseButtonY), "void ReleaseButtonY()");
static as::RegisterGlobalFunction s_PressButtonL("dbg", asFUNCTIONPR(PressButtonL, (), void), "void PressButtonL()");
static as::RegisterGlobalFunction s_PressButtonL2("dbg", asFUNCTIONPR(PressButtonL, (s32), void), "void PressButtonL(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonL("dbg", asFUNCTION(ReleaseButtonL), "void ReleaseButtonL()");
static as::RegisterGlobalFunction s_PressButtonR("dbg", asFUNCTIONPR(PressButtonR, (), void), "void PressButtonR()");
static as::RegisterGlobalFunction s_PressButtonR2("dbg", asFUNCTIONPR(PressButtonR, (s32), void), "void PressButtonR(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonR("dbg", asFUNCTION(ReleaseButtonR), "void ReleaseButtonR()");
static as::RegisterGlobalFunction s_PressButtonZL("dbg", asFUNCTIONPR(PressButtonZL, (), void), "void PressButtonZL()");
static as::RegisterGlobalFunction s_PressButtonZL2("dbg", asFUNCTIONPR(PressButtonZL, (s32), void), "void PressButtonZL(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonZL("dbg", asFUNCTION(ReleaseButtonZL), "void ReleaseButtonZL()");
static as::RegisterGlobalFunction s_PressButtonZR("dbg", asFUNCTIONPR(PressButtonZR, (), void), "void PressButtonZR()");
static as::RegisterGlobalFunction s_PressButtonZR2("dbg", asFUNCTIONPR(PressButtonZR, (s32), void), "void PressButtonZR(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonZR("dbg", asFUNCTION(ReleaseButtonZR), "void ReleaseButtonZR()");
static as::RegisterGlobalFunction s_PressButtonMinus("dbg", asFUNCTIONPR(PressButtonMinus, (), void), "void PressButtonMinus()");
static as::RegisterGlobalFunction s_PressButtonMinus2("dbg", asFUNCTIONPR(PressButtonMinus, (s32), void), "void PressButtonMinus(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonMinus("dbg", asFUNCTION(ReleaseButtonMinus), "void ReleaseButtonMinus()");
static as::RegisterGlobalFunction s_PressButtonPlus("dbg", asFUNCTIONPR(PressButtonPlus, (), void), "void PressButtonPlus()");
static as::RegisterGlobalFunction s_PressButtonPlus2("dbg", asFUNCTIONPR(PressButtonPlus, (s32), void), "void PressButtonPlus(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonPlus("dbg", asFUNCTION(ReleaseButtonPlus), "void ReleaseButtonPlus()");
static as::RegisterGlobalFunction s_PressButtonUp("dbg", asFUNCTIONPR(PressButtonUp, (), void), "void PressButtonUp()");
static as::RegisterGlobalFunction s_PressButtonUp2("dbg", asFUNCTIONPR(PressButtonUp, (s32), void), "void PressButtonUp(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonUp("dbg", asFUNCTION(ReleaseButtonUp), "void ReleaseButtonUp()");
static as::RegisterGlobalFunction s_PressButtonDown("dbg", asFUNCTIONPR(PressButtonDown, (), void), "void PressButtonDown()");
static as::RegisterGlobalFunction s_PressButtonDown2("dbg", asFUNCTIONPR(PressButtonDown, (s32), void), "void PressButtonDown(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonDown("dbg", asFUNCTION(ReleaseButtonDown), "void ReleaseButtonDown()");
static as::RegisterGlobalFunction s_PressButtonLeft("dbg", asFUNCTIONPR(PressButtonLeft, (), void), "void PressButtonLeft()");
static as::RegisterGlobalFunction s_PressButtonLeft2("dbg", asFUNCTIONPR(PressButtonLeft, (s32), void), "void PressButtonLeft(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonLeft("dbg", asFUNCTION(ReleaseButtonLeft), "void ReleaseButtonLeft()");
static as::RegisterGlobalFunction s_PressButtonRight("dbg", asFUNCTIONPR(PressButtonRight, (), void), "void PressButtonRight()");
static as::RegisterGlobalFunction s_PressButtonRight2("dbg", asFUNCTIONPR(PressButtonRight, (s32), void), "void PressButtonRight(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonRight("dbg", asFUNCTION(ReleaseButtonRight), "void ReleaseButtonRight()");
static as::RegisterGlobalFunction s_PressButtonLsUp("dbg", asFUNCTIONPR(PressButtonLsUp, (), void), "void PressButtonLsUp()");
static as::RegisterGlobalFunction s_PressButtonLsUp2("dbg", asFUNCTIONPR(PressButtonLsUp, (s32), void), "void PressButtonLsUp(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonLsUp("dbg", asFUNCTION(ReleaseButtonLsUp), "void ReleaseButtonLsUp()");
static as::RegisterGlobalFunction s_PressButtonLsDown("dbg", asFUNCTIONPR(PressButtonLsDown, (), void), "void PressButtonLsDown()");
static as::RegisterGlobalFunction s_PressButtonLsDown2("dbg", asFUNCTIONPR(PressButtonLsDown, (s32), void), "void PressButtonLsDown(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonLsDown("dbg", asFUNCTION(ReleaseButtonLsDown), "void ReleaseButtonLsDown()");
static as::RegisterGlobalFunction s_PressButtonLsLeft("dbg", asFUNCTIONPR(PressButtonLsLeft, (), void), "void PressButtonLsLeft()");
static as::RegisterGlobalFunction s_PressButtonLsLeft2("dbg", asFUNCTIONPR(PressButtonLsLeft, (s32), void), "void PressButtonLsLeft(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonLsLeft("dbg", asFUNCTION(ReleaseButtonLsLeft), "void ReleaseButtonLsLeft()");
static as::RegisterGlobalFunction s_PressButtonLsRight("dbg", asFUNCTIONPR(PressButtonLsRight, (), void), "void PressButtonLsRight()");
static as::RegisterGlobalFunction s_PressButtonLsRight2("dbg", asFUNCTIONPR(PressButtonLsRight, (s32), void), "void PressButtonLsRight(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonLsRight("dbg", asFUNCTION(ReleaseButtonLsRight), "void ReleaseButtonLsRight()");
static as::RegisterGlobalFunction s_PressButtonRsUp("dbg", asFUNCTIONPR(PressButtonRsUp, (), void), "void PressButtonRsUp()");
static as::RegisterGlobalFunction s_PressButtonRsUp2("dbg", asFUNCTIONPR(PressButtonRsUp, (s32), void), "void PressButtonRsUp(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonRsUp("dbg", asFUNCTION(ReleaseButtonRsUp), "void ReleaseButtonRsUp()");
static as::RegisterGlobalFunction s_PressButtonRsDown("dbg", asFUNCTIONPR(PressButtonRsDown, (), void), "void PressButtonRsDown()");
static as::RegisterGlobalFunction s_PressButtonRsDown2("dbg", asFUNCTIONPR(PressButtonRsDown, (s32), void), "void PressButtonRsDown(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonRsDown("dbg", asFUNCTION(ReleaseButtonRsDown), "void ReleaseButtonRsDown()");
static as::RegisterGlobalFunction s_PressButtonRsLeft("dbg", asFUNCTIONPR(PressButtonRsLeft, (), void), "void PressButtonRsLeft()");
static as::RegisterGlobalFunction s_PressButtonRsLeft2("dbg", asFUNCTIONPR(PressButtonRsLeft, (s32), void), "void PressButtonRsLeft(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonRsLeft("dbg", asFUNCTION(ReleaseButtonRsLeft), "void ReleaseButtonRsLeft()");
static as::RegisterGlobalFunction s_PressButtonRsRight("dbg", asFUNCTIONPR(PressButtonRsRight, (), void), "void PressButtonRsRight()");
static as::RegisterGlobalFunction s_PressButtonRsRight2("dbg", asFUNCTIONPR(PressButtonRsRight, (s32), void), "void PressButtonRsRight(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseButtonRsRight("dbg", asFUNCTION(ReleaseButtonRsRight), "void ReleaseButtonRsRight()");
static as::RegisterGlobalFunction s_PressDbgButtonA("dbg", asFUNCTIONPR(PressDbgButtonA, (), void), "void PressDbgButtonA()");
static as::RegisterGlobalFunction s_PressDbgButtonA2("dbg", asFUNCTIONPR(PressDbgButtonA, (s32), void), "void PressDbgButtonA(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonA("dbg", asFUNCTION(ReleaseDbgButtonA), "void ReleaseDbgButtonA()");
static as::RegisterGlobalFunction s_PressDbgButtonB("dbg", asFUNCTIONPR(PressDbgButtonB, (), void), "void PressDbgButtonB()");
static as::RegisterGlobalFunction s_PressDbgButtonB2("dbg", asFUNCTIONPR(PressDbgButtonB, (s32), void), "void PressDbgButtonB(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonB("dbg", asFUNCTION(ReleaseDbgButtonB), "void ReleaseDbgButtonB()");
static as::RegisterGlobalFunction s_PressDbgButtonX("dbg", asFUNCTIONPR(PressDbgButtonX, (), void), "void PressDbgButtonX()");
static as::RegisterGlobalFunction s_PressDbgButtonX2("dbg", asFUNCTIONPR(PressDbgButtonX, (s32), void), "void PressDbgButtonX(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonX("dbg", asFUNCTION(ReleaseDbgButtonX), "void ReleaseDbgButtonX()");
static as::RegisterGlobalFunction s_PressDbgButtonY("dbg", asFUNCTIONPR(PressDbgButtonY, (), void), "void PressDbgButtonY()");
static as::RegisterGlobalFunction s_PressDbgButtonY2("dbg", asFUNCTIONPR(PressDbgButtonY, (s32), void), "void PressDbgButtonY(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonY("dbg", asFUNCTION(ReleaseDbgButtonY), "void ReleaseDbgButtonY()");
static as::RegisterGlobalFunction s_PressDbgButtonL("dbg", asFUNCTIONPR(PressDbgButtonL, (), void), "void PressDbgButtonL()");
static as::RegisterGlobalFunction s_PressDbgButtonL2("dbg", asFUNCTIONPR(PressDbgButtonL, (s32), void), "void PressDbgButtonL(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonL("dbg", asFUNCTION(ReleaseDbgButtonL), "void ReleaseDbgButtonL()");
static as::RegisterGlobalFunction s_PressDbgButtonR("dbg", asFUNCTIONPR(PressDbgButtonR, (), void), "void PressDbgButtonR()");
static as::RegisterGlobalFunction s_PressDbgButtonR2("dbg", asFUNCTIONPR(PressDbgButtonR, (s32), void), "void PressDbgButtonR(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonR("dbg", asFUNCTION(ReleaseDbgButtonR), "void ReleaseDbgButtonR()");
static as::RegisterGlobalFunction s_PressDbgButtonZL("dbg", asFUNCTIONPR(PressDbgButtonZL, (), void), "void PressDbgButtonZL()");
static as::RegisterGlobalFunction s_PressDbgButtonZL2("dbg", asFUNCTIONPR(PressDbgButtonZL, (s32), void), "void PressDbgButtonZL(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonZL("dbg", asFUNCTION(ReleaseDbgButtonZL), "void ReleaseDbgButtonZL()");
static as::RegisterGlobalFunction s_PressDbgButtonZR("dbg", asFUNCTIONPR(PressDbgButtonZR, (), void), "void PressDbgButtonZR()");
static as::RegisterGlobalFunction s_PressDbgButtonZR2("dbg", asFUNCTIONPR(PressDbgButtonZR, (s32), void), "void PressDbgButtonZR(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonZR("dbg", asFUNCTION(ReleaseDbgButtonZR), "void ReleaseDbgButtonZR()");
static as::RegisterGlobalFunction s_PressDbgButtonSelect("dbg", asFUNCTIONPR(PressDbgButtonSelect, (), void), "void PressDbgButtonSelect()");
static as::RegisterGlobalFunction s_PressDbgButtonSelect2("dbg", asFUNCTIONPR(PressDbgButtonSelect, (s32), void), "void PressDbgButtonSelect(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonSelect("dbg", asFUNCTION(ReleaseDbgButtonSelect), "void ReleaseDbgButtonSelect()");
static as::RegisterGlobalFunction s_PressDbgButtonStart("dbg", asFUNCTIONPR(PressDbgButtonStart, (), void), "void PressDbgButtonStart()");
static as::RegisterGlobalFunction s_PressDbgButtonStart2("dbg", asFUNCTIONPR(PressDbgButtonStart, (s32), void), "void PressDbgButtonStart(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonStart("dbg", asFUNCTION(ReleaseDbgButtonStart), "void ReleaseDbgButtonStart()");
static as::RegisterGlobalFunction s_PressDbgButtonUp("dbg", asFUNCTIONPR(PressDbgButtonUp, (), void), "void PressDbgButtonUp()");
static as::RegisterGlobalFunction s_PressDbgButtonUp2("dbg", asFUNCTIONPR(PressDbgButtonUp, (s32), void), "void PressDbgButtonUp(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonUp("dbg", asFUNCTION(ReleaseDbgButtonUp), "void ReleaseDbgButtonUp()");
static as::RegisterGlobalFunction s_PressDbgButtonDown("dbg", asFUNCTIONPR(PressDbgButtonDown, (), void), "void PressDbgButtonDown()");
static as::RegisterGlobalFunction s_PressDbgButtonDown2("dbg", asFUNCTIONPR(PressDbgButtonDown, (s32), void), "void PressDbgButtonDown(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonDown("dbg", asFUNCTION(ReleaseDbgButtonDown), "void ReleaseDbgButtonDown()");
static as::RegisterGlobalFunction s_PressDbgButtonLeft("dbg", asFUNCTIONPR(PressDbgButtonLeft, (), void), "void PressDbgButtonLeft()");
static as::RegisterGlobalFunction s_PressDbgButtonLeft2("dbg", asFUNCTIONPR(PressDbgButtonLeft, (s32), void), "void PressDbgButtonLeft(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonLeft("dbg", asFUNCTION(ReleaseDbgButtonLeft), "void ReleaseDbgButtonLeft()");
static as::RegisterGlobalFunction s_PressDbgButtonRight("dbg", asFUNCTIONPR(PressDbgButtonRight, (), void), "void PressDbgButtonRight()");
static as::RegisterGlobalFunction s_PressDbgButtonRight2("dbg", asFUNCTIONPR(PressDbgButtonRight, (s32), void), "void PressDbgButtonRight(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonRight("dbg", asFUNCTION(ReleaseDbgButtonRight), "void ReleaseDbgButtonRight()");
static as::RegisterGlobalFunction s_PressDbgButtonLsUp("dbg", asFUNCTIONPR(PressDbgButtonLsUp, (), void), "void PressDbgButtonLsUp()");
static as::RegisterGlobalFunction s_PressDbgButtonLsUp2("dbg", asFUNCTIONPR(PressDbgButtonLsUp, (s32), void), "void PressDbgButtonLsUp(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonLsUp("dbg", asFUNCTION(ReleaseDbgButtonLsUp), "void ReleaseDbgButtonLsUp()");
static as::RegisterGlobalFunction s_PressDbgButtonLsDown("dbg", asFUNCTIONPR(PressDbgButtonLsDown, (), void), "void PressDbgButtonLsDown()");
static as::RegisterGlobalFunction s_PressDbgButtonLsDown2("dbg", asFUNCTIONPR(PressDbgButtonLsDown, (s32), void), "void PressDbgButtonLsDown(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonLsDown("dbg", asFUNCTION(ReleaseDbgButtonLsDown), "void ReleaseDbgButtonLsDown()");
static as::RegisterGlobalFunction s_PressDbgButtonLsLeft("dbg", asFUNCTIONPR(PressDbgButtonLsLeft, (), void), "void PressDbgButtonLsLeft()");
static as::RegisterGlobalFunction s_PressDbgButtonLsLeft2("dbg", asFUNCTIONPR(PressDbgButtonLsLeft, (s32), void), "void PressDbgButtonLsLeft(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonLsLeft("dbg", asFUNCTION(ReleaseDbgButtonLsLeft), "void ReleaseDbgButtonLsLeft()");
static as::RegisterGlobalFunction s_PressDbgButtonLsRight("dbg", asFUNCTIONPR(PressDbgButtonLsRight, (), void), "void PressDbgButtonLsRight()");
static as::RegisterGlobalFunction s_PressDbgButtonLsRight2("dbg", asFUNCTIONPR(PressDbgButtonLsRight, (s32), void), "void PressDbgButtonLsRight(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonLsRight("dbg", asFUNCTION(ReleaseDbgButtonLsRight), "void ReleaseDbgButtonLsRight()");
static as::RegisterGlobalFunction s_PressDbgButtonRsUp("dbg", asFUNCTIONPR(PressDbgButtonRsUp, (), void), "void PressDbgButtonRsUp()");
static as::RegisterGlobalFunction s_PressDbgButtonRsUp2("dbg", asFUNCTIONPR(PressDbgButtonRsUp, (s32), void), "void PressDbgButtonRsUp(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonRsUp("dbg", asFUNCTION(ReleaseDbgButtonRsUp), "void ReleaseDbgButtonRsUp()");
static as::RegisterGlobalFunction s_PressDbgButtonRsDown("dbg", asFUNCTIONPR(PressDbgButtonRsDown, (), void), "void PressDbgButtonRsDown()");
static as::RegisterGlobalFunction s_PressDbgButtonRsDown2("dbg", asFUNCTIONPR(PressDbgButtonRsDown, (s32), void), "void PressDbgButtonRsDown(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonRsDown("dbg", asFUNCTION(ReleaseDbgButtonRsDown), "void ReleaseDbgButtonRsDown()");
static as::RegisterGlobalFunction s_PressDbgButtonRsLeft("dbg", asFUNCTIONPR(PressDbgButtonRsLeft, (), void), "void PressDbgButtonRsLeft()");
static as::RegisterGlobalFunction s_PressDbgButtonRsLeft2("dbg", asFUNCTIONPR(PressDbgButtonRsLeft, (s32), void), "void PressDbgButtonRsLeft(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonRsLeft("dbg", asFUNCTION(ReleaseDbgButtonRsLeft), "void ReleaseDbgButtonRsLeft()");
static as::RegisterGlobalFunction s_PressDbgButtonRsRight("dbg", asFUNCTIONPR(PressDbgButtonRsRight, (), void), "void PressDbgButtonRsRight()");
static as::RegisterGlobalFunction s_PressDbgButtonRsRight2("dbg", asFUNCTIONPR(PressDbgButtonRsRight, (s32), void), "void PressDbgButtonRsRight(s32 tick)");
static as::RegisterGlobalFunction s_ReleaseDbgButtonRsRight("dbg", asFUNCTION(ReleaseDbgButtonRsRight), "void ReleaseDbgButtonRsRight()");
static as::RegisterGlobalFunction s_Stick("dbg", asFUNCTIONPR(Stick, (f32, f32), void), "void Stick(f32 x, f32 y)");
static as::RegisterGlobalFunction s_DbgStick("dbg", asFUNCTIONPR(DbgStick, (f32, f32), void), "void DbgStick(f32 x, f32 y)");
static as::RegisterGlobalFunction s_Stick2("dbg", asFUNCTIONPR(Stick, (f32, f32, s32), void), "void Stick(f32 x, f32 y, int tick )");
static as::RegisterGlobalFunction s_DbgStick2("dbg", asFUNCTIONPR(DbgStick, (f32, f32, s32), void), "void DbgStick(f32 x, f32 y, int tick )");
static as::RegisterGlobalFunction s_RightStick("dbg", asFUNCTIONPR(RightStick, (f32, f32), void), "void RightStick(f32 x, f32 y)");
static as::RegisterGlobalFunction s_DbgRightStick("dbg", asFUNCTIONPR(DbgRightStick, (f32, f32), void), "void DbgRightStick(f32 x, f32 y)");
static as::RegisterGlobalFunction s_RightStick2("dbg", asFUNCTIONPR(RightStick, (f32, f32, s32), void), "void RightStick(f32 x, f32 y, int tick )");
static as::RegisterGlobalFunction s_DbgRightStick2("dbg", asFUNCTIONPR(DbgRightStick, (f32, f32, s32), void), "void DbgRightStick(f32 x, f32 y, int tick )");
static as::RegisterGlobalFunction s_ClearInput("dbg", asFUNCTION(ClearInput), "void ClearInput()");
static as::RegisterGlobalFunction s_ClearDbgInput("dbg", asFUNCTION(ClearDbgInput), "void ClearDbgInput()");
static as::RegisterGlobalFunction s_CheckFlag("dbg::mobj", asFUNCTION(CheckFlag), "bool CheckFlag(string mapId, string disposId, string flagGroupId)");
static as::RegisterGlobalFunction s_SetFlag("dbg::mobj", asFUNCTION(SetFlag), "void SetFlag(string mapId, string disposId, string flagGroupId)");
static as::RegisterGlobalFunction s_ResetFlag("dbg::mobj", asFUNCTION(ResetFlag), "void ResetFlag(string mapId, string disposId, string flagGroupId)");
static as::RegisterGlobalFunction s_CheckSwitch("dbg::mobj", asFUNCTION(CheckSwitch), "int CheckSwitch(string mapId, string disposId, string flagGroupId)");
static as::RegisterGlobalFunction s_SetSwitch("dbg::mobj", asFUNCTION(SetSwitch), "void SetSwitch(string mapId, string disposId, string flagGroupId, int val)");
static as::RegisterGlobalFunction s_ResetSwitch("dbg::mobj", asFUNCTION(ResetSwitch), "void ResetSwitch(string mapId, string disposId, string flagGroupId)");
static as::RegisterGlobalFunction s_Collected("dbg::item", asFUNCTION(Collected), "void Collected(string mapId, string disposId, string flagGroupId)");
static as::RegisterGlobalFunction s_SetHouseDoorId("dbg::fld", asFUNCTION(SetHouseDoorId), "void SetHouseDoorId(const string& id)");
static as::RegisterGlobalFunction s_ResetHouseDoorId("dbg::fld", asFUNCTION(ResetHouseDoorId), "void ResetHouseDoorId()");
static as::RegisterGlobalFunction s_GetHouseDoorId("dbg::fld", asFUNCTION(GetHouseDoorId), "string GetHouseDoorId()");
static as::RegisterGlobalFunction s_Create("dbg::image_overlap", asFUNCTION(Create), "void Create(string dbgImageName, string dbgFilePath)");
static as::RegisterGlobalFunction s_Destroy("dbg::image_overlap", asFUNCTION(Destroy), "void Destroy(string dbgImageName)");
static as::RegisterGlobalFunction s_DestroyAll("dbg::image_overlap", asFUNCTION(DestroyAll), "void DestroyAll()");
static as::RegisterGlobalFunction s_SetPos3("dbg::image_overlap", asFUNCTIONPR(SetPos, (as::string, math::Vec3), void), "void SetPos(string dbgImageName, math::Vec3 pos)");
static as::RegisterGlobalFunction s_Show("dbg::image_overlap", asFUNCTION(Show), "void Show(string dbgImageName)");
static as::RegisterGlobalFunction s_Hide("dbg::image_overlap", asFUNCTION(Hide), "void Hide(string dbgImageName)");
static as::RegisterGlobalFunction s_SetScale("dbg::image_overlap", asFUNCTION(SetScale), "void SetScale(string dbgImageName, f32 scale)");
static as::RegisterGlobalFunction s_SetAlpha("dbg::image_overlap", asFUNCTION(SetAlpha), "void SetAlpha(string dbgImageName, f32 alpha)");
static as::RegisterGlobalFunction s_IsComplete("dbg::opening_title", asFUNCTION(IsComplete), "bool IsComplete()");
static as::RegisterGlobalFunction s_GetYoshiColor("dbg::opening_title", asFUNCTION(GetYoshiColor), "int GetYoshiColor()");
static as::RegisterGlobalFunction s_EnableComplete("dbg::opening_title", asFUNCTION(EnableComplete), "void EnableComplete(int yoshi_color)");
static as::RegisterGlobalFunction s_DisableComplete("dbg::opening_title", asFUNCTION(DisableComplete), "void DisableComplete()");
