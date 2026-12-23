#pragma once

// A map object (RTTI wld::fld::mobj::Mobj, derived from wld::mobj::MobjBase, a character;
// constructor 0x71004379d8). Only what the natives and the decompiled overrides use is mapped.

#include <stddef.h>
#include <memory>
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
#include "wld/chr/script_func.h"
#include "wld/fld/handles.h"
#include "wld/handle.h"
#include "wld/mobj/mobj_base.h"
#include "wld/res/res.h"

namespace wld {
namespace fld {
namespace gmap {
class Gmap;
}  // namespace gmap
namespace mobj {

class Manager;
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
static_assert(sizeof(MobjStateManager) == 0x40, "MobjStateManager layout");

// One entry of a map object's item set (three in a row in the dispos record at 0x60 and in
// MobjData at 0x20): the item given, and how many times it is given before the next entry.
struct MobjItemSet {
    const char* id;
    s32 count;
};

// The setup record of a map object kind (an entry of wld::fld::data::s_mobjData; the class is not
// mapped).
struct MobjData {
    const char* id;  // 0x00: what the map object is known by (Mobj::getId)
    u8 pad_08[0x10 - 0x08];
    const char* model;  // 0x10: the kind's model (data::FindModelMobj)
    u8 pad_18[0x20 - 0x18];
    MobjItemSet itemSets[3];  // 0x20: the kind's item set (Mobj::getItemSet)
    // The kind's script ("default/mobj_default_rsh", "mobj_Locker", ...), or null.
    const char* script;  // 0x50
    // The script functions of its init and main (Mobj::runInit, runMain), or null.
    const char* funcInit;  // 0x58
    const char* funcMain;  // 0x60
    const char* funcAction;  // 0x68: the script function of its action (mobj::GetFuncAction), or null
    u8 pad_70[0x80 - 0x70];
    bool noSoundActor;  // 0x80: init gives the object no sound actor of its name
    bool inactive;      // 0x81 (provisional; init stores its negation in Mobj::m_KindActive)
    u8 pad_82[0x90 - 0x82];
    const char* helpLabel;     // 0x90: Chr::m_HelpLabel
    const char* soundTrigger;  // 0x98: unless the dispos record names one
    const char* soundAction;   // 0xa0: the same
};
static_assert(sizeof(MobjData) == 0xa8, "MobjData layout");
static_assert(offsetof(MobjData, script) == 0x50, "MobjData layout");
static_assert(offsetof(MobjData, soundAction) == 0xa0, "MobjData layout");

// What a map object is set up from (built by mobj::Entry and the map's loader; the class is not
// mapped): its name and kind, where it stands and how it is turned.
struct EntryParam {
    const char* name;  // 0x00
    const char* kind;  // 0x08: the MobjData id
    f32 pos[3];        // 0x10
    f32 rot[3];        // 0x1c
    // Two words init keeps in Mobj::m_EntryWords; their readers are not traced.
    u32 words[2];      // 0x28
    s32 index;         // 0x30: -1 unless the loader gives one
    u8 pad_34[0x38 - 0x34];
    // The placement's word at 0x98 (data::DisposMobj::extra; fld::Manager::disposMap), 0 from
    // mobj::Entry; its reader is not traced.
    u64 extra;         // 0x38
    bool reserved_40;  // 0x40: cleared by fld::Manager::disposMap
    u8 pad_41[0x48 - 0x41];
    // The map's placement record (data::DisposMobj) the object comes from, or null; init reads
    // its words at 0xd8, 0xec and 0xf0.
    const void* dispos;  // 0x48
    bool isAobj;  // 0x50: the kind's id holds "Aobj"
};
static_assert(offsetof(EntryParam, extra) == 0x38 && offsetof(EntryParam, dispos) == 0x48 &&
                  offsetof(EntryParam, isAobj) == 0x50,
              "EntryParam layout");

class Mobj : public wld::mobj::MobjBase {
public:
    static const chr::ChrType* GetStaticType() {
        return chr::StaticChrType<Mobj, wld::mobj::MobjBase>();
    }

    // Declared first so that it stays the key function: the vtable is not emitted until the
    // destructor is written.
    ~Mobj() override;  // 0x7100437ce0
    // Sets the slot up for `manager` (0x71004379d8; mobj::Entry).
    explicit Mobj(Manager* manager);
    void* getDefaultParam() override;  // 0x7100443e20: the type node (GetStaticType)
    void onUpdateBegin() override;     // 0x7100438e18: empty
    void updateMove() override;        // 0x7100438dac
    void updateHit() override;         // 0x7100438dc0
    void updateHitAfter() override;    // 0x7100438dbc: empty
    const char* getId() override;      // 0x7100438e6c
    void show() override;              // 0x7100438e1c
    void hide() override;              // 0x7100438e44
    void onRemove() override;          // 0x7100442508: empty
    bool isPlayer() override;          // 0x7100441ed4: m_HitCorrect 1 and attribute bit 19 clear

    // The virtuals Mobj adds (slots 86-90; main calls none of them).
    virtual void onSetup();        // 0x71004423bc: empty
    virtual void releaseScripts();  // 0x71004423c0: clears the scripts' held run control bits
    virtual void holdScripts();     // 0x7100442464: holds the scripts by run control bits 0-14
    virtual void onActivate();     // 0x710044250c: empty
    virtual void onDeactivate();   // 0x7100442510: empty

    // The entry of `sets` the item set is at, by the "Switch_<map>_<dispos>_ItemCount" count
    // (0x7100440124).
    const MobjItemSet* getItemSet(const MobjItemSet* sets);
    // Runs the kind's script function "exit" (0x7100441ef4; the map object manager calls it).
    void runExit();
    // Replace a texture of the model (mobj::SetMultimapTexture, SetMultimapTextureDirect;
    // 0x7100442770, 0x7100443a18).
    void setMultimapTexture(const std::string& textureName);
    void setMultimapTextureDirect(const std::string& materialName, const std::string& textureName);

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

    // The virtuals Mobj introduces before Chr's (slots 3 and 4 of its own table).
    void updateVisibility() override;  // 0x7100438474
    void updateBefore() override;      // 0x7100438d00
    // Sets the map object up from `param` after the constructor (0x71004392cc; mobj::Entry and
    // the map's loader).
    void init(const EntryParam& param);
    // Builds the "COURCE" item count text of the map object and projects its position; the print
    // itself is not in the release (0x7100438e78).
    void drawDebugInfo();
    // Keeps `name` among the item locators when the model has the bone (0x710043fd88; "Lct_ItemL",
    // "Lct_ItemR", "Lct_ItemC").
    void addItemLct(const char* name);

    // Records `id` as the state changed to and changes to it.
    void changeState(MobjStateId id) {
        m_StateId = id;
        m_StateManager->change(id);
    }

    // The hit place of the reaction under way, -1 once the Reaction state ends (provisional).
    s32 m_ReactionHitPlace;  // 0xf20
    s32 m_ReactionCount;     // 0xf24
    bool m_DirectReaction;   // 0xf28
    // Ends the Reaction state at its next update without waiting (provisional name).
    bool m_ReactionEndRequest;  // 0xf29
    u8 pad_f2a[2];
    s32 m_ReactionMask;  // 0xf2c
    // The direction range and speed an item comes out with (mobj::SetItemDir, SetItemSpd); a
    // negative value is unset.
    f32 m_ItemDir;       // 0xf30
    f32 m_ItemDirRange;  // 0xf34
    f32 m_ItemSpd;       // 0xf38
    f32 m_UnkF3c;  // 0xf3c: cleared by the constructor (unknown; a float, by the stores)
    gmap::Gmap* m_Gmap;  // 0xf40: the field's map at init (its script holds the dispos functions)
    MobjData* m_Data;  // 0xf48
    MobjData* m_NextData;  // 0xf50: the record the Zombie state changes to, instead of ending
    // The map object's dispos record, which also keys its flag and switch (mobj::CheckFlag).
    dbg::mobj::ObjectKey* m_Dispos;  // 0xf58
    // The dispos record's camera fade distance (Chr::m_CameraFadeNear takes it with the fade
    // component).
    f32 m_DisposCameraFadeNear;  // 0xf60
    u32 m_EntryWords[2];  // 0xf64: EntryParam::words
    u8 pad_f6c[0xf70 - 0xf6c];
    as::ScriptHandle m_Script;  // 0xf70: the script the kind's functions are looked up in
    as::ScriptHandle m_OwnScript;  // 0xf88: a script of the map object's own, released with it
    as::ContextHandle m_InitContext;  // 0xfa0: the "init" script (runInit)
    as::ContextHandle m_MainContext;  // 0xfb8: the "main" script (runMain)
    as::ContextHandle m_EndContext;  // 0xfd0: the script the Zombie state waits for
    u8 pad_fe8[0xff0 - 0xfe8];
    std::string m_SwitchAction;  // 0xff0 (mobj::SwitchAction, resetSwitchAction)
    // The functions mobj::SetReserveScriptFunc keeps for later, by number.
    std::string m_ReserveScriptFuncs[5];  // 0x1008
    chr::ActionScripts m_SubActionScripts;  // 0x1080: its m_Current (0x11a8) is held with m_MainContext
    // The item set count is a global switch (else a local one of the group "COURCE").
    bool m_ItemCountGlobal;  // 0x11c0
    u8 pad_11c1[0x11c8 - 0x11c1];
    as::Variable m_WorkVariables[MOBJ_WORK_COUNT];  // 0x11c8 (mobj::GetWorkVariable)
    // The item set is looked up in "wld::fld::data::s_data" by its first entry's id.
    bool m_ItemSetFromData;  // 0x1268
    bool m_ReactionPlayable;  // 0x1269 (mobj::SetReactionPlayable)
    // !MobjData::inactive (provisional; the reader is not traced).
    bool m_KindActive;  // 0x126a
    bool m_Hidden;  // 0x126b: set by hide, cleared by show
    u8 pad_126c[0x1270 - 0x126c];
    std::unique_ptr<MobjStateManager> m_StateManager;  // 0x1270
    s32 m_StateId;  // 0x1278: the state last changed to (mobj::LockHole, Delete)
    s32 m_StateId2;  // 0x127c: initialized to 2
    res::ResHandle m_ScriptRes;  // 0x1280: the script resource m_Script came from
    chr::ScriptFunc m_ScriptFuncs[3];  // 0x12a0: init, main, action
    bool m_ReactionPermitted;  // 0x13f0 (mobj::PermitReaction)
    u8 pad_13f1[0x13f8 - 0x13f1];
    std::vector<as::string> m_ItemLctNames;  // 0x13f8: the item locators' names
    bool m_KouraHitReaction;  // 0x1410 (mobj::SetKouraHitReaction)
    bool m_ReactionNoCheckPlayer;  // 0x1411 (mobj::SetReactionNoCheckPlayer)
};
static_assert(sizeof(Mobj) == 0x1420, "Mobj layout");
static_assert(offsetof(Mobj, m_ReactionHitPlace) == 0xf20, "Mobj layout");
static_assert(offsetof(Mobj, m_Data) == 0xf48, "Mobj layout");
static_assert(offsetof(Mobj, m_EndContext) == 0xfd0, "Mobj layout");
static_assert(offsetof(Mobj, m_StateId) == 0x1278, "Mobj layout");
static_assert(offsetof(Mobj, m_ReactionNoCheckPlayer) == 0x1411, "Mobj layout");

}  // namespace mobj
}  // namespace fld

}  // namespace wld

// Kept (possibly original): the node is instantiated in one file only (see wld::chr::StaticChrType).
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
inline MobjHandle::MobjHandle(Mobj* mobj, typename util::Handle<Mobj>::DeferredTag tag)
    : Handle<Mobj>(mobj, tag) {}
inline MobjHandle::MobjHandle(const MobjHandle& h) : Handle<Mobj>(h.get()) {}
inline MobjHandle::MobjHandle(const chr::ChrHandle& h) : Handle<Mobj>(chr::DynamicCast<Mobj>(h.get())) {}

// The map object called `name` (0x71003f83c0).
MobjHandle GetHandle(const char* name, MobjHandle owner);
// The map object called `name`, or null (0x71003f8580; GetHandle inlines it).
Mobj* Find(const char* name);

}  // namespace mobj
}  // namespace fld
}  // namespace wld
