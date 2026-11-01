#pragma once

// A script value of any of the script's basic types (RTTI class as::Variable, registered to the
// script as `as::Variable`, 0x28 bytes). It holds one value and its type; a string or an `any`
// is owned through a pointer and freed when the value changes or the variable is destroyed.
// The getters and setters are inline: every user inlines them, and the copies the script calls
// are out of line next to the registration (getInt 0x71002082f8, setInt 0x7100314dec, ...).
//
// Natives that keep state across NATIVE_WAIT calls store it in the context's work variable
// (as::Context::m_NativeWork) or in a Variable the script passes back to them.

#include <new>

#include "../add_on/scriptany/scriptany.h"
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
    };

    Variable() {
        m_Type = TYPE_NONE;
        m_Value.pointer = nullptr;
    }
    // A pointer value (TYPE_POINTER): the work objects of natives that wait on something.
    explicit Variable(void* pointer) {
        m_Type = TYPE_POINTER;
        m_Value.pointer = pointer;
    }
    virtual ~Variable();

    // The conversions test the other types in the order of their values. clang turns such a
    // chain into a switch that it lowers in reverse source order, which gives the game's
    // `cmp #5`, `cmp #3` and the dead `cmp #2` of the last case (getInt 0x71002082f8).
    s32 getInt() const {
        if (m_Type == TYPE_HEX) {
            return static_cast<s32>(m_Value.hex);
        }
        if (m_Type == TYPE_FLOAT) {
            return static_cast<s32>(m_Value.f);
        }
        if (m_Type == TYPE_BOOL) {
            return m_Value.boolean;
        }
        return m_Value.i;
    }

    u32 getHex() const {
        if (m_Type == TYPE_INT) {
            return static_cast<u32>(m_Value.i);
        }
        if (m_Type == TYPE_FLOAT) {
            return static_cast<u32>(m_Value.f);
        }
        if (m_Type == TYPE_BOOL) {
            return m_Value.boolean;
        }
        return m_Value.hex;
    }

    f32 getFloat() const {
        if (m_Type == TYPE_INT) {
            return static_cast<f32>(m_Value.i);
        }
        if (m_Type == TYPE_HEX) {
            return static_cast<f32>(m_Value.hex);
        }
        if (m_Type == TYPE_BOOL) {
            return static_cast<f32>(m_Value.boolean);
        }
        return m_Value.f;
    }

    void* getPointer() const { return m_Value.pointer; }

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

    void setInt(s32 value) {
        clear();
        m_Value.i = value;
        m_Type = TYPE_INT;
    }

    // Copies another variable's value (an owned string or `any` is copied too; 0x71002a58c4).
    void setVariable(const Variable& variable);

    // Holds a copy of `any` (0x71002087b8). Not decompiled yet.
    void setAny(const CScriptAny& any);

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
    // bits. Out of line at 0x7100208494 (int), 0x7100208524 (float), 0x7100208638 (bool).
    s32& refInt() {
        clear();
        m_Type = TYPE_INT;
        return m_Value.i;
    }

    u32& refHex() {
        clear();
        m_Type = TYPE_HEX;
        return m_Value.hex;
    }

    f32& refFloat() {
        clear();
        m_Type = TYPE_FLOAT;
        return m_Value.f;
    }

    bool& refBool() {
        clear();
        m_Type = TYPE_BOOL;
        return m_Value.boolean;
    }

    // An owned string, made empty if the value was not one (0x71002085b4).
    string& refString() {
        if (m_Type != TYPE_STRING) {
            if (m_Type == TYPE_ANY) {
                m_Value.any->Release();
                m_Value.pointer = nullptr;
                m_Type = TYPE_NONE;
            }
            string* str = static_cast<string*>(
                mem::g_Manager->Alloc(sizeof(string), 0x20, VARIABLE_STRING_HEAP));
            new (str) string();
            m_Value.str = str;
            *str = "";
        }
        m_Type = TYPE_STRING;
        return *m_Value.str;
    }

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

    union {
        s32 i;
        u32 hex;
        f32 f;
        bool boolean;
        string* str;
        CScriptAny* any;
        void* pointer;
    } m_Value;
    u8 pad_10[0x20 - 0x10];
    s32 m_Type;
};

}  // namespace as
