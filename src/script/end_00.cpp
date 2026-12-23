// The script namespace `end_00`: string-keyed dictionaries for the ending's scripts, and the
// ending's crowd of NPCs (the audience and the characters of the parade).

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "script/game.h"
#include "wld/fld/nannpc.h"

using wld::fld::nannpc::NanNpc;

// An iterator over a DictionaryStrU64 (script type DictionaryStrU64Iterator).
class DictionaryStrU64Iterator : private std::map<as::string, u64>::iterator {
public:
    typedef std::map<as::string, u64>::iterator Base;

    DictionaryStrU64Iterator() {}
    DictionaryStrU64Iterator(const Base& it) : Base(it) {}
    virtual ~DictionaryStrU64Iterator() {}

    DictionaryStrU64Iterator& opAssign(const DictionaryStrU64Iterator& other) {
        Base::operator=(other);
        return *this;
    }
    bool opEquals(const DictionaryStrU64Iterator& other) {
        const Base it = other;
        return static_cast<const Base&>(*this) == it;
    }
    DictionaryStrU64Iterator& opPreInc() {
        Base::operator++();
        return *this;
    }
    DictionaryStrU64Iterator& opPostInc() {
        Base::operator++(0);
        return *this;
    }
    DictionaryStrU64Iterator& opPreDec() {
        Base::operator--();
        return *this;
    }
    DictionaryStrU64Iterator& opPostDec() {
        Base::operator--(0);
        return *this;
    }
    as::string get_Key() { return (*this)->first; }
    void set_Value(u64 v) { (*this)->second = v; }
    u64 get_Value() { return (*this)->second; }
};

// A dictionary of u64 values by string (script type DictionaryStrU64).
class DictionaryStrU64 {
public:
    typedef std::map<as::string, u64> Map;

    s32 get_Count() const { return m_Map.size(); }
    bool get_IsEmpty() const { return m_Map.empty(); }

    // All keys of the dictionary, in order.
    CScriptArray* get_Keys() {
        CScriptArray* keys = CScriptArray::Create(as::g_ScriptEngine->GetTypeInfoByDecl("array<string>"), m_Map.size());
        u32 i = 0;
        for (Map::iterator it = m_Map.begin(); it != m_Map.end(); ++it) {
            keys->SetValue(i++, const_cast<as::string*>(&it->first));
        }
        return keys;
    }

    // Empties the dictionary.
    void Clear() { m_Map.clear(); }

    // Removes `key`. Returns whether it was there.
    bool Remove(const as::string& key) { return m_Map.erase(key) != 0; }

    // Removes `key` and gives its value. Returns whether it was there.
    bool Remove(const as::string& key, u64& value) {
        if (m_Map.count(key) == 0) {
            return false;
        }
        value = m_Map.at(key);
        return m_Map.erase(key) != 0;
    }

    // Adds `key` with a value, unless it is there already.
    void Add(const as::string& key, const u64& value) {
        if (m_Map.count(key) == 0) {
            m_Map.insert(Map::value_type(key, value));
        }
    }

    // Adds `key` with a value. Returns false when it is there already.
    bool TryAdd(const as::string& key, const u64& value) {
        if (m_Map.count(key) != 0) {
            return false;
        }
        m_Map.insert(Map::value_type(key, value));
        return true;
    }

    // Adds nothing in spite of its name: it only tells whether `key` is there.
    bool TryAdd(const as::string& key) { return m_Map.count(key) != 0; }

    // The first entry of the dictionary.
    DictionaryStrU64Iterator begin() { return DictionaryStrU64Iterator(m_Map.begin()); }
    // The end of the dictionary, behind the last entry.
    DictionaryStrU64Iterator end() { return DictionaryStrU64Iterator(m_Map.end()); }

    u64& opIndex(const as::string& key) { return m_Map.at(key); }
    const u64& opIndex(const as::string& key) const { return m_Map.at(key); }

    Map m_Map;
};

// An iterator over a DictionaryStrS32 (script type DictionaryStrS32Iterator).
class DictionaryStrS32Iterator : private std::map<as::string, s32>::iterator {
public:
    typedef std::map<as::string, s32>::iterator Base;

    DictionaryStrS32Iterator() {}
    DictionaryStrS32Iterator(const Base& it) : Base(it) {}
    virtual ~DictionaryStrS32Iterator() {}

    DictionaryStrS32Iterator& opAssign(const DictionaryStrS32Iterator& other) {
        Base::operator=(other);
        return *this;
    }
    bool opEquals(const DictionaryStrS32Iterator& other) {
        const Base it = other;
        return static_cast<const Base&>(*this) == it;
    }
    DictionaryStrS32Iterator& opPreInc() {
        Base::operator++();
        return *this;
    }
    DictionaryStrS32Iterator& opPostInc() {
        Base::operator++(0);
        return *this;
    }
    DictionaryStrS32Iterator& opPreDec() {
        Base::operator--();
        return *this;
    }
    DictionaryStrS32Iterator& opPostDec() {
        Base::operator--(0);
        return *this;
    }
    as::string get_Key() { return (*this)->first; }
    void set_Value(s32 v) { (*this)->second = v; }
    s32 get_Value() { return (*this)->second; }
};

// A dictionary of s32 values by string (script type DictionaryStrS32).
class DictionaryStrS32 {
public:
    typedef std::map<as::string, s32> Map;

    s32 get_Count() const { return m_Map.size(); }
    bool get_IsEmpty() const { return m_Map.empty(); }

    // All keys of the dictionary, in order.
    CScriptArray* get_Keys() {
        CScriptArray* keys = CScriptArray::Create(as::g_ScriptEngine->GetTypeInfoByDecl("array<string>"), m_Map.size());
        u32 i = 0;
        for (Map::iterator it = m_Map.begin(); it != m_Map.end(); ++it) {
            keys->SetValue(i++, const_cast<as::string*>(&it->first));
        }
        return keys;
    }

    // Empties the dictionary.
    void Clear() { m_Map.clear(); }

    // Removes `key`. Returns whether it was there.
    bool Remove(const as::string& key) { return m_Map.erase(key) != 0; }

    // Removes `key` and gives its value. Returns whether it was there.
    bool Remove(const as::string& key, s32& value) {
        if (m_Map.count(key) == 0) {
            return false;
        }
        value = m_Map.at(key);
        return m_Map.erase(key) != 0;
    }

    // Adds `key` with a value, unless it is there already.
    // 0x71008c246c
    void Add(const as::string& key, const s32& value) {
        if (m_Map.count(key) == 0) {
            m_Map.insert(std::make_pair(key, value));
        }
    }

    // Adds `key` with a value. Returns false when it is there already.
    // 0x71008c262c
    bool TryAdd(const as::string& key, const s32& value) {
        if (m_Map.count(key) != 0) {
            return false;
        }
        m_Map.insert(std::make_pair(key, value));
        return true;
    }

    // Adds nothing in spite of its name: it only tells whether `key` is there.
    bool TryAdd(const as::string& key) { return m_Map.count(key) != 0; }

    // The first entry of the dictionary.
    DictionaryStrS32Iterator begin() { return DictionaryStrS32Iterator(m_Map.begin()); }
    // The end of the dictionary, behind the last entry.
    DictionaryStrS32Iterator end() { return DictionaryStrS32Iterator(m_Map.end()); }

    s32& opIndex(const as::string& key) { return m_Map.at(key); }
    const s32& opIndex(const as::string& key) const { return m_Map.at(key); }

    Map m_Map;
};

static void ConstructDictionaryStrU64Iterator(DictionaryStrU64Iterator* self) { new (self) DictionaryStrU64Iterator(); }
static void DestructDictionaryStrU64Iterator(DictionaryStrU64Iterator* self) { self->~DictionaryStrU64Iterator(); }
static void ConstructDictionaryStrU64(DictionaryStrU64* self) { new (self) DictionaryStrU64(); }
static void DestructDictionaryStrU64(DictionaryStrU64* self) { self->~DictionaryStrU64(); }
static void ConstructDictionaryStrS32Iterator(DictionaryStrS32Iterator* self) { new (self) DictionaryStrS32Iterator(); }
static void DestructDictionaryStrS32Iterator(DictionaryStrS32Iterator* self) { self->~DictionaryStrS32Iterator(); }
static void ConstructDictionaryStrS32(DictionaryStrS32* self) { new (self) DictionaryStrS32(); }
static void DestructDictionaryStrS32(DictionaryStrS32* self) { self->~DictionaryStrS32(); }

// Script constants (registered by address).
const s32 ExtNpcID_KRNG = 0;  // 0x7100d3d3a8
const s32 ExtNpcID_GDNN = 1;  // 0x7100d3d3ac
const s32 ExtNpcID_GDNM = 2;  // 0x7100d3d3b0
const s32 ExtNpcID_GDNE = 3;  // 0x7100d3d3b4
const s32 ExtNpcID_PNI = 4;  // 0x7100d3d3b8
const s32 ExtNpcID_TGE = 5;  // 0x7100d3d3bc
const s32 ExtNpcID_BOM = 6;  // 0x7100d3d3c0
const s32 ExtNpcID_TRS = 7;  // 0x7100d3d3c4
const s32 ExtNpcID_KNPSF_Boro = 8;  // 0x7100d3d3c8
const s32 ExtNpcID_MOA = 9;  // 0x7100d3d3cc
const s32 ExtNpcID_num = 10;  // 0x7100d3d3d0
const s32 ExtAnimeID_Stay = 0;  // 0x7100d3d3d4
const s32 ExtAnimeID_Walk = 1;  // 0x7100d3d3d8
const s32 ExtAnimeID_Run = 2;  // 0x7100d3d3dc
const s32 ExtAnimeID_num = 3;  // 0x7100d3d3e0
const s32 ExtAnimeID_KNP_Audience_WaitFront = 3;  // 0x7100d3d3e4
const s32 ExtAnimeID_BOMHY_Audience_WaitFront = 4;  // 0x7100d3d3e8
const s32 ExtAnimeID_BRSH_Audience_WaitFront = 5;  // 0x7100d3d3ec
const s32 ExtAnimeID_GDNN_Audience_WaitFront = 6;  // 0x7100d3d3f0
const s32 ExtAnimeID_HEIBL_Audience_WaitFront = 7;  // 0x7100d3d3f4
const s32 ExtAnimeID_HEI_Audience_WaitFront = 8;  // 0x7100d3d3f8
const s32 ExtAnimeID_KRNG_Audience_WaitFront = 9;  // 0x7100d3d3fc
const s32 ExtAnimeID_KUR_Audience_WaitFront = 10;  // 0x7100d3d400
const s32 ExtAnimeID_LUG_Audience_WaitFront = 11;  // 0x7100d3d404
const s32 ExtAnimeID_NOK_Audience_WaitFront = 12;  // 0x7100d3d408
const s32 ExtAnimeID_PKF_Audience_WaitFront = 13;  // 0x7100d3d40c
const s32 ExtAnimeID_PNI_Audience_WaitFront = 14;  // 0x7100d3d410
const s32 ExtAnimeID_PNS_Audience_WaitFront = 15;  // 0x7100d3d414
const s32 ExtAnimeID_TRS_Audience_WaitFront = 16;  // 0x7100d3d418
const s32 ExtAnimeID_KNP_Audience_WaitBack = 17;  // 0x7100d3d41c
const s32 ExtAnimeID_BOMHY_Audience_WaitBack = 18;  // 0x7100d3d420
const s32 ExtAnimeID_BRSH_Audience_WaitBack = 19;  // 0x7100d3d424
const s32 ExtAnimeID_GDNN_Audience_WaitBack = 20;  // 0x7100d3d428
const s32 ExtAnimeID_HEIBL_Audience_WaitBack = 21;  // 0x7100d3d42c
const s32 ExtAnimeID_HEI_Audience_WaitBack = 22;  // 0x7100d3d430
const s32 ExtAnimeID_KRNG_Audience_WaitBack = 23;  // 0x7100d3d434
const s32 ExtAnimeID_KUR_Audience_WaitBack = 24;  // 0x7100d3d438
const s32 ExtAnimeID_LUG_Audience_WaitBack = 25;  // 0x7100d3d43c
const s32 ExtAnimeID_NOK_Audience_WaitBack = 26;  // 0x7100d3d440
const s32 ExtAnimeID_PKF_Audience_WaitBack = 27;  // 0x7100d3d444
const s32 ExtAnimeID_PNI_Audience_WaitBack = 28;  // 0x7100d3d448
const s32 ExtAnimeID_PNS_Audience_WaitBack = 29;  // 0x7100d3d44c
const s32 ExtAnimeID_TRS_Audience_WaitBack = 30;  // 0x7100d3d450
const s32 ExtAnimeID_KNP_Audience_JumpFront = 31;  // 0x7100d3d454
const s32 ExtAnimeID_BOMHY_Audience_JumpFront = 32;  // 0x7100d3d458
const s32 ExtAnimeID_BRSH_Audience_JumpFront = 33;  // 0x7100d3d45c
const s32 ExtAnimeID_GDNN_Audience_JumpFront = 34;  // 0x7100d3d460
const s32 ExtAnimeID_HEIBL_Audience_JumpFront = 35;  // 0x7100d3d464
const s32 ExtAnimeID_HEI_Audience_JumpFront = 36;  // 0x7100d3d468
const s32 ExtAnimeID_KRNG_Audience_JumpFront = 37;  // 0x7100d3d46c
const s32 ExtAnimeID_KUR_Audience_JumpFront = 38;  // 0x7100d3d470
const s32 ExtAnimeID_LUG_Audience_JumpFront = 39;  // 0x7100d3d474
const s32 ExtAnimeID_NOK_Audience_JumpFront = 40;  // 0x7100d3d478
const s32 ExtAnimeID_PKF_Audience_JumpFront = 41;  // 0x7100d3d47c
const s32 ExtAnimeID_PNI_Audience_JumpFront = 42;  // 0x7100d3d480
const s32 ExtAnimeID_PNS_Audience_JumpFront = 43;  // 0x7100d3d484
const s32 ExtAnimeID_TRS_Audience_JumpFront = 44;  // 0x7100d3d488
const s32 ExtAnimeID_KNP_Audience_JumpBack = 45;  // 0x7100d3d48c
const s32 ExtAnimeID_BOMHY_Audience_JumpBack = 46;  // 0x7100d3d490
const s32 ExtAnimeID_BRSH_Audience_JumpBack = 47;  // 0x7100d3d494
const s32 ExtAnimeID_GDNN_Audience_JumpBack = 48;  // 0x7100d3d498
const s32 ExtAnimeID_HEIBL_Audience_JumpBack = 49;  // 0x7100d3d49c
const s32 ExtAnimeID_HEI_Audience_JumpBack = 50;  // 0x7100d3d4a0
const s32 ExtAnimeID_KRNG_Audience_JumpBack = 51;  // 0x7100d3d4a4
const s32 ExtAnimeID_KUR_Audience_JumpBack = 52;  // 0x7100d3d4a8
const s32 ExtAnimeID_LUG_Audience_JumpBack = 53;  // 0x7100d3d4ac
const s32 ExtAnimeID_NOK_Audience_JumpBack = 54;  // 0x7100d3d4b0
const s32 ExtAnimeID_PKF_Audience_JumpBack = 55;  // 0x7100d3d4b4
const s32 ExtAnimeID_PNI_Audience_JumpBack = 56;  // 0x7100d3d4b8
const s32 ExtAnimeID_PNS_Audience_JumpBack = 57;  // 0x7100d3d4bc
const s32 ExtAnimeID_TRS_Audience_JumpBack = 58;  // 0x7100d3d4c0
const s32 ExtAnimeID_ELM1 = 59;  // 0x7100d3d4c4
const s32 ExtAnimeID_ELM2 = 60;  // 0x7100d3d4c8
const s32 ExtAnimeID_ELM3 = 61;  // 0x7100d3d4cc
const s32 ExtAnimeID_ELM4 = 62;  // 0x7100d3d4d0
const s32 ExtAnimeID_PNI_Bubble = 63;  // 0x7100d3d4d4
const s32 ExtAnimeID_KNPSF_Boro_LiftUp1 = 64;  // 0x7100d3d4d8
const s32 ExtAnimeID_KNPSF_Boro_LiftUp2 = 65;  // 0x7100d3d4dc
const s32 ExtAnimeID_KNPSF_Boro_LiftUp3 = 66;  // 0x7100d3d4e0
const s32 ExtAnimeID_KNPSF_Boro_LiftUp4 = 67;  // 0x7100d3d4e4

// The ending's crowd: each character's three motions (stay, walk, run or its own), then the
// audience's and the parade's motions from ExtAnimeID_KNP_Audience_WaitFront on.
static const wld::fld::nannpc::Entry s_Entries[] = {
    {"ホネノコ", "N_WaitA1", 0.0f},
    {"ホネノコ", "N_WaitA1", 6.0f},
    {"ホネノコ", "N_WaitA1", 12.0f},
    {"ホネノコ", "N_WaitA1", 18.0f},
    {"ホネノコ", "N_WalkA1", 0.0f},
    {"ホネノコ", "N_WalkA1", 10.0f},
    {"ホネノコ", "N_WalkA1", 20.0f},
    {"ホネノコ", "N_WalkA1", 30.0f},
    {"ホネノコ", "N_RunA1", 0.0f},
    {"ホネノコ", "N_RunA1", 4.0f},
    {"ホネノコ", "N_RunA1", 8.0f},
    {"ホネノコ", "N_RunA1", 16.0f},
    {"第三勢力部下", "N_WaitA1", 0.0f},
    {"第三勢力部下", "N_WaitA1", 10.0f},
    {"第三勢力部下", "N_WaitA1", 20.0f},
    {"第三勢力部下", "N_WaitA1", 30.0f},
    {"第三勢力部下", "N_WalkA1", 0.0f},
    {"第三勢力部下", "N_WalkA1", 10.0f},
    {"第三勢力部下", "N_WalkA1", 20.0f},
    {"第三勢力部下", "N_WalkA1", 30.0f},
    {"第三勢力部下", "N_RunA1", 0.0f},
    {"第三勢力部下", "N_RunA1", 6.0f},
    {"第三勢力部下", "N_RunA1", 12.0f},
    {"第三勢力部下", "N_RunA1", 18.0f},
    {"第三勢力研究員", "N_WaitA1", 0.0f},
    {"第三勢力研究員", "N_WaitA1", 10.0f},
    {"第三勢力研究員", "N_WaitA1", 20.0f},
    {"第三勢力研究員", "N_WaitA1", 30.0f},
    {"第三勢力研究員", "N_WalkA1", 0.0f},
    {"第三勢力研究員", "N_WalkA1", 10.0f},
    {"第三勢力研究員", "N_WalkA1", 20.0f},
    {"第三勢力研究員", "N_WalkA1", 30.0f},
    {"第三勢力研究員", "N_RunA1", 0.0f},
    {"第三勢力研究員", "N_RunA1", 6.0f},
    {"第三勢力研究員", "N_RunA1", 12.0f},
    {"第三勢力研究員", "N_RunA1", 18.0f},
    {"第三勢力エリート", "N_WaitA1", 0.0f},
    {"第三勢力エリート", "N_WaitA1", 10.0f},
    {"第三勢力エリート", "N_WaitA1", 20.0f},
    {"第三勢力エリート", "N_WaitA1", 30.0f},
    {"第三勢力エリート", "N_WalkA1", 0.0f},
    {"第三勢力エリート", "N_WalkA1", 10.0f},
    {"第三勢力エリート", "N_WalkA1", 20.0f},
    {"第三勢力エリート", "N_WalkA1", 30.0f},
    {"第三勢力エリート", "N_RunA1", 0.0f},
    {"第三勢力エリート", "N_RunA1", 6.0f},
    {"第三勢力エリート", "N_RunA1", 12.0f},
    {"第三勢力エリート", "N_RunA1", 18.0f},
    {"プニ族", "N_WaitA1", 0.0f},
    {"プニ族", "N_WaitA1", 30.0f},
    {"プニ族", "N_WaitA1", 60.0f},
    {"プニ族", "N_WaitA1", 90.0f},
    {"プニ族", "N_WalkA1", 4.0f},
    {"プニ族", "N_WalkA1", 8.0f},
    {"プニ族", "N_WalkA1", 12.0f},
    {"プニ族", "N_WalkA1", 16.0f},
    {"プニ族", "N_DamageA1", 0.0f},
    {"プニ族", "N_DamageA1", 2.0f},
    {"プニ族", "N_DamageA1", 4.0f},
    {"プニ族", "N_DamageA1", 6.0f},
    {"トゲ族", "N_WaitA1", 0.0f},
    {"トゲ族", "N_WaitA1", 6.0f},
    {"トゲ族", "N_WaitA1", 12.0f},
    {"トゲ族", "N_WaitA1", 18.0f},
    {"トゲ族", "N_WalkA1", 0.0f},
    {"トゲ族", "N_WalkA1", 2.0f},
    {"トゲ族", "N_WalkA1", 4.0f},
    {"トゲ族", "N_WalkA1", 6.0f},
    {"トゲ族", "N_DamageA1", 0.0f},
    {"トゲ族", "N_DamageA1", 2.0f},
    {"トゲ族", "N_DamageA1", 4.0f},
    {"トゲ族", "N_DamageA1", 6.0f},
    {"NPCボム兵２", "N_WaitA1", 0.0f},
    {"NPCボム兵２", "N_WaitA1", 10.0f},
    {"NPCボム兵２", "N_WaitA1", 20.0f},
    {"NPCボム兵２", "N_WaitA1", 30.0f},
    {"NPCボム兵２", "N_WalkA1", 0.0f},
    {"NPCボム兵２", "N_WalkA1", 10.0f},
    {"NPCボム兵２", "N_WalkA1", 20.0f},
    {"NPCボム兵２", "N_WalkA1", 30.0f},
    {"NPCボム兵２", "N_SmileB1", 0.0f},
    {"NPCボム兵２", "N_SmileB1", 4.0f},
    {"NPCボム兵２", "N_SmileB1", 8.0f},
    {"NPCボム兵２", "N_SmileB1", 12.0f},
    {"テレサ", "N_WaitA1", 0.0f},
    {"テレサ", "N_WaitA1", 60.0f},
    {"テレサ", "N_WaitA1", 120.0f},
    {"テレサ", "N_WaitA1", 180.0f},
    {"テレサ", "N_WalkA1", 0.0f},
    {"テレサ", "N_WalkA1", 2.0f},
    {"テレサ", "N_WalkA1", 4.0f},
    {"テレサ", "N_WalkA1", 6.0f},
    {"テレサ", "N_RunA1", 0.0f},
    {"テレサ", "N_RunA1", 2.0f},
    {"テレサ", "N_RunA1", 4.0f},
    {"テレサ", "N_RunA1", 6.0f},
    {"ボロ水夫", "N_WaitA1", 0.0f},
    {"ボロ水夫", "N_WaitA1", 40.0f},
    {"ボロ水夫", "N_WaitA1", 80.0f},
    {"ボロ水夫", "N_WaitA1", 120.0f},
    {"ボロ水夫", "N_WalkA1", 0.0f},
    {"ボロ水夫", "N_WalkA1", 10.0f},
    {"ボロ水夫", "N_WalkA1", 20.0f},
    {"ボロ水夫", "N_WalkA1", 30.0f},
    {"ボロ水夫", "N_GladB1", 0.0f},
    {"ボロ水夫", "N_GladB1", 4.0f},
    {"ボロ水夫", "N_GladB1", 8.0f},
    {"ボロ水夫", "N_GladB1", 12.0f},
    {"モアモア", "N_WaitA1", 0.0f},
    {"モアモア", "N_WaitA1", 10.0f},
    {"モアモア", "N_WaitA1", 20.0f},
    {"モアモア", "N_WaitA1", 30.0f},
    {"モアモア", "N_WalkA1", 0.0f},
    {"モアモア", "N_WalkA1", 10.0f},
    {"モアモア", "N_WalkA1", 20.0f},
    {"モアモア", "N_WalkA1", 30.0f},
    {"モアモア", "N_RunA1", 0.0f},
    {"モアモア", "N_RunA1", 4.0f},
    {"モアモア", "N_RunA1", 8.0f},
    {"モアモア", "N_RunA1", 12.0f},
    {"E_観客キノピオ", "N_Wait_frontA1", 0.0f},
    {"E_観客ヘビーボム", "N_Wait_frontA1", 0.0f},
    {"E_観客ハンマーブロス", "N_Wait_frontA1", 0.0f},
    {"E_観客ぐんだんいん", "N_Wait_frontA1", 0.0f},
    {"E_観客黒ヘイホー", "N_Wait_frontA1", 0.0f},
    {"E_観客ヘイホー", "N_Wait_frontA1", 0.0f},
    {"E_観客ホネノコ", "N_Wait_frontA1", 0.0f},
    {"E_観客クリボー", "N_Wait_frontA1", 0.0f},
    {"E_観客ルイージ", "N_Wait_frontA1", 0.0f},
    {"E_観客ノコノコ", "N_Wait_frontA1", 0.0f},
    {"E_観客パックンフラワー", "N_Wait_frontA1", 0.0f},
    {"E_観客プニ族", "N_Wait_frontA1", 0.0f},
    {"E_観客パンジーさん", "N_Wait_frontA1", 0.0f},
    {"E_観客テレサ", "N_Wait_frontA1", 0.0f},
    {"E_観客キノピオ", "N_Wait_backA1", 0.0f},
    {"E_観客ヘビーボム", "N_Wait_backA1", 0.0f},
    {"E_観客ハンマーブロス", "N_Wait_backA1", 0.0f},
    {"E_観客ぐんだんいん", "N_Wait_backA1", 0.0f},
    {"E_観客黒ヘイホー", "N_Wait_backA1", 0.0f},
    {"E_観客ヘイホー", "N_Wait_backA1", 0.0f},
    {"E_観客ホネノコ", "N_Wait_backA1", 0.0f},
    {"E_観客クリボー", "N_Wait_backA1", 0.0f},
    {"E_観客ルイージ", "N_Wait_backA1", 0.0f},
    {"E_観客ノコノコ", "N_Wait_backA1", 0.0f},
    {"E_観客パックンフラワー", "N_Wait_backA1", 0.0f},
    {"E_観客プニ族", "N_Wait_backA1", 0.0f},
    {"E_観客パンジーさん", "N_Wait_backA1", 0.0f},
    {"E_観客テレサ", "N_Wait_backA1", 0.0f},
    {"E_観客キノピオ", "N_Jump_frontA1", 0.0f},
    {"E_観客ヘビーボム", "N_Jump_frontA1", 0.0f},
    {"E_観客ハンマーブロス", "N_Jump_frontA1", 0.0f},
    {"E_観客ぐんだんいん", "N_Jump_frontA1", 0.0f},
    {"E_観客黒ヘイホー", "N_Jump_frontA1", 0.0f},
    {"E_観客ヘイホー", "N_Jump_frontA1", 0.0f},
    {"E_観客ホネノコ", "N_Jump_frontA1", 0.0f},
    {"E_観客クリボー", "N_Jump_frontA1", 0.0f},
    {"E_観客ルイージ", "N_Jump_frontA1", 0.0f},
    {"E_観客ノコノコ", "N_Jump_frontA1", 0.0f},
    {"E_観客パックンフラワー", "N_Jump_frontA1", 0.0f},
    {"E_観客プニ族", "N_Jump_frontA1", 0.0f},
    {"E_観客パンジーさん", "N_Jump_frontA1", 0.0f},
    {"E_観客テレサ", "N_Jump_frontA1", 0.0f},
    {"E_観客キノピオ", "N_Jump_backA1", 0.0f},
    {"E_観客ヘビーボム", "N_Jump_backA1", 0.0f},
    {"E_観客ハンマーブロス", "N_Jump_backA1", 0.0f},
    {"E_観客ぐんだんいん", "N_Jump_backA1", 0.0f},
    {"E_観客黒ヘイホー", "N_Jump_backA1", 0.0f},
    {"E_観客ヘイホー", "N_Jump_backA1", 0.0f},
    {"E_観客ホネノコ", "N_Jump_backA1", 0.0f},
    {"E_観客クリボー", "N_Jump_backA1", 0.0f},
    {"E_観客ルイージ", "N_Jump_backA1", 0.0f},
    {"E_観客ノコノコ", "N_Jump_backA1", 0.0f},
    {"E_観客パックンフラワー", "N_Jump_backA1", 0.0f},
    {"E_観客プニ族", "N_Jump_backA1", 0.0f},
    {"E_観客パンジーさん", "N_Jump_backA1", 0.0f},
    {"E_観客テレサ", "N_Jump_backA1", 0.0f},
    {"エルモス", "N_WaitB1", 0.0f},
    {"エルモス", "N_WaitB1", 10.0f},
    {"エルモス", "N_WaitB1", 20.0f},
    {"エルモス", "N_WaitB1", 30.0f},
    {"プニ族", "N_BubbleA1", 0.0f},
    {"ボロ水夫", "N_WaitC1", 0.0f},
    {"ボロ水夫", "N_WaitC1", 50.0f},
    {"ボロ水夫", "N_WaitC1", 100.0f},
    {"ボロ水夫", "N_WaitC1", 150.0f},
    {nullptr, nullptr, 0.0f},
};

// The motion ids of each character (ExtNpcID_*) and motion (ExtAnimeID_Stay, _Walk, _Run), ended
// by -1. Not const: main counts the ids at run time, so the optimiser did not see them as constant.
static s16 s_NpcAnime[10][3][5] = {
    {{0, 1, 2, 3, -1}, {4, 5, 6, 7, -1}, {8, 9, 10, 11, -1}},
    {{12, 13, 14, 15, -1}, {16, 17, 18, 19, -1}, {20, 21, 22, 23, -1}},
    {{24, 25, 26, 27, -1}, {28, 29, 30, 31, -1}, {32, 33, 34, 35, -1}},
    {{36, 37, 38, 39, -1}, {40, 41, 42, 43, -1}, {44, 45, 46, 47, -1}},
    {{48, 49, 50, 51, -1}, {52, 53, 54, 55, -1}, {56, 57, 58, 59, -1}},
    {{60, 61, 62, 63, -1}, {64, 65, 66, 67, -1}, {68, 69, 70, 71, -1}},
    {{72, 73, 74, 75, -1}, {76, 77, 78, 79, -1}, {80, 81, 82, 83, -1}},
    {{84, 85, 86, 87, -1}, {88, 89, 90, 91, -1}, {92, 93, 94, 95, -1}},
    {{96, 97, 98, 99, -1}, {100, 101, 102, 103, -1}, {104, 105, 106, 107, -1}},
    {{108, 109, 110, 111, -1}, {112, 113, 114, 115, -1}, {116, 117, 118, 119, -1}},
};

// The motion ids of ExtAnimeID_KNP_Audience_WaitFront (3) onward.
static s16 s_ExtAnime[65][5] = {
    {120, 120, 120, 120, -1},  // 3
    {121, 121, 121, 121, -1},  // 4
    {122, 122, 122, 122, -1},  // 5
    {123, 123, 123, 123, -1},  // 6
    {124, 124, 124, 124, -1},  // 7
    {125, 125, 125, 125, -1},  // 8
    {126, 126, 126, 126, -1},  // 9
    {127, 127, 127, 127, -1},  // 10
    {128, 128, 128, 128, -1},  // 11
    {129, 129, 129, 129, -1},  // 12
    {130, 130, 130, 130, -1},  // 13
    {131, 131, 131, 131, -1},  // 14
    {132, 132, 132, 132, -1},  // 15
    {133, 133, 133, 133, -1},  // 16
    {134, 134, 134, 134, -1},  // 17
    {135, 135, 135, 135, -1},  // 18
    {136, 136, 136, 136, -1},  // 19
    {137, 137, 137, 137, -1},  // 20
    {138, 138, 138, 138, -1},  // 21
    {139, 139, 139, 139, -1},  // 22
    {140, 140, 140, 140, -1},  // 23
    {141, 141, 141, 141, -1},  // 24
    {142, 142, 142, 142, -1},  // 25
    {143, 143, 143, 143, -1},  // 26
    {144, 144, 144, 144, -1},  // 27
    {145, 145, 145, 145, -1},  // 28
    {146, 146, 146, 146, -1},  // 29
    {147, 147, 147, 147, -1},  // 30
    {148, 148, 148, 148, -1},  // 31
    {149, 149, 149, 149, -1},  // 32
    {150, 150, 150, 150, -1},  // 33
    {151, 151, 151, 151, -1},  // 34
    {152, 152, 152, 152, -1},  // 35
    {153, 153, 153, 153, -1},  // 36
    {154, 154, 154, 154, -1},  // 37
    {155, 155, 155, 155, -1},  // 38
    {156, 156, 156, 156, -1},  // 39
    {157, 157, 157, 157, -1},  // 40
    {158, 158, 158, 158, -1},  // 41
    {159, 159, 159, 159, -1},  // 42
    {160, 160, 160, 160, -1},  // 43
    {161, 161, 161, 161, -1},  // 44
    {162, 162, 162, 162, -1},  // 45
    {163, 163, 163, 163, -1},  // 46
    {164, 164, 164, 164, -1},  // 47
    {165, 165, 165, 165, -1},  // 48
    {166, 166, 166, 166, -1},  // 49
    {167, 167, 167, 167, -1},  // 50
    {168, 168, 168, 168, -1},  // 51
    {169, 169, 169, 169, -1},  // 52
    {170, 170, 170, 170, -1},  // 53
    {171, 171, 171, 171, -1},  // 54
    {172, 172, 172, 172, -1},  // 55
    {173, 173, 173, 173, -1},  // 56
    {174, 174, 174, 174, -1},  // 57
    {175, 175, 175, 175, -1},  // 58
    {176, 177, 178, 179, -1},  // 59
    {176, 177, 178, 179, -1},  // 60
    {176, 177, 178, 179, -1},  // 61
    {176, 177, 178, 179, -1},  // 62
    {180, 180, 180, 180, -1},  // 63
    {181, 182, 183, 184, -1},  // 64
    {181, 182, 183, 184, -1},  // 65
    {181, 182, 183, 184, -1},  // 66
    {181, 182, 183, 184, -1},  // 67
};

// The number of crowd NPCs set up (nannpc_mode_setup).
static s32 s_NpcNum;

// The crowd NPC of a script index (-250000000: the first), or null.
static NanNpc* Search(s32 index) {
    if (index == -250000000) {
        index = 0;
    }
    for (s32 i = 0; i < wld::fld::nannpc::g_Work.tableSize; i++) {
        NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        std::sprintf(wld::fld::nannpc::g_NameBuffer, "%06x", index);
        if (std::strcmp(npc->name, wld::fld::nannpc::g_NameBuffer) == 0) {
            return npc;
        }
    }
    return nullptr;
}

// The crowd NPC of a script index, which must exist.
static NanNpc* Find(s32 index) {
    if (index == -250000000) {
        index = 0;
    }
    NanNpc* table;
    s32 i = 0;
    do {
        table = wld::fld::nannpc::g_Work.table;
        std::sprintf(wld::fld::nannpc::g_NameBuffer, "%06x", index);
    } while (std::strcmp(table[i++].name, wld::fld::nannpc::g_NameBuffer) != 0);
    return &table[i - 1];
}

// The end (-1) of a motion table, looked for in its first 256 ids. A pointer that steps with the count
// (main's loop steps a 32-bit byte offset, compared with 0x200, and returns table + 0x200 at the end).
static const s16* GetAnimeEnd(const s16* table) {
    const s16* p = table;
    for (s32 i = 0; i < 0x100; i++, p++) {
        if (*p == -1) {
            break;
        }
    }
    return p;
}

// Sets up the crowd of the ending with `nanNpcChrNum` characters.
// 0x71008c2970
static void nannpc_mode_setup(s32 nanNpcChrNum) {
    s_NpcNum = nanNpcChrNum;
    wld::fld::nannpc::Setup(s_Entries, nullptr, nullptr, nullptr, nanNpcChrNum);
    wld::fld::nannpc::g_Work.mainFunc = wld::fld::nannpc::UpdateWithAnime;
    // The count and the 64-bit index are two counters: the 32-bit test is kept (cmp w, w).
    s64 index = 0;
    for (s32 i = 0; i < s_NpcNum; i++, index++) {
        wld::fld::nannpc::Id id;
        id.kind = wld::fld::nannpc::ID_INDEX;
        id.index = index;
        wld::fld::nannpc::AddNpc(id);
        NanNpc* npc = &wld::fld::nannpc::g_Work.table[index];
        npc->update = nullptr;
        npc->mode = ExtNpcID_KRNG;
        npc->subMode = ExtAnimeID_Walk;
        wld::fld::nannpc::SetAnimeTable(npc, s_NpcAnime[ExtNpcID_KRNG][ExtAnimeID_Walk], -1.0f);
    }
    as::Context::current()->done();
}

// Makes member `index` of the crowd a character of kind `ext_npc_id` with the animation
// `ext_anime_id`, unless that animation is playing already.
// 0x71008c3620
static void nannpc_change_anime(s32 index, s32 ext_npc_id, s32 ext_anime_id) {
    NanNpc* npc = Search(index);
    npc->mode = ext_npc_id;
    npc->subMode = ext_anime_id;
    // A new motion unless the NPC already plays one of the table (the tables end apart). Each arm takes
    // its table first, so the arms differ from their first instruction and the animeTable load is not hoisted.
    if (ext_anime_id < ExtAnimeID_num) {
        const s16* table = s_NpcAnime[ext_npc_id][ext_anime_id];
        if (GetAnimeEnd(npc->animeTable) != GetAnimeEnd(table)) {
            wld::fld::nannpc::SetAnimeTable(npc, table, -1.0f);
        }
    } else {
        const s16* table = s_ExtAnime[ext_anime_id - ExtAnimeID_num];
        if (GetAnimeEnd(npc->animeTable) != GetAnimeEnd(table)) {
            wld::fld::nannpc::SetAnimeTable(npc, table, -1.0f);
        }
    }
    as::Context::current()->done();
}

// Makes member `index` of the crowd a character of kind `ext_npc_id` with the animation
// `ext_anime_id`, from the start and at the given speed.
static void nannpc_change_anime_force(s32 index, s32 ext_npc_id, s32 ext_anime_id, f32 anime_frame_rate) {
    NanNpc* npc = Find(index);
    npc->mode = ext_npc_id;
    npc->subMode = ext_anime_id;
    if (ext_anime_id < ExtAnimeID_num) {
        wld::fld::nannpc::SetAnimeTable(npc, s_NpcAnime[ext_npc_id][ext_anime_id], anime_frame_rate);
    } else {
        wld::fld::nannpc::SetAnimeTable(npc, s_ExtAnime[ext_anime_id - ExtAnimeID_num], anime_frame_rate);
    }
    as::Context::current()->done();
}

// The kind of character that member `index` of the crowd is.
static s32 nannpc_get_npc_id(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->mode;
}

// The animation that member `index` of the crowd plays.
static s32 nannpc_get_anime_id(s32 index) {
    NanNpc* npc = Search(index);
    as::Context::current()->done();
    return npc->subMode;
}

// Sets how solid member `index` of the crowd is, from 0 (not to be seen) to 255.
static void nannpc_set_alpha(s32 index, u8 alpha) {
    wld::fld::nannpc::Paper* paper = Find(index)->paper;
    paper->alpha = alpha / 255.0f;
}

// The script API of namespace `end_00`.
static as::RegisterObjectType s_Type_DictionaryStrU64Iterator("end_00", "DictionaryStrU64Iterator", 0x10, 0x1f02);
static as::RegisterObjectBehaviour s_DictionaryStrU64Iterator_Construct("end_00", "DictionaryStrU64Iterator", asFUNCTION(ConstructDictionaryStrU64Iterator), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_DictionaryStrU64Iterator_Destruct("end_00", "DictionaryStrU64Iterator", asFUNCTION(DestructDictionaryStrU64Iterator), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DictionaryStrU64Iterator_opAssign("end_00", "DictionaryStrU64Iterator", asMETHOD(DictionaryStrU64Iterator, opAssign), "DictionaryStrU64Iterator &opAssign(const DictionaryStrU64Iterator &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64Iterator_opEquals("end_00", "DictionaryStrU64Iterator", asMETHOD(DictionaryStrU64Iterator, opEquals), "bool opEquals(const DictionaryStrU64Iterator &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64Iterator_opPreInc("end_00", "DictionaryStrU64Iterator", asMETHOD(DictionaryStrU64Iterator, opPreInc), "DictionaryStrU64Iterator &opPreInc()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64Iterator_opPostInc("end_00", "DictionaryStrU64Iterator", asMETHOD(DictionaryStrU64Iterator, opPostInc), "DictionaryStrU64Iterator &opPostInc()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64Iterator_opPreDec("end_00", "DictionaryStrU64Iterator", asMETHOD(DictionaryStrU64Iterator, opPreDec), "DictionaryStrU64Iterator &opPreDec()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64Iterator_opPostDec("end_00", "DictionaryStrU64Iterator", asMETHOD(DictionaryStrU64Iterator, opPostDec), "DictionaryStrU64Iterator &opPostDec()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64Iterator_get_Key("end_00", "DictionaryStrU64Iterator", asMETHOD(DictionaryStrU64Iterator, get_Key), "const string get_Key() property", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64Iterator_set_Value("end_00", "DictionaryStrU64Iterator", asMETHOD(DictionaryStrU64Iterator, set_Value), "void set_Value(u64 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64Iterator_get_Value("end_00", "DictionaryStrU64Iterator", asMETHOD(DictionaryStrU64Iterator, get_Value), "u64 get_Value() property", asCALL_THISCALL);
static as::RegisterObjectType s_Type_DictionaryStrU64("end_00", "DictionaryStrU64", 0x18, 0x1f02);
static as::RegisterObjectBehaviour s_DictionaryStrU64_Construct("end_00", "DictionaryStrU64", asFUNCTION(ConstructDictionaryStrU64), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_DictionaryStrU64_Destruct("end_00", "DictionaryStrU64", asFUNCTION(DestructDictionaryStrU64), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DictionaryStrU64_get_Count("end_00", "DictionaryStrU64", asMETHOD(DictionaryStrU64, get_Count), "s32 get_Count() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64_get_IsEmpty("end_00", "DictionaryStrU64", asMETHOD(DictionaryStrU64, get_IsEmpty), "bool get_IsEmpty() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64_get_Keys("end_00", "DictionaryStrU64", asMETHOD(DictionaryStrU64, get_Keys), "array<string>@ get_Keys() property", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64_Clear("end_00", "DictionaryStrU64", asMETHOD(DictionaryStrU64, Clear), "void Clear()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64_Remove("end_00", "DictionaryStrU64", asMETHODPR(DictionaryStrU64, Remove, (const as::string&), bool), "bool Remove(const string& key)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64_Remove2("end_00", "DictionaryStrU64", asMETHODPR(DictionaryStrU64, Remove, (const as::string&, u64&), bool), "bool Remove(const string& key, u64& value)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64_Add("end_00", "DictionaryStrU64", asMETHOD(DictionaryStrU64, Add), "void Add(const string& key, const u64& value)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64_TryAdd("end_00", "DictionaryStrU64", asMETHODPR(DictionaryStrU64, TryAdd, (const as::string&, const u64&), bool), "bool TryAdd(const string& key, const u64& value)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64_TryAdd2("end_00", "DictionaryStrU64", asMETHODPR(DictionaryStrU64, TryAdd, (const as::string&), bool), "bool TryAdd(const string& key)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64_begin("end_00", "DictionaryStrU64", asMETHOD(DictionaryStrU64, begin), "DictionaryStrU64Iterator begin()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64_end("end_00", "DictionaryStrU64", asMETHOD(DictionaryStrU64, end), "DictionaryStrU64Iterator end()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64_opIndex("end_00", "DictionaryStrU64", asMETHODPR(DictionaryStrU64, opIndex, (const as::string&), u64&), "u64 &opIndex(const string& key)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrU64_opIndex2("end_00", "DictionaryStrU64", asMETHODPR(DictionaryStrU64, opIndex, (const as::string&) const, const u64&), "const u64 &opIndex(const string& key) const", asCALL_THISCALL);
static as::RegisterObjectType s_Type_DictionaryStrS32Iterator("end_00", "DictionaryStrS32Iterator", 0x10, 0x1f02);
static as::RegisterObjectBehaviour s_DictionaryStrS32Iterator_Construct("end_00", "DictionaryStrS32Iterator", asFUNCTION(ConstructDictionaryStrS32Iterator), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_DictionaryStrS32Iterator_Destruct("end_00", "DictionaryStrS32Iterator", asFUNCTION(DestructDictionaryStrS32Iterator), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DictionaryStrS32Iterator_opAssign("end_00", "DictionaryStrS32Iterator", asMETHOD(DictionaryStrS32Iterator, opAssign), "DictionaryStrS32Iterator &opAssign(const DictionaryStrS32Iterator &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32Iterator_opEquals("end_00", "DictionaryStrS32Iterator", asMETHOD(DictionaryStrS32Iterator, opEquals), "bool opEquals(const DictionaryStrS32Iterator &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32Iterator_opPreInc("end_00", "DictionaryStrS32Iterator", asMETHOD(DictionaryStrS32Iterator, opPreInc), "DictionaryStrS32Iterator &opPreInc()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32Iterator_opPostInc("end_00", "DictionaryStrS32Iterator", asMETHOD(DictionaryStrS32Iterator, opPostInc), "DictionaryStrS32Iterator &opPostInc()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32Iterator_opPreDec("end_00", "DictionaryStrS32Iterator", asMETHOD(DictionaryStrS32Iterator, opPreDec), "DictionaryStrS32Iterator &opPreDec()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32Iterator_opPostDec("end_00", "DictionaryStrS32Iterator", asMETHOD(DictionaryStrS32Iterator, opPostDec), "DictionaryStrS32Iterator &opPostDec()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32Iterator_get_Key("end_00", "DictionaryStrS32Iterator", asMETHOD(DictionaryStrS32Iterator, get_Key), "const string get_Key() property", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32Iterator_set_Value("end_00", "DictionaryStrS32Iterator", asMETHOD(DictionaryStrS32Iterator, set_Value), "void set_Value(s32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32Iterator_get_Value("end_00", "DictionaryStrS32Iterator", asMETHOD(DictionaryStrS32Iterator, get_Value), "s32 get_Value() property", asCALL_THISCALL);
static as::RegisterObjectType s_Type_DictionaryStrS32("end_00", "DictionaryStrS32", 0x18, 0x1f02);
static as::RegisterObjectBehaviour s_DictionaryStrS32_Construct("end_00", "DictionaryStrS32", asFUNCTION(ConstructDictionaryStrS32), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_DictionaryStrS32_Destruct("end_00", "DictionaryStrS32", asFUNCTION(DestructDictionaryStrS32), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_DictionaryStrS32_get_Count("end_00", "DictionaryStrS32", asMETHOD(DictionaryStrS32, get_Count), "s32 get_Count() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32_get_IsEmpty("end_00", "DictionaryStrS32", asMETHOD(DictionaryStrS32, get_IsEmpty), "bool get_IsEmpty() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32_get_Keys("end_00", "DictionaryStrS32", asMETHOD(DictionaryStrS32, get_Keys), "array<string>@ get_Keys() property", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32_Clear("end_00", "DictionaryStrS32", asMETHOD(DictionaryStrS32, Clear), "void Clear()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32_Remove("end_00", "DictionaryStrS32", asMETHODPR(DictionaryStrS32, Remove, (const as::string&), bool), "bool Remove(const string& key)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32_Remove2("end_00", "DictionaryStrS32", asMETHODPR(DictionaryStrS32, Remove, (const as::string&, s32&), bool), "bool Remove(const string& key, s32& value)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32_Add("end_00", "DictionaryStrS32", asMETHOD(DictionaryStrS32, Add), "void Add(const string& key, const s32& value)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32_TryAdd("end_00", "DictionaryStrS32", asMETHODPR(DictionaryStrS32, TryAdd, (const as::string&, const s32&), bool), "bool TryAdd(const string& key, const s32& value)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32_TryAdd2("end_00", "DictionaryStrS32", asMETHODPR(DictionaryStrS32, TryAdd, (const as::string&), bool), "bool TryAdd(const string& key)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32_begin("end_00", "DictionaryStrS32", asMETHOD(DictionaryStrS32, begin), "DictionaryStrS32Iterator begin()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32_end("end_00", "DictionaryStrS32", asMETHOD(DictionaryStrS32, end), "DictionaryStrS32Iterator end()", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32_opIndex("end_00", "DictionaryStrS32", asMETHODPR(DictionaryStrS32, opIndex, (const as::string&), s32&), "s32 &opIndex(const string& key)", asCALL_THISCALL);
static as::RegisterObjectMethod s_DictionaryStrS32_opIndex2("end_00", "DictionaryStrS32", asMETHODPR(DictionaryStrS32, opIndex, (const as::string&) const, const s32&), "const s32 &opIndex(const string& key) const", asCALL_THISCALL);
static as::RegisterGlobalProperty s_ExtNpcID_KRNG("end_00", "const as_s32 ExtNpcID_KRNG", &ExtNpcID_KRNG);
static as::RegisterGlobalProperty s_ExtNpcID_GDNN("end_00", "const as_s32 ExtNpcID_GDNN", &ExtNpcID_GDNN);
static as::RegisterGlobalProperty s_ExtNpcID_GDNM("end_00", "const as_s32 ExtNpcID_GDNM", &ExtNpcID_GDNM);
static as::RegisterGlobalProperty s_ExtNpcID_GDNE("end_00", "const as_s32 ExtNpcID_GDNE", &ExtNpcID_GDNE);
static as::RegisterGlobalProperty s_ExtNpcID_PNI("end_00", "const as_s32 ExtNpcID_PNI", &ExtNpcID_PNI);
static as::RegisterGlobalProperty s_ExtNpcID_TGE("end_00", "const as_s32 ExtNpcID_TGE", &ExtNpcID_TGE);
static as::RegisterGlobalProperty s_ExtNpcID_BOM("end_00", "const as_s32 ExtNpcID_BOM", &ExtNpcID_BOM);
static as::RegisterGlobalProperty s_ExtNpcID_TRS("end_00", "const as_s32 ExtNpcID_TRS", &ExtNpcID_TRS);
static as::RegisterGlobalProperty s_ExtNpcID_KNPSF_Boro("end_00", "const as_s32 ExtNpcID_KNPSF_Boro", &ExtNpcID_KNPSF_Boro);
static as::RegisterGlobalProperty s_ExtNpcID_MOA("end_00", "const as_s32 ExtNpcID_MOA", &ExtNpcID_MOA);
static as::RegisterGlobalProperty s_ExtNpcID_num("end_00", "const as_s32 ExtNpcID_num", &ExtNpcID_num);
static as::RegisterGlobalProperty s_ExtAnimeID_Stay("end_00", "const as_s32 ExtAnimeID_Stay", &ExtAnimeID_Stay);
static as::RegisterGlobalProperty s_ExtAnimeID_Walk("end_00", "const as_s32 ExtAnimeID_Walk", &ExtAnimeID_Walk);
static as::RegisterGlobalProperty s_ExtAnimeID_Run("end_00", "const as_s32 ExtAnimeID_Run", &ExtAnimeID_Run);
static as::RegisterGlobalProperty s_ExtAnimeID_num("end_00", "const as_s32 ExtAnimeID_num", &ExtAnimeID_num);
static as::RegisterGlobalProperty s_ExtAnimeID_KNP_Audience_WaitFront("end_00", "const as_s32 ExtAnimeID_KNP_Audience_WaitFront", &ExtAnimeID_KNP_Audience_WaitFront);
static as::RegisterGlobalProperty s_ExtAnimeID_BOMHY_Audience_WaitFront("end_00", "const as_s32 ExtAnimeID_BOMHY_Audience_WaitFront", &ExtAnimeID_BOMHY_Audience_WaitFront);
static as::RegisterGlobalProperty s_ExtAnimeID_BRSH_Audience_WaitFront("end_00", "const as_s32 ExtAnimeID_BRSH_Audience_WaitFront", &ExtAnimeID_BRSH_Audience_WaitFront);
static as::RegisterGlobalProperty s_ExtAnimeID_GDNN_Audience_WaitFront("end_00", "const as_s32 ExtAnimeID_GDNN_Audience_WaitFront", &ExtAnimeID_GDNN_Audience_WaitFront);
static as::RegisterGlobalProperty s_ExtAnimeID_HEIBL_Audience_WaitFront("end_00", "const as_s32 ExtAnimeID_HEIBL_Audience_WaitFront", &ExtAnimeID_HEIBL_Audience_WaitFront);
static as::RegisterGlobalProperty s_ExtAnimeID_HEI_Audience_WaitFront("end_00", "const as_s32 ExtAnimeID_HEI_Audience_WaitFront", &ExtAnimeID_HEI_Audience_WaitFront);
static as::RegisterGlobalProperty s_ExtAnimeID_KRNG_Audience_WaitFront("end_00", "const as_s32 ExtAnimeID_KRNG_Audience_WaitFront", &ExtAnimeID_KRNG_Audience_WaitFront);
static as::RegisterGlobalProperty s_ExtAnimeID_KUR_Audience_WaitFront("end_00", "const as_s32 ExtAnimeID_KUR_Audience_WaitFront", &ExtAnimeID_KUR_Audience_WaitFront);
static as::RegisterGlobalProperty s_ExtAnimeID_LUG_Audience_WaitFront("end_00", "const as_s32 ExtAnimeID_LUG_Audience_WaitFront", &ExtAnimeID_LUG_Audience_WaitFront);
static as::RegisterGlobalProperty s_ExtAnimeID_NOK_Audience_WaitFront("end_00", "const as_s32 ExtAnimeID_NOK_Audience_WaitFront", &ExtAnimeID_NOK_Audience_WaitFront);
static as::RegisterGlobalProperty s_ExtAnimeID_PKF_Audience_WaitFront("end_00", "const as_s32 ExtAnimeID_PKF_Audience_WaitFront", &ExtAnimeID_PKF_Audience_WaitFront);
static as::RegisterGlobalProperty s_ExtAnimeID_PNI_Audience_WaitFront("end_00", "const as_s32 ExtAnimeID_PNI_Audience_WaitFront", &ExtAnimeID_PNI_Audience_WaitFront);
static as::RegisterGlobalProperty s_ExtAnimeID_PNS_Audience_WaitFront("end_00", "const as_s32 ExtAnimeID_PNS_Audience_WaitFront", &ExtAnimeID_PNS_Audience_WaitFront);
static as::RegisterGlobalProperty s_ExtAnimeID_TRS_Audience_WaitFront("end_00", "const as_s32 ExtAnimeID_TRS_Audience_WaitFront", &ExtAnimeID_TRS_Audience_WaitFront);
static as::RegisterGlobalProperty s_ExtAnimeID_KNP_Audience_WaitBack("end_00", "const as_s32 ExtAnimeID_KNP_Audience_WaitBack", &ExtAnimeID_KNP_Audience_WaitBack);
static as::RegisterGlobalProperty s_ExtAnimeID_BOMHY_Audience_WaitBack("end_00", "const as_s32 ExtAnimeID_BOMHY_Audience_WaitBack", &ExtAnimeID_BOMHY_Audience_WaitBack);
static as::RegisterGlobalProperty s_ExtAnimeID_BRSH_Audience_WaitBack("end_00", "const as_s32 ExtAnimeID_BRSH_Audience_WaitBack", &ExtAnimeID_BRSH_Audience_WaitBack);
static as::RegisterGlobalProperty s_ExtAnimeID_GDNN_Audience_WaitBack("end_00", "const as_s32 ExtAnimeID_GDNN_Audience_WaitBack", &ExtAnimeID_GDNN_Audience_WaitBack);
static as::RegisterGlobalProperty s_ExtAnimeID_HEIBL_Audience_WaitBack("end_00", "const as_s32 ExtAnimeID_HEIBL_Audience_WaitBack", &ExtAnimeID_HEIBL_Audience_WaitBack);
static as::RegisterGlobalProperty s_ExtAnimeID_HEI_Audience_WaitBack("end_00", "const as_s32 ExtAnimeID_HEI_Audience_WaitBack", &ExtAnimeID_HEI_Audience_WaitBack);
static as::RegisterGlobalProperty s_ExtAnimeID_KRNG_Audience_WaitBack("end_00", "const as_s32 ExtAnimeID_KRNG_Audience_WaitBack", &ExtAnimeID_KRNG_Audience_WaitBack);
static as::RegisterGlobalProperty s_ExtAnimeID_KUR_Audience_WaitBack("end_00", "const as_s32 ExtAnimeID_KUR_Audience_WaitBack", &ExtAnimeID_KUR_Audience_WaitBack);
static as::RegisterGlobalProperty s_ExtAnimeID_LUG_Audience_WaitBack("end_00", "const as_s32 ExtAnimeID_LUG_Audience_WaitBack", &ExtAnimeID_LUG_Audience_WaitBack);
static as::RegisterGlobalProperty s_ExtAnimeID_NOK_Audience_WaitBack("end_00", "const as_s32 ExtAnimeID_NOK_Audience_WaitBack", &ExtAnimeID_NOK_Audience_WaitBack);
static as::RegisterGlobalProperty s_ExtAnimeID_PKF_Audience_WaitBack("end_00", "const as_s32 ExtAnimeID_PKF_Audience_WaitBack", &ExtAnimeID_PKF_Audience_WaitBack);
static as::RegisterGlobalProperty s_ExtAnimeID_PNI_Audience_WaitBack("end_00", "const as_s32 ExtAnimeID_PNI_Audience_WaitBack", &ExtAnimeID_PNI_Audience_WaitBack);
static as::RegisterGlobalProperty s_ExtAnimeID_PNS_Audience_WaitBack("end_00", "const as_s32 ExtAnimeID_PNS_Audience_WaitBack", &ExtAnimeID_PNS_Audience_WaitBack);
static as::RegisterGlobalProperty s_ExtAnimeID_TRS_Audience_WaitBack("end_00", "const as_s32 ExtAnimeID_TRS_Audience_WaitBack", &ExtAnimeID_TRS_Audience_WaitBack);
static as::RegisterGlobalProperty s_ExtAnimeID_KNP_Audience_JumpFront("end_00", "const as_s32 ExtAnimeID_KNP_Audience_JumpFront", &ExtAnimeID_KNP_Audience_JumpFront);
static as::RegisterGlobalProperty s_ExtAnimeID_BOMHY_Audience_JumpFront("end_00", "const as_s32 ExtAnimeID_BOMHY_Audience_JumpFront", &ExtAnimeID_BOMHY_Audience_JumpFront);
static as::RegisterGlobalProperty s_ExtAnimeID_BRSH_Audience_JumpFront("end_00", "const as_s32 ExtAnimeID_BRSH_Audience_JumpFront", &ExtAnimeID_BRSH_Audience_JumpFront);
static as::RegisterGlobalProperty s_ExtAnimeID_GDNN_Audience_JumpFront("end_00", "const as_s32 ExtAnimeID_GDNN_Audience_JumpFront", &ExtAnimeID_GDNN_Audience_JumpFront);
static as::RegisterGlobalProperty s_ExtAnimeID_HEIBL_Audience_JumpFront("end_00", "const as_s32 ExtAnimeID_HEIBL_Audience_JumpFront", &ExtAnimeID_HEIBL_Audience_JumpFront);
static as::RegisterGlobalProperty s_ExtAnimeID_HEI_Audience_JumpFront("end_00", "const as_s32 ExtAnimeID_HEI_Audience_JumpFront", &ExtAnimeID_HEI_Audience_JumpFront);
static as::RegisterGlobalProperty s_ExtAnimeID_KRNG_Audience_JumpFront("end_00", "const as_s32 ExtAnimeID_KRNG_Audience_JumpFront", &ExtAnimeID_KRNG_Audience_JumpFront);
static as::RegisterGlobalProperty s_ExtAnimeID_KUR_Audience_JumpFront("end_00", "const as_s32 ExtAnimeID_KUR_Audience_JumpFront", &ExtAnimeID_KUR_Audience_JumpFront);
static as::RegisterGlobalProperty s_ExtAnimeID_LUG_Audience_JumpFront("end_00", "const as_s32 ExtAnimeID_LUG_Audience_JumpFront", &ExtAnimeID_LUG_Audience_JumpFront);
static as::RegisterGlobalProperty s_ExtAnimeID_NOK_Audience_JumpFront("end_00", "const as_s32 ExtAnimeID_NOK_Audience_JumpFront", &ExtAnimeID_NOK_Audience_JumpFront);
static as::RegisterGlobalProperty s_ExtAnimeID_PKF_Audience_JumpFront("end_00", "const as_s32 ExtAnimeID_PKF_Audience_JumpFront", &ExtAnimeID_PKF_Audience_JumpFront);
static as::RegisterGlobalProperty s_ExtAnimeID_PNI_Audience_JumpFront("end_00", "const as_s32 ExtAnimeID_PNI_Audience_JumpFront", &ExtAnimeID_PNI_Audience_JumpFront);
static as::RegisterGlobalProperty s_ExtAnimeID_PNS_Audience_JumpFront("end_00", "const as_s32 ExtAnimeID_PNS_Audience_JumpFront", &ExtAnimeID_PNS_Audience_JumpFront);
static as::RegisterGlobalProperty s_ExtAnimeID_TRS_Audience_JumpFront("end_00", "const as_s32 ExtAnimeID_TRS_Audience_JumpFront", &ExtAnimeID_TRS_Audience_JumpFront);
static as::RegisterGlobalProperty s_ExtAnimeID_KNP_Audience_JumpBack("end_00", "const as_s32 ExtAnimeID_KNP_Audience_JumpBack", &ExtAnimeID_KNP_Audience_JumpBack);
static as::RegisterGlobalProperty s_ExtAnimeID_BOMHY_Audience_JumpBack("end_00", "const as_s32 ExtAnimeID_BOMHY_Audience_JumpBack", &ExtAnimeID_BOMHY_Audience_JumpBack);
static as::RegisterGlobalProperty s_ExtAnimeID_BRSH_Audience_JumpBack("end_00", "const as_s32 ExtAnimeID_BRSH_Audience_JumpBack", &ExtAnimeID_BRSH_Audience_JumpBack);
static as::RegisterGlobalProperty s_ExtAnimeID_GDNN_Audience_JumpBack("end_00", "const as_s32 ExtAnimeID_GDNN_Audience_JumpBack", &ExtAnimeID_GDNN_Audience_JumpBack);
static as::RegisterGlobalProperty s_ExtAnimeID_HEIBL_Audience_JumpBack("end_00", "const as_s32 ExtAnimeID_HEIBL_Audience_JumpBack", &ExtAnimeID_HEIBL_Audience_JumpBack);
static as::RegisterGlobalProperty s_ExtAnimeID_HEI_Audience_JumpBack("end_00", "const as_s32 ExtAnimeID_HEI_Audience_JumpBack", &ExtAnimeID_HEI_Audience_JumpBack);
static as::RegisterGlobalProperty s_ExtAnimeID_KRNG_Audience_JumpBack("end_00", "const as_s32 ExtAnimeID_KRNG_Audience_JumpBack", &ExtAnimeID_KRNG_Audience_JumpBack);
static as::RegisterGlobalProperty s_ExtAnimeID_KUR_Audience_JumpBack("end_00", "const as_s32 ExtAnimeID_KUR_Audience_JumpBack", &ExtAnimeID_KUR_Audience_JumpBack);
static as::RegisterGlobalProperty s_ExtAnimeID_LUG_Audience_JumpBack("end_00", "const as_s32 ExtAnimeID_LUG_Audience_JumpBack", &ExtAnimeID_LUG_Audience_JumpBack);
static as::RegisterGlobalProperty s_ExtAnimeID_NOK_Audience_JumpBack("end_00", "const as_s32 ExtAnimeID_NOK_Audience_JumpBack", &ExtAnimeID_NOK_Audience_JumpBack);
static as::RegisterGlobalProperty s_ExtAnimeID_PKF_Audience_JumpBack("end_00", "const as_s32 ExtAnimeID_PKF_Audience_JumpBack", &ExtAnimeID_PKF_Audience_JumpBack);
static as::RegisterGlobalProperty s_ExtAnimeID_PNI_Audience_JumpBack("end_00", "const as_s32 ExtAnimeID_PNI_Audience_JumpBack", &ExtAnimeID_PNI_Audience_JumpBack);
static as::RegisterGlobalProperty s_ExtAnimeID_PNS_Audience_JumpBack("end_00", "const as_s32 ExtAnimeID_PNS_Audience_JumpBack", &ExtAnimeID_PNS_Audience_JumpBack);
static as::RegisterGlobalProperty s_ExtAnimeID_TRS_Audience_JumpBack("end_00", "const as_s32 ExtAnimeID_TRS_Audience_JumpBack", &ExtAnimeID_TRS_Audience_JumpBack);
static as::RegisterGlobalProperty s_ExtAnimeID_ELM1("end_00", "const as_s32 ExtAnimeID_ELM1", &ExtAnimeID_ELM1);
static as::RegisterGlobalProperty s_ExtAnimeID_ELM2("end_00", "const as_s32 ExtAnimeID_ELM2", &ExtAnimeID_ELM2);
static as::RegisterGlobalProperty s_ExtAnimeID_ELM3("end_00", "const as_s32 ExtAnimeID_ELM3", &ExtAnimeID_ELM3);
static as::RegisterGlobalProperty s_ExtAnimeID_ELM4("end_00", "const as_s32 ExtAnimeID_ELM4", &ExtAnimeID_ELM4);
static as::RegisterGlobalProperty s_ExtAnimeID_PNI_Bubble("end_00", "const as_s32 ExtAnimeID_PNI_Bubble", &ExtAnimeID_PNI_Bubble);
static as::RegisterGlobalProperty s_ExtAnimeID_KNPSF_Boro_LiftUp1("end_00", "const as_s32 ExtAnimeID_KNPSF_Boro_LiftUp1", &ExtAnimeID_KNPSF_Boro_LiftUp1);
static as::RegisterGlobalProperty s_ExtAnimeID_KNPSF_Boro_LiftUp2("end_00", "const as_s32 ExtAnimeID_KNPSF_Boro_LiftUp2", &ExtAnimeID_KNPSF_Boro_LiftUp2);
static as::RegisterGlobalProperty s_ExtAnimeID_KNPSF_Boro_LiftUp3("end_00", "const as_s32 ExtAnimeID_KNPSF_Boro_LiftUp3", &ExtAnimeID_KNPSF_Boro_LiftUp3);
static as::RegisterGlobalProperty s_ExtAnimeID_KNPSF_Boro_LiftUp4("end_00", "const as_s32 ExtAnimeID_KNPSF_Boro_LiftUp4", &ExtAnimeID_KNPSF_Boro_LiftUp4);
static as::RegisterGlobalFunction s_nannpc_mode_setup("end_00", asFUNCTION(nannpc_mode_setup), "void nannpc_mode_setup(s32 nanNpcChrNum)");
static as::RegisterGlobalFunction s_nannpc_change_anime("end_00", asFUNCTION(nannpc_change_anime), "void nannpc_change_anime(as_s32 index, as_s32 ext_npc_id, as_s32 ext_anime_id)");
static as::RegisterGlobalFunction s_nannpc_change_anime_force("end_00", asFUNCTION(nannpc_change_anime_force), "void nannpc_change_anime_force(as_s32 index, as_s32 ext_npc_id, as_s32 ext_anime_id, as_f32 anime_frame_rate = -1.0f)");
static as::RegisterGlobalFunction s_nannpc_get_npc_id("end_00", asFUNCTION(nannpc_get_npc_id), "as_s32 nannpc_get_npc_id(as_s32 index)");
static as::RegisterGlobalFunction s_nannpc_get_anime_id("end_00", asFUNCTION(nannpc_get_anime_id), "as_s32 nannpc_get_anime_id(as_s32 index)");
static as::RegisterGlobalFunction s_nannpc_set_alpha("end_00", asFUNCTION(nannpc_set_alpha), "void nannpc_set_alpha(as_s32 index, u8 alpha)");
