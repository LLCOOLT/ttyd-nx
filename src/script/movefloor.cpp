// The script namespace `movefloor`: moving floors and their ride scripts.

#include <random>
#include <string>

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "math/random.h"
#include "math/sin_table.h"
#include "math/vector.h"
#include "nn/os/os_Tick.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/fld/movefloor.h"

#define HIDDEN __attribute__((visibility("hidden")))

// Constants that the scripts read.
static const s32 MOVE_FLOOR_MODE_YOKO = 0;
static const s32 MOVE_FLOOR_MODE_TATE = 1;
static const s32 MOVE_FLOOR_MODE_OKUTEMAE = 2;
static const s32 MOVE_FLOOR_MODE_JUJI = 3;
static const s32 MOVE_FLOOR_MODE_KAITEN = 4;
static const s32 MOVE_FLOOR_MODE_TEISI = 5;
static const s32 MOVE_FLOOR_AXIS_X = 0;
static const s32 MOVE_FLOOR_AXIS_Y = 1;
static const s32 MOVE_FLOOR_AXIS_Z = 2;
static const s32 MOVE_FLOOR_KIND_YUKA = 0;
static const s32 MOVE_FLOOR_KIND_TARU = 1;
static const s32 MOVE_FLOOR_KIND_UZU = 2;

/**
 * Starts the script of the moving floor `mapobj` ("MoveFloor_<mapobj>", running movefloor::moving_floor),
 * handing it its values in the local work variables.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
static inline __attribute__((always_inline)) as::Context* StartFloorScript(const as::string& mapobj, const as::string& hitobj) {
    as::Context* context = as::g_Manager
                               ->createNamedContext(("MoveFloor_" + mapobj).c_str(), as::Context::current()->m_Script,
                                                    "void movefloor::moving_floor()",
                                                    0, wld::fld::RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD)
                               .get();
    if (context != nullptr) {
        context->m_LocalWork[0].refString() = mapobj;
        context->m_LocalWork[1].refString() = hitobj;
    }
    return context;
}

/**
 * The moving floor's script: lw2-lw6 the move, lw8 the quake time, lw11 no turn, lw12 a plain floor,
 * lw13-lw16 the sounds.
 */
static as::Context* Setup(const as::string& mapobj, const as::string& hitobj, f32 start, f32 end, s32 mvmsec,
                          s32 stmsec, s32 mode, const as::string& seid_move, const as::string& seid_stop,
                          const as::string& seid_up, const as::string& seid_down, f32 qkmsec) {
    as::Context* context = StartFloorScript(mapobj, hitobj);
    if (context != nullptr) {
        as::Variable* lw = context->m_LocalWork;
        lw[2].refFloat() = start;
        lw[3].refFloat() = end;
        lw[4].refInt() = mvmsec;
        lw[5].refInt() = stmsec;
        lw[6].refInt() = mode;
        lw[7].refString() = "";
        lw[8].refInt() = (s32)qkmsec;
        lw[11].refFloat() = 0.0f;
        lw[12].refInt() = MOVE_FLOOR_KIND_YUKA;
        lw[13].refString() = seid_move;
        lw[14].refString() = seid_stop;
        lw[15].refString() = seid_up;
        lw[16].refString() = seid_down;
    }
    return context;
}

/** Makes a floor that goes from side to side between `start` and `end`. */
static as::ContextHandle SetupYoko(const as::string& mapobj, const as::string& hitobj, f32 start, f32 end,
                                   s32 mvmsec, s32 stmsec) {
    as::Context* context = Setup(mapobj, hitobj, start, end, mvmsec, stmsec, MOVE_FLOOR_MODE_YOKO,
                                 as::string(""), as::string(""), as::string(""), as::string(""), 0.0f);
    as::Context::current()->done();
    return as::ContextHandle(context);
}

/**
 * Makes a floor that goes from side to side between `start` and `end` and shakes for `qkmsec` before it goes.
 */
static as::ContextHandle SetupYoko(const as::string& mapobj, const as::string& hitobj, f32 start, f32 end,
                                   s32 mvmsec, s32 stmsec, s32 qkmsec) {
    as::Context* context = Setup(mapobj, hitobj, start, end, mvmsec, stmsec, MOVE_FLOOR_MODE_YOKO,
                                 as::string(""), as::string(""), as::string(""), as::string(""), (f32)qkmsec);
    as::Context::current()->done();
    return as::ContextHandle(context);
}

/**
 * Makes the map object `mobjname` a floor that goes from side to side between `start` and `end`, with sounds
 * for moving and stopping.
 */
static as::ContextHandle SetupYoko(const as::string& mobjname, f32 start, f32 end, s32 mvmsec, s32 stmsec,
                                   const as::string& seid_move, const as::string& seid_stop) {
    as::Context* context = Setup(mobjname, as::string("None"), start, end, mvmsec, stmsec, MOVE_FLOOR_MODE_YOKO,
                                 seid_move, seid_stop, as::string(""), as::string(""), 0.0f);
    as::Context::current()->done();
    return as::ContextHandle(context);
}

/** Makes a floor that goes up and down between `start` and `end`. */
static as::ContextHandle SetupTate(const as::string& mapobj, const as::string& hitobj, f32 start, f32 end,
                                   s32 mvmsec, s32 stmsec) {
    as::Context* context = Setup(mapobj, hitobj, start, end, mvmsec, stmsec, MOVE_FLOOR_MODE_TATE,
                                 as::string(""), as::string(""), as::string(""), as::string(""), 0.0f);
    as::Context::current()->done();
    return as::ContextHandle(context);
}

/**
 * Makes the map object `mobjname` a floor that goes up and down between `start` and `end`, with sounds for
 * moving, stopping, going up and going down.
 */
static as::ContextHandle SetupTate(const as::string& mobjname, f32 start, f32 end, s32 mvmsec, s32 stmsec,
                                   const as::string& seid_move, const as::string& seid_stop,
                                   const as::string& seid_up, const as::string& seid_down) {
    as::Context* context = Setup(mobjname, as::string("None"), start, end, mvmsec, stmsec, MOVE_FLOOR_MODE_TATE,
                                 seid_move, seid_stop, seid_up, seid_down, 0.0f);
    as::Context::current()->done();
    return as::ContextHandle(context);
}

/**
 * Starts the script of a floor that sinks while ridden ("MoveFloor_<mobjname>"), handing it its values in
 * the local work variables.
 */
static as::ContextHandle SetupRidedown(const as::string& mobjname, f32 start, f32 end, f32 speed, s32 kind,
                                       const as::string& seid_stop, const as::string& seid_up,
                                       const as::string& seid_down, CScriptAny* shareValue) {
    as::Context* context = as::g_Manager
                               ->createNamedContext(("MoveFloor_" + mobjname).c_str(), as::Context::current()->m_Script,
                                                    "void movefloor::ridedown_floor()",
                                                    0, wld::fld::RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD)
                               .get();
    if (context != nullptr) {
        *context->m_LocalWork[0].refAny() = *shareValue;
        context->m_LocalWork[1].refString() = mobjname;
        context->m_LocalWork[2].refFloat() = start;
        context->m_LocalWork[3].refFloat() = end;
        context->m_LocalWork[4].refFloat() = speed;
        context->m_LocalWork[5].refInt() = kind;
        context->m_LocalWork[6].refString() = seid_stop;
        context->m_LocalWork[7].refString() = seid_up;
        context->m_LocalWork[8].refString() = seid_down;
    }
    shareValue->Release();
    as::Context::current()->done();
    return as::ContextHandle(context);
}

/** The whirlpool's script: as Setup, with the turn speed and a second axis (lw8-lw10). */
static as::Context* SetupUzu(const as::string& mapobj, const as::string& hitobj, f32 turn, f32 start, f32 end,
                             f32 start2, f32 end2, s32 mvmsec, s32 mvmsec2, s32 stmsec, s32 mode) {
    as::Context* context = StartFloorScript(mapobj, hitobj);
    if (context != nullptr) {
        as::Variable* lw = context->m_LocalWork;
        lw[2].refFloat() = start;
        lw[3].refFloat() = end;
        lw[4].refInt() = mvmsec;
        lw[5].refInt() = stmsec;
        lw[6].refInt() = mode;
        lw[7].refString() = "";
        lw[8].refFloat() = start2;
        lw[9].refFloat() = end2;
        lw[10].refInt() = mvmsec2;
        lw[11].refFloat() = turn;
        lw[12].refInt() = MOVE_FLOOR_KIND_UZU;
    }
    return context;
}

/** The barrel's script: as Setup, with the turn speed and no second axis. */
static as::Context* SetupTaru(const as::string& mapobj, const as::string& hitobj, f32 turn, f32 start, f32 end,
                              s32 mvmsec, s32 stmsec, s32 mode) {
    as::Context* context = StartFloorScript(mapobj, hitobj);
    if (context != nullptr) {
        as::Variable* lw = context->m_LocalWork;
        lw[2].refFloat() = start;
        lw[3].refFloat() = end;
        lw[4].refInt() = mvmsec;
        lw[5].refInt() = stmsec;
        lw[6].refInt() = mode;
        lw[7].refString() = "";
        lw[8].refFloat() = 0.0f;
        lw[9].refFloat() = 0.0f;
        lw[10].refInt() = 0;
        lw[11].refFloat() = turn;
        lw[12].refInt() = MOVE_FLOOR_KIND_TARU;
    }
    return context;
}

/** Makes a turning floor that goes from side to side. */
static as::ContextHandle SetupUzuYoko(const as::string& mapobj, const as::string& hitobj, f32 turn, f32 start,
                                      f32 end, s32 mvmsec, s32 stmsec) {
    as::Context* context =
        SetupUzu(mapobj, hitobj, turn, start, end, 0.0f, 0.0f, mvmsec, 0, stmsec, MOVE_FLOOR_MODE_YOKO);
    as::Context::current()->done();
    return as::ContextHandle(context);
}

/** Makes a turning floor that goes to the back and the front. */
static as::ContextHandle SetupUzuOkutemae(const as::string& mapobj, const as::string& hitobj, f32 turn, f32 start,
                                          f32 end, s32 mvmsec, s32 stmsec) {
    as::Context* context =
        SetupUzu(mapobj, hitobj, turn, start, end, 0.0f, 0.0f, mvmsec, 0, stmsec, MOVE_FLOOR_MODE_OKUTEMAE);
    as::Context::current()->done();
    return as::ContextHandle(context);
}

/** Makes a turning floor that goes round: two ways, each with its own time. */
static as::ContextHandle SetupUzuKaiten(const as::string& mapobj, const as::string& hitobj, f32 turn, f32 start,
                                        f32 end, s32 mvmsec, f32 start2, f32 end2, s32 mvmsec2, s32 stmsec) {
    as::Context* context =
        SetupUzu(mapobj, hitobj, turn, start, end, start2, end2, mvmsec, mvmsec2, stmsec, MOVE_FLOOR_MODE_KAITEN);
    as::Context::current()->done();
    return as::ContextHandle(context);
}

/** Makes a rolling barrel that goes from side to side. */
static as::ContextHandle SetupTaruYoko(const as::string& mapobj, const as::string& hitobj, f32 turn, f32 start,
                                       f32 end, s32 mvmsec, s32 stmsec) {
    as::Context* context = SetupTaru(mapobj, hitobj, turn, start, end, mvmsec, stmsec, MOVE_FLOOR_MODE_YOKO);
    as::Context::current()->done();
    return as::ContextHandle(context);
}

/** Makes a rolling barrel that goes to the back and the front. */
static as::ContextHandle SetupTaruOkutemae(const as::string& mapobj, const as::string& hitobj, f32 turn, f32 start,
                                           f32 end, s32 mvmsec, s32 stmsec) {
    as::Context* context = SetupTaru(mapobj, hitobj, turn, start, end, mvmsec, stmsec, MOVE_FLOOR_MODE_OKUTEMAE);
    as::Context::current()->done();
    return as::ContextHandle(context);
}
using wld::fld::movefloor::Work;
using pouch::g_PouchData;

/** The barrel's bob: 3 units along a sine of a random phase; none for another kind of floor. */
static f32 BarrelBob(const Work* w) {
    if (w->kind != MOVE_FLOOR_KIND_TARU) {
        return 0.0f;
    }
    s32 vCount = g_PouchData->vCount;
    std::uniform_int_distribution<s32> dist(0, 0x7fff);
    u32 phase = (dist(math::g_RandomEngine) + vCount) & 0x3f;
    return s_SinTableDeg[(s32)((f32)phase * 5.625f)] * 3.0f;
}

/**
 * Makes the work of the floor whose script calls it, from the script's local work variables: lw2-lw4 the
 * start, end and milliseconds of the first axis's move, lw5 the stop time, lw6 the mode, lw11 the turn
 * speed, lw8 the quake time (the second axis's start for the cross and turning modes, with lw9 and lw10 its
 * end and milliseconds), lw12 the kind.
 */
static as::Variable Alloc() {
    Work* w = static_cast<Work*>(g_ScriptAllocator.Allocate(sizeof(Work), 0x20));
    *w = Work();
    as::Context* context = as::Context::current();
    context->m_NativeWork.refPointer() = w;
    as::Variable* lw = context->m_LocalWork;
    w->mode = lw[6].refInt();
    w->kind = lw[12].refInt();
    f32 pos;
    switch (w->mode) {
    case MOVE_FLOOR_MODE_YOKO:
        w->stage = MOVE_FLOOR_AXIS_X;
        w->flags &= ~wld::fld::movefloor::FLAG_NO_STOP;
        w->speed = 1.0f;
        w->start[MOVE_FLOOR_AXIS_X] = lw[2].refFloat();
        w->end[MOVE_FLOOR_AXIS_X] = lw[3].refFloat();
        w->moveMsec[MOVE_FLOOR_AXIS_X] = lw[4].refInt();
        w->pos[MOVE_FLOOR_AXIS_X] = w->start[MOVE_FLOOR_AXIS_X];
        break;
    case MOVE_FLOOR_MODE_TATE:
        w->stage = MOVE_FLOOR_AXIS_Y;
        w->speed = 1.0f;
        w->start[MOVE_FLOOR_AXIS_Y] = lw[2].refFloat();
        w->end[MOVE_FLOOR_AXIS_Y] = lw[3].refFloat();
        w->moveMsec[MOVE_FLOOR_AXIS_Y] = lw[4].refInt();
        w->pos[MOVE_FLOOR_AXIS_Y] = w->start[MOVE_FLOOR_AXIS_Y];
        break;
    case MOVE_FLOOR_MODE_OKUTEMAE:
        w->stage = MOVE_FLOOR_AXIS_Z;
        w->speed = 1.0f;
        w->start[MOVE_FLOOR_AXIS_Z] = lw[2].refFloat();
        w->end[MOVE_FLOOR_AXIS_Z] = lw[3].refFloat();
        w->moveMsec[MOVE_FLOOR_AXIS_Z] = lw[4].refInt();
        w->pos[MOVE_FLOOR_AXIS_Z] = w->start[MOVE_FLOOR_AXIS_Z];
        break;
    case MOVE_FLOOR_MODE_JUJI:
        // A cross: it starts at the middle of both moves.
        w->stage = MOVE_FLOOR_AXIS_X;
        w->speed = 1.0f;
        w->start[MOVE_FLOOR_AXIS_X] = lw[2].refFloat();
        w->end[MOVE_FLOOR_AXIS_X] = lw[3].refFloat();
        w->moveMsec[MOVE_FLOOR_AXIS_X] = lw[4].refInt();
        w->pos[MOVE_FLOOR_AXIS_X] = w->start[MOVE_FLOOR_AXIS_X] * 0.5f + w->end[MOVE_FLOOR_AXIS_X] * 0.5f;
        w->start[MOVE_FLOOR_AXIS_Z] = lw[8].refFloat();
        w->end[MOVE_FLOOR_AXIS_Z] = lw[9].refFloat();
        w->moveMsec[MOVE_FLOOR_AXIS_Z] = lw[10].refInt();
        w->pos[MOVE_FLOOR_AXIS_Z] = w->start[MOVE_FLOOR_AXIS_Z] * 0.5f + w->end[MOVE_FLOOR_AXIS_Z] * 0.5f;
        break;
    case MOVE_FLOOR_MODE_KAITEN:
        // Round a rectangle: X from its start, Z from its start.
        w->stage = MOVE_FLOOR_AXIS_Z;
        w->speed = 1.0f;
        w->start[MOVE_FLOOR_AXIS_X] = lw[2].refFloat();
        w->end[MOVE_FLOOR_AXIS_X] = lw[3].refFloat();
        w->moveMsec[MOVE_FLOOR_AXIS_X] = lw[4].refInt();
        w->pos[MOVE_FLOOR_AXIS_X] = w->start[MOVE_FLOOR_AXIS_X];
        w->start[MOVE_FLOOR_AXIS_Z] = lw[8].refFloat();
        w->end[MOVE_FLOOR_AXIS_Z] = lw[9].refFloat();
        w->moveMsec[MOVE_FLOOR_AXIS_Z] = lw[10].refInt();
        w->pos[MOVE_FLOOR_AXIS_Z] = w->start[MOVE_FLOOR_AXIS_Z];
        break;
    case MOVE_FLOOR_MODE_TEISI:
        w->stage = MOVE_FLOOR_AXIS_X;
        w->flags &= ~wld::fld::movefloor::FLAG_NO_STOP;
        w->speed = 1.0f;
        w->start[MOVE_FLOOR_AXIS_X] = lw[2].refFloat();
        w->end[MOVE_FLOOR_AXIS_X] = lw[3].refFloat();
        w->moveMsec[MOVE_FLOOR_AXIS_X] = lw[4].refInt();
        w->pos[MOVE_FLOOR_AXIS_X] = w->start[MOVE_FLOOR_AXIS_X];
        break;
    default:
        goto times;
    }
    w->turnSpeed = lw[11].refFloat();
times:
    w->stopMsec = lw[5].refInt();
    w->quakeMsec = lw[8].refInt();
    w->prevPos[0] = w->pos[0];
    w->prevPos[1] = w->pos[1];
    w->prevPos[2] = w->pos[2];
    w->prevBob = w->bob;
    w->bob = BarrelBob(w);
    as::Context::current()->done();
    return as::Variable(static_cast<void*>(w));
}

/** Frees the work of a moving floor. */
static void Free(as::Variable& work) {
    void* w = work.getPointer();
    if (w != nullptr) {
        g_ScriptAllocator.Free(w);
    }
    work.setPointer(nullptr);
    as::Context::current()->done();
}

/**
 * Starts the next move of the floor's sequence: from start to end, or back when `reverse`, beginning `phase`
 * of the way along.
 */
static void Initialize(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    // Left unset on the paths that do not use them.
    f32 phase;
    s32 reverse;
    // FAKE: the hint makes the default case look a little rarer, which puts its code after the TEISI case's.
    switch (__builtin_expect_with_probability(static_cast<u32>(w->mode), MOVE_FLOOR_MODE_YOKO, 0.45)) {
    case MOVE_FLOOR_MODE_YOKO:
    case MOVE_FLOOR_MODE_TATE:
    case MOVE_FLOOR_MODE_OKUTEMAE: {
        // There and back.
        s32 step = w->step;
        if (step > 0) {
            w->step = 0;
            reverse = 1;
        } else {
            w->step = step + 1;
            reverse = step;
        }
        phase = 0.0f;
        break;
    }
    case MOVE_FLOOR_MODE_JUJI: {
        // The cross: each arm out from the middle (without stopping) and back (stopping).
        s32 step = w->step;
        switch (step) {
        case 0:
            w->flags &= ~wld::fld::movefloor::FLAG_NO_STOP;
            w->stage = MOVE_FLOOR_AXIS_X;
            w->speed = 1.0f;
            reverse = 1;
            phase = 0.5f;
            break;
        case 1:
            w->flags |= wld::fld::movefloor::FLAG_NO_STOP;
            w->stage = MOVE_FLOOR_AXIS_X;
            w->speed = 0.5f;
            reverse = 0;
            phase = 0.0f;
            break;
        case 2:
            w->flags &= ~wld::fld::movefloor::FLAG_NO_STOP;
            w->stage = MOVE_FLOOR_AXIS_Z;
            w->speed = 1.0f;
            reverse = 1;
            phase = 0.5f;
            break;
        case 3:
            w->flags |= wld::fld::movefloor::FLAG_NO_STOP;
            w->stage = MOVE_FLOOR_AXIS_Z;
            w->speed = 0.5f;
            reverse = 0;
            phase = 0.0f;
            break;
        case 4:
            w->flags &= ~wld::fld::movefloor::FLAG_NO_STOP;
            w->stage = MOVE_FLOOR_AXIS_X;
            w->speed = 1.0f;
            reverse = 0;
            phase = 0.5f;
            break;
        case 5:
            w->flags |= wld::fld::movefloor::FLAG_NO_STOP;
            w->stage = MOVE_FLOOR_AXIS_X;
            w->speed = 0.5f;
            reverse = 1;
            phase = 0.0f;
            break;
        case 6:
            w->flags &= ~wld::fld::movefloor::FLAG_NO_STOP;
            w->stage = MOVE_FLOOR_AXIS_Z;
            w->speed = 1.0f;
            reverse = 0;
            phase = 0.5f;
            break;
        case 7:
            w->flags |= wld::fld::movefloor::FLAG_NO_STOP;
            w->stage = MOVE_FLOOR_AXIS_Z;
            w->speed = 0.5f;
            reverse = 1;
            phase = 0.0f;
            break;
        }
        if (++w->step > 7) {
            w->step = 0;
        }
        break;
    }
    case MOVE_FLOOR_MODE_KAITEN: {
        // Round the rectangle, one side at a time.
        s32 step = w->step;
        switch (step) {
        case 0:
            w->stage = MOVE_FLOOR_AXIS_Z;
            reverse = 0;
            w->speed = 1.0f;
            break;
        case 1:
            w->stage = MOVE_FLOOR_AXIS_X;
            reverse = 0;
            w->speed = 1.0f;
            break;
        case 2:
            w->stage = MOVE_FLOOR_AXIS_Z;
            reverse = 1;
            w->speed = 1.0f;
            break;
        case 3:
            w->stage = MOVE_FLOOR_AXIS_X;
            reverse = 1;
            w->speed = 1.0f;
            break;
        }
        phase = 0.0f;
        if (++w->step > 3) {
            w->step = 0;
        }
        break;
    }
    case MOVE_FLOOR_MODE_TEISI:
        // Stopped at the end.
        reverse = w->step;
        phase = 1.0f;
        break;
    }
    f32* from;
    f32* to;
    if (reverse) {
        to = &w->start[w->stage];
        from = &w->end[w->stage];
    } else {
        to = &w->end[w->stage];
        from = &w->start[w->stage];
    }
    w->velocity = (*to - *from) / (f32)w->moveMsec[w->stage];
    f32 v;
    if (reverse) {
        v = (1.0f - phase) * w->end[w->stage] + phase * w->start[w->stage];
    } else {
        v = (1.0f - phase) * w->start[w->stage] + phase * w->end[w->stage];
    }
    w->value = v;
    w->elapsed = phase * (f32)w->moveMsec[w->stage];
    as::Context::current()->done();
}

/** Moves the floor by the time since Main2 and gives its place, with the barrel's bob. */
static math::Vec3 Main(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    as::Context* context = as::Context::running();
    context->m_InheritData += g_PouchData->frameTicks;
    nn::os::Tick ticks = {static_cast<s64>(context->m_InheritData - w->startTick)};
    s32 us = nn::os::ConvertToTimeSpan(ticks).m_NanoSeconds / 1000;
    f32 prevElapsed = w->elapsed;
    f32 elapsed = prevElapsed + (f32)us / 1000.0f;
    w->elapsed = elapsed;
    s32 elapsedMsec = (s32)elapsed;
    f32 duration = (f32)w->moveMsec[w->stage] * w->speed;
    if (elapsedMsec >= (s32)duration) {
        w->elapsed = duration;
        elapsed = duration;
    }
    f32 delta = (elapsed - prevElapsed) * 1000.0f;
    w->value = w->velocity * delta / 1000.0f + w->value;
    w->prevPos[0] = w->pos[0];
    w->prevPos[1] = w->pos[1];
    w->prevPos[2] = w->pos[2];
    w->prevBob = w->bob;
    w->bob = BarrelBob(w);
    w->pos[w->stage] = w->value;
    f32 x = w->pos[0];
    f32 y = w->pos[1];
    f32 bob = w->bob;
    f32 z = w->pos[2];
    as::Context::current()->done();
    return math::Vec3(x, y + bob, z);
}

/** Starts timing the move from the context's clock. */
static void Main2(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    w->startTick = as::Context::running()->m_InheritData;
    as::Context::current()->done();
}

/** The way a floor moves (MOVE_FLOOR_MODE_*). */
static s32 GetMode(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    as::Context::current()->done();
    return w->mode;
}

/** The kind of a moving floor. */
static s32 GetKind(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    as::Context::current()->done();
    return w->kind;
}

/** Whether the floor is paused. */
static bool IsPause(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    as::Context::current()->done();
    return (w->flags & wld::fld::movefloor::FLAG_PAUSE) != 0;
}

/** The floor's place with a new bob for the barrel. */
static math::Vec3 GetPos(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    w->prevBob = w->bob;
    f32 bob = BarrelBob(w);
    w->bob = bob;
    f32 x = w->pos[0];
    f32 y = w->pos[1];
    f32 z = w->pos[2];
    as::Context::current()->done();
    return math::Vec3(x, y + bob, z);
}

/** Turns the floor on by one step and gives its angle. */
static f32 UpdateTurn(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    f32 turn = w->turnSpeed + w->turn;
    if (turn < 0.0f) {
        turn += 360.0f;
    }
    if (turn >= 360.0f) {
        turn -= 360.0f;
    }
    w->turn = turn;
    as::Context::current()->done();
    return w->turn;
}

/** How far the floor moved this frame, its bob included. */
static math::Vec3 GetNowBPoint(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    f32 pos0 = w->pos[0];
    f32 pos1 = w->pos[1];
    f32 bob = w->bob;
    f32 prevPos1 = w->prevPos[1];
    f32 prevBob = w->prevBob;
    f32 prevPos0 = w->prevPos[0];
    f32 pos2 = w->pos[2];
    f32 prevPos2 = w->prevPos[2];
    as::Context::current()->done();
    f32 y = (pos1 + bob) - (prevPos1 + prevBob);
    f32 z = pos2 - prevPos2;
    f32 x = pos0 - prevPos0;
    return math::Vec3(x, y, z);
}

/** Whether the floor has reached the end of its way. */
static bool IsEnd(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    as::Context::current()->done();
    return (s32)w->elapsed >= (s32)(w->moveMsec[w->stage] * w->speed);
}

/** How many frames the floor stops at each end. */
static f32 GetStopFrame(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    as::Context::current()->done();
    if (w->flags & wld::fld::movefloor::FLAG_NO_STOP) {
        return 0.0f;
    }
    return (f32)(w->stopMsec * 60 / 1000);
}

/** How many frames the floor shakes before it goes. */
static f32 GetQuakeFrame(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    as::Context::current()->done();
    if (w->flags & wld::fld::movefloor::FLAG_NO_STOP) {
        return 0.0f;
    }
    return (f32)(w->quakeMsec * 60 / 1000);
}

/** Stops the floor's script and frees its work. */
static void Delete(as::ContextHandle handle) {
    as::Context* context = handle.get();
    if (context != nullptr) {
        g_ScriptAllocator.Free(context->m_NativeWork.getPointer());
        as::g_Manager->stopContext(handle, true);
    }
    as::Context::current()->done();
}

static as::RegisterGlobalProperty s_MOVE_FLOOR_MODE_YOKO("movefloor", "const as_s32 MOVE_FLOOR_MODE_YOKO", &MOVE_FLOOR_MODE_YOKO);
static as::RegisterGlobalProperty s_MOVE_FLOOR_MODE_TATE("movefloor", "const as_s32 MOVE_FLOOR_MODE_TATE", &MOVE_FLOOR_MODE_TATE);
static as::RegisterGlobalProperty s_MOVE_FLOOR_MODE_OKUTEMAE("movefloor", "const as_s32 MOVE_FLOOR_MODE_OKUTEMAE", &MOVE_FLOOR_MODE_OKUTEMAE);
static as::RegisterGlobalProperty s_MOVE_FLOOR_MODE_JUJI("movefloor", "const as_s32 MOVE_FLOOR_MODE_JUJI", &MOVE_FLOOR_MODE_JUJI);
static as::RegisterGlobalProperty s_MOVE_FLOOR_MODE_KAITEN("movefloor", "const as_s32 MOVE_FLOOR_MODE_KAITEN", &MOVE_FLOOR_MODE_KAITEN);
static as::RegisterGlobalProperty s_MOVE_FLOOR_MODE_TEISI("movefloor", "const as_s32 MOVE_FLOOR_MODE_TEISI", &MOVE_FLOOR_MODE_TEISI);
static as::RegisterGlobalProperty s_MOVE_FLOOR_AXIS_X("movefloor", "const as_s32 MOVE_FLOOR_AXIS_X", &MOVE_FLOOR_AXIS_X);
static as::RegisterGlobalProperty s_MOVE_FLOOR_AXIS_Y("movefloor", "const as_s32 MOVE_FLOOR_AXIS_Y", &MOVE_FLOOR_AXIS_Y);
static as::RegisterGlobalProperty s_MOVE_FLOOR_AXIS_Z("movefloor", "const as_s32 MOVE_FLOOR_AXIS_Z", &MOVE_FLOOR_AXIS_Z);
static as::RegisterGlobalProperty s_MOVE_FLOOR_KIND_YUKA("movefloor", "const as_s32 MOVE_FLOOR_KIND_YUKA", &MOVE_FLOOR_KIND_YUKA);
static as::RegisterGlobalProperty s_MOVE_FLOOR_KIND_TARU("movefloor", "const as_s32 MOVE_FLOOR_KIND_TARU", &MOVE_FLOOR_KIND_TARU);
static as::RegisterGlobalProperty s_MOVE_FLOOR_KIND_UZU("movefloor", "const as_s32 MOVE_FLOOR_KIND_UZU", &MOVE_FLOOR_KIND_UZU);
static as::RegisterGlobalFunction s_SetupYoko("movefloor", asFUNCTIONPR(SetupYoko, (const as::string&, const as::string&, f32, f32, s32, s32), as::ContextHandle), "as::ContextHandle SetupYoko(const string& mapobj, const string& hitobj, float start, float end, int mvmsec, int stmsec)");
static as::RegisterGlobalFunction s_SetupYoko2("movefloor", asFUNCTIONPR(SetupYoko, (const as::string&, const as::string&, f32, f32, s32, s32, s32), as::ContextHandle), "as::ContextHandle SetupYoko(const string& mapobj, const string& hitobj, float start, float end, int mvmsec, int stmsec, int qkmsec)");
static as::RegisterGlobalFunction s_SetupYoko3("movefloor", asFUNCTIONPR(SetupYoko, (const as::string&, f32, f32, s32, s32, const as::string&, const as::string&), as::ContextHandle), "as::ContextHandle SetupYoko(const string& mobjname, float start, float end, int mvmsec, int stmsec, const string& seid_move, const string& seid_stop)");
static as::RegisterGlobalFunction s_SetupTate("movefloor", asFUNCTIONPR(SetupTate, (const as::string&, const as::string&, f32, f32, s32, s32), as::ContextHandle), "as::ContextHandle SetupTate(const string& mapobj, const string& hitobj, float start, float end, int mvmsec, int stmsec)");
static as::RegisterGlobalFunction s_SetupTate2("movefloor", asFUNCTIONPR(SetupTate, (const as::string&, f32, f32, s32, s32, const as::string&, const as::string&, const as::string&, const as::string&), as::ContextHandle), "as::ContextHandle SetupTate(const string& mobjname, float start, float end, int mvmsec, int stmsec, const string& seid_move, const string& seid_stop, const string& seid_up, const string& seid_down)");
static as::RegisterGlobalFunction s_SetupRidedown("movefloor", asFUNCTION(SetupRidedown), "as::ContextHandle SetupRidedown(const string& mobjname, float start, float end, float speed, int kind, const string& seid_stop, const string& seid_up, const string& seid_down, any@ shareValue)");
static as::RegisterGlobalFunction s_SetupUzuYoko("movefloor", asFUNCTION(SetupUzuYoko), "as::ContextHandle SetupUzuYoko(const string& mapobj, const string& hitobj, float turn, float start, float end, int mvmsec, int stmsec)");
static as::RegisterGlobalFunction s_SetupUzuOkutemae("movefloor", asFUNCTION(SetupUzuOkutemae), "as::ContextHandle SetupUzuOkutemae(const string& mapobj, const string& hitobj, float turn, float start, float end, int mvmsec, int stmsec)");
static as::RegisterGlobalFunction s_SetupUzuKaiten("movefloor", asFUNCTION(SetupUzuKaiten), "as::ContextHandle SetupUzuKaiten(const string& mapobj, const string& hitobj, float turn, float start, float end, int mvmsec, float start2, float end2, int mvmsec2, int stmsec)");
static as::RegisterGlobalFunction s_SetupTaruYoko("movefloor", asFUNCTION(SetupTaruYoko), "as::ContextHandle SetupTaruYoko(const string& mapobj, const string& hitobj, float turn, float start, float end, int mvmsec, int stmsec)");
static as::RegisterGlobalFunction s_SetupTaruOkutemae("movefloor", asFUNCTION(SetupTaruOkutemae), "as::ContextHandle SetupTaruOkutemae(const string& mapobj, const string& hitobj, float turn, float start, float end, int mvmsec, int stmsec)");
static as::RegisterGlobalFunction s_Alloc("movefloor", asFUNCTION(Alloc), "as::Variable Alloc()");
static as::RegisterGlobalFunction s_Free("movefloor", asFUNCTION(Free), "void Free(as::Variable& work)");
static as::RegisterGlobalFunction s_Initialize("movefloor", asFUNCTION(Initialize), "void Initialize(as::Variable& work)");
static as::RegisterGlobalFunction s_Main("movefloor", asFUNCTION(Main), "math::Vec3 Main(as::Variable& work)");
static as::RegisterGlobalFunction s_Main2("movefloor", asFUNCTION(Main2), "void Main2(as::Variable& work)");
static as::RegisterGlobalFunction s_GetMode("movefloor", asFUNCTION(GetMode), "int GetMode(as::Variable& work)");
static as::RegisterGlobalFunction s_GetKind("movefloor", asFUNCTION(GetKind), "int GetKind(as::Variable& work)");
static as::RegisterGlobalFunction s_IsPause("movefloor", asFUNCTION(IsPause), "bool IsPause(as::Variable& work)");
static as::RegisterGlobalFunction s_GetPos("movefloor", asFUNCTION(GetPos), "math::Vec3 GetPos(as::Variable& work)");
static as::RegisterGlobalFunction s_UpdateTurn("movefloor", asFUNCTION(UpdateTurn), "as_f32 UpdateTurn(as::Variable& work)");
static as::RegisterGlobalFunction s_GetNowBPoint("movefloor", asFUNCTION(GetNowBPoint), "math::Vec3 GetNowBPoint(as::Variable& work)");
static as::RegisterGlobalFunction s_IsEnd("movefloor", asFUNCTION(IsEnd), "bool IsEnd(as::Variable& work)");
static as::RegisterGlobalFunction s_GetStopFrame("movefloor", asFUNCTION(GetStopFrame), "float GetStopFrame(as::Variable& work)");
static as::RegisterGlobalFunction s_GetQuakeFrame("movefloor", asFUNCTION(GetQuakeFrame), "float GetQuakeFrame(as::Variable& work)");
static as::RegisterGlobalFunction s_Delete("movefloor", asFUNCTION(Delete), "void Delete(as::ContextHandle handle)");
