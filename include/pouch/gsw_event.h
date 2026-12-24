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
    GswEvent() {}
    virtual ~GswEvent() {}

    /** The name of the current event. */
    as::string get_v();
    /** The number of the current event. */
    s32 get_no() const;
    /** Move the story on to an event, by name or number. An earlier event than the current one is ignored. */
    void set_v(const as::string& v);
    void set_no(s32 no);
    /** Set the event, by name or number, even back to an earlier one. */
    void set_v_direct(const as::string& v);
    void set_no_direct(s32 no);
    /** The debugger's text; empty in this build. */
    as::string GetDbgCode() const;

    /** Where the current event stands against the event called `v`: -1 before it, 0 at it, 1 after it. */
    s32 CompareNo(const char* v) const;
    /** Whether the current event lies between `s` and `e`, both included. */
    bool CompareBW(const as::string& s, const as::string& e) const;
    /** Whether the current event is `v`. */
    bool CompareE(const as::string& v) const;
    /** Whether the current event is not `v`. */
    bool CompareNE(const as::string& v) const;
    /** Whether the current event is `v` or a later one. */
    bool CompareLE(const as::string& v) const;
    /** Whether the current event is `v` or an earlier one. */
    bool CompareSE(const as::string& v) const;
    /** Whether the current event is later than `v`. */
    bool CompareL(const as::string& v) const;
    /** Whether the current event is earlier than `v`. */
    bool CompareS(const as::string& v) const;
    bool CompareBW(const as::string& s, s32 e) const;
    bool CompareBW(s32 s, const as::string& e) const;

    // The same with the events' numbers.
    bool CompareBW(s32 s, s32 e) const;
    bool CompareE(s32 v) const;
    bool CompareNE(s32 v) const;
    bool CompareLE(s32 v) const;
    bool CompareSE(s32 v) const;
    bool CompareL(s32 v) const;
    bool CompareS(s32 v) const;
};

/** The number of the story event called `name` (which must exist) plus `offset`. */
s32 GetGswEventNo(const char* name, s32 offset);

}  // namespace pouch
