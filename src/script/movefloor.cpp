// The script namespace `movefloor`: moving floors and their ride scripts.

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "math/vector.h"
#include "wld/fld/movefloor.h"

#define HIDDEN __attribute__((visibility("hidden")))

// Script constants (registered by address).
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

// FAKE: natives not decompiled yet, declared for their registration records.
// The moving floor's script (0x710069ea80; not decompiled).
as::Context* Setup(const as::string& mapobj, const as::string& hitobj, s32 mvmsec, s32 stmsec, s32 mode, f32 start,
                   f32 end, const as::string& seid_move, const as::string& seid_stop,
                   const as::string& seid_up, const as::string& seid_down, f32 qkmsec);

static as::ContextHandle SetupYoko(const as::string& mapobj, const as::string& hitobj, f32 start, f32 end,
                                   s32 mvmsec, s32 stmsec) {
    as::Context* context = Setup(mapobj, hitobj, mvmsec, stmsec, MOVE_FLOOR_MODE_YOKO, start, end,
                                 as::string(""), as::string(""), as::string(""), as::string(""), 0.0f);
    as::Context::current()->done();
    return as::ContextHandle(context);
}
static as::ContextHandle SetupYoko(const as::string& mapobj, const as::string& hitobj, f32 start, f32 end,
                                   s32 mvmsec, s32 stmsec, s32 qkmsec) {
    as::Context* context = Setup(mapobj, hitobj, mvmsec, stmsec, MOVE_FLOOR_MODE_YOKO, start, end,
                                 as::string(""), as::string(""), as::string(""), as::string(""), (f32)qkmsec);
    as::Context::current()->done();
    return as::ContextHandle(context);
}
static as::ContextHandle SetupYoko(const as::string& mobjname, f32 start, f32 end, s32 mvmsec, s32 stmsec,
                                   const as::string& seid_move, const as::string& seid_stop) {
    as::Context* context = Setup(mobjname, as::string("None"), mvmsec, stmsec, MOVE_FLOOR_MODE_YOKO, start, end,
                                 seid_move, seid_stop, as::string(""), as::string(""), 0.0f);
    as::Context::current()->done();
    return as::ContextHandle(context);
}
static as::ContextHandle SetupTate(const as::string& mapobj, const as::string& hitobj, f32 start, f32 end,
                                   s32 mvmsec, s32 stmsec) {
    as::Context* context = Setup(mapobj, hitobj, mvmsec, stmsec, MOVE_FLOOR_MODE_TATE, start, end,
                                 as::string(""), as::string(""), as::string(""), as::string(""), 0.0f);
    as::Context::current()->done();
    return as::ContextHandle(context);
}
static as::ContextHandle SetupTate(const as::string& mobjname, f32 start, f32 end, s32 mvmsec, s32 stmsec,
                                   const as::string& seid_move, const as::string& seid_stop,
                                   const as::string& seid_up, const as::string& seid_down) {
    as::Context* context = Setup(mobjname, as::string("None"), mvmsec, stmsec, MOVE_FLOOR_MODE_TATE, start, end,
                                 seid_move, seid_stop, seid_up, seid_down, 0.0f);
    as::Context::current()->done();
    return as::ContextHandle(context);
}
HIDDEN as::ContextHandle SetupRidedown(const as::string&, f32, f32, f32, s32, const as::string&, const as::string&, const as::string&, CScriptAny*);
// The whirlpool's script (0x710069f250) and the barrel's (0x710069f950); not decompiled.
as::Context* SetupUzu(const as::string& mapobj, const as::string& hitobj, f32 turn, f32 start, f32 end,
                             s32 mvmsec, s32 mvmsec2, s32 stmsec, f32 start2, f32 end2, s32 mode);
as::Context* SetupTaru(const as::string& mapobj, const as::string& hitobj, f32 turn, f32 start, f32 end,
                              s32 mvmsec, s32 stmsec, s32 mode);

static as::ContextHandle SetupUzuYoko(const as::string& mapobj, const as::string& hitobj, f32 turn, f32 start,
                                      f32 end, s32 mvmsec, s32 stmsec) {
    as::Context* context =
        SetupUzu(mapobj, hitobj, turn, start, end, mvmsec, 0, stmsec, 0.0f, 0.0f, MOVE_FLOOR_MODE_YOKO);
    as::Context::current()->done();
    return as::ContextHandle(context);
}
static as::ContextHandle SetupUzuOkutemae(const as::string& mapobj, const as::string& hitobj, f32 turn, f32 start,
                                          f32 end, s32 mvmsec, s32 stmsec) {
    as::Context* context =
        SetupUzu(mapobj, hitobj, turn, start, end, mvmsec, 0, stmsec, 0.0f, 0.0f, MOVE_FLOOR_MODE_OKUTEMAE);
    as::Context::current()->done();
    return as::ContextHandle(context);
}
static as::ContextHandle SetupUzuKaiten(const as::string& mapobj, const as::string& hitobj, f32 turn, f32 start,
                                        f32 end, s32 mvmsec, f32 start2, f32 end2, s32 mvmsec2, s32 stmsec) {
    as::Context* context =
        SetupUzu(mapobj, hitobj, turn, start, end, mvmsec, mvmsec2, stmsec, start2, end2, MOVE_FLOOR_MODE_KAITEN);
    as::Context::current()->done();
    return as::ContextHandle(context);
}
static as::ContextHandle SetupTaruYoko(const as::string& mapobj, const as::string& hitobj, f32 turn, f32 start,
                                       f32 end, s32 mvmsec, s32 stmsec) {
    as::Context* context = SetupTaru(mapobj, hitobj, turn, start, end, mvmsec, stmsec, MOVE_FLOOR_MODE_YOKO);
    as::Context::current()->done();
    return as::ContextHandle(context);
}
static as::ContextHandle SetupTaruOkutemae(const as::string& mapobj, const as::string& hitobj, f32 turn, f32 start,
                                           f32 end, s32 mvmsec, s32 stmsec) {
    as::Context* context = SetupTaru(mapobj, hitobj, turn, start, end, mvmsec, stmsec, MOVE_FLOOR_MODE_OKUTEMAE);
    as::Context::current()->done();
    return as::ContextHandle(context);
}
HIDDEN as::Variable Alloc();
HIDDEN void Free(as::Variable&);
HIDDEN void Initialize(as::Variable&);
HIDDEN math::Vec3 Main(as::Variable&);
HIDDEN void Main2(as::Variable&);
HIDDEN math::Vec3 GetPos(as::Variable&);
HIDDEN math::Vec3 GetNowBPoint(as::Variable&);
HIDDEN void Delete(as::ContextHandle);

using wld::fld::movefloor::Work;

static s32 GetMode(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    as::Context::current()->done();
    return w->mode;
}

static s32 GetKind(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    as::Context::current()->done();
    return w->kind;
}

static bool IsPause(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    as::Context::current()->done();
    return (w->flags & wld::fld::movefloor::FLAG_PAUSE) != 0;
}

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

static bool IsEnd(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    as::Context::current()->done();
    f32 elapsed = w->elapsed;
    f32 speed = w->speed;
    return (s32)elapsed >= (s32)(speed * (f32)w->moveMsec[w->stage]);
}

static f32 GetStopFrame(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    as::Context::current()->done();
    if (w->flags & wld::fld::movefloor::FLAG_NO_STOP) {
        return 0.0f;
    }
    return (f32)(w->stopMsec * 60 / 1000);
}

static f32 GetQuakeFrame(as::Variable& work) {
    Work* w = static_cast<Work*>(work.getPointer());
    as::Context::current()->done();
    if (w->flags & wld::fld::movefloor::FLAG_NO_STOP) {
        return 0.0f;
    }
    return (f32)(w->quakeMsec * 60 / 1000);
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
