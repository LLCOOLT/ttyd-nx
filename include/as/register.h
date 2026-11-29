#pragma once

// How the game registers its script API. Every script declaration is a static object of one of
// the classes below; its constructor (run by the unit's static initialiser) pushes it onto the
// list of its kind. When as::Manager creates the engine (0x71002f37bc) it walks the eight lists:
// SetDefaultNamespace(record's namespace), the engine call for the kind, SetDefaultNamespace("").
// Global functions are registered with asCALL_CDECL.
//
// The record layouts are read off that walker; the class names are invented. The list heads are
// defined with as::Manager and reached through the GOT. The constructors link the record first
// and fill it in afterwards: the static initialisers match only in that order
// (script/pouch, 0x7100656ae0).

#include "angelscript.h"
#include "types.h"

namespace as {

// engine->SetDefaultNamespace(ns); nothing else (0x71025024c8).
class RegisterNamespace {
public:
    explicit RegisterNamespace(const char* ns) {
        m_Next = s_Head;
        s_Head = this;
        m_Namespace = ns;
    }

    const char* m_Namespace;
    RegisterNamespace* m_Next;

    static RegisterNamespace* s_Head;
};

// engine->RegisterObjectType(name, size, flags) (0x71025024a0).
class RegisterObjectType {
public:
    RegisterObjectType(const char* ns, const char* name, s32 size, asDWORD flags) {
        m_Next = s_Head;
        s_Head = this;
        m_Namespace = ns;
        m_Name = name;
        m_Size = size;
        m_Flags = flags;
    }

    const char* m_Namespace;
    const char* m_Name;
    s32 m_Size;
    asDWORD m_Flags;
    RegisterObjectType* m_Next;

    static RegisterObjectType* s_Head;
};

// engine->RegisterFuncdef(decl) (0x7102502498).
class RegisterFuncdef {
public:
    RegisterFuncdef(const char* ns, const char* decl) {
        m_Next = s_Head;
        s_Head = this;
        m_Namespace = ns;
        m_Declaration = decl;
    }

    const char* m_Namespace;
    const char* m_Declaration;
    RegisterFuncdef* m_Next;

    static RegisterFuncdef* s_Head;
};

// engine->RegisterObjectProperty(obj, decl, offset) (0x71025024a8).
class RegisterObjectProperty {
public:
    RegisterObjectProperty(const char* ns, const char* obj, const char* decl, s32 offset) {
        m_Next = s_Head;
        s_Head = this;
        m_Namespace = ns;
        m_Object = obj;
        m_Declaration = decl;
        m_Offset = offset;
    }

    const char* m_Namespace;
    const char* m_Object;
    const char* m_Declaration;
    s32 m_Offset;
    RegisterObjectProperty* m_Next;

    static RegisterObjectProperty* s_Head;
};

// engine->RegisterObjectBehaviour(obj, behaviour, decl, func, callConv) (0x71025024b0).
class RegisterObjectBehaviour {
public:
    RegisterObjectBehaviour(const char* ns, const char* obj, const asSFuncPtr& func, const char* decl,
                            asEBehaviours behaviour, asDWORD callConv) {
        m_Next = s_Head;
        s_Head = this;
        m_Namespace = ns;
        m_Object = obj;
        m_Function = func;
        m_Declaration = decl;
        m_Behaviour = behaviour;
        m_CallConv = callConv;
    }

    const char* m_Namespace;
    const char* m_Object;
    asSFuncPtr m_Function;
    const char* m_Declaration;
    asEBehaviours m_Behaviour;
    asDWORD m_CallConv;
    RegisterObjectBehaviour* m_Next;

    static RegisterObjectBehaviour* s_Head;
};

// engine->RegisterObjectMethod(obj, decl, func, callConv) (0x71025024b8).
class RegisterObjectMethod {
public:
    RegisterObjectMethod(const char* ns, const char* obj, const asSFuncPtr& func, const char* decl,
                         asDWORD callConv) {
        m_Next = s_Head;
        s_Head = this;
        m_Namespace = ns;
        m_Object = obj;
        m_Function = func;
        m_Declaration = decl;
        m_CallConv = callConv;
    }

    const char* m_Namespace;
    const char* m_Object;
    asSFuncPtr m_Function;
    const char* m_Declaration;
    asDWORD m_CallConv;
    RegisterObjectMethod* m_Next;

    static RegisterObjectMethod* s_Head;
};

// engine->RegisterGlobalFunction(decl, func, asCALL_CDECL) (0x7102502490).
class RegisterGlobalFunction {
public:
    RegisterGlobalFunction(const char* ns, const asSFuncPtr& func, const char* decl) {
        m_Next = s_Head;
        s_Head = this;
        m_Namespace = ns;
        m_Function = func;
        m_Declaration = decl;
    }

    const char* m_Namespace;
    asSFuncPtr m_Function;
    const char* m_Declaration;
    RegisterGlobalFunction* m_Next;

    static RegisterGlobalFunction* s_Head;
};

// engine->RegisterGlobalProperty(decl, ptr) (0x71025024c0).
class RegisterGlobalProperty {
public:
    RegisterGlobalProperty(const char* ns, const char* decl, const void* ptr) {
        m_Next = s_Head;
        s_Head = this;
        m_Namespace = ns;
        m_Declaration = decl;
        m_Pointer = ptr;
    }

    const char* m_Namespace;
    const char* m_Declaration;
    const void* m_Pointer;
    RegisterGlobalProperty* m_Next;

    static RegisterGlobalProperty* s_Head;
};

// Registers the names the scripts use for the number types ("s32", "as_f32", "int32_t", ...);
// the engine set-up calls it (0x71003012b0).
void RegisterTypedefs(asIScriptEngine* engine);

}  // namespace as
