#pragma once

// The checks of the field's event cases that the script namespace `cases` enters (wld::fld::cases::Check_*).

#include <stddef.h>

#include "math/matrix.h"
#include "math/vector.h"
#include "types.h"
#include "wld/fld/cases/manager.h"

// A check holds no state: the cases natives share one instance of each (instance()).
namespace wld {
namespace fld {
namespace cases {

/** A case that runs when the script asks (cases::DbgEntryTest). */
class Check_DbgTest : public ObjCheck {
public:
    bool check(Obj* obj, chr::Chr* chr) override;
    static Check_DbgTest* instance() {
        static Check_DbgTest s_Instance;
        return &s_Instance;
    }
};

/** A character touches a hit object. */
class Check_HitObjTrigger : public ObjCheck {
public:
    struct Param {
        Param() : m_Flags(0) {}
        // The two flags, also as one number: the constructor clears them together.
        union {
            u16 m_Flags;
            struct {
                bool m_Touching;  // 0x0: touched last frame
                bool m_Pending;   // 0x1: the touch waits for the case to run (cleared by run)
            };
        };
    };

    bool check(Obj* obj, chr::Chr* chr) override;
    void run(Obj* obj, chr::Chr* chr) override;
    static Check_HitObjTrigger* instance() {
        static Check_HitObjTrigger s_Instance;
        return &s_Instance;
    }
};
static_assert(sizeof(Check_HitObjTrigger::Param) == 0x2, "Check_HitObjTrigger::Param layout");
static_assert(offsetof(Check_HitObjTrigger::Param, m_Pending) == 0x1, "Check_HitObjTrigger::Param layout");

/** A character crosses the centre of a hit object along X. */
class Check_CrossObjCenterX : public ObjCheck {
public:
    struct Param {
        Param() : m_SideKnown(false), m_WasNegative(false), m_Crossed(0) {}
        bool m_SideKnown;    // 0x0: m_WasNegative holds the side of the last frame
        bool m_WasNegative;  // 0x1: it was the negative side of X
        u8 m_Crossed;        // 0x2: the crossing waits for the case to run (cleared by run)
    };

    bool check(Obj* obj, chr::Chr* chr) override;
    void run(Obj* obj, chr::Chr* chr) override;
    static Check_CrossObjCenterX* instance() {
        static Check_CrossObjCenterX s_Instance;
        return &s_Instance;
    }
};
static_assert(sizeof(Check_CrossObjCenterX::Param) == 0x3, "Check_CrossObjCenterX::Param layout");
static_assert(offsetof(Check_CrossObjCenterX::Param, m_Crossed) == 0x2, "Check_CrossObjCenterX::Param layout");

/** A character leaves a hit object. */
class Check_HitObjRelease : public ObjCheck {
public:
    struct Param {
        Param() : m_Flags(0) {}
        // The two flags, also as one number: the constructor clears them together.
        union {
            u16 m_Flags;
            struct {
                bool m_Touching;  // 0x0: touched last frame
                bool m_Pending;   // 0x1: the release waits for the case to run (cleared by run)
            };
        };
    };

    bool check(Obj* obj, chr::Chr* chr) override;
    void run(Obj* obj, chr::Chr* chr) override;
    static Check_HitObjRelease* instance() {
        static Check_HitObjRelease s_Instance;
        return &s_Instance;
    }
};
static_assert(sizeof(Check_HitObjRelease::Param) == 0x2, "Check_HitObjRelease::Param layout");
static_assert(offsetof(Check_HitObjRelease::Param, m_Pending) == 0x1, "Check_HitObjRelease::Param layout");

/** A character pushes against a hit object for a time. */
class Check_HitObjPushMsec : public ObjCheck {
public:
    struct Work {
        explicit Work(f32 msec) : m_Elapsed(0) { m_Msec = msec; }
        f32 m_Msec;
        f32 m_Elapsed;  // the milliseconds pushed so far (check adds the frame's)
    };

    bool check(Obj* obj, chr::Chr* chr) override;
    static Check_HitObjPushMsec* instance() {
        static Check_HitObjPushMsec s_Instance;
        return &s_Instance;
    }
};

/** The player may open the pause menu. */
class Check_CallMenu : public ObjCheck {
public:
    bool check(Obj* obj, chr::Chr* chr) override;
    static Check_CallMenu* instance() {
        static Check_CallMenu s_Instance;
        return &s_Instance;
    }
};

/** The player calls the partner. */
class Check_CallParty : public ObjCheck {
public:
    bool check(Obj* obj, chr::Chr* chr) override;
    static Check_CallParty* instance() {
        static Check_CallParty s_Instance;
        return &s_Instance;
    }
};

/**
 * An area of the area checks: a box turned by a matrix, given by its half sizes, its centre and the matrix's
 * rows. Unknown: what sets the areas of the checks.
 */
struct AreaBox {
    math::Vec3 m_HalfSize;
    const math::Vec3* m_Center;  // 0x10
    const f32 (*m_Rows)[4];      // 0x18: three rows of a 3x4 matrix, the translation last
};
static_assert(offsetof(AreaBox, m_Rows) == 0x18, "AreaBox layout");
/** An area of the area checks: a sphere. */
struct AreaSphere {
    math::Vec3 m_Center;
    f32 m_Radius;  // 0x10
};
static_assert(sizeof(AreaSphere) == 0x20, "AreaSphere layout");
static_assert(offsetof(AreaSphere, m_Radius) == 0x10, "AreaSphere layout");

/** A character enters the area of a hit object. */
class Check_HitObjAreaIn : public ObjCheck {
public:
    /** The hit object's area: a box or a sphere, the other one null. */
    struct Param {
        Param() : m_Hit(nullptr), m_Box(nullptr), m_Sphere(nullptr), m_Inside(false) {}
        void* m_Hit;                 // 0x00: cleared when the case is set up; nothing else uses it
        const AreaBox* m_Box;        // 0x08
        const AreaSphere* m_Sphere;  // 0x10
        bool m_Inside;               // 0x18: inside last frame
    };

    void onEntry(Obj* obj) override;
    bool check(Obj* obj, chr::Chr* chr) override;
    static Check_HitObjAreaIn* instance() {
        static Check_HitObjAreaIn s_Instance;
        return &s_Instance;
    }
};
static_assert(sizeof(Check_HitObjAreaIn::Param) == 0x20, "Check_HitObjAreaIn::Param layout");
static_assert(offsetof(Check_HitObjAreaIn::Param, m_Inside) == 0x18, "Check_HitObjAreaIn::Param layout");

/** A character leaves the area of a hit object. */
class Check_HitObjAreaOut : public ObjCheck {
public:
    /** The same layout as Check_HitObjAreaIn::Param. */
    struct Param {
        Param() : m_Hit(nullptr), m_Box(nullptr), m_Sphere(nullptr), m_Inside(false) {}
        void* m_Hit;
        const AreaBox* m_Box;
        const AreaSphere* m_Sphere;
        bool m_Inside;
    };

    void onEntry(Obj* obj) override;
    bool check(Obj* obj, chr::Chr* chr) override;
    static Check_HitObjAreaOut* instance() {
        static Check_HitObjAreaOut s_Instance;
        return &s_Instance;
    }
};

/** A script value becomes true: a bool, an as::Variable or what a script function returns. */
class Check_VariableIsTrue : public ObjCheck {
public:
    class Param {
    public:
        Param()
            : m_Variable(nullptr),
              m_Flag(nullptr),
              m_Getter(nullptr),
              m_GetterDecl(nullptr),
              m_Script(),
              m_Context(),
              m_GetterRunning(false),
              m_GetterResult(false),
              m_Done(false) {}
        virtual ~Param() {
            if (m_Getter != nullptr) {
                m_Getter->Release();
            }
            delete[] m_GetterDecl;
        }

        /** Reads the value from what `getter` returns, run in the calling script. */
        void setGetter(asIScriptFunction* getter);

        as::Variable* m_Variable;      // 0x8
        bool* m_Flag;                  // 0x10
        asIScriptFunction* m_Getter;   // 0x18
        char* m_GetterDecl;            // 0x20: a copy of the declaration of m_Getter
        as::ScriptHandle m_Script;     // 0x28: the script the getter runs in
        as::ContextHandle m_Context;   // 0x40: the context that runs the getter
        bool m_GetterRunning;  // 0x58
        bool m_GetterResult;   // 0x59: what the getter returned last
        // Set when the case has run; ResetVariableIsTrue clears it.
        bool m_Done;  // 0x5a
    };

    bool check(Obj* obj, chr::Chr* chr) override;
    void run(Obj* obj, chr::Chr* chr) override;
    static Check_VariableIsTrue* instance() {
        static Check_VariableIsTrue s_Instance;
        return &s_Instance;
    }
};
static_assert(sizeof(Check_VariableIsTrue::Param) == 0x60, "Check_VariableIsTrue::Param layout");
static_assert(offsetof(Check_VariableIsTrue::Param, m_Done) == 0x5a, "Check_VariableIsTrue::Param layout");

/** The player talks to a character: the access balloon shows over it. */
class Check_Access : public ObjCheck {
public:
    struct Param {
        explicit Param(s32 balloon) : m_BalloonType(balloon) {}
        s32 m_BalloonType;  // the balloon shown (script chr::BalloonType_*)
    };

    void onEntry(Obj* obj) override;
    bool check(Obj* obj, chr::Chr* chr) override;
    void onCancel(Obj* obj) override;
    void onUncancel(Obj* obj) override;
    /** Shows the balloon of `obj` over the character its locator names. */
    static void ShowBalloon(Obj* obj);
    /**
     * The object that EntryAccessCore uses (src/script/cases.cpp); shops and the doors of the map have their
     * own. Not inline, so that the native reaches it as a variable of check_access.cpp.
     */
    static Check_Access* instance();
};

}  // namespace cases
}  // namespace fld
}  // namespace wld
