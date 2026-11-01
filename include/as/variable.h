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

namespace as {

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

    s32 getInt() const {
        if (m_Type == TYPE_BOOL) {
            return m_Value.boolean;
        }
        if (m_Type == TYPE_FLOAT) {
            return static_cast<s32>(m_Value.f);
        }
        if (m_Type == TYPE_HEX) {
            return static_cast<s32>(m_Value.hex);
        }
        return m_Value.i;
    }

    u32 getHex() const {
        if (m_Type == TYPE_BOOL) {
            return m_Value.boolean;
        }
        if (m_Type == TYPE_FLOAT) {
            return static_cast<u32>(m_Value.f);
        }
        if (m_Type == TYPE_INT) {
            return static_cast<u32>(m_Value.i);
        }
        return m_Value.hex;
    }

    void* getPointer() const { return m_Value.pointer; }

    bool isPointer() const { return m_Type == TYPE_POINTER; }

    // Frees an owned string or `any` and leaves the variable empty.
    void clear() {
        if (m_Type == TYPE_ANY) {
            m_Value.any->Release();
        } else if (m_Type == TYPE_STRING) {
            string* str = m_Value.str;
            str->~string();
            mem::g_Manager->GetAllocator(VARIABLE_STRING_HEAP)->Free(str);
        } else {
            return;
        }
        m_Value.pointer = nullptr;
        m_Type = TYPE_NONE;
    }

    void setInt(s32 value) {
        clear();
        m_Value.i = value;
        m_Type = TYPE_INT;
    }

    void setPointer(void* pointer) {
        clear();
        m_Value.pointer = pointer;
        m_Type = TYPE_POINTER;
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
