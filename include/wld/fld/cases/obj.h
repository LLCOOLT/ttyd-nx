#pragma once

// One event case of the field (RTTI wld::fld::cases::Obj, a wld::HandlePtr; 0x1f0 bytes): a
// script function that runs when its check (wld::fld::cases::ObjCheck) says a character meets
// the case's condition. The cases manager owns 256 of them.

#include <string.h>
#include <string>
#include <typeinfo>

#include "as/context.h"
#include "as/handle.h"
#include "as/script.h"
#include "math/vector.h"
#include "types.h"
#include "wld/chr/handle.h"
#include "wld/fld/player/handle.h"
#include "wld/handle.h"

class CScriptAny;

namespace collision {
namespace hit {
struct RelayPoint;
}  // namespace hit
}  // namespace collision

namespace wld {
namespace fld {
namespace cases {

class Obj;

/** The condition of a case (RTTI wld::fld::cases::ObjCheck, the base of the Check_* classes). */
class ObjCheck {
public:
    virtual ~ObjCheck() {}
    /** The case `obj` was set up with this check. */
    virtual void onEntry(Obj* obj);
    /** Whether `chr` meets the condition of `obj`. */
    virtual bool check(Obj* obj, chr::Chr* chr) = 0;
    /** The case's function is about to run: gives its context the names of the case and of its locator. */
    virtual void run(Obj* obj, chr::Chr* chr);
    /** The case `obj` was disabled. */
    virtual void onCancel(Obj* obj);
    /** The case `obj` was enabled again. */
    virtual void onUncancel(Obj* obj);

    /**
     * The contact of `chr` this frame that the case `obj` names by its locator (a hit object name, or
     * "<name>/<mesh>"), or null.
     */
    collision::hit::RelayPoint* _isHit(Obj* obj, chr::Chr* chr);
    /**
     * The access balloon `balloon` of the case `obj`: shown over its locator while `chr` touches it (when
     * `touch`), or while the player's access names its locator.
     */
    void _checkAccess(Obj* obj, chr::Chr* chr, s32 balloon, bool touch);
};

/**
 * An owned object of any type: the parameters of a case's check (RTTI
 * wld::fld::cases::any_unique::any_base and any_ptr<T>).
 */
class any_unique {
public:
    /** What the holder knows of any object. */
    class any_base {
    public:
        virtual ~any_base() {}
        virtual const std::type_info& type() const = 0;
    };

    /** The owned object of the type T. */
    template <class T>
    class any_ptr : public any_base {
    public:
        explicit any_ptr(T* ptr) : m_Ptr(ptr) {}
        ~any_ptr() override { delete m_Ptr; }
        const std::type_info& type() const override { return typeid(T); }

        T* m_Ptr;
    };

    any_unique() : m_Ptr(nullptr) {}
    /** Owns `ptr`. */
    template <class T>
    explicit any_unique(T* ptr) : m_Ptr(new any_ptr<T>(ptr)) {}
    ~any_unique() { delete m_Ptr; }

    any_unique& operator=(any_unique&& other) {
        if (other.m_Ptr != nullptr && &other != this) {
            delete m_Ptr;
            m_Ptr = other.m_Ptr;
            other.m_Ptr = nullptr;
        }
        return *this;
    }

    void reset() {
        delete m_Ptr;
        m_Ptr = nullptr;
    }

    /** The held object's type (typeid(void) when empty). */
    // FAKE: a function of its own (src/wld/fld/cases/obj.cpp), so that its callers keep the test for an empty holder.
    const std::type_info& type() const;

    /** The object, which is a T. The release build keeps the type() call of the check. */
    template <class T>
    T* get() {
        const std::type_info& type = m_Ptr != nullptr ? m_Ptr->type() : typeid(void);
        return type == typeid(T) ? static_cast<any_ptr<T>*>(m_Ptr)->m_Ptr : nullptr;
    }

    any_base* m_Ptr;
};

// The priorities of the cases (the script's cases::Priority_*): of the cases met in a frame the lowest runs.
const s32 PRIORITY_HURRY = 0;
const s32 PRIORITY_NORMAL = 1;
const s32 PRIORITY_DELAY = 2;
const s32 PRIORITY_END = 3;

/** What a case is set up from (0x68 bytes). */
struct EntryData {
    typedef void (*Callback)(Obj* obj);

    EntryData()
        : m_Type(-1),
          m_Flags(0),
          m_Check(nullptr),
          m_Name(nullptr),
          m_Locate(""),
          m_Func(nullptr),
          m_Priority(PRIORITY_NORMAL),
          m_Callback(nullptr),
          m_Arg(nullptr),
          m_Arg2(nullptr) {
        m_Script.m_Index = as::HandlePtr::INVALID_INDEX;
        m_Script.m_Serial = 0;
        m_Script.m_Ptr = nullptr;
    }

    s32 m_Type;         // 0x00: where the character is touched (a collision::hit::HitPlace; Obj::m_CaseType)
    u32 m_Flags;        // 0x04: Obj::FLG_*
    ObjCheck* m_Check;  // 0x08
    const char* m_Name;    // 0x10
    const char* m_Locate;  // 0x18
    const char* m_Func;    // 0x20: the script function the case runs
    // The script the case's function is looked up in (the script of the context that entered it).
    as::ScriptHandle m_Script;  // 0x28
    s32 m_Priority;               // 0x40: PRIORITY_*, also the priority of the function's context
    // Called when the case has run; none leaves the case's own empty one.
    Callback m_Callback;  // 0x48
    any_unique m_Param;   // 0x50: the case takes it over
    CScriptAny* m_Arg;    // 0x58: the script argument of the function
    CScriptAny* m_Arg2;   // 0x60
};
static_assert(sizeof(EntryData) == 0x68, "EntryData layout");
static_assert(offsetof(EntryData, m_Priority) == 0x40, "EntryData layout");
static_assert(offsetof(EntryData, m_Arg2) == 0x60, "EntryData layout");

/** One entered case. */
class Obj : public HandlePtr {
public:
    // Bits of m_Flags the manager keeps itself.
    static const u32 FLAG_ENABLED = 1u << 0;
    static const u32 FLAG_HIT = 1u << 1;   // met this frame (checkPlayer, checkChr)
    static const u32 FLAG_KEEP = 1u << 2;  // cancel leaves the case alone
    // Bits a case is entered with, under the names the scripts have for them (cases::FLG_*).
    static const u32 FLG_ONCE = 1u << 4;            // disabled as it runs
    static const u32 FLG_LOCK = 1u << 5;            // no other case runs until its function ends
    static const u32 FLG_SYS_STOP = 1u << 6;        // changes the run control of its function (run)
    static const u32 FLG_WAIT = 1u << 7;            // a met case stays met while its check fails
    static const u32 FLG_NEAREST_CHECK = 1u << 8;   // only the first contact of its place counts (ContactStayMask)
    static const u32 FLG_OVER_WRITE = 1u << 9;      // meeting it again stops the running function
    static const u32 FLG_UNIQUE = 1u << 10;         // meeting it again does nothing while the function runs
    static const u32 FLG_BEGIN_MATCH = 1u << 11;    // the locator is only the start of the contact's path (_isHit)
    static const u32 FLG_CONTAINS_CHILD = 1u << 12; // the meshes below the locator's node count too (_isHit)
    static const u32 FLG_NONPLAYABLE = 1u << 13;    // met even when the player is not free
    static const u32 FLG_FORCE_EXEC = 1u << 14;     // checked by checkChr instead of checkPlayer
    static const u32 FLG_PLAYER_NEAR = 1u << 15;    // the nearest to Mario wins a draw (Manager::checkPlayer)
    // The system flags (sys::SYSTEM_FLAG_*, 16 bits up) set while the case runs; with any of them it gets FLG_LOCK.
    static const u32 FLAG_SYSTEM_FLAGS_MASK = 0x7fff0000;
    static const u32 FLAG_SYSTEM_FLAGS_SHIFT = 16;

    Obj();
    ~Obj() override;

    /** Empties the case. */
    void reset();
    /** Fills the case in from `data`. */
    void setup(EntryData& data);
    /** Whether `player` meets the case now; a met case keeps him in m_Player. */
    bool checkPlayer(player::Player* player);
    /** The same for a case with FLG_FORCE_EXEC and any character. */
    bool checkChr(chr::Chr* chr);
    /** Runs the case's function. */
    void run();

    /** Whether the case is the one called `name` with (`arg` set) or without a script argument. */
    bool isSame(const char* name, const void* arg) const {
        if (strcmp(m_Name, name) != 0) {
            return false;
        }
        return m_Arg != nullptr ? arg != nullptr : arg == nullptr;
    }

    s32 m_CaseType;     // 0x10: the hit place it was entered with (HitPlace, HIT_PLACE_NONE for none)
    u32 m_TypeMask;     // 0x14: a bit for each hit place it answers to (HIT_PLACE_FLAG_*)
    ObjCheck* m_Check;  // 0x18
    u32 m_Flags;        // 0x20: FLAG_*, FLG_*
    char m_Name[0x40];    // 0x24
    char m_Locate[0x40];  // 0x64
    char m_Func[0x40];    // 0xa4
    // The script the case's function runs in.
    as::ScriptHandle m_Script;  // 0xe8
    // The context running the case's function.
    as::ContextHandle m_Running;  // 0x100
    s32 m_Priority;               // 0x118: PRIORITY_*
    player::PlayerHandle m_Player;   // 0x120
    EntryData::Callback m_Callback;  // 0x140
    chr::ChrHandle m_Chr;            // 0x148
    any_unique m_Param;              // 0x168
    CScriptAny* m_Arg;               // 0x170
    CScriptAny* m_Arg2;              // 0x178
    math::Vec3 m_Pos;                // 0x180
    bool m_HasPos;                   // 0x190
    math::Vec3 m_PrevPos;            // 0x1a0
    std::string m_Text;              // 0x1b0
    u8 pad_1c8[0x1d0 - 0x1c8];
    // Where the character the case's contact was with stood (Check_HitObjTrigger).
    math::Vec3 m_HitPos;  // 0x1d0
    bool m_ForceHit;  // 0x1e0: the next check meets the case whatever its condition
};
static_assert(sizeof(Obj) == 0x1f0, "Obj layout");
static_assert(offsetof(Obj, m_CaseType) == 0x10, "Obj layout");
static_assert(offsetof(Obj, m_Script) == 0xe8, "Obj layout");
static_assert(offsetof(Obj, m_Arg) == 0x170, "Obj layout");
static_assert(offsetof(Obj, m_ForceHit) == 0x1e0, "Obj layout");

/** A handle to a case (RTTI wld::fld::cases::ObjHandle). */
class ObjHandle : public Handle<Obj> {
public:
    ObjHandle() {}
    explicit ObjHandle(Obj* obj) : Handle<Obj>(obj) {}
    ~ObjHandle() override;

    /** Names the case `h` names (src/script/cases.cpp, the script's opAssign). */
    ObjHandle& operator=(const ObjHandle& h);
};

}  // namespace cases
}  // namespace fld
}  // namespace wld
