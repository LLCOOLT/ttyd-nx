#pragma once

// The states of the field map's state machine (RTTI wld::fld::gmap::state::*, each derived from
// wld::base::State<wld::fld::gmap::Gmap>) and the machine itself (RTTI
// wld::fld::gmap::GmapStateManager; constructor 0x71005158f8).

#include "types.h"
#include "wld/base/state.h"
#include "wld/fld/gmap/gmap.h"

namespace wld {
namespace fld {
namespace gmap {

// The ids the GmapStateManager constructor stores each state at.
enum GmapStateId {
    GMAP_STATE_IDLE,
    GMAP_STATE_PREPARE,
    GMAP_STATE_INIT,
    GMAP_STATE_MAIN,
    GMAP_STATE_NUM,
};

namespace state {

class Idle : public base::State<Gmap> {
public:
    Idle(const char* name, GmapStateId id);
    void enter(Gmap* gmap) override;          // 0x710051371c: empty
    void update(Gmap* gmap) override;         // 0x7100513720: empty
    void postCollision(Gmap* gmap) override;  // 0x7100513724: empty
    void exit(Gmap* gmap) override;           // 0x7100513728: empty
};

class Init : public base::State<Gmap> {
public:
    Init(const char* name, GmapStateId id);
    void postCollision(Gmap* gmap) override;  // 0x7100513858: empty
    void exit(Gmap* gmap) override;           // 0x710051385c: empty
    void enter(Gmap* gmap) override;          // 0x7100513758
    void update(Gmap* gmap) override;         // 0x7100513768
};

class Main : public base::State<Gmap> {
public:
    Main(const char* name, GmapStateId id);
    void enter(Gmap* gmap) override;          // 0x7100513888: empty
    void update(Gmap* gmap) override;         // 0x710051388c: empty
    void postCollision(Gmap* gmap) override;  // 0x7100513890: empty
    void exit(Gmap* gmap) override;           // 0x7100513894: empty
};

class Prepare : public base::State<Gmap> {
public:
    Prepare(const char* name, GmapStateId id);
    void postCollision(Gmap* gmap) override;  // 0x7100513aec: empty
    void exit(Gmap* gmap) override;           // 0x7100513af0: empty
    void enter(Gmap* gmap) override;          // 0x71005138c0
    void update(Gmap* gmap) override;         // 0x7100513974
};

}  // namespace state

class GmapStateManager : public base::StateManager<Gmap, GmapStateId> {
public:
    explicit GmapStateManager(Gmap* gmap);  // 0x71005158f8
    ~GmapStateManager() override;           // 0x7100515b88

    Gmap* m_Gmap;  // 0x40
};
static_assert(sizeof(GmapStateManager) == 0x48, "GmapStateManager layout");
static_assert(offsetof(GmapStateManager, m_Gmap) == 0x40, "GmapStateManager layout");

}  // namespace gmap
}  // namespace fld
}  // namespace wld
