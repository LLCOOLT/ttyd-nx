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

/** Something the player can use a button on: a character or a case of the map (PlayerParam::m_AccessList). */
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

/**
 * What the player can do where he stands (Manager::m_Param): the access that is offered, its balloon
 * over his head, and the balloon of Goombella's tattle.
 */
struct PlayerParam {
    explicit PlayerParam(Player* player);
    // FAKE: always_inline: the destructor has to be inlined into the out-of-line reset of the unique_ptr.
    __attribute__((always_inline)) ~PlayerParam() = default;

    /** Back to the values a field starts with. */
    void reset();

    /** The map object in front of the player (player::GetFrontMobj). */
    chr::ChrHandle getFrontMobj();

    /** Offers the access of the character `chr`; whether it was taken. */
    bool entryAccess(chr::Chr* chr);
    /** Whether an access by the name `name` is offered. */
    bool hasAccess(std::string_view name);
    /** Whether an access with the balloon `balloon` can be taken now. */
    bool canAccess(s32 balloon);
    /** Whether the balloon of the access `name` is shown. */
    bool isActionBalloon(std::string_view name);
    /**
     * Offers the access of the case `name` at its locator `locate`, at `pos` (and from `prevPos`), with
     * the label `text` for the tattle. Whether it was taken.
     */
    bool requestAccess(std::string_view name, std::string_view locate, s32 balloon, const math::Vec3* pos,
                       const math::Vec3* prevPos, std::string_view text);

    /** One frame: the list of accesses, the one offered and the tattle's balloon (Player::updateMove). */
    void update();
    /** Offers the access of `chr` as the one the button takes; whether it was free. */
    bool updateYAccess(chr::Chr* chr);
    /** Offers the access `name` with its balloon at `pos` as the one the button takes; whether it was free. */
    bool requestYAccess(std::string_view name, s32 balloon, const math::Vec3* pos);
    /** Takes the access of `chr` back when it is the one offered. */
    void cancelYAccess(chr::Chr* chr);
    /** Whether an access is offered that takes the jump button (PlayerKey::update). */
    bool isYAccessWalk() const;
    /** Takes the access the player waits for once he is free (Player::updateHit). */
    void updateAccessWait();
    /** Opens and closes the access balloon (Player::updateVisibility). */
    void updateBalloon();
    /** Whether `chr`'s access shape is hit by `player`. */
    bool isAccessHit(Player* player, chr::Chr* chr);

    Player* m_Player;  // 0x0: the constructor's argument
    std::list<AccessEntry> m_AccessList;  // 0x8
    // What the balloon of Goombella's tattle ("Balloon_X") is shown for: a character, or the label of a
    // case (GetCaseMonoshiriLabel); and what it is for next (update).
    chr::ChrHandle m_MonoshiriChr;      // 0x20
    chr::ChrHandle m_NextMonoshiriChr;  // 0x40
    std::string m_MonoshiriLabel;       // 0x60
    std::string m_NextMonoshiriLabel;   // 0x78
    f32 m_ShellTime;  // 0x90: while positive the partner of type 1 cannot start its ability
    u8 pad_94[0x98 - 0x94];
    // 0x98: the access offered: the character's name or the case's locator, empty without one. The
    // material sounds also try it as a part of their name (Chr::playMaterialSE).
    std::string m_AccessName;
    chr::ChrHandle m_AccessWait;  // 0xb0: the character the player waits to access
    bool m_AccessWaiting;  // 0xd0: the player waits to access m_AccessWait
    u8 pad_d1[0xd4 - 0xd1];
    s32 m_YAccessType;  // 0xd4: the balloon shown: what the button does (ACCESS_Y_*)
    u32 m_YAccessFlags;  // 0xd8: chr::ActionBalloonData::flags of the access offered; bit 3 takes the jump button
    // The Y button access requestYAccess offered: its balloon and where.
    s32 m_YAccessBalloon;  // 0xdc
    math::Vec3 m_YAccessPos;  // 0xe0
    bool m_YAccessPosSet;  // 0xf0: cleared with the position
    bool m_BalloonFollow;  // 0xf1
    u8 pad_f2[0x100 - 0xf2];
    math::Vec3 m_BalloonPos;  // 0x100: zero after reset
    // The access balloon's delay: updateBalloon counts m_BalloonTime up to m_BalloonDelay while
    // m_BalloonWait is set, then opens it.
    bool m_BalloonWait;  // 0x110: set by reset
    bool m_BalloonAccess;  // 0x111
    u8 pad_112[0x114 - 0x112];
    s32 m_BalloonTime;  // 0x114
    s32 m_BalloonDelay;  // 0x118
    bool m_DisableAAccessFromPartyAbility;  // 0x11c
    u8 pad_11d[0x120 - 0x11d];
    // The name of the pipe case the player stands at (Check_Dokan).
    std::string m_DokanCaseName;  // 0x120
    u8 m_YAccess;  // 0x138: an access is offered (1), or not (0)
    bool m_YAccessNew;  // 0x139: it was just offered; its balloon opens this frame
    bool m_YAccessKeep;  // 0x13a: it was just taken back; its balloon closes after the delay
    bool m_BalloonForceOff;  // 0x13b (player::EnableBalloonForceOff, DisableBalloonForceOff)
    bool m_BalloonShown;  // 0x13c: the access balloon is open
};
static_assert(sizeof(PlayerParam) == 0x140, "PlayerParam layout");
static_assert(offsetof(PlayerParam, m_AccessWaiting) == 0xd0, "PlayerParam layout");
static_assert(offsetof(PlayerParam, m_BalloonWait) == 0x110, "PlayerParam layout");
static_assert(offsetof(PlayerParam, m_BalloonForceOff) == 0x13b, "PlayerParam layout");

/** Takes back the access that the case `name` offers at its locator `locate`. */
void CancelAccess(std::string_view name, std::string_view locate);

// The PlayerParam::m_YAccessType that cancels the ship mode (player::IsAccessYShipCancel).
const s32 ACCESS_Y_SHIP_CANCEL = 12;

/** The manager of the player. */
class Manager : public chr::Manager {
public:
    /**
     * The manager's debug values (RTTI wld::fld::player::Manager::DebugInfo, derived from
     * util::Property<DebugInfo>; the object at 0x60). Both names are empty.
     * Value-initialised as one block of 0xc0 bytes in create, so every tuning value up to 0x120 is
     * a member of it.
     */
    class DebugInfo : public util::Property<DebugInfo> {
    public:
        const char* GetName() const override;
        const char* GetGroup() const override;

        u32 reserved_8;
        bool reserved_c;
        // 0xd: the walk leans the model toward the camera (PlayerStateManager::updateMoveSpeed).
        bool m_CorrectAngle;
        bool m_HammerTurn;        // 0xe
        bool m_HammerSide;        // 0xf
        bool m_HammerSideClamp;   // 0x10
        bool m_HammerFrontClamp;  // 0x11
        u8 pad_12[0x14 - 0x12];
        f32 m_HammerTurnFrame;    // 0x14
        bool m_HammerPrevStick;   // 0x18
        bool reserved_19;
        bool reserved_1a;
        bool reserved_1b;
        bool reserved_1c;
        bool reserved_1d;
        bool reserved_1e;
        u8 pad_1f;
        bool reserved_20;
        bool reserved_21;
        u8 pad_22[0x24 - 0x22];
        // How far past the front and the back a hammer model keeps its side (PeraCalculator_Hammer).
        f32 m_HammerPeraMargin;  // 0x24
        void* reserved_28;
        bool reserved_30;
        u8 pad_31[0x34 - 0x31];
        f32 reserved_34;
        f32 reserved_38;
        u8 pad_3c[0x40 - 0x3c];
        math::Vec3 reserved_40;
        f32 reserved_50;
        f32 reserved_54;
        f32 reserved_58;
        f32 reserved_5c;
        f32 m_CorrectAngleLimit;  // 0x60: how far it leans (Direction::m_CorrectAngle)
        f32 m_HammerTurnStep;   // 0x64
        f32 m_HammerTurnLimit;  // 0x68
        f32 reserved_6c;
        f32 reserved_70;
        s32 reserved_74;
        f32 reserved_78;
        f32 reserved_7c;
        bool reserved_80;
        u8 pad_81[0x84 - 0x81];
        f32 reserved_84;
        f32 reserved_88;
        f32 reserved_8c;
        f32 reserved_90;
        f32 reserved_94;
        f32 reserved_98;
        bool reserved_9c;
        u8 pad_9d[0xa0 - 0x9d];
        f32 reserved_a0;
        f32 reserved_a4;
        s32 reserved_a8;
        f32 reserved_ac;
        f32 m_SleepMsec;  // 0xb0 (GetSleepMsec)
        u8 pad_b4[0xc0 - 0xb4];
    };

    /** Makes the manager (fld::Manager::setup) with room for one player, and makes it g_Manager. */
    static Manager* create(cam::RoadData* road);
    explicit Manager(cam::RoadData* road);
    ~Manager() override;
    /** Slot 4: unlinks the player, destroys it and gives its slot back. */
    void remove(chr::Chr* chr) override;
    /** Slot 5: the debug text over the players, with their state's name. */
    void drawDebugName() override;
    /**
     * Makes Mario for the side to be played (its model "P_MAR", "P_PCH" or "P_KPA") in the pool, links it,
     * and gives the manager new settings for it.
     */
    PlayerHandle entry();

    /** The player called `name` ("mario"), or null. */
    // FAKE: noinline (main calls it from every native): otherwise ThinLTO imports it into the
    // natives' units with player.cpp's copies of the Player and Chr types, which the IR linker
    // fails to merge, and the comparisons with GetMario() get their operands swapped
    // (chr::SetDispOffsetPos).
    __attribute__((noinline)) Player* find(const char* name);
    /** A handle to the manager's first player (the HUD's notifications). */
    PlayerHandle getPlayer();
    /**
     * Stops the player `name` for an encounter ("Encount Stop"), keeping its position, or with `restart`
     * restarts it and puts it back there.
     */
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

// The player manager, while a field is loaded.
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

/** Mario, the player most `player` natives act on. */
inline Player* GetMario() {
    return g_Manager->find("mario");
}

}  // namespace player
}  // namespace fld
}  // namespace wld
