#pragma once

// The script's debug menu (script type dbg::DebugWindow): a window of buttons, labels, watches and
// edit fields that scripts build through the `dbg` natives. Created by the script (factory
// behaviours, 0xa0 bytes from the debug heap) and reference counted.
//
// The members are defined with the natives in src/script/dbg.cpp, which does not decompile them
// yet.

#include <functional>
#include <list>
#include <string>

#include "../add_on/scriptany/scriptany.h"
#include "angelscript.h"
#include "as/handle.h"
#include "as/string.h"
#include "math/vector.h"
#include "mem/manager.h"
#include "nn/util/util_Color.h"
#include "types.h"

namespace dbg {
namespace ui {

class CanvasRenderer;
class Window;

// The colour a menu entry is drawn in (script constants dbg::ui::ColorType_*).
enum ColorType {
    COLOR_TYPE_DEFAULT = 0,
    COLOR_TYPE_WEAK = 1,
    COLOR_TYPE_WEAK_YELLOW = 2,
    COLOR_TYPE_INACTIVE = 3,
    COLOR_TYPE_RED = 4,
    COLOR_TYPE_ORANGE = 5,
    COLOR_TYPE_YELLOW = 6,
    COLOR_TYPE_GREEN = 7,
    COLOR_TYPE_BLUE = 8,
    COLOR_TYPE_PURPLE = 9,
    COLOR_TYPE_PINK = 10,
    COLOR_TYPE_DARK_GREEN = 11,
    COLOR_TYPE_NUM = 12,
};

const s32 ColorType_Default = COLOR_TYPE_DEFAULT;
const s32 ColorType_Weak = COLOR_TYPE_WEAK;
const s32 ColorType_WeakYellow = COLOR_TYPE_WEAK_YELLOW;
const s32 ColorType_Inactive = COLOR_TYPE_INACTIVE;
const s32 ColorType_Red = COLOR_TYPE_RED;
const s32 ColorType_Orange = COLOR_TYPE_ORANGE;
const s32 ColorType_Yellow = COLOR_TYPE_YELLOW;
const s32 ColorType_Green = COLOR_TYPE_GREEN;
const s32 ColorType_Blue = COLOR_TYPE_BLUE;
const s32 ColorType_Purple = COLOR_TYPE_PURPLE;
const s32 ColorType_Pink = COLOR_TYPE_PINK;
const s32 ColorType_DarkGreen = COLOR_TYPE_DARK_GREEN;
const s32 ColorType_num = COLOR_TYPE_NUM;

}  // namespace ui

// The script's callback types (funcdefs dbg::Callback::*). A script function handle of one of
// them reaches the natives as an asIScriptFunction; the overloads of one menu entry that differ
// only in the callback types take these to tell the C++ functions apart.
namespace Callback {
class GetBool;
class GetConstBool;
class GetPtrBool;
class GetConstPtrBool;
class GetS32;
class GetConstS32;
class GetPtrS32;
class GetConstPtrS32;
class GetF32;
class GetConstF32;
class GetPtrF32;
class GetConstPtrF32;
class GetVec3;
class GetConstVec3;
class GetPtrVec3;
class GetConstPtrVec3;
class GetString;
class GetConstString;
class GetPtrString;
class GetConstPtrString;
class SetBool;
class SetConstBool;
class SetPtrBool;
class SetConstPtrBool;
class SetS32;
class SetConstS32;
class SetPtrS32;
class SetConstPtrS32;
class SetF32;
class SetConstF32;
class SetPtrF32;
class SetConstPtrF32;
class SetVec3;
class SetConstVec3;
class SetPtrVec3;
class SetConstPtrVec3;
}  // namespace Callback

// The heap the debug menu allocates its windows and entries from.
const s32 DEBUG_HEAP = 5;

class DebugWindow;

/** Empties the system root menu (wld::fld::Manager::releaseMap calls it). */
void ClearEntries();
/** Runs `func` with (window, arg) in a new context of `script` until it ends. */
void CallWindowFunc(asIScriptFunction* func, const as::ScriptHandle& script, DebugWindow* const& window,
                    CScriptAny* const& arg);

// A child window entry (0x48 bytes from the debug heap): a window AddChildWindow adds to its
// parent, or one EntryWindow and EntryButton add to the system root menu. It holds a reference
// to each script object and to the window.
struct ChildWindow {
    static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, DEBUG_HEAP); }
    static void operator delete(void* ptr) { mem::g_Manager->GetAllocator(DEBUG_HEAP)->Free(ptr); }

    // Takes a reference to each script object and to the window.
    ChildWindow(asIScriptFunction* func, CScriptAny* arg, asIScriptFunction* destructorCallback,
                ui::ColorType displayColorType, DebugWindow* window, u32 windowId = 0);
    ChildWindow(asIScriptFunction* func, CScriptAny* arg, asIScriptFunction* destructorCallback,
                ui::ColorType displayColorType, DebugWindow* window, const as::string& name, u32 windowId = 0);
    // An entry for a simple callback, which takes no argument.
    ChildWindow(asIScriptFunction* func, ui::ColorType displayColorType, DebugWindow* window, const as::string& name,
                u32 windowId);
    /** Releases the references. */
    ~ChildWindow();

    asIScriptFunction* m_Func;
    CScriptAny* m_Arg;
    // Called when the window is deleted (AddChildWindow's destructor_callback).
    asIScriptFunction* m_DestructorCallback;
    ui::ColorType m_DisplayColorType;
    DebugWindow* m_Window;
    as::string m_Name;
    u32 m_WindowId;
};
static_assert(sizeof(ChildWindow) == 0x48, "ChildWindow layout");

// What a registered script callback is for (ScriptCallback::m_Kind).
enum CallbackKind {
    CALLBACK_WATCH = 1,       // AddWatch: the value shown
    CALLBACK_USAGE = 2,       // AddUsage: the value used
    CALLBACK_USAGE_MAX = 3,   // AddUsage: its maximum
    CALLBACK_EDIT_GET = 4,    // AddEdit: reads the value
    CALLBACK_EDIT_SET = 5,    // AddEdit: writes it
    CALLBACK_RADIO_GET = 6,   // AddRadioButton: reads the value
    CALLBACK_RADIO_SET = 7,   // AddRadioButton: writes it
    CALLBACK_COLOR_GET = 8,   // AddFColorEdit: reads the colour
    CALLBACK_COLOR_SET = 9,   // AddFColorEdit: writes it
    CALLBACK_EDITABLE = 10,   // AddFColorEdit: whether the colour can be edited
};

// A script function a menu entry calls (0x50 bytes from the debug heap), kept in its window's
// callback list.
struct ScriptCallback {
    // The debug menu's objects come from heap 5.
    static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, DEBUG_HEAP); }
    static void operator delete(void* ptr) { mem::g_Manager->GetAllocator(DEBUG_HEAP)->Free(ptr); }

    ScriptCallback(asIScriptFunction* func, CScriptAny* arg, ui::ColorType displayColorType) {
        m_Func = func;
        m_Arg = arg;
        m_DisplayColorType = displayColorType;
    }
    ~ScriptCallback() {
        m_Func->Release();
        if (m_Arg != nullptr) {
            m_Arg->Release();
        }
    }

    asIScriptFunction* m_Func;
    CScriptAny* m_Arg;
    ui::ColorType m_DisplayColorType;
    u8 pad_14[0x18 - 0x14];
    // The entry's name.
    as::string m_Name;
    s32 m_Kind;
    // The context the function of an AddSimpleButton entry runs in; while it runs, the button does nothing. Empty
    // for every other entry.
    as::ContextHandle m_Context;
};
static_assert(sizeof(ScriptCallback) == 0x50, "ScriptCallback layout");

// The script function behind a callback parameter (the funcdef types are AngelScript functions).
template <class T>
inline asIScriptFunction* AsFunction(T* callback) {
    return reinterpret_cast<asIScriptFunction*>(callback);
}

// The value a getter function returns, run in `script`: G is the script's return type, a value
// or a pointer to one.
template <class T, class G>
T CallGetter(asIScriptFunction* getter, const as::ScriptHandle& script);
// Passes `value` to a setter function, run in `script`: S is the script's parameter type.
template <class T, class S>
void CallSetter(asIScriptFunction* setter, const as::ScriptHandle& script, const T& value);

// A usage entry (a value and its maximum, shown with `fmt` when it is not empty) under `path` +
// `name`.
void _AddUsage(const as::string& path, const as::string& name, const as::string& fmt,
               const std::function<s32()>& getter, const std::function<s32()>& max_getter,
               ui::ColorType displayColorType);
// A watch entry showing the getter's value under `path` + `name`.
template <class T>
void _AddWatch(const as::string& path, const as::string& name, const std::function<T()>& getter,
               ui::ColorType displayColorType);

// Kept (possibly original): hidden visibility: the registration takes the members' addresses directly, as from the file
// that defines them.
class __attribute__((visibility("hidden"))) DebugWindow {
public:
    typedef std::list<ScriptCallback*>::iterator CallbackIterator;

    // The script's root window, and no window (script properties of dbg::DebugWindow).
    static const u32 ScriptRootWindowID;
    static const u32 InvalidWindowID;

    static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, DEBUG_HEAP); }
    static void operator delete(void* ptr) { mem::g_Manager->GetAllocator(DEBUG_HEAP)->Free(ptr); }

    /** A script root window (Create()), and a window named `windowName`. */
    DebugWindow();
    DebugWindow(const as::string& windowName, u32 windowId);
    /** Deletes the child windows and callbacks. */
    ~DebugWindow();
    /** The frame's step of the debug menu. Does nothing in the released game. */
    __attribute__((visibility("default"))) static void Update();

    /** Makes a debug window; the one with a name is a window of its own. */
    static DebugWindow* Create();
    static DebugWindow* Create(const as::string& windowName);
    /** The count of the window's users: Release deletes the window with the last one. */
    void AddRef();
    void Release();
    /** The name of the window. */
    as::string GetWindowName() const;
    /** Adds a button that calls a script function with an argument. */
    void AddButton(const as::string& button_name, asIScriptFunction* func, CScriptAny* func_arg, ui::ColorType displayColorType);
    /** Adds a button that calls a script function without arguments. */
    void AddSimpleButton(const as::string& button_name, asIScriptFunction* simple_func, ui::ColorType displayColorType);
    /**
     * Adds one of several buttons of which the pressed one sets a number: in a variable, or through script functions,
     * with an overload for every way in which these can hand the number over.
     */
    void AddRadioButton(const as::string& button_name, s32 index, s32& value, ui::ColorType displayColorType);
    void AddRadioButton(const as::string& button_name, s32 index, Callback::GetS32* getter, Callback::SetS32* setter, ui::ColorType displayColorType);
    void AddRadioButton(const as::string& button_name, s32 index, Callback::GetS32* getter, Callback::SetConstS32* setter, ui::ColorType displayColorType);
    void AddRadioButton(const as::string& button_name, s32 index, Callback::GetS32* getter, Callback::SetPtrS32* setter, ui::ColorType displayColorType);
    void AddRadioButton(const as::string& button_name, s32 index, Callback::GetS32* getter, Callback::SetConstPtrS32* setter, ui::ColorType displayColorType);
    void AddRadioButton(const as::string& button_name, s32 index, Callback::GetConstS32* getter, Callback::SetS32* setter, ui::ColorType displayColorType);
    void AddRadioButton(const as::string& button_name, s32 index, Callback::GetConstS32* getter, Callback::SetConstS32* setter, ui::ColorType displayColorType);
    void AddRadioButton(const as::string& button_name, s32 index, Callback::GetConstS32* getter, Callback::SetPtrS32* setter, ui::ColorType displayColorType);
    void AddRadioButton(const as::string& button_name, s32 index, Callback::GetConstS32* getter, Callback::SetConstPtrS32* setter, ui::ColorType displayColorType);
    void AddRadioButton(const as::string& button_name, s32 index, Callback::GetPtrS32* getter, Callback::SetS32* setter, ui::ColorType displayColorType);
    void AddRadioButton(const as::string& button_name, s32 index, Callback::GetPtrS32* getter, Callback::SetConstS32* setter, ui::ColorType displayColorType);
    void AddRadioButton(const as::string& button_name, s32 index, Callback::GetPtrS32* getter, Callback::SetPtrS32* setter, ui::ColorType displayColorType);
    void AddRadioButton(const as::string& button_name, s32 index, Callback::GetPtrS32* getter, Callback::SetConstPtrS32* setter, ui::ColorType displayColorType);
    void AddRadioButton(const as::string& button_name, s32 index, Callback::GetConstPtrS32* getter, Callback::SetS32* setter, ui::ColorType displayColorType);
    void AddRadioButton(const as::string& button_name, s32 index, Callback::GetConstPtrS32* getter, Callback::SetConstS32* setter, ui::ColorType displayColorType);
    void AddRadioButton(const as::string& button_name, s32 index, Callback::GetConstPtrS32* getter, Callback::SetPtrS32* setter, ui::ColorType displayColorType);
    void AddRadioButton(const as::string& button_name, s32 index, Callback::GetConstPtrS32* getter, Callback::SetConstPtrS32* setter, ui::ColorType displayColorType);
    /** Adds a line of text. */
    void AddLabel(const as::string& button_name);
    void AddLabel(const as::string& button_name, ui::ColorType displayColorType);
    /** The same in a colour and a size. The label shows the last part of the name, after its last '/'. */
    void AddLabelEx(const as::string& button_name, nn::util::Color4f color, f32 scale);
    /** Adds a line between rows. Does nothing in the released game, like the next two. */
    void AddSeparator(const as::string& path_name);
    void AddSeparator(const as::string& path_name, ui::ColorType displayColorType);
    /** Adds a long line between rows. */
    void AddSeparatorLong(const as::string& path_name);
    void AddSeparatorLong(const as::string& path_name, ui::ColorType displayColorType);
    /** Starts a new line. */
    void AddBr(const as::string& path_name);
    void AddBr(const as::string& path_name, ui::ColorType displayColorType);
    /** Adds a row that shows a value, kept in a variable. */
    void AddWatch(const as::string& button_name, bool& value, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, s32& value, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, f32& value, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, math::Vec3& value, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, as::string& value, ui::ColorType displayColorType);
    /** Adds a row that shows how much of a maximum is used, in the format `fmt` if there is one. */
    void AddUsage(const as::string& button_name, s32& value, s32& max_value, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, s32& value, s32& max_value, ui::ColorType displayColorType);
    /**
     * Adds a row that shows what a script function returns: an overload for each kind of value and every way in which
     * the function can hand it over.
     */
    void AddWatch(const as::string& button_name, Callback::GetBool* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetConstBool* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetPtrBool* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetConstPtrBool* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetS32* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetConstS32* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetPtrS32* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetConstPtrS32* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetF32* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetConstF32* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetPtrF32* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetConstPtrF32* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetVec3* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetConstVec3* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetPtrVec3* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetConstPtrVec3* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetString* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetConstString* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetPtrString* getter, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, Callback::GetConstPtrString* getter, ui::ColorType displayColorType);
    /** Adds a row that shows how much of a maximum is used, through script functions. */
    void AddUsage(const as::string& button_name, Callback::GetS32* getter, Callback::GetS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, Callback::GetS32* getter, Callback::GetConstS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, Callback::GetS32* getter, Callback::GetPtrS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, Callback::GetS32* getter, Callback::GetConstPtrS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, Callback::GetConstS32* getter, Callback::GetS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, Callback::GetConstS32* getter, Callback::GetConstS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, Callback::GetConstS32* getter, Callback::GetPtrS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, Callback::GetConstS32* getter, Callback::GetConstPtrS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, Callback::GetPtrS32* getter, Callback::GetS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, Callback::GetPtrS32* getter, Callback::GetConstS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, Callback::GetPtrS32* getter, Callback::GetPtrS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, Callback::GetPtrS32* getter, Callback::GetConstPtrS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::GetS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::GetConstS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::GetPtrS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::GetConstPtrS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetS32* getter, Callback::GetS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetS32* getter, Callback::GetConstS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetS32* getter, Callback::GetPtrS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetS32* getter, Callback::GetConstPtrS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetConstS32* getter, Callback::GetS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetConstS32* getter, Callback::GetConstS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetConstS32* getter, Callback::GetPtrS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetConstS32* getter, Callback::GetConstPtrS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetPtrS32* getter, Callback::GetS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetPtrS32* getter, Callback::GetConstS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetPtrS32* getter, Callback::GetPtrS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetPtrS32* getter, Callback::GetConstPtrS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetConstPtrS32* getter, Callback::GetS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetConstPtrS32* getter, Callback::GetConstS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetConstPtrS32* getter, Callback::GetPtrS32* max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, Callback::GetConstPtrS32* getter, Callback::GetConstPtrS32* max_getter, ui::ColorType displayColorType);
    /**
     * Adds a row that edits a value, between `min` and `max` if they are given: in a variable, or through script
     * functions, with an overload for each kind of value and every way in which these can hand it over.
     */
    void AddEdit(const as::string& button_name, bool& value, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, s32& value, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, f32& value, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, math::Vec3& value, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, s32& value, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, f32& value, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, math::Vec3& value, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetBool* getter, Callback::SetBool* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetBool* getter, Callback::SetConstBool* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetBool* getter, Callback::SetPtrBool* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetBool* getter, Callback::SetConstPtrBool* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstBool* getter, Callback::SetBool* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstBool* getter, Callback::SetConstBool* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstBool* getter, Callback::SetPtrBool* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstBool* getter, Callback::SetConstPtrBool* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrBool* getter, Callback::SetBool* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrBool* getter, Callback::SetConstBool* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrBool* getter, Callback::SetPtrBool* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrBool* getter, Callback::SetConstPtrBool* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrBool* getter, Callback::SetBool* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrBool* getter, Callback::SetConstBool* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrBool* getter, Callback::SetPtrBool* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrBool* getter, Callback::SetConstPtrBool* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetS32* getter, Callback::SetS32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetS32* getter, Callback::SetConstS32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetS32* getter, Callback::SetPtrS32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetS32* getter, Callback::SetConstPtrS32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstS32* getter, Callback::SetS32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstS32* getter, Callback::SetConstS32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstS32* getter, Callback::SetPtrS32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstS32* getter, Callback::SetConstPtrS32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrS32* getter, Callback::SetS32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrS32* getter, Callback::SetConstS32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrS32* getter, Callback::SetPtrS32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrS32* getter, Callback::SetConstPtrS32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::SetS32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::SetConstS32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::SetPtrS32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::SetConstPtrS32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetF32* getter, Callback::SetF32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetF32* getter, Callback::SetConstF32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetF32* getter, Callback::SetPtrF32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetF32* getter, Callback::SetConstPtrF32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstF32* getter, Callback::SetF32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstF32* getter, Callback::SetConstF32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstF32* getter, Callback::SetPtrF32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstF32* getter, Callback::SetConstPtrF32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrF32* getter, Callback::SetF32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrF32* getter, Callback::SetConstF32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrF32* getter, Callback::SetPtrF32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrF32* getter, Callback::SetConstPtrF32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrF32* getter, Callback::SetF32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrF32* getter, Callback::SetConstF32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrF32* getter, Callback::SetPtrF32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrF32* getter, Callback::SetConstPtrF32* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetS32* getter, Callback::SetS32* setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetS32* getter, Callback::SetConstS32* setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetS32* getter, Callback::SetPtrS32* setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetS32* getter, Callback::SetConstPtrS32* setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstS32* getter, Callback::SetS32* setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstS32* getter, Callback::SetConstS32* setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstS32* getter, Callback::SetPtrS32* setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstS32* getter, Callback::SetConstPtrS32* setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrS32* getter, Callback::SetS32* setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrS32* getter, Callback::SetConstS32* setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrS32* getter, Callback::SetPtrS32* setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrS32* getter, Callback::SetConstPtrS32* setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::SetS32* setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::SetConstS32* setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::SetPtrS32* setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrS32* getter, Callback::SetConstPtrS32* setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetF32* getter, Callback::SetF32* setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetF32* getter, Callback::SetConstF32* setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetF32* getter, Callback::SetPtrF32* setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetF32* getter, Callback::SetConstPtrF32* setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstF32* getter, Callback::SetF32* setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstF32* getter, Callback::SetConstF32* setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstF32* getter, Callback::SetPtrF32* setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstF32* getter, Callback::SetConstPtrF32* setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrF32* getter, Callback::SetF32* setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrF32* getter, Callback::SetConstF32* setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrF32* getter, Callback::SetPtrF32* setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrF32* getter, Callback::SetConstPtrF32* setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrF32* getter, Callback::SetF32* setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrF32* getter, Callback::SetConstF32* setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrF32* getter, Callback::SetPtrF32* setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrF32* getter, Callback::SetConstPtrF32* setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetPtrVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstPtrVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetPtrVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstPtrVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetPtrVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstPtrVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetPtrVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstPtrVec3* setter, math::Vec3 min, math::Vec3 max, ui::ColorType displayColorType);
    /**
     * Adds a row that edits a colour: in a variable, or through script functions, with an overload for every way in
     * which these can hand it over. `is_editable` or `editableChecker` says whether it can be changed.
     */
    void AddFColorEdit(const as::string& button_name, math::Vec3& value, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, math::Vec3& value, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, math::Vec3& value, ui::ColorType displayColorType, asIScriptFunction* editableChecker);
    void AddFColorEdit(const as::string& button_name, math::Vec3& value, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetVec3* setter, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstVec3* setter, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetPtrVec3* setter, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstPtrVec3* setter, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetVec3* setter, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstVec3* setter, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetPtrVec3* setter, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstPtrVec3* setter, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetVec3* setter, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstVec3* setter, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetPtrVec3* setter, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstPtrVec3* setter, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetVec3* setter, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstVec3* setter, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetPtrVec3* setter, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstPtrVec3* setter, bool& is_editable);
    void AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetVec3* setter, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstVec3* setter, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetPtrVec3* setter, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetVec3* getter, Callback::SetConstPtrVec3* setter, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetVec3* setter, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstVec3* setter, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetPtrVec3* setter, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstVec3* getter, Callback::SetConstPtrVec3* setter, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetVec3* setter, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstVec3* setter, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetPtrVec3* setter, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetPtrVec3* getter, Callback::SetConstPtrVec3* setter, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetVec3* setter, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstVec3* setter, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetPtrVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetPtrVec3* setter, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstPtrVec3* setter, ui::ColorType displayColorType, Callback::GetBool* editableChecker);
    void AddFColorEdit(const as::string& button_name, Callback::GetConstPtrVec3* getter, Callback::SetConstPtrVec3* setter, Callback::GetBool* editableChecker);
    /**
     * Adds (or replaces, keeping its ID) the child window named `window_name`; InvalidWindowID when the window
     * cannot be a child.
     */
    u32 AddChildWindow(const as::string& window_name, asIScriptFunction* func, CScriptAny* func_arg, asIScriptFunction* destructor_callback, ui::ColorType displayColorType);
    /** Takes the window out of the debug menu. Does nothing in the released game. */
    void DeleteWindow();
    /** Whether the window is in the debug menu; never in the released game. */
    bool IsCreateWindow();
    /** The path of the window's menu: the path names of its parents and its own, joined by '>'. */
    as::string GetFullPath() const;
    /** The path of the row `button_name` in the debug menu. */
    as::string GetButtonPath(const as::string& button_name) const;
    /** The next window ID of the script root, skipping the root's ID and the invalid one. */
    u32 GenerateWindowID();
    /** Whether this is the scripts' own root window. */
    bool IsScriptRoot() const;

    // Registers `func` for the entry `name` (an entry's callback of the same kind is replaced).
    CallbackIterator AddCallback(const as::string& name, s32 kind, asIScriptFunction* func, CScriptAny* arg,
                                 ui::ColorType displayColorType);
    // The window's path name.
    as::string GetPathName() const { return m_PathName; }

    // The script root window this window belongs to (itself for a root).
    DebugWindow* GetScriptRoot() {
        DebugWindow* window = this;
        while (window->m_WindowId != ScriptRootWindowID) {
            window = window->m_ParentDebugWindow;
        }
        return window;
    }

    // The entries behind the script callback overloads: T is the value type, G and S the getter's
    // and setter's script types (the value, or a pointer to it).
    template <class T>
    void AddWatch(const as::string& button_name, const std::function<T()>& getter, ui::ColorType displayColorType);
    template <class T, class G>
    void AddWatchCore(const as::string& button_name, asIScriptFunction* getter, ui::ColorType displayColorType);
    template <class G, class M>
    void AddUsageCore(const as::string& button_name, asIScriptFunction* getter, asIScriptFunction* max_getter,
                      ui::ColorType displayColorType);
    template <class G, class M>
    void AddUsageCore(const as::string& button_name, const as::string& fmt, asIScriptFunction* getter,
                      asIScriptFunction* max_getter, ui::ColorType displayColorType);
    template <class T, class G, class S>
    void AddEditCore(const as::string& button_name, asIScriptFunction* getter, asIScriptFunction* setter,
                     ui::ColorType displayColorType);
    template <class T, class G, class S>
    void AddEditCore(const as::string& button_name, asIScriptFunction* getter, asIScriptFunction* setter, T min,
                     T max, ui::ColorType displayColorType);
    template <class G, class S>
    void AddRadioButtonCore(const as::string& button_name, s32 index, asIScriptFunction* getter,
                            asIScriptFunction* setter, ui::ColorType displayColorType);
    template <class T, class G, class S>
    void AddFColorEditCore(const as::string& button_name, asIScriptFunction* getter, asIScriptFunction* setter,
                           ui::ColorType displayColorType, asIScriptFunction* editableChecker);
    template <class T, class G, class S>
    void AddFColorEditCore(const as::string& button_name, asIScriptFunction* getter, asIScriptFunction* setter,
                           ui::ColorType displayColorType, bool& is_editable);

    // The same rows with functions of the game code in place of script functions.
    void AddRadioButton(const as::string& button_name, s32 index, const std::function<s32()>& getter,
                        const std::function<void(const s32&)>& setter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const std::function<s32()>& getter,
                  const std::function<s32()>& max_getter, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, const std::function<s32()>& getter,
                  const std::function<s32()>& max_getter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, const std::function<bool()>& getter,
                 const std::function<void(const bool&)>& setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, const std::function<s32()>& getter,
                 const std::function<void(const s32&)>& setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, const std::function<f32()>& getter,
                 const std::function<void(const f32&)>& setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, const std::function<math::Vec3()>& getter,
                 const std::function<void(const math::Vec3&)>& setter, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, const std::function<s32()>& getter,
                 const std::function<void(const s32&)>& setter, s32 min, s32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, const std::function<f32()>& getter,
                 const std::function<void(const f32&)>& setter, f32 min, f32 max, ui::ColorType displayColorType);
    void AddEdit(const as::string& button_name, const std::function<math::Vec3()>& getter,
                 const std::function<void(const math::Vec3&)>& setter, math::Vec3 min, math::Vec3 max,
                 ui::ColorType displayColorType);
    void AddFColorEdit(const as::string& button_name, const std::function<math::Vec3()>& getter,
                       const std::function<void(const math::Vec3&)>& setter, ui::ColorType displayColorType,
                       bool& is_editable);
    void AddFColorEdit(const as::string& button_name, const std::function<math::Vec3()>& getter,
                       const std::function<void(const math::Vec3&)>& setter, ui::ColorType displayColorType,
                       asIScriptFunction* editableChecker);

    bool m_IsDeleted;
    u32 m_WindowId;
    // The last window ID GenerateWindowID gave out (in a script root).
    u32 m_LastWindowId;
    u8 pad_c[0x10 - 0xc];
    // The script that created the window (callbacks run in their root window's script).
    as::ScriptHandle m_Script;
    // The window belongs to the script "dbg_common": its system root entries go to their own list.
    bool m_IsCommon;  // 0x28
    u8 pad_29[0x30 - 0x29];
    DebugWindow* m_ParentDebugWindow;
    // The child windows AddChildWindow added.
    std::list<ChildWindow*> m_ChildWindows;
    std::list<ScriptCallback*> m_Callbacks;
    as::string m_WindowName;
    // The window name with '/' replaced by '_'.
    as::string m_PathName;
    s32 m_RefCount;
    u8 pad_9c[0xa0 - 0x9c];
};
static_assert(sizeof(DebugWindow) == 0xa0, "DebugWindow layout");
static_assert(offsetof(DebugWindow, m_IsCommon) == 0x28, "DebugWindow layout");

}  // namespace dbg
