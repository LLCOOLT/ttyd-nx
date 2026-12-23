#pragma once

// The states of the field map's state machine (RTTI wld::fld::gmap::state::*, each derived from
// wld::base::State<wld::fld::gmap::Gmap>) and the machine itself (RTTI
// wld::fld::gmap::GmapStateManager).

#include "types.h"
#include "wld/base/state.h"
#include "wld/fld/gmap/gmap.h"

namespace wld {
namespace fld {
namespace gmap {

/** The ids the GmapStateManager constructor stores each state at. */
enum GmapStateId {
    GMAP_STATE_IDLE,
    GMAP_STATE_PREPARE,
    GMAP_STATE_INIT,
    GMAP_STATE_MAIN,
    GMAP_STATE_NUM,
};

namespace state {

/** The map is not started yet. */
class Idle : public base::State<Gmap> {
public:
    Idle(const char* name, GmapStateId id);
    void enter(Gmap* gmap) override;          // empty
    void update(Gmap* gmap) override;         // empty
    void postCollision(Gmap* gmap) override;  // empty
    void exit(Gmap* gmap) override;           // empty
};

/** The map's "start" script runs. */
class Init : public base::State<Gmap> {
public:
    Init(const char* name, GmapStateId id);
    void postCollision(Gmap* gmap) override;  // empty
    void exit(Gmap* gmap) override;           // empty
    void enter(Gmap* gmap) override;
    void update(Gmap* gmap) override;
};

/** The map runs. */
class Main : public base::State<Gmap> {
public:
    Main(const char* name, GmapStateId id);
    void enter(Gmap* gmap) override;          // empty
    void update(Gmap* gmap) override;         // empty
    void postCollision(Gmap* gmap) override;  // empty
    void exit(Gmap* gmap) override;           // empty
};

/** The map's "prepare" script runs and the extra textures load. */
class Prepare : public base::State<Gmap> {
public:
    Prepare(const char* name, GmapStateId id);
    void postCollision(Gmap* gmap) override;  // empty
    void exit(Gmap* gmap) override;           // empty
    void enter(Gmap* gmap) override;
    void update(Gmap* gmap) override;
};

}  // namespace state

/** The states of a map, GMAP_STATE_*. */
class GmapStateManager : public base::StateManager<Gmap, GmapStateId> {
public:
    explicit GmapStateManager(Gmap* gmap);
    ~GmapStateManager() override;

    Gmap* m_Gmap;  // 0x40
};
static_assert(sizeof(GmapStateManager) == 0x48, "GmapStateManager layout");
static_assert(offsetof(GmapStateManager, m_Gmap) == 0x40, "GmapStateManager layout");

}  // namespace gmap
}  // namespace fld
}  // namespace wld
