#pragma once

// The script type sw::GswEvent: the story progress, i.e. the name of the current event, kept in
// PouchData::gswEvent. Event names also have numbers (their order in the game's event table), so
// scripts can compare progress with get_no and the Compare* methods.
//
// The object itself is empty: its script constructor stores pouch::GswEvent's vtable (RTTI name
// N5pouch8GswEventE), and every method works on the global pouch.

#include "as/string.h"
#include "types.h"

namespace pouch {

class GswEvent {
public:
    // Written out: a static event (wld::fld::party::SelectHint) is built behind a guard in main.
    GswEvent() {}
    virtual ~GswEvent() {}

    as::string get_v();                                    // 0x710065911c
    s32 get_no() const;                                    // 0x7100659130
    void set_v(const as::string& v);                       // 0x7100659350
    void set_no(s32 no);                                   // 0x7100659368
    void set_v_direct(const as::string& v);                // 0x7100659390
    void set_no_direct(s32 no);                            // 0x71006593b8
    as::string GetDbgCode() const;                         // 0x71006593ec

    // Where the current event stands against the event called `v`: -1 before it, 0 at it, 1 after
    // it (0x71006593fc; not decompiled yet).
    s32 CompareNo(const char* v) const;
    // The comparisons with event names (not decompiled yet).
    bool CompareBW(const as::string& s, const as::string& e) const;  // 0x71006594dc
    bool CompareE(const as::string& v) const;                         // 0x71006595ec
    bool CompareNE(const as::string& v) const;                        // 0x7100659614
    bool CompareLE(const as::string& v) const;                        // 0x7100659598
    bool CompareSE(const as::string& v) const;                        // 0x71006595c0
    bool CompareL(const as::string& v) const;                         // 0x710065963c
    bool CompareS(const as::string& v) const;                         // 0x7100659664
    bool CompareBW(const as::string& s, s32 e) const;                 // 0x710065968c
    bool CompareBW(s32 s, const as::string& e) const;                 // 0x7100659730

    bool CompareBW(s32 s, s32 e) const;                    // 0x71006597e8
    bool CompareE(s32 v) const;                            // 0x7100659824
    bool CompareNE(s32 v) const;                           // 0x710065984c
    bool CompareLE(s32 v) const;                           // 0x71006597c0
    bool CompareSE(s32 v) const;                           // 0x7100659708
    bool CompareL(s32 v) const;                            // 0x7100659874
    bool CompareS(s32 v) const;                            // 0x710065989c
};

// The number of the story event called `name` (which must exist) plus `offset` (0x71006598c4).
s32 GetGswEventNo(const char* name, s32 offset);

}  // namespace pouch
