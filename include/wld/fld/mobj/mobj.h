#pragma once

// A map object (RTTI wld::fld::mobj::Mobj, derived from wld::mobj::MobjBase, a character;
// constructor 0x71004379d8). Only what the natives and the decompiled overrides use is mapped.

#include "as/handle.h"
#include "math/vector.h"
#include "types.h"
#include "wld/base/state.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/handle.h"
#include "wld/mobj/mobj_base.h"

namespace wld {
namespace fld {
namespace mobj {

class Mobj;

// The ids the MobjStateManager constructor stores each state at.
enum MobjStateId {
    MOBJ_STATE_PREPARE = 0,
    MOBJ_STATE_WAIT = 1,
    MOBJ_STATE_REACTION = 2,
    MOBJ_STATE_PAUSE = 3,
    MOBJ_STATE_ZOMBIE = 4,
    MOBJ_STATE_OUT_SIDE_CONTROL = 5,
    MOBJ_STATE_NUM = 7,
};
// A map object's state machine (RTTI wld::fld::mobj::MobjStateManager, 0x40 bytes).
class MobjStateManager : public base::StateManager<Mobj, MobjStateId> {
public:
    explicit MobjStateManager(Mobj* mobj);  // 0x710056acec
    ~MobjStateManager() override;
};

// The setup record of a map object kind (an entry of wld::fld::data::s_mobjData; the class is not
// mapped).
struct MobjData {
    const char* id;  // 0x00: what the map object is known by (Mobj::getId)
};

class Mobj : public wld::mobj::MobjBase {
public:
    static const chr::ChrType* GetStaticType() {
        return chr::StaticChrType<Mobj, wld::mobj::MobjBase>();
    }

    // Declared first so that it stays the key function: the vtable is not emitted until the
    // destructor is written.
    ~Mobj() override;  // 0x7100437ce0
    void* getDefaultParam() override;  // 0x7100443e20: the type node (GetStaticType)
    void onUpdateBegin() override;     // 0x7100438e18: empty
    void updateMove() override;        // 0x7100438dac
    void updateHit() override;         // 0x7100438dc0
    void updateHitAfter() override;    // 0x7100438dbc: empty
    const char* getId() override;      // 0x7100438e6c
    void show() override;              // 0x7100438e1c
    void hide() override;              // 0x7100438e44
    void onRemove() override;          // 0x7100442508: empty

    // The position of the item locator `index` (0x71004422b0).
    math::Vec3 getItemLct(s32 index);

    u8 pad_f20[0xf48 - 0xf20];
    MobjData* m_Data;  // 0xf48
    MobjData* m_NextData;  // 0xf50: the record the Zombie state changes to, instead of ending
    u8 pad_f58[0xfd0 - 0xf58];
    as::ContextHandle m_EndContext;  // 0xfd0: the script the Zombie state waits for
    u8 pad_fe8[0x126b - 0xfe8];
    bool m_Hidden;  // 0x126b: set by hide, cleared by show
    u8 pad_126c[0x1270 - 0x126c];
    MobjStateManager* m_StateManager;  // 0x1270
};

}  // namespace mobj
}  // namespace fld

}  // namespace wld

// FAKE: see wld::chr::StaticChrType.
extern template const wld::chr::ChrType*
wld::chr::StaticChrType<wld::fld::mobj::Mobj, wld::mobj::MobjBase>();

namespace wld {
namespace chr {
// Out of line (0x710041d700): three levels of the type tree are not inlined.
template <>
fld::mobj::Mobj* DynamicCast<fld::mobj::Mobj>(Chr* chr);
}  // namespace chr

namespace fld {
namespace mobj {

// The script type mobj::Handle (0x20 bytes; RTTI wld::fld::mobj::MobjHandle). Its vtable is defined
// outside the natives.
}  // namespace mobj
}  // namespace fld
}  // namespace wld

// FAKE: util::Handle<Mobj>'s vtable is reached through the GOT, as when another unit defines it.
extern template class util::Handle<wld::fld::mobj::Mobj>;

namespace wld {
namespace fld {
namespace mobj {

class MobjHandle : public Handle<Mobj> {
public:
    MobjHandle() {}
    explicit MobjHandle(Mobj* mobj) : Handle<Mobj>(mobj) {}
    MobjHandle(const MobjHandle& h) : Handle<Mobj>(h.get()) {}
    explicit MobjHandle(const chr::ChrHandle& h) : Handle<Mobj>(chr::DynamicCast<Mobj>(h.get())) {}
    virtual ~MobjHandle();
    MobjHandle& operator=(const MobjHandle& h) = default;

    // The script's opImplConv to chr::Handle (0x710056ac40).
    chr::ChrHandle toChrHandle() const;
};

// The map object called `name` (0x71003f83c0).
MobjHandle GetHandle(const char* name, MobjHandle owner);
// The map object called `name`, or null (0x71003f8580; GetHandle inlines it).
Mobj* Find(const char* name);

}  // namespace mobj
}  // namespace fld
}  // namespace wld
