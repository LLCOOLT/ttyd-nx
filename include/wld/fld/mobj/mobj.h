#pragma once

// A map object (RTTI wld::fld::mobj::Mobj, derived from wld::mobj::MobjBase, a character;
// constructor 0x71004379d8). Only what the natives and the decompiled overrides use is mapped.

#include <vector>

#include "as/handle.h"
#include "as/string.h"
#include "as/variable.h"
#include "dbg/mobj_key.h"
#include "math/vector.h"
#include "types.h"
#include "wld/base/state.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/fld/handles.h"
#include "wld/handle.h"
#include "wld/mobj/mobj_base.h"

namespace wld {
namespace fld {
namespace mobj {

class Mobj;

// The number of a map object's work variables (mobj::GetWorkVariable).
const s32 MOBJ_WORK_COUNT = 4;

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
    u8 pad_08[0x68 - 0x08];
    const char* funcAction;  // 0x68: the script function of its action (mobj::GetFuncAction), or null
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
    // Counts one more item given from the item set, and starts the count again (0x7100440484,
    // 0x71004405cc; not decompiled yet).
    void incItemSetEntryCount();
    void resetItemSetEntryCount();
    // Reacts as if hit at `hitPlace` (mobj::DirectReaction; 0x7100441ca8, not decompiled yet).
    void directReaction(s32 hitPlace, bool direct);
    // Whether the map object reacts to what hit it this frame: its hit bits changed under its
    // reaction mask and, unless m_ReactionNoCheckPlayer, Mario may set it off; never while the
    // game is paused (0x710043ffb0, not decompiled yet; Wait::postCollision).
    bool canReact();
    void setSwitchAction(const std::string& action) { m_SwitchAction = action; }
    // Run the kind's script functions "init", "main" and "action" (the dispos record's own
    // functions first, then the kind's, then "<name>_init" ... of the map's script; 0x7100440ed8,
    // 0x71004415c0, 0x71004406d8; not decompiled yet). runMain first stops the main script still
    // running.
    void runInit();
    void runMain();
    void runAction();

    // Records `id` as the state changed to and changes to it.
    void changeState(MobjStateId id) {
        m_StateId = id;
        m_StateManager->change(id);
    }

    u8 pad_f20[0xf30 - 0xf20];
    // The direction range and speed an item comes out with (mobj::SetItemDir, SetItemSpd); a
    // negative value is unset.
    f32 m_ItemDir;       // 0xf30
    f32 m_ItemDirRange;  // 0xf34
    f32 m_ItemSpd;       // 0xf38
    u8 pad_f3c[0xf48 - 0xf3c];
    MobjData* m_Data;  // 0xf48
    MobjData* m_NextData;  // 0xf50: the record the Zombie state changes to, instead of ending
    // The map object's dispos record, which also keys its flag and switch (mobj::CheckFlag).
    dbg::mobj::ObjectKey* m_Dispos;  // 0xf58
    u8 pad_f60[0xfd0 - 0xf60];
    as::ContextHandle m_EndContext;  // 0xfd0: the script the Zombie state waits for
    u8 pad_fe8[0xff0 - 0xfe8];
    std::string m_SwitchAction;  // 0xff0 (mobj::SwitchAction, resetSwitchAction)
    u8 pad_1008[0x11c8 - 0x1008];
    as::Variable m_WorkVariables[MOBJ_WORK_COUNT];  // 0x11c8 (mobj::GetWorkVariable)
    u8 pad_1268[0x1269 - 0x1268];
    bool m_ReactionPlayable;  // 0x1269 (mobj::SetReactionPlayable)
    u8 pad_126a[0x126b - 0x126a];
    bool m_Hidden;  // 0x126b: set by hide, cleared by show
    u8 pad_126c[0x1270 - 0x126c];
    MobjStateManager* m_StateManager;  // 0x1270
    s32 m_StateId;  // 0x1278: the state last changed to (mobj::LockHole, Delete)
    u8 pad_127c[0x13f0 - 0x127c];
    bool m_ReactionPermitted;  // 0x13f0 (mobj::PermitReaction)
    u8 pad_13f1[0x13f8 - 0x13f1];
    std::vector<as::string> m_ItemLctNames;  // 0x13f8: the item locators' names
    bool m_KouraHitReaction;  // 0x1410 (mobj::SetKouraHitReaction)
    bool m_ReactionNoCheckPlayer;  // 0x1411 (mobj::SetReactionNoCheckPlayer)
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

// The script type mobj::Handle: wld/fld/handles.h. Its constructors:
inline MobjHandle::MobjHandle(Mobj* mobj) : Handle<Mobj>(mobj) {}
inline MobjHandle::MobjHandle(const MobjHandle& h) : Handle<Mobj>(h.get()) {}
inline MobjHandle::MobjHandle(const chr::ChrHandle& h) : Handle<Mobj>(chr::DynamicCast<Mobj>(h.get())) {}

// The map object called `name` (0x71003f83c0).
MobjHandle GetHandle(const char* name, MobjHandle owner);
// The map object called `name`, or null (0x71003f8580; GetHandle inlines it).
Mobj* Find(const char* name);

}  // namespace mobj
}  // namespace fld
}  // namespace wld
