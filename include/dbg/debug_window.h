#pragma once

// The script's debug menu (script type dbg::DebugWindow): a window of buttons, labels, watches and
// edit fields that scripts build through the `dbg` natives. Created by the script (factory
// behaviours, 0xa0 bytes from the debug heap) and reference counted.
//
// The members are defined with the natives in src/script/dbg.cpp, which does not decompile them
// yet.

#include "../add_on/scriptany/scriptany.h"
#include "angelscript.h"
#include "as/string.h"
#include "math/vector.h"
#include "nn/util/util_Color.h"
#include "types.h"

namespace dbg {
namespace ui {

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

// FAKE: hidden visibility stands in for the members' definitions in src/script/dbg.cpp, which are
// not decompiled yet: the registration takes their addresses with adrp/add, as from the file
// that defines them.
class __attribute__((visibility("hidden"))) DebugWindow {
public:
    // The script's root window, and no window (script properties of dbg::DebugWindow).
    static const u32 ScriptRootWindowID;
    static const u32 InvalidWindowID;

    static DebugWindow* Create();
    static DebugWindow* Create(const as::string& windowName);
    void AddRef();
    void Release();
    as::string GetWindowName() const;
    void AddButton(const as::string& button_name, asIScriptFunction* func, CScriptAny* func_arg, ui::ColorType displayColorType);
    void AddSimpleButton(const as::string& button_name, asIScriptFunction* simple_func, ui::ColorType displayColorType);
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
    void AddLabel(const as::string& button_name);
    void AddLabel(const as::string& button_name, ui::ColorType displayColorType);
    void AddLabelEx(const as::string& button_name, nn::util::Color4f color, f32 scale);
    void AddSeparator(const as::string& path_name);
    void AddSeparator(const as::string& path_name, ui::ColorType displayColorType);
    void AddSeparatorLong(const as::string& path_name);
    void AddSeparatorLong(const as::string& path_name, ui::ColorType displayColorType);
    void AddBr(const as::string& path_name);
    void AddBr(const as::string& path_name, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, bool& value, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, s32& value, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, f32& value, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, math::Vec3& value, ui::ColorType displayColorType);
    void AddWatch(const as::string& button_name, as::string& value, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, s32& value, s32& max_value, ui::ColorType displayColorType);
    void AddUsage(const as::string& button_name, const as::string& fmt, s32& value, s32& max_value, ui::ColorType displayColorType);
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
    u32 AddChildWindow(const as::string& window_name, asIScriptFunction* func, CScriptAny* func_arg, asIScriptFunction* destructor_callback, ui::ColorType displayColorType);
    void DeleteWindow();
    bool IsCreateWindow();
    as::string GetFullPath() const;
    as::string GetButtonPath(const as::string& button_name) const;
    u32 GenerateWindowID();
    bool IsScriptRoot() const;

    bool m_IsDeleted;
    u32 m_WindowId;
    u8 pad_8[0x30 - 0x8];
    DebugWindow* m_ParentDebugWindow;
    u8 pad_38[0x68 - 0x38];
    as::string m_WindowName;
    // The window name with '/' replaced by '_'.
    as::string m_PathName;
    s32 m_RefCount;
    u8 pad_9c[0xa0 - 0x9c];
};

}  // namespace dbg
