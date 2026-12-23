// as::Variable: the members the script and other units call out of line.

#include "as/variable.h"

#include "as/context.h"
#include "as/script.h"

namespace as {

Variable::~Variable() { clear(); }

Variable::Variable(s32 value) {
    m_Value.pointer = nullptr;
    m_Type = TYPE_INT;
    m_Value.i = value;
}

/**
 * The value converted to the type asked for. The conversions test the other types in the order of their
 * values.
 */
s32 Variable::getInt() const {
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

/** The value as a number, from text in hexadecimal. */
u32 Variable::getHex() const {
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

/** The value as a number with a fraction. */
f32 Variable::getFloat() const {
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

/** The owned string or `any` of a TYPE_STRING or TYPE_ANY value (the script's getString and getAny). */
string& Variable::getString() const {
    return *m_Value.str;
}

/** The value as true or false. */
bool Variable::getBool() const {
    if (m_Type == TYPE_INT) {
        return m_Value.i != 0;
    }
    if (m_Type == TYPE_HEX) {
        return m_Value.hex != 0;
    }
    if (m_Type == TYPE_FLOAT) {
        return m_Value.f != 0.0f;
    }
    return m_Value.boolean;
}

CScriptAny& Variable::getAny() const {
    return *m_Value.any;
}

// FAKE: noinline: main calls it out of line from callers such as Variable::setVariable.
__attribute__((noinline)) ContextHandle Variable::getHandle() const {
    return ContextHandle(m_Value.handle.get());
}

/**
 * The value as a reference of the given type, for the script to read and write (the global lw_*
 * natives). An owned string or `any` is freed first; any other value keeps its bits. refInt, refFloat,
 * refBool and refPointer are defined in src/as/variable.cpp.
 */
s32& Variable::refInt() {
    clear();
    m_Type = TYPE_INT;
    return m_Value.i;
}

/** The value itself, to change it. Only for a variable of this type; the same for the two below. */
f32& Variable::refFloat() {
    clear();
    m_Type = TYPE_FLOAT;
    return m_Value.f;
}

/** An owned string, made empty if the value was not one. */
string& Variable::refString() {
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

bool& Variable::refBool() {
    clear();
    m_Type = TYPE_BOOL;
    return m_Value.boolean;
}

void*& Variable::refPointer() {
    clear();
    m_Type = TYPE_POINTER;
    return m_Value.pointer;
}

bool Variable::isInt() const {
    return m_Type == TYPE_INT;
}

bool Variable::isHex() const {
    return m_Type == TYPE_HEX;
}

bool Variable::isFloat() const {
    return m_Type == TYPE_FLOAT;
}

bool Variable::isString() const {
    return m_Type == TYPE_STRING;
}

bool Variable::isBool() const {
    return m_Type == TYPE_BOOL;
}

bool Variable::isAny() const {
    return m_Type == TYPE_ANY;
}

// FAKE: noinline: main calls it out of line from callers such as Variable::setVariable.
__attribute__((noinline)) void Variable::setAny(const CScriptAny& any) {
    *refAny() = any;
}

void Variable::setRef(void* ref, s32 typeId) {
    refAny()->Store(ref, typeId);
}

}  // namespace as
