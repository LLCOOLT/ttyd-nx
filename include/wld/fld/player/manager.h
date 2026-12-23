#pragma once

// The field's players (RTTI wld::fld::player::Manager, derived from wld::chr::Manager).

#include <list>
#include <memory>
#include <string_view>

#include "collision/dbg/debug_flag.h"
#include "collision/fast_alloc.h"
#include "math/vector.h"
#include "types.h"
#include "wld/chr/handle.h"
#include "wld/chr/manager.h"
#include "wld/fld/player/handle.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace cam {
class RoadData;
}
namespace fld {
namespace player {

// A character the player can access (an element of PlayerParam::m_AccessList; the class is not
// mapped).
struct AccessEntry {
    bool active = false;         // 0x0
    chr::Chr* chr = nullptr;  // 0x8
    std::string locate;  // 0x10: the case's locator (CancelAccess compares it)
    std::string name;    // 0x28: the case's name (CancelAccess compares it)
    std::string text;    // 0x40
    s32 balloon = 0;         // 0x58
    math::Vec3 pos;      // 0x60
    bool posSet = false;         // 0x70
    bool balloonFollow = false;  // 0x71
    math::Vec3 balloonPos;  // 0x80
    bool isNew = false;          // 0x90
    // Set by chr::Access::update when the character stops offering its access.
    bool ended = false;  // 0x91
};
static_assert(sizeof(AccessEntry) == 0xa0, "AccessEntry layout");
static_assert(offsetof(AccessEntry, balloon) == 0x58, "AccessEntry layout");
static_assert(offsetof(AccessEntry, ended) == 0x91, "AccessEntry layout");

// The player's settings (the object at Manager + 0x50; the class is not mapped).
struct PlayerParam {
    // 0x71008f2ac0: the settings of `player` (0x140 bytes; Manager::entry).
    explicit PlayerParam(Player* player);
    // FAKE: always_inline: main inlines the destructor into the out-of-line unique_ptr reset
    // (0x71005231c0); ours calls it (the ChrHandle destructors are in another unit).
    __attribute__((always_inline)) ~PlayerParam() = default;

    // 0x71008f49f0: back to the values a field starts with.
    void reset();

    // The mobj in front of the player (player::GetFrontMobj).
    chr::ChrHandle getFrontMobj();  // 0x71008f4540

    // Offers the access of `chr`; whether it was taken (0x71008f55b0; not named in
    // data/functions.csv yet, the name is invented).
    bool entryAccess(chr::Chr* chr);
    // Whether an access by the name `name` is offered (0x71008f43b0; not named in
    // data/functions.csv yet, the name is invented).
    bool hasAccess(std::string_view name);
    // The access balloons of the field's cases (wld::fld::cases::ObjCheck::_checkAccess and the
    // checks; not decompiled, the names are invented). Whether the balloon `balloon` can be
    // taken now (0x71008f39c8); whether the action balloon of the access `name` is shown
    // (0x71008f412c); offers the access of the case `name` at its locator `locate`, at `pos`
    // (and from `prevPos`) with the text `text`, and whether it was taken (0x71008f527c).
    bool canAccess(s32 balloon);
    bool isActionBalloon(std::string_view name);
    bool requestAccess(std::string_view name, std::string_view locate, s32 balloon, const math::Vec3* pos,
                       const math::Vec3* prevPos, std::string_view text);

    // The settings' own helpers (src/wld/fld/player/state/jabara_grab.cpp; names invented): the
    // frame's update (Player::updateMove), the Y button access (offered by requestYAccess at
    // `pos`, followed by updateYAccess, taken back by cancelYAccess), the wait for an access
    // (Player::updateHit), the access balloon (Player::updateVisibility) and whether `chr`'s
    // access shape is hit by `player`.
    void update();                                  // 0x71008f2c40
    bool updateYAccess(chr::Chr* chr);              // 0x71008f3f74
    bool requestYAccess(std::string_view name, s32 balloon, const math::Vec3* pos);  // 0x71008f385c
    void cancelYAccess(chr::Chr* chr);              // 0x71008f3d48
    // Whether the Y button access is offered and takes the jump's key (PlayerKey::update; no copy
    // in main, the name is invented).
    bool isYAccessWalk() const;
    void updateAccessWait();                        // 0x71008f3eb8
    void updateBalloon();                           // 0x71008f46fc
    bool isAccessHit(Player* player, chr::Chr* chr);  // 0x71008f4b0c

    Player* m_Player;  // 0x0: the constructor's argument
    std::list<AccessEntry> m_AccessList;  // 0x8
    chr::ChrHandle m_Unk20;  // 0x20
    chr::ChrHandle m_Unk40;  // 0x40
    std::string m_CaseMonoshiriLabel;  // 0x60: the label of the case's monoshiri (GetCaseMonoshiriLabel)
    std::string m_YAccessName;  // 0x78: emptied by reset (provisional name)
    f32 m_ShellTime;  // 0x90: while positive the partner of type 1 cannot start its ability
    u8 pad_94[0x98 - 0x94];
    // Tried after the floor material in the names of the player's material sounds
    // (Chr::playMaterialSE).
    // FIXME: the cases' access checks compare it with a case's locator (the access taken?).
    std::string m_SEVariant;  // 0x98
    chr::ChrHandle m_AccessWait;  // 0xb0: the character the player waits to access
    bool m_AccessWaiting;  // 0xd0: the player waits to access m_AccessWait
    u8 pad_d1[0xd4 - 0xd1];
    s32 m_YAccessType;  // 0xd4: what the Y button does (ACCESS_Y_*)
    // Bit 3: the Y button access takes the jump's key (PlayerKey::update).
    u32 m_YAccessFlags;  // 0xd8
    // The Y button access requestYAccess offered: its balloon and where (provisional names).
    s32 m_YAccessBalloon;  // 0xdc
    math::Vec3 m_YAccessPos;  // 0xe0
    bool m_YAccessPosSet;  // 0xf0: cleared with the position
    bool m_BalloonFollow;  // 0xf1
    u8 pad_f2[0x100 - 0xf2];
    math::Vec3 m_BalloonPos;  // 0x100: zero after reset
    // The access balloon's delay: updateBalloon counts m_BalloonTime up to m_BalloonDelay while
    // m_BalloonWait is set, then opens it (provisional names).
    bool m_BalloonWait;  // 0x110: set by reset
    bool m_BalloonAccess;  // 0x111
    u8 pad_112[0x114 - 0x112];
    s32 m_BalloonTime;  // 0x114
    s32 m_BalloonDelay;  // 0x118
    bool m_DisableAAccessFromPartyAbility;  // 0x11c
    u8 pad_11d[0x120 - 0x11d];
    // The name of the pipe case the player stands at (Check_Dokan; provisional name).
    std::string m_DokanCaseName;  // 0x120
    u8 m_YAccess;  // 0x138: non-zero while the Y button access is offered
    u8 m_YAccessSub;  // 0x139: cleared with m_YAccess (provisional name)
    bool m_YAccessKeep;  // 0x13a: cleared by reset (provisional name)
    bool m_BalloonForceOff;  // 0x13b (player::EnableBalloonForceOff, DisableBalloonForceOff)
    bool m_Unk13c;           // 0x13c
};
static_assert(sizeof(PlayerParam) == 0x140, "PlayerParam layout");
static_assert(offsetof(PlayerParam, m_AccessWaiting) == 0xd0, "PlayerParam layout");
static_assert(offsetof(PlayerParam, m_BalloonWait) == 0x110, "PlayerParam layout");
static_assert(offsetof(PlayerParam, m_BalloonForceOff) == 0x13b, "PlayerParam layout");

// Takes back the access a case `name` at `locate` offered (the player's PlayerParam; 0x71008f59a0,
// not decompiled, the name is invented).
void CancelAccess(std::string_view name, std::string_view locate);

// The PlayerParam::m_YAccessType that cancels the ship mode (player::IsAccessYShipCancel).
const s32 ACCESS_Y_SHIP_CANCEL = 12;

class Manager : public chr::Manager {
public:
    // The manager's debug values (RTTI wld::fld::player::Manager::DebugInfo, derived from
    // util::Property<DebugInfo>; the object at 0x60). Both names are empty.
    // Value-initialised as one block of 0xc0 bytes in create, so every tuning value up to 0x120 is
    // a member of it.
    class DebugInfo : public util::Property<DebugInfo> {
    public:
        const char* GetName() const override;   // 0x7100522f20
        const char* GetGroup() const override;  // 0x7100522f2c

        u32 unk_8;                // 0x8
        bool unk_c;               // 0xc
        // 0xd: the walk leans the model toward the camera (PlayerStateManager::updateMoveSpeed).
        bool m_CorrectAngle;
        bool m_HammerTurn;        // 0xe
        bool m_HammerSide;        // 0xf
        bool m_HammerSideClamp;   // 0x10
        bool m_HammerFrontClamp;  // 0x11
        u8 pad_12[0x14 - 0x12];
        f32 m_HammerTurnFrame;    // 0x14
        bool m_HammerPrevStick;   // 0x18
        bool unk_19;              // 0x19
        bool unk_1a;              // 0x1a
        bool unk_1b;              // 0x1b
        bool unk_1c;              // 0x1c
        bool unk_1d;              // 0x1d
        bool unk_1e;              // 0x1e
        u8 pad_1f;
        bool unk_20;            // 0x20
        bool unk_21;            // 0x21
        u8 pad_22[0x24 - 0x22];
        // How far past the front and the back a hammer model keeps its side (PeraCalculator_Hammer).
        f32 m_HammerPeraMargin;  // 0x24
        void* unk_28;            // 0x28
        bool unk_30;             // 0x30
        u8 pad_31[0x34 - 0x31];
        f32 unk_34;              // 0x34
        f32 unk_38;              // 0x38
        u8 pad_3c[0x40 - 0x3c];
        math::Vec3 unk_40;       // 0x40
        f32 unk_50;              // 0x50
        f32 unk_54;              // 0x54
        f32 unk_58;              // 0x58
        f32 unk_5c;              // 0x5c
        f32 m_CorrectAngleLimit;  // 0x60: how far it leans (Direction::m_CorrectAngle)
        f32 m_HammerTurnStep;   // 0x64
        f32 m_HammerTurnLimit;  // 0x68
        f32 unk_6c;             // 0x6c
        f32 unk_70;             // 0x70
        s32 unk_74;             // 0x74
        f32 unk_78;             // 0x78
        f32 unk_7c;             // 0x7c
        bool unk_80;            // 0x80
        u8 pad_81[0x84 - 0x81];
        f32 unk_84;             // 0x84
        f32 unk_88;             // 0x88
        f32 unk_8c;             // 0x8c
        f32 unk_90;             // 0x90
        f32 unk_94;             // 0x94
        f32 unk_98;             // 0x98
        bool unk_9c;            // 0x9c
        u8 pad_9d[0xa0 - 0x9d];
        f32 unk_a0;            // 0xa0
        f32 unk_a4;            // 0xa4
        s32 unk_a8;            // 0xa8
        f32 unk_ac;            // 0xac
        f32 m_SleepMsec;  // 0xb0 (GetSleepMsec)
        s32 unk_b4;            // 0xb4
        void* unk_b8;          // 0xb8
    };

    // 0x7100521938: makes the manager (fld::Manager::setup) with room for one player, and makes
    // it g_Manager.
    static Manager* create(cam::RoadData* road);
    explicit Manager(cam::RoadData* road);  // inline in create
    ~Manager() override;  // 0x7100521710
    // Slot 4 (0x7100521c58): unlinks the player, destroys it and gives its slot back.
    void remove(chr::Chr* chr) override;
    // Slot 5 (0x7100521dd4): the debug text over the players, with their state's name.
    void drawDebugName() override;
    // 0x710052292c: makes Mario for the side to be played (its model "P_MAR", "P_PCH" or
    // "P_KPA") in the pool, links it, and gives the manager new settings for it.
    PlayerHandle entry();

    // The player called `name` ("mario"), or null (0x7100522814).
    // FAKE: noinline (main calls it from every native): otherwise ThinLTO imports it into the
    // natives' units with player.cpp's copies of the Player and Chr types, which the IR linker
    // fails to merge, and the comparisons with GetMario() get their operands swapped
    // (chr::SetDispOffsetPos).
    __attribute__((noinline)) Player* find(const char* name);
    // A handle to the manager's first player (0x7100522abc; the HUD's notifications).
    PlayerHandle getPlayer();
    // 0x7100522c20: stops the player `name` for an encounter ("Encount Stop"), keeping its
    // position, or with `restart` restarts it and puts it back there.
    void encountStop(bool restart, const char* name);

    util::FastAllocLite<Player, 0> m_Pool;  // 0x28: the players' storage (one slot)
    std::unique_ptr<PlayerParam> m_Param;  // 0x50
    u8 pad_58[0x60 - 0x58];
    DebugInfo m_DebugInfo;  // 0x60
    math::Vec3 m_EncountPos;  // 0x120: the player's position as the encounter stopped it
};
static_assert(sizeof(Manager) == 0x130, "Manager layout");
static_assert(offsetof(Manager, m_Pool) == 0x28, "Manager layout");
static_assert(offsetof(Manager, m_EncountPos) == 0x120, "Manager layout");
static_assert(sizeof(Manager::DebugInfo) == 0xc0, "Manager::DebugInfo layout");
static_assert(offsetof(Manager::DebugInfo, m_CorrectAngle) == 0xd, "Manager::DebugInfo layout");
static_assert(offsetof(Manager::DebugInfo, m_HammerPrevStick) == 0x18, "Manager::DebugInfo layout");
static_assert(offsetof(Manager::DebugInfo, m_SleepMsec) == 0xb0, "Manager::DebugInfo layout");

// The player manager, while a field is loaded (0x7102578e60).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

// Mario, the player most `player` natives act on.
inline Player* GetMario() {
    return g_Manager->find("mario");
}

}  // namespace player
}  // namespace fld
}  // namespace wld
