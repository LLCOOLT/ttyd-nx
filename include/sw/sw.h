#pragma once

// The script types of namespace `sw`: handles to one save word or flag, by name.
//   gsw  / gswf : a global word / flag (pouch::Switch::m_Gsw / m_Gswf)
//   lsw  / lswf : a local word / flag of the current area ("COURCE" group)
// Each object holds only the name. GetName, SetName and IsValid are one function for all four
// types (the registrations share their addresses), so they belong to a common base.

#include "as/string.h"
#include "types.h"

namespace sw {

// The group that sw::lsw and sw::lswf use (the spelling is the game's).
constexpr const char* LOCAL_GROUP = "COURCE";

class SwitchName {
public:
    SwitchName() { m_Name = as::string(""); }
    SwitchName(const as::string& base, s32 ia, s32 ib, s32 ic) { SetName(base, ia, ib, ic); }
    SwitchName(const SwitchName& other) { m_Name = other.m_Name; }

    const as::string& GetName() const;                                     // 0x710086ddd4
    // The name is `base`, followed by "_A<ia>", ... for each index that is not negative.
    // FAKE: hidden until it is decompiled in src/sw/sw.cpp, so the registration takes its address
    // with adrp/add as from its own file.
    __attribute__((visibility("hidden"))) void SetName(const as::string& base, s32 ia = -1, s32 ib = -1,
                                                       s32 ic = -1);  // 0x710086ddd8
    bool IsValid() const;                                                  // 0x710086e610

protected:
    as::string m_Name;
};

class gswf : public SwitchName {
public:
    gswf() {}
    gswf(const as::string& base, s32 ia, s32 ib, s32 ic) : SwitchName(base, ia, ib, ic) {}
    gswf(bool v, const as::string& base, s32 ia, s32 ib, s32 ic);

    bool get_v();          // 0x710086dd20
    void set_v(bool v);    // 0x710086dd78
};

class gsw : public SwitchName {
public:
    gsw() {}
    gsw(const as::string& base, s32 ia, s32 ib, s32 ic) : SwitchName(base, ia, ib, ic) {}
    gsw(s32 v, const as::string& base, s32 ia, s32 ib, s32 ic);

    s32 get_v();           // 0x710086e7c0
    void set_v(s32 v);     // 0x710086e818
};

class lswf : public SwitchName {
public:
    lswf() {}
    lswf(const as::string& base, s32 ia, s32 ib, s32 ic) : SwitchName(base, ia, ib, ic) {}
    lswf(bool v, const as::string& base, s32 ia, s32 ib, s32 ic);

    bool get_v();          // 0x710086ea20
    void set_v(bool v);    // 0x710086ea80
};

class lsw : public SwitchName {
public:
    lsw() {}
    lsw(const as::string& base, s32 ia, s32 ib, s32 ic) : SwitchName(base, ia, ib, ic) {}
    lsw(s32 v, const as::string& base, s32 ia, s32 ib, s32 ic);

    s32 get_v();           // 0x710086ec90
    void set_v(s32 v);     // 0x710086ecf0
};

}  // namespace sw
