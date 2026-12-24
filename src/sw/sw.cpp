// The script namespace `sw`: the types for save words and save flags, and the script functions for them.

#include <stdio.h>

#include <new>

#include "as/context.h"
#include "as/register.h"
#include "pouch/gsw_event.h"
#include "pouch/switch.h"
#include "sw/sw.h"
#include "snd/fnd/crc32.h"
#include "snd/fnd/string_find.h"

namespace pouch {
// The numbers of the story events by name (src/pouch/script.cpp).
// Kept (possibly original): hidden visibility, here and below: other files reach it directly.
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<s32> s_GswEventTable;
}  // namespace pouch

namespace sw {

/** The name of the switch. */
const as::string& SwitchName::GetName() const {
    return m_Name;
}

/**
 * The name is `base` with "_A<ia>" if `ia` is not negative, then "B<ib>" if `ib` is not either,
 * then "C<ic>" if `ic` is not.
 */
void SwitchName::SetName(const as::string& base, s32 ia, s32 ib, s32 ic) {
    if (ia < 0) {
        m_Name = base;
        return;
    }
    if (ib < 0) {
        m_Name = as::string(base + "_A" + std::to_string(ia).c_str());
        return;
    }
    if (ic < 0) {
        m_Name = as::string(base + "_A" + std::to_string(ia).c_str() + "B" + std::to_string(ib).c_str());
        return;
    }
    m_Name = as::string(base + "_A" + std::to_string(ia).c_str() + "B" + std::to_string(ib).c_str() + "C" + std::to_string(ic).c_str());
}

/** Whether the switch has a name. */
bool SwitchName::IsValid() const {
    return m_Name != "";
}

/** Names the global flag `base` with up to three numbers and sets it to `v`. */
gswf::gswf(bool v, const as::string& base, s32 ia, s32 ib, s32 ic) : SwitchName(base, ia, ib, ic) {
    pouch::g_Switch->setGswf(m_Name.c_str(), v);
}

/** The flag's value, false without a name. */
bool gswf::get_v() {
    if (!IsValid()) {
        return false;
    }
    return pouch::g_Switch->getGswf(m_Name.c_str());
}

/** Sets the flag, if it has a name. */
void gswf::set_v(bool v) {
    if (IsValid()) {
        pouch::g_Switch->setGswf(m_Name.c_str(), v);
    }
}

/** Names the global word `base` with up to three numbers and sets it to `v`. */
gsw::gsw(s32 v, const as::string& base, s32 ia, s32 ib, s32 ic) : SwitchName(base, ia, ib, ic) {
    pouch::g_Switch->setGsw(m_Name.c_str(), v);
}

/** The word's value, 0 without a name. */
s32 gsw::get_v() {
    if (!IsValid()) {
        return 0;
    }
    return pouch::g_Switch->getGsw(m_Name.c_str());
}

/** Sets the word, if it has a name. */
void gsw::set_v(s32 v) {
    if (IsValid()) {
        pouch::g_Switch->setGsw(m_Name.c_str(), v);
    }
}

/** Names the local flag `base` with up to three numbers and sets it to `v`. */
lswf::lswf(bool v, const as::string& base, s32 ia, s32 ib, s32 ic) : SwitchName(base, ia, ib, ic) {
    pouch::g_Switch->setLswf(LOCAL_GROUP, m_Name.c_str(), v);
}

/** The flag's value on this map, false without a name. */
bool lswf::get_v() {
    if (!IsValid()) {
        return false;
    }
    return pouch::g_Switch->getLswf(LOCAL_GROUP, m_Name.c_str());
}

/** Sets the map's flag, if it has a name. */
void lswf::set_v(bool v) {
    if (IsValid()) {
        pouch::g_Switch->setLswf(LOCAL_GROUP, m_Name.c_str(), v);
    }
}

/** Names the local word `base` with up to three numbers and sets it to `v`. */
lsw::lsw(s32 v, const as::string& base, s32 ia, s32 ib, s32 ic) : SwitchName(base, ia, ib, ic) {
    pouch::g_Switch->setLsw(LOCAL_GROUP, m_Name.c_str(), v);
}

/** The word's value on this map, 0 without a name. */
s32 lsw::get_v() {
    if (!IsValid()) {
        return 0;
    }
    return pouch::g_Switch->getLsw(LOCAL_GROUP, m_Name.c_str());
}

/** Sets the map's word, if it has a name. */
void lsw::set_v(s32 v) {
    if (IsValid()) {
        pouch::g_Switch->setLsw(LOCAL_GROUP, m_Name.c_str(), v);
    }
}

}  // namespace sw

// The script behaviours of the four switch types (asCALL_CDECL_OBJLAST: the object comes last).

/** The script constructor of a switch without a name. */
template <class T>
static void Construct(T* self) {
    new (self) T();
}

/** The script constructor from a name with up to three numbers in it. */
template <class T>
static void ConstructNamed(const as::string& base, s32 ia, s32 ib, s32 ic, T* self) {
    new (self) T(base, ia, ib, ic);
}

/** The script constructor that also sets the switch to `v`. */
template <class T, class V>
static void ConstructWithValue(V v, const as::string& base, s32 ia, s32 ib, s32 ic, T* self) {
    new (self) T(v, base, ia, ib, ic);
}

/** The script copy constructor. */
template <class T>
static void ConstructCopy(const T& other, T* self) {
    new (self) T(other);
}

/** The script destructor. */
template <class T>
static void Destruct(T* self) {
    self->~T();
}

/** Clears the local switches of `group`. */
static void ClearGroup(const as::string& group) {
    as::Context::current()->done();
    pouch::g_Switch->clearGroup(group.c_str());
}

/** The script constructor of sw::GswEvent. */
static void ConstructGswEvent(pouch::GswEvent* self) {
    new (self) pouch::GswEvent();
}

/** The script destructor of sw::GswEvent. */
static void DestructGswEvent(pouch::GswEvent* self) {
    self->~GswEvent();
}

/** The number of the story event called `v`, which must exist. */
static s32 ConvertNo(const as::string& v) {
    const char* name = v.c_str();
    u32 hash = snd::fnd::CalcCrc32(name, 0);
    return *(*snd::fnd::StringFind<s32>::Search(pouch::s_GswEventTable.m_Sorted,
                                                pouch::s_GswEventTable.m_Count, hash, name, 0))
                ->m_Data;
}

/** The number of the story event called `v`, plus `offset`. */
static s32 ConvertNo(const as::string& v, s32 offset) {
    const char* name = v.c_str();
    u32 hash = snd::fnd::CalcCrc32(name, 0);
    return *(*snd::fnd::StringFind<s32>::Search(pouch::s_GswEventTable.m_Sorted,
                                                pouch::s_GswEventTable.m_Count, hash, name, 0))
                ->m_Data +
           offset;
}

/** The script API of namespace `sw`. */
static as::RegisterNamespace s_Namespace("sw");
static as::RegisterObjectType s_gswf("sw", "gswf", sizeof(sw::gswf), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_gswf_construct("sw", "gswf", asFUNCTION(Construct<sw::gswf>), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_gswf_construct2("sw", "gswf", asFUNCTION(ConstructNamed<sw::gswf>), "void f(const string& b, s32 ia=-1, s32 ib=-1, s32 ic=-1)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_gswf_construct3("sw", "gswf", asFUNCTIONPR((ConstructWithValue<sw::gswf, bool>), (bool, const as::string&, s32, s32, s32, sw::gswf*), void), "void f(bool v, const string& b, s32 ia=-1, s32 ib=-1, s32 ic=-1)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_gswf_construct4("sw", "gswf", asFUNCTION(ConstructCopy<sw::gswf>), "void f(const gswf& v)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_gswf_destruct("sw", "gswf", asFUNCTION(Destruct<sw::gswf>), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_gswf_get_v("sw", "gswf", asMETHOD(sw::gswf, get_v), "bool get_v() property", asCALL_THISCALL);
static as::RegisterObjectMethod s_gswf_set_v("sw", "gswf", asMETHOD(sw::gswf, set_v), "void set_v(bool v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_gswf_GetName("sw", "gswf", asMETHOD(sw::gswf, GetName), "const string& GetName() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_gswf_SetName("sw", "gswf", asMETHOD(sw::gswf, SetName), "void SetName(const string& b, s32 ia=-1, s32 ib=-1, s32 ic=-1)", asCALL_THISCALL);
static as::RegisterObjectMethod s_gswf_IsValid("sw", "gswf", asMETHOD(sw::gswf, IsValid), "bool IsValid() const", asCALL_THISCALL);
static as::RegisterObjectType s_gsw("sw", "gsw", sizeof(sw::gsw), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_gsw_construct("sw", "gsw", asFUNCTION(Construct<sw::gsw>), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_gsw_construct2("sw", "gsw", asFUNCTION(ConstructNamed<sw::gsw>), "void f(const string& b, s32 ia=-1, s32 ib=-1, s32 ic=-1)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_gsw_construct3("sw", "gsw", asFUNCTIONPR((ConstructWithValue<sw::gsw, s32>), (s32, const as::string&, s32, s32, s32, sw::gsw*), void), "void f(int v, const string& b, s32 ia=-1, s32 ib=-1, s32 ic=-1)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_gsw_construct4("sw", "gsw", asFUNCTION(ConstructCopy<sw::gsw>), "void f(const gsw& v)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_gsw_destruct("sw", "gsw", asFUNCTION(Destruct<sw::gsw>), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_gsw_get_v("sw", "gsw", asMETHOD(sw::gsw, get_v), "int get_v() property", asCALL_THISCALL);
static as::RegisterObjectMethod s_gsw_set_v("sw", "gsw", asMETHOD(sw::gsw, set_v), "void set_v(int v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_gsw_GetName("sw", "gsw", asMETHOD(sw::gsw, GetName), "const string& GetName() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_gsw_SetName("sw", "gsw", asMETHOD(sw::gsw, SetName), "void SetName(const string& b, s32 ia=-1, s32 ib=-1, s32 ic=-1)", asCALL_THISCALL);
static as::RegisterObjectMethod s_gsw_IsValid("sw", "gsw", asMETHOD(sw::gsw, IsValid), "bool IsValid() const", asCALL_THISCALL);
static as::RegisterObjectType s_lswf("sw", "lswf", sizeof(sw::lswf), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_lswf_construct("sw", "lswf", asFUNCTION(Construct<sw::lswf>), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_lswf_construct2("sw", "lswf", asFUNCTION(ConstructNamed<sw::lswf>), "void f(const string& b, s32 ia=-1, s32 ib=-1, s32 ic=-1)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_lswf_construct3("sw", "lswf", asFUNCTIONPR((ConstructWithValue<sw::lswf, bool>), (bool, const as::string&, s32, s32, s32, sw::lswf*), void), "void f(bool v, const string& b, s32 ia=-1, s32 ib=-1, s32 ic=-1)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_lswf_construct4("sw", "lswf", asFUNCTION(ConstructCopy<sw::lswf>), "void f(const lswf& v)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_lswf_destruct("sw", "lswf", asFUNCTION(Destruct<sw::lswf>), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_lswf_get_v("sw", "lswf", asMETHOD(sw::lswf, get_v), "bool get_v() property", asCALL_THISCALL);
static as::RegisterObjectMethod s_lswf_set_v("sw", "lswf", asMETHOD(sw::lswf, set_v), "void set_v(bool v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_lswf_GetName("sw", "lswf", asMETHOD(sw::lswf, GetName), "const string& GetName() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_lswf_SetName("sw", "lswf", asMETHOD(sw::lswf, SetName), "void SetName(const string& b, s32 ia=-1, s32 ib=-1, s32 ic=-1)", asCALL_THISCALL);
static as::RegisterObjectMethod s_lswf_IsValid("sw", "lswf", asMETHOD(sw::lswf, IsValid), "bool IsValid() const", asCALL_THISCALL);
static as::RegisterObjectType s_lsw("sw", "lsw", sizeof(sw::lsw), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_lsw_construct("sw", "lsw", asFUNCTION(Construct<sw::lsw>), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_lsw_construct2("sw", "lsw", asFUNCTION(ConstructNamed<sw::lsw>), "void f(const string& b, s32 ia=-1, s32 ib=-1, s32 ic=-1)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_lsw_construct3("sw", "lsw", asFUNCTIONPR((ConstructWithValue<sw::lsw, s32>), (s32, const as::string&, s32, s32, s32, sw::lsw*), void), "void f(int v, const string& b, s32 ia=-1, s32 ib=-1, s32 ic=-1)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_lsw_construct4("sw", "lsw", asFUNCTION(ConstructCopy<sw::lsw>), "void f(const lsw& v)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_lsw_destruct("sw", "lsw", asFUNCTION(Destruct<sw::lsw>), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_lsw_get_v("sw", "lsw", asMETHOD(sw::lsw, get_v), "int get_v() property", asCALL_THISCALL);
static as::RegisterObjectMethod s_lsw_set_v("sw", "lsw", asMETHOD(sw::lsw, set_v), "void set_v(int v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_lsw_GetName("sw", "lsw", asMETHOD(sw::lsw, GetName), "const string& GetName() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_lsw_SetName("sw", "lsw", asMETHOD(sw::lsw, SetName), "void SetName(const string& b, s32 ia=-1, s32 ib=-1, s32 ic=-1)", asCALL_THISCALL);
static as::RegisterObjectMethod s_lsw_IsValid("sw", "lsw", asMETHOD(sw::lsw, IsValid), "bool IsValid() const", asCALL_THISCALL);
static as::RegisterGlobalFunction s_ClearGroup("sw", asFUNCTION(ClearGroup), "void ClearGroup(const string& group_name)");
static as::RegisterObjectType s_GswEvent("sw", "GswEvent", sizeof(pouch::GswEvent), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_GswEvent_construct("sw", "GswEvent", asFUNCTION(ConstructGswEvent), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_GswEvent_destruct("sw", "GswEvent", asFUNCTION(DestructGswEvent), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_GswEvent_get_v("sw", "GswEvent", asMETHOD(pouch::GswEvent, get_v), "string get_v() property", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_get_no("sw", "GswEvent", asMETHOD(pouch::GswEvent, get_no), "int get_no() property", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_set_v("sw", "GswEvent", asMETHOD(pouch::GswEvent, set_v), "void set_v(const string& v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_set_no("sw", "GswEvent", asMETHOD(pouch::GswEvent, set_no), "void set_no(int v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_set_v_direct("sw", "GswEvent", asMETHOD(pouch::GswEvent, set_v_direct), "void set_v_direct(const string& v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_set_no_direct("sw", "GswEvent", asMETHOD(pouch::GswEvent, set_no_direct), "void set_no_direct(int v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_GetDbgCode("sw", "GswEvent", asMETHOD(pouch::GswEvent, GetDbgCode), "as::string GetDbgCode() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_CompareBW("sw", "GswEvent", asMETHODPR(pouch::GswEvent, CompareBW, (const as::string&, const as::string&) const, bool), "bool CompareBW(const as::string& s, const as::string& e) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_CompareE("sw", "GswEvent", asMETHODPR(pouch::GswEvent, CompareE, (const as::string&) const, bool), "bool CompareE(const as::string& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_CompareNE("sw", "GswEvent", asMETHODPR(pouch::GswEvent, CompareNE, (const as::string&) const, bool), "bool CompareNE(const as::string& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_CompareLE("sw", "GswEvent", asMETHODPR(pouch::GswEvent, CompareLE, (const as::string&) const, bool), "bool CompareLE(const as::string& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_CompareSE("sw", "GswEvent", asMETHODPR(pouch::GswEvent, CompareSE, (const as::string&) const, bool), "bool CompareSE(const as::string& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_CompareL("sw", "GswEvent", asMETHODPR(pouch::GswEvent, CompareL, (const as::string&) const, bool), "bool CompareL(const as::string& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_CompareS("sw", "GswEvent", asMETHODPR(pouch::GswEvent, CompareS, (const as::string&) const, bool), "bool CompareS(const as::string& v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_CompareBW2("sw", "GswEvent", asMETHODPR(pouch::GswEvent, CompareBW, (const as::string&, s32) const, bool), "bool CompareBW(const as::string& s, as_s32 e) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_CompareBW3("sw", "GswEvent", asMETHODPR(pouch::GswEvent, CompareBW, (s32, const as::string&) const, bool), "bool CompareBW(as_s32 s, const as::string& e) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_CompareBW4("sw", "GswEvent", asMETHODPR(pouch::GswEvent, CompareBW, (s32, s32) const, bool), "bool CompareBW(as_s32 s, as_s32 e) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_CompareE2("sw", "GswEvent", asMETHODPR(pouch::GswEvent, CompareE, (s32) const, bool), "bool CompareE(as_s32 v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_CompareNE2("sw", "GswEvent", asMETHODPR(pouch::GswEvent, CompareNE, (s32) const, bool), "bool CompareNE(as_s32 v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_CompareLE2("sw", "GswEvent", asMETHODPR(pouch::GswEvent, CompareLE, (s32) const, bool), "bool CompareLE(as_s32 v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_CompareSE2("sw", "GswEvent", asMETHODPR(pouch::GswEvent, CompareSE, (s32) const, bool), "bool CompareSE(as_s32 v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_CompareL2("sw", "GswEvent", asMETHODPR(pouch::GswEvent, CompareL, (s32) const, bool), "bool CompareL(as_s32 v) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_GswEvent_CompareS2("sw", "GswEvent", asMETHODPR(pouch::GswEvent, CompareS, (s32) const, bool), "bool CompareS(as_s32 v) const", asCALL_THISCALL);
static as::RegisterGlobalFunction s_ConvertNo("sw", asFUNCTIONPR(ConvertNo, (const as::string&), s32), "int ConvertNo(const string& v)");
static as::RegisterGlobalFunction s_ConvertNo2("sw", asFUNCTIONPR(ConvertNo, (const as::string&, s32), s32), "int ConvertNo(const string& v, int offset)");
