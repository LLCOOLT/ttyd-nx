#pragma once

// A script value of any of the script's basic types (RTTI class as::Variable, registered to the
// script as `as::Variable`, 0x28 bytes). It holds one value and its type; a string or an `any`
// is owned through a pointer and freed when the value changes or the variable is destroyed.
// The getters, the reference accessors and the type tests are defined in src/as/variable.cpp
// (0x71002082f8 onward), and other units inline them at link time; clear() and the setters are
// inline here (the script's setInt 0x7100314dec is a copy next to the registration).
//
// Natives that keep state across NATIVE_WAIT calls store it in the context's work variable
// (as::Context::m_NativeWork) or in a Variable the script passes back to them.

#include <new>

#include "../add_on/scriptany/scriptany.h"
#include "as/handle.h"
#include "as/string.h"
#include "mem/manager.h"
#include "types.h"

// AngelScript's allocation function (as_memory.cpp), which the game's `any` values come from.
extern asALLOCFUNC_t userAlloc;

namespace as {

// The script engine (0x7102502388), which a Variable's `any` values belong to.
extern asIScriptEngine* g_Engine;

// The heap of the strings a Variable owns.
const s32 VARIABLE_STRING_HEAP = 4;

class Variable {
public:
    enum Type {
        TYPE_NONE = 0,
        TYPE_INT = 1,
        TYPE_HEX = 2,
        TYPE_FLOAT = 3,
        TYPE_STRING = 4,
        TYPE_BOOL = 5,
        TYPE_POINTER = 6,
        TYPE_ANY = 7,
        TYPE_HANDLE = 8,
    };

    Variable() {
        m_Type = TYPE_NONE;
        m_Value.pointer = nullptr;
    }
    // Defined in src/as/variable.cpp: users inline it at link time, and the vtable is emitted
    // there too.
    explicit Variable(s32 value);
    // A hex value (the script's constructors from u8, u16 and u32).
    explicit Variable(u32 value) {
        m_Value.pointer = nullptr;
        m_Type = TYPE_HEX;
        m_Value.hex = value;
    }
    explicit Variable(f32 value) {
        m_Value.pointer = nullptr;
        m_Type = TYPE_FLOAT;
        m_Value.f = value;
    }
    explicit Variable(bool value) {
        m_Value.pointer = nullptr;
        m_Type = TYPE_BOOL;
        m_Value.boolean = value;
    }
    // A pointer value (TYPE_POINTER): the work objects of natives that wait on something.
    explicit Variable(void* pointer) {
        m_Type = TYPE_POINTER;
        m_Value.pointer = pointer;
    }
    // Inline: the vtable is emitted by every unit that uses a Variable, and main reaches it
    // through the GOT even from the destructors (0x71002081ac).
    virtual ~Variable() { reset(); }

    // The value converted to the type asked for. The conversions test the other types in the
    // order of their values; clang turns such a chain into a switch that it lowers in reverse
    // source order, which gives the game's `cmp #5`, `cmp #3` and the dead `cmp #2` of the last
    // case (getInt). Defined in src/as/variable.cpp: other units inline them at link time.
    s32 getInt() const;
    u32 getHex() const;
    f32 getFloat() const;
    bool getBool() const;

    void* getPointer() const { return m_Value.pointer; }

    // A new handle to the context a TYPE_HANDLE value names (null if it is gone).
    ContextHandle getHandle() const;

    // The owned string or `any` of a TYPE_STRING or TYPE_ANY value (the script's getString and
    // getAny).
    string& getString() const;
    CScriptAny& getAny() const;

    bool isInt() const;
    bool isHex() const;
    bool isFloat() const;
    bool isString() const;
    bool isBool() const;
    bool isAny() const;

    bool isPointer() const { return m_Type == TYPE_POINTER; }

    // Frees an owned string or `any` and leaves the variable empty.
    void clear() {
        if (m_Type == TYPE_STRING) {
            string* str = m_Value.str;
            str->~string();
            mem::g_Manager->GetAllocator(VARIABLE_STRING_HEAP)->Free(str);
            m_Value.str = nullptr;
            m_Type = TYPE_NONE;
        } else if (m_Type == TYPE_ANY) {
            m_Value.any->Release();
            m_Value.any = nullptr;
            m_Type = TYPE_NONE;
        }
    }

    // FAKE: clear() out of line (src/as/context.cpp), for the code that clears or destroys a
    // whole array of variables: main has one copy per variable there, which a loop of calls
    // unrolled at compile time and inlined at link time gives (as::Context::finalize, the
    // destructors of Context and Script). The destructor calls it for the same reason.
    void reset();
    void setInt(s32 value) {
        clear();
        m_Type = TYPE_INT;
        m_Value.i = value;
    }

    // Copies another variable's value (an owned string or `any` is copied too; 0x71002a58c4).
    void setVariable(const Variable& variable);
    // Holds a copy of `handle` (TYPE_HANDLE; setVariable's case, out of line at 0x71002a5bdc).
    void setHandle(const ContextHandle& handle);

    // Holds a copy of `any`, or of a value of any script type (the script's constructor from
    // `?&in`).
    void setAny(const CScriptAny& any);
    void setRef(void* ref, s32 typeId);

    void setHex(u32 value) {
        clear();
        m_Type = TYPE_HEX;
        m_Value.hex = value;
    }

    void setString(const string& value) { refString() = value; }

    void setBool(bool value) {
        clear();
        m_Type = TYPE_BOOL;
        m_Value.boolean = value;
    }

    // The script's opAssign: the setters returning the variable.
    Variable& operator=(s32 value) {
        setInt(value);
        return *this;
    }
    Variable& operator=(u32 value) {
        setHex(value);
        return *this;
    }
    Variable& operator=(f32 value) {
        setFloat(value);
        return *this;
    }
    Variable& operator=(const string& value) {
        setString(value);
        return *this;
    }
    Variable& operator=(bool value) {
        setBool(value);
        return *this;
    }
    Variable& operator=(const Variable& variable) {
        setVariable(variable);
        return *this;
    }
    Variable& operator=(const CScriptAny& any) {
        setAny(any);
        return *this;
    }

    void setFloat(f32 value) {
        clear();
        m_Value.f = value;
        m_Type = TYPE_FLOAT;
    }

    void setPointer(void* pointer) {
        clear();
        m_Value.pointer = pointer;
        m_Type = TYPE_POINTER;
    }

    // The value as a reference of the given type, for the script to read and write (the
    // global lw_* natives). An owned string or `any` is freed first; any other value keeps its
    // bits. refInt, refFloat, refBool and refPointer are defined in src/as/variable.cpp.
    s32& refInt();

    u32& refHex() {
        clear();
        m_Type = TYPE_HEX;
        return m_Value.hex;
    }

    f32& refFloat();
    bool& refBool();
    void*& refPointer();

    // The value as a context handle (btl::Drop keeps the event it waits for in one); an owned
    // string or `any` is freed first and the other bits are kept.
    ContextHandle& refHandle() {
        clear();
        m_Type = TYPE_HANDLE;
        return m_Value.handle;
    }

    // An owned string, made empty if the value was not one.
    string& refString();

    // An owned `any`, made empty if the value was not one.
    CScriptAny* refAny() {
        if (m_Type != TYPE_ANY) {
            if (m_Type == TYPE_STRING) {
                string* str = m_Value.str;
                str->~string();
                mem::g_Manager->GetAllocator(VARIABLE_STRING_HEAP)->Free(str);
                m_Value.pointer = nullptr;
                m_Type = TYPE_NONE;
            }
            m_Value.any = new (userAlloc(sizeof(CScriptAny))) CScriptAny(g_Engine);
        }
        m_Type = TYPE_ANY;
        return m_Value.any;
    }

    // The value; a handle fills the whole union, the other types only its first word.
    union Value {
        Value() {}
        ~Value() {}

        s32 i;
        u32 hex;
        f32 f;
        bool boolean;
        string* str;
        CScriptAny* any;
        void* pointer;
        ContextHandle handle;
    } m_Value;
    s32 m_Type;
};

}  // namespace as
