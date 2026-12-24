// The script API of the script manager's own types: the handles to scripts and contexts, as::Variable,
// and the run control bits.

#include <new>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/variable.h"

namespace as {

// The run control bits (as::Context::m_RunCtrl): what part of the game holds a context.
static const s32 AS_RUNCTRL_LEVEL1 = 0x1;
static const s32 AS_RUNCTRL_FIELD = 0x2;
static const s32 AS_RUNCTRL_FIELD_ENEMY = 0x4;
static const s32 AS_RUNCTRL_FIELD_NPC = 0x8;
static const s32 AS_RUNCTRL_FIELD_ENV = 0x10;
static const s32 AS_RUNCTRL_PARTY = 0x20;
static const s32 AS_RUNCTRL_MENU = 0x40;
static const s32 AS_RUNCTRL_BATTLE = 0x80;
static const s32 AS_RUNCTRL_BATTLE_UNIT = 0x100;
static const s32 AS_RUNCTRL_BATTLE_ENV = 0x200;
static const s32 AS_RUNCTRL_PAUSE = 0x400;

}  // namespace as

using namespace as;

/**
 * Natives of the script constructors and destructors (asCALL_CDECL_OBJLAST: the object comes
 * last).
 */
static void ConstructScriptHandle(ScriptHandle* self) {
    new (self) ScriptHandle();
}
static void DestructScriptHandle(ScriptHandle* self) {
    self->~ScriptHandle();
}
static void ConstructContextHandle(ContextHandle* self) {
    new (self) ContextHandle();
}
static void DestructContextHandle(ContextHandle* self) {
    self->~ContextHandle();
}

/** The same for Variable: empty, with each kind of value it can hold, and as a copy. */
static void ConstructVariable(Variable* self) {
    new (self) Variable();
}
static void ConstructVariableS8(s8 value, Variable* self) {
    new (self) Variable(static_cast<s32>(value));
}
static void ConstructVariableU8(u8 value, Variable* self) {
    new (self) Variable(static_cast<u32>(value));
}
static void ConstructVariableS16(s16 value, Variable* self) {
    new (self) Variable(static_cast<s32>(value));
}
static void ConstructVariableU16(u16 value, Variable* self) {
    new (self) Variable(static_cast<u32>(value));
}
static void ConstructVariableS32(s32 value, Variable* self) {
    new (self) Variable(value);
}
static void ConstructVariableU32(u32 value, Variable* self) {
    new (self) Variable(value);
}
static void ConstructVariableF32(f32 value, Variable* self) {
    new (self) Variable(value);
}
static void ConstructVariableString(const string& value, Variable* self) {
    new (self) Variable();
    self->refString() = value;
}
static void ConstructVariableBool(bool value, Variable* self) {
    new (self) Variable(value);
}
static void ConstructVariableCopy(const Variable& value, Variable* self) {
    new (self) Variable();
    self->setVariable(value);
}
static void ConstructVariableAny(const CScriptAny& value, Variable* self) {
    new (self) Variable();
    self->setAny(value);
}
static void ConstructVariableRef(void* ref, s32 typeId, Variable* self) {
    new (self) Variable();
    self->setRef(ref, typeId);
}
static void DestructVariable(Variable* self) {
    self->~Variable();
}

static RegisterNamespace s_Namespace("as");
static RegisterGlobalProperty s_RunCtrlLevel1("as", "const as_s32 AS_RUNCTRL_LEVEL1", &AS_RUNCTRL_LEVEL1);
static RegisterGlobalProperty s_RunCtrlField("as", "const as_s32 AS_RUNCTRL_FIELD", &AS_RUNCTRL_FIELD);
static RegisterGlobalProperty s_RunCtrlFieldEnemy("as", "const as_s32 AS_RUNCTRL_FIELD_ENEMY",
                                                  &AS_RUNCTRL_FIELD_ENEMY);
static RegisterGlobalProperty s_RunCtrlFieldNpc("as", "const as_s32 AS_RUNCTRL_FIELD_NPC",
                                                &AS_RUNCTRL_FIELD_NPC);
static RegisterGlobalProperty s_RunCtrlFieldEnv("as", "const as_s32 AS_RUNCTRL_FIELD_ENV",
                                                &AS_RUNCTRL_FIELD_ENV);
static RegisterGlobalProperty s_RunCtrlParty("as", "const as_s32 AS_RUNCTRL_PARTY", &AS_RUNCTRL_PARTY);
static RegisterGlobalProperty s_RunCtrlMenu("as", "const as_s32 AS_RUNCTRL_MENU", &AS_RUNCTRL_MENU);
static RegisterGlobalProperty s_RunCtrlBattle("as", "const as_s32 AS_RUNCTRL_BATTLE", &AS_RUNCTRL_BATTLE);
static RegisterGlobalProperty s_RunCtrlBattleUnit("as", "const as_s32 AS_RUNCTRL_BATTLE_UNIT",
                                                  &AS_RUNCTRL_BATTLE_UNIT);
static RegisterGlobalProperty s_RunCtrlBattleEnv("as", "const as_s32 AS_RUNCTRL_BATTLE_ENV",
                                                 &AS_RUNCTRL_BATTLE_ENV);
static RegisterGlobalProperty s_RunCtrlPause("as", "const as_s32 AS_RUNCTRL_PAUSE", &AS_RUNCTRL_PAUSE);

static RegisterObjectType s_TypeScriptHandle("as", "ScriptHandle", sizeof(ScriptHandle),
                                             asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static RegisterObjectBehaviour s_ScriptHandleConstruct("as", "ScriptHandle", asFUNCTION(ConstructScriptHandle),
                                                       "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static RegisterObjectBehaviour s_ScriptHandleDestruct("as", "ScriptHandle", asFUNCTION(DestructScriptHandle),
                                                      "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static RegisterObjectMethod s_ScriptHandle_opAssign("as", "ScriptHandle",
                                                    asMETHODPR(ScriptHandle, operator=, (const ScriptHandle&), ScriptHandle&),
                                                    "ScriptHandle &opAssign(const ScriptHandle &)", asCALL_THISCALL);

static RegisterObjectType s_TypeContextHandle("as", "ContextHandle", sizeof(ContextHandle),
                                              asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static RegisterObjectBehaviour s_ContextHandleConstruct("as", "ContextHandle", asFUNCTION(ConstructContextHandle),
                                                        "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static RegisterObjectBehaviour s_ContextHandleDestruct("as", "ContextHandle", asFUNCTION(DestructContextHandle),
                                                       "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static RegisterObjectMethod s_ContextHandle_opAssign("as", "ContextHandle",
                                                     asMETHODPR(ContextHandle, operator=, (const ContextHandle&), ContextHandle&),
                                                     "ContextHandle &opAssign(const ContextHandle &)", asCALL_THISCALL);
static RegisterObjectMethod s_ContextHandle_getLW_Var("as", "ContextHandle",
                                                      asMETHODPR(ContextHandle, getLW_Var, (s32) const, Variable&),
                                                      "Variable& getLW_Var(int no) const", asCALL_THISCALL);

static RegisterObjectType s_TypeVariable("as", "Variable", sizeof(Variable), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static RegisterObjectBehaviour s_VariableConstruct("as", "Variable", asFUNCTION(ConstructVariable), "void f()",
                                                   asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static RegisterObjectBehaviour s_VariableConstructS8("as", "Variable", asFUNCTION(ConstructVariableS8),
                                                     "void f(s8 v)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static RegisterObjectBehaviour s_VariableConstructU8("as", "Variable", asFUNCTION(ConstructVariableU8),
                                                     "void f(u8 v)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static RegisterObjectBehaviour s_VariableConstructS16("as", "Variable", asFUNCTION(ConstructVariableS16),
                                                      "void f(s16 v)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static RegisterObjectBehaviour s_VariableConstructU16("as", "Variable", asFUNCTION(ConstructVariableU16),
                                                      "void f(u16 v)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static RegisterObjectBehaviour s_VariableConstructS32("as", "Variable", asFUNCTION(ConstructVariableS32),
                                                      "void f(int v)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static RegisterObjectBehaviour s_VariableConstructU32("as", "Variable", asFUNCTION(ConstructVariableU32),
                                                      "void f(u32 v)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static RegisterObjectBehaviour s_VariableConstructF32("as", "Variable", asFUNCTION(ConstructVariableF32),
                                                      "void f(f32 v)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static RegisterObjectBehaviour s_VariableConstructString("as", "Variable", asFUNCTION(ConstructVariableString),
                                                         "void f(const string& v)", asBEHAVE_CONSTRUCT,
                                                         asCALL_CDECL_OBJLAST);
static RegisterObjectBehaviour s_VariableConstructBool("as", "Variable", asFUNCTION(ConstructVariableBool),
                                                       "void f(bool v)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static RegisterObjectBehaviour s_VariableConstructCopy("as", "Variable", asFUNCTION(ConstructVariableCopy),
                                                       "void f(const Variable& v)", asBEHAVE_CONSTRUCT,
                                                       asCALL_CDECL_OBJLAST);
static RegisterObjectBehaviour s_VariableConstructAny("as", "Variable", asFUNCTION(ConstructVariableAny),
                                                      "void f(any& v)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static RegisterObjectBehaviour s_VariableConstructRef("as", "Variable", asFUNCTION(ConstructVariableRef),
                                                      "void f(?&in v)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static RegisterObjectBehaviour s_VariableDestruct("as", "Variable", asFUNCTION(DestructVariable), "void f()",
                                                  asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static RegisterObjectMethod s_Variable_getInt("as", "Variable", asMETHODPR(Variable, getInt, () const, s32),
                                              "as_s32 getInt() const", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_getHex("as", "Variable", asMETHODPR(Variable, getHex, () const, u32),
                                              "as_u32 getHex() const", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_getFloat("as", "Variable", asMETHODPR(Variable, getFloat, () const, f32),
                                                "as_f32 getFloat() const", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_getString("as", "Variable",
                                                 asMETHODPR(Variable, getString, () const, string&),
                                                 "string& getString() const", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_getBool("as", "Variable", asMETHODPR(Variable, getBool, () const, bool),
                                               "bool getBool() const", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_getAny("as", "Variable", asMETHODPR(Variable, getAny, () const, CScriptAny&),
                                              "any& getAny() const", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_isInt("as", "Variable", asMETHODPR(Variable, isInt, () const, bool),
                                             "bool isInt() const", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_isHex("as", "Variable", asMETHODPR(Variable, isHex, () const, bool),
                                             "bool isHex() const", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_isFloat("as", "Variable", asMETHODPR(Variable, isFloat, () const, bool),
                                               "bool isFloat() const", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_isString("as", "Variable", asMETHODPR(Variable, isString, () const, bool),
                                                "bool isString() const", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_isBool("as", "Variable", asMETHODPR(Variable, isBool, () const, bool),
                                              "bool isBool() const", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_isAny("as", "Variable", asMETHODPR(Variable, isAny, () const, bool),
                                             "bool isAny() const", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_setInt("as", "Variable", asMETHODPR(Variable, setInt, (s32), void),
                                              "void setInt(const as_s32 v)", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_setHex("as", "Variable", asMETHODPR(Variable, setHex, (u32), void),
                                              "void setHex(const as_u32 v)", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_setFloat("as", "Variable", asMETHODPR(Variable, setFloat, (f32), void),
                                                "void setFloat(const as_f32 v)", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_setString("as", "Variable",
                                                 asMETHODPR(Variable, setString, (const string&), void),
                                                 "void setString(const string& v)", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_setBool("as", "Variable", asMETHODPR(Variable, setBool, (bool), void),
                                               "void setBool(const bool v)", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_setVariable("as", "Variable",
                                                   asMETHODPR(Variable, setVariable, (const Variable&), void),
                                                   "void setVariable(const Variable& v)", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_setAny("as", "Variable", asMETHODPR(Variable, setAny, (const CScriptAny&), void),
                                              "void setAny(const any& v)", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_opAssignS32("as", "Variable", asMETHODPR(Variable, operator=, (s32), Variable&),
                                                   "Variable &opAssign(const int)", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_opAssignU32("as", "Variable", asMETHODPR(Variable, operator=, (u32), Variable&),
                                                   "Variable &opAssign(const u32)", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_opAssignF32("as", "Variable", asMETHODPR(Variable, operator=, (f32), Variable&),
                                                   "Variable &opAssign(const f32)", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_opAssignString("as", "Variable",
                                                      asMETHODPR(Variable, operator=, (const string&), Variable&),
                                                      "Variable &opAssign(const string&)", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_opAssignBool("as", "Variable", asMETHODPR(Variable, operator=, (bool), Variable&),
                                                    "Variable &opAssign(const bool)", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_opAssignVariable("as", "Variable",
                                                        asMETHODPR(Variable, operator=, (const Variable&), Variable&),
                                                        "Variable &opAssign(const Variable&)", asCALL_THISCALL);
static RegisterObjectMethod s_Variable_opAssignAny("as", "Variable",
                                                   asMETHODPR(Variable, operator=, (const CScriptAny&), Variable&),
                                                   "Variable &opAssign(const any&)", asCALL_THISCALL);
