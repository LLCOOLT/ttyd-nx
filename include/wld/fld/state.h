#pragma once

// The field's own state machine (RTTI wld::fld::StateManager, a wld::base::SeqManager<wld::fld::StateId>, and
// the wld::fld::State* sequences): whether the field is entering a map, running, leaving it, in a battle or a
// menu. The field manager creates it with every state and keeps it at m_StateManager.

#include "sys/fiber/fiber.h"
#include "types.h"
#include "wld/base/seq.h"

namespace wld {
namespace fld {

class Manager;

/** The ids the StateManager constructor stores each state at; the names follow the classes. */
enum StateId {
    STATE_ERROR = 0,
    STATE_IDLE = 1,
    STATE_ENTER_FIELD = 2,
    STATE_ENTER_FIELD_VIEWER = 3,
    STATE_FIELD_MAIN = 4,
    STATE_EXIT_FIELD = 5,
    STATE_FIELD_ENCOUNT = 6,
    STATE_BATTLE = 7,
    STATE_GAME_OVER_FOR_BATTLE = 8,
    STATE_GAME_OVER_FOR_FIELD = 9,
    STATE_MENU = 10,
    STATE_ESCAPE_MAP = 11,
    STATE_PAPERYZE = 12,
    STATE_EXIT = 13,
    STATE_NUM = 14,
};

// Kept (possibly original): five of the states below have hidden visibility: the game reaches them directly, as from
// their own file.

/** A state of the field (0x68 bytes). */
class State : public base::Seq {
public:
    State(Manager* field, const char* name, StateId id) : Seq(name, id), m_Field(field), m_Wait(0.0f) {}

    u8 pad_51[0x58 - 0x51];
    Manager* m_Field;  // 0x58
    f32 m_Wait;        // 0x60: frames the state waits, or has waited
};
static_assert(sizeof(State) == 0x68, "State layout");
static_assert(offsetof(State, m_Field) == 0x58, "State layout");
static_assert(offsetof(State, m_Wait) == 0x60, "State layout");

/** Does nothing. Unknown: nothing goes to it. */
class StateError : public State {
public:
    explicit StateError(Manager* field) : State(field, "Error", STATE_ERROR) {}
    void update() override {}
};

/** The field waits: nothing is loaded, or the map viewer runs. */
class StateIdle : public State {
public:
    explicit StateIdle(Manager* field) : State(field, "Idle", STATE_IDLE) {}
    void update() override;
};

/** The map is loaded, set up and shown, and Mario comes in by a link. */
// Kept (possibly original): hidden visibility (see the note below StateId).
class __attribute__((visibility("hidden"))) StateEnterField : public State {
public:
    explicit StateEnterField(Manager* field) : State(field, "EnterField", STATE_ENTER_FIELD) {}
    void update() override;
};

/** Starts the map viewer. */
class StateEnterFieldViewer : public State {
public:
    explicit StateEnterFieldViewer(Manager* field)
        : State(field, "EnterFieldViewer", STATE_ENTER_FIELD_VIEWER) {}
    void update() override;
};

/** The field runs, until a game over, a menu, a battle or the exit of the map. */
// Kept (possibly original): hidden visibility (see the note below StateId).
class __attribute__((visibility("hidden"))) StateFieldMain : public State {
public:
    explicit StateFieldMain(Manager* field) : State(field, "FieldMain", STATE_FIELD_MAIN) {}
    void update() override;
};

/** The map is left: its exit script and fade, the save, the release, then the next map. */
// Kept (possibly original): hidden visibility (see the note below StateId).
class __attribute__((visibility("hidden"))) StateExitField : public State {
public:
    explicit StateExitField(Manager* field) : State(field, "ExitField", STATE_EXIT_FIELD) {}
    void update() override;
};

/** A battle starts: the enemies' scripts and the fade. */
class StateFieldEncount : public State {
public:
    explicit StateFieldEncount(Manager* field) : State(field, "FieldEncount", STATE_FIELD_ENCOUNT) {}
    void update() override;
};

/** A battle, from the set-up of its stage to the way back into the field. */
// Kept (possibly original): hidden visibility (see the note below StateId).
class __attribute__((visibility("hidden"))) StateBattle : public State {
public:
    explicit StateBattle(Manager* field) : State(field, "Battle", STATE_BATTLE) {}
    void update() override;
};

/** The game over after a battle. */
class StateGameOverForBattle : public State {
public:
    explicit StateGameOverForBattle(Manager* field)
        : State(field, "GameOverForBattle", STATE_GAME_OVER_FOR_BATTLE) {}
    void update() override;
};

/** The game over in the field. */
// Kept (possibly original): hidden visibility (see the note below StateId).
class __attribute__((visibility("hidden"))) StateGameOverForField : public State {
public:
    explicit StateGameOverForField(Manager* field)
        : State(field, "GameOverForField", STATE_GAME_OVER_FOR_FIELD) {}
    void update() override;
};

/** Does nothing. Unknown: nothing goes to it. */
class StateMenu : public State {
public:
    explicit StateMenu(Manager* field) : State(field, "Menu", STATE_MENU) {}
    void update() override {}
};

/** Does nothing. Unknown: nothing goes to it. */
class StateEscapeMap : public State {
public:
    explicit StateEscapeMap(Manager* field) : State(field, "EscapeMap", STATE_ESCAPE_MAP) {}
    void update() override {}
};

/** Does nothing. Unknown: nothing goes to it. */
class StatePaperyze : public State {
public:
    explicit StatePaperyze(Manager* field) : State(field, "Paperyze", STATE_PAPERYZE) {}
    void update() override {}
};

/** The field is left: does nothing more. */
class StateExit : public State {
public:
    explicit StateExit(Manager* field) : State(field, "Exit", STATE_EXIT) {}
    void update() override {}
};

// The fiber that saves the game while StateExitField goes on, null while there is none.
// FAKE: hidden: the game reaches it directly.
extern __attribute__((visibility("hidden"))) sys::fiber::Fiber* g_ExitFiber;

// Set for the length of a battle, from the moment the field enters it.
extern bool g_IsInBattle;

/** The state machine of the field. */
class StateManager : public base::SeqManager<StateId> {
public:
    /** Creates every state and changes to STATE_IDLE. */
    StateManager(Manager* field, u32 num);
};

}  // namespace fld
}  // namespace wld
