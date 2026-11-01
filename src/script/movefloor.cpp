// The script namespace `movefloor`: moving floors and their ride scripts.

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "math/vector.h"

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
HIDDEN as::ContextHandle SetupYoko(const as::string&, const as::string&, f32, f32, s32, s32);
HIDDEN as::ContextHandle SetupYoko(const as::string&, const as::string&, f32, f32, s32, s32, s32);
HIDDEN as::ContextHandle SetupYoko(const as::string&, f32, f32, s32, s32, const as::string&, const as::string&);
HIDDEN as::ContextHandle SetupTate(const as::string&, const as::string&, f32, f32, s32, s32);
HIDDEN as::ContextHandle SetupTate(const as::string&, f32, f32, s32, s32, const as::string&, const as::string&, const as::string&, const as::string&);
HIDDEN as::ContextHandle SetupRidedown(const as::string&, f32, f32, f32, s32, const as::string&, const as::string&, const as::string&, CScriptAny*);
HIDDEN as::ContextHandle SetupUzuYoko(const as::string&, const as::string&, f32, f32, f32, s32, s32);
HIDDEN as::ContextHandle SetupUzuOkutemae(const as::string&, const as::string&, f32, f32, f32, s32, s32);
HIDDEN as::ContextHandle SetupUzuKaiten(const as::string&, const as::string&, f32, f32, f32, s32, f32, f32, s32, s32);
HIDDEN as::ContextHandle SetupTaruYoko(const as::string&, const as::string&, f32, f32, f32, s32, s32);
HIDDEN as::ContextHandle SetupTaruOkutemae(const as::string&, const as::string&, f32, f32, f32, s32, s32);
HIDDEN as::Variable Alloc();
HIDDEN void Free(as::Variable&);
HIDDEN void Initialize(as::Variable&);
HIDDEN math::Vec3 Main(as::Variable&);
HIDDEN void Main2(as::Variable&);
HIDDEN s32 GetMode(as::Variable&);
HIDDEN s32 GetKind(as::Variable&);
HIDDEN bool IsPause(as::Variable&);
HIDDEN math::Vec3 GetPos(as::Variable&);
HIDDEN f32 UpdateTurn(as::Variable&);
HIDDEN math::Vec3 GetNowBPoint(as::Variable&);
HIDDEN bool IsEnd(as::Variable&);
HIDDEN f32 GetStopFrame(as::Variable&);
HIDDEN f32 GetQuakeFrame(as::Variable&);
HIDDEN void Delete(as::ContextHandle);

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
