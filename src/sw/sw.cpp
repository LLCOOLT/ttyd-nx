// The script namespace `sw`: the save word and flag types and their natives.

#include "pouch/switch.h"
#include "sw/sw.h"

namespace sw {

const as::string& SwitchName::GetName() const { return m_Name; }

bool SwitchName::IsValid() const { return m_Name != ""; }

gswf::gswf(bool v, const as::string& base, s32 ia, s32 ib, s32 ic) : SwitchName(base, ia, ib, ic) {
    pouch::g_Switch->setGswf(m_Name.c_str(), v);
}

bool gswf::get_v() {
    if (!IsValid()) {
        return false;
    }
    return pouch::g_Switch->getGswf(m_Name.c_str());
}

void gswf::set_v(bool v) {
    if (IsValid()) {
        pouch::g_Switch->setGswf(m_Name.c_str(), v);
    }
}

gsw::gsw(s32 v, const as::string& base, s32 ia, s32 ib, s32 ic) : SwitchName(base, ia, ib, ic) {
    pouch::g_Switch->setGsw(m_Name.c_str(), v);
}

s32 gsw::get_v() {
    if (!IsValid()) {
        return 0;
    }
    return pouch::g_Switch->getGsw(m_Name.c_str());
}

void gsw::set_v(s32 v) {
    if (IsValid()) {
        pouch::g_Switch->setGsw(m_Name.c_str(), v);
    }
}

lswf::lswf(bool v, const as::string& base, s32 ia, s32 ib, s32 ic) : SwitchName(base, ia, ib, ic) {
    pouch::g_Switch->setLswf(LOCAL_GROUP, m_Name.c_str(), v);
}

bool lswf::get_v() {
    if (!IsValid()) {
        return false;
    }
    return pouch::g_Switch->getLswf(LOCAL_GROUP, m_Name.c_str());
}

void lswf::set_v(bool v) {
    if (IsValid()) {
        pouch::g_Switch->setLswf(LOCAL_GROUP, m_Name.c_str(), v);
    }
}

lsw::lsw(s32 v, const as::string& base, s32 ia, s32 ib, s32 ic) : SwitchName(base, ia, ib, ic) {
    pouch::g_Switch->setLsw(LOCAL_GROUP, m_Name.c_str(), v);
}

s32 lsw::get_v() {
    if (!IsValid()) {
        return 0;
    }
    return pouch::g_Switch->getLsw(LOCAL_GROUP, m_Name.c_str());
}

void lsw::set_v(s32 v) {
    if (IsValid()) {
        pouch::g_Switch->setLsw(LOCAL_GROUP, m_Name.c_str(), v);
    }
}

}  // namespace sw
