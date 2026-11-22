// The script namespace `ui::staffcredit`: the staff credits.
//
// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// data/lto_symbols.txt gives them stand-ins: the registration records take their addresses with
// adrp/add, as from this file.

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "sys/proc/proc.h"
#include "ui/staffcredit/manager.h"
#include "util/color.h"

#define HIDDEN __attribute__((visibility("hidden")))

using ui::staffcredit::Manager;

// The staff credits' process, while it runs.
static Manager* FindManager() {
    return static_cast<Manager*>(sys::proc::g_Manager->find(Manager::NAME));
}

namespace ui {
namespace staffcredit {

// Script constants (registered by address).
const s32 CREDIT_NONE = 0;
const s32 CREDIT_PART = 1;
const s32 CREDIT_COMPANY = 2;
const s32 CREDIT_TWOPERSONS = 3;
const s32 CREDIT_ONEPERSON = 4;
const s32 CREDIT_PICTURE = 5;
const s32 CREDIT_BGANIMATION = 6;
const s32 CREDIT_BACKTREEFADE = 7;
const s32 CREDIT_FRONTTREEFADE = 8;
const s32 CREDIT_KARTMOVE = 9;
const s32 CREDIT_COMMAND = 10;
const s32 LOCATION_RIGHT = 0;
const s32 LOCATION_CENTER = 1;
const s32 LOCATION_LEFT = 2;
const s32 ALIGN_RIGHT = 0;
const s32 ALIGN_CENTER = 1;
const s32 ALIGN_LEFT = 2;
const s32 REGION_JAPAN = 1;
const s32 REGION_AMERICA = 2;
const s32 REGION_EUROPE = 4;
const s32 REGION_ASIA = 8;

}  // namespace staffcredit
}  // namespace ui

static void Create() {
    if (as::Context::running()->isFirstCall()) {
        ui::staffcredit::StartProcess();
    }
    Manager* manager = FindManager();
    if (manager != nullptr && !manager->m_Loaded) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

static s32 GetCurrentCreditType() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0;
    }
    return manager->m_Current->type;
}

static as::string GetCurrentCreditLabel() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return as::string("");
    }
    return as::string(manager->m_Current->label.c_str());
}

static as::string GetCurrentCreditNameLabel() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return as::string("");
    }
    return as::string(manager->m_Current->label.c_str());
}

static as::string GetCurrentCreditAnime() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return as::string("");
    }
    return as::string(manager->m_Current->label.c_str());
}

static s32 GetCurrentCreditLocation() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 1;
    }
    return manager->m_Current->location;
}

static f32 GetCurrentCreditStartTime() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Current->startTime;
}

static math::Vec2 GetCurrentCreditStart() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return math::Vec2(0.0f, 0.0f);
    }
    return math::Vec2(manager->m_Current->start[0], manager->m_Current->start[1]);
}

static math::Vec2 GetCurrentCreditEnd() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return math::Vec2(0.0f, 0.0f);
    }
    return math::Vec2(manager->m_Current->end[0], manager->m_Current->end[1]);
}

static f32 GetCurrentCreditLifeTime() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Current->lifeTime;
}

static f32 GetCurrentCreditSpeed() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Current->speed;
}

static f32 GetCurrentCreditRotZ() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Current->rotZ;
}

static f32 GetCurrentCreditScale() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Region == 1 ? manager->m_Current->scaleRegion1 : manager->m_Current->scale;
}

static f32 GetCurrentCreditAppearRate() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Current->start[0];
}

static f32 GetCurrentCreditBaseX() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Current->baseX;
}

static s32 GetCurrentCreditAlign() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 1;
    }
    return manager->m_Current->align;
}

static s32 GetCurrentCreditMoveType() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0;
    }
    return manager->m_Current->moveType;
}

static s32 GetCurrentCreditAnimeChannel() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0;
    }
    return manager->m_Current->animeChannel;
}

static s32 GetCurrentCreditId() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return -1;
    }
    return manager->m_CurrentId;
}

static f32 GetCurrentCreditStartFrame() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Current->start[0];
}

static void CorrectCurrentCredit() {
    Manager* manager = FindManager();
    if (manager != nullptr) {
        manager->m_CurrentId = 0;
        as::Context::current()->done();
    }
    as::Context::current()->done();
}

static bool Next() {
    Manager* manager = FindManager();
    if (manager == nullptr) {
        as::Context::current()->done();
        return false;
    }
    ui::staffcredit::Credit* credits = manager->m_Credits.data();
    s32 phase = manager->m_Phase;
    s32 index = manager->m_CurrentId;
    size_t count = manager->m_Credits.size();
    bool waiting = false;
    if (phase == 3) {
        if (count <= (size_t)(s64)index) {
            manager->m_Phase = 4;
            waiting = true;
        }
    } else if (count <= (size_t)(s64)index || phase != 4) {
        waiting = true;
    } else {
        manager->m_Phase = 3;
    }
    if (!waiting && !(credits[index].startTime <= manager->m_PlayTime)) {
        waiting = true;
    }
    if (waiting) {
        as::Context::running()->wait();
        return true;
    }
    // Entries of the first four types that scrolled out of the screen are skipped.
    f32 threshold = manager->m_PlayTime + -1200.0f / manager->m_ScrollSpeed;
    while ((size_t)(s64)index < count) {
        const ui::staffcredit::Credit& credit = credits[index];
        if ((u32)(credit.type - 1) > 3 || !(credit.startTime <= threshold)) {
            break;
        }
        index++;
        manager->m_CurrentId = index;
    }
    manager->m_CurrentId = index + 1;
    ui::staffcredit::Credit* current = &credits[index];
    manager->m_Current = current;
    bool more = current->type != 11;
    as::Context::current()->done();
    return more;
}

static f32 GetScrollSpeed() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_ScrollSpeed;
}

static f32 GetCenterSpace() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_CenterSpace;
}

static f32 GetStaffCreditTime() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0.0f;
    }
    return manager->m_Time;
}

static void SetPlayTimeFrame(f32 frame) {
    Manager* manager = FindManager();
    if (manager != nullptr) {
        manager->m_PlayTime = frame;
        as::Context::current()->done();
    }
    as::Context::current()->done();
}

static void Begin() {
    Manager* manager = FindManager();
    if (manager != nullptr) {
        if (manager->m_Phase == 1) {
            manager->m_Phase = 2;
        }
        as::Context::current()->done();
    }
    as::Context::current()->done();
}

static void End() {
    Manager* manager = FindManager();
    if (manager != nullptr) {
        manager->m_Phase = 1;
        as::Context::current()->done();
    }
    as::Context::current()->done();
}

static void Reload() {
    Manager* manager = FindManager();
    if (manager != nullptr) {
        manager->reload();
        as::Context::current()->done();
    }
    as::Context::current()->done();
}

static void ChangeDebugRegion(s32 region) {
    Manager* manager = FindManager();
    if (manager != nullptr) {
        if (manager->m_UseDebugRegion) {
            manager->m_DebugRegion = region;
            manager->m_Region = region;
        }
        as::Context::current()->done();
    }
    as::Context::current()->done();
}

static s32 GetRegion() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return 0;
    }
    return manager->m_Region;
}

// The region of each language of the console (nn::settings::Language order).
static const s32 s_LanguageRegion[17] = {
    ui::staffcredit::REGION_JAPAN, ui::staffcredit::REGION_AMERICA, ui::staffcredit::REGION_EUROPE,  ui::staffcredit::REGION_EUROPE, ui::staffcredit::REGION_EUROPE, ui::staffcredit::REGION_EUROPE,
    ui::staffcredit::REGION_ASIA,    ui::staffcredit::REGION_ASIA,    ui::staffcredit::REGION_EUROPE,  ui::staffcredit::REGION_EUROPE, ui::staffcredit::REGION_EUROPE, ui::staffcredit::REGION_ASIA,
    ui::staffcredit::REGION_EUROPE,  ui::staffcredit::REGION_AMERICA, ui::staffcredit::REGION_AMERICA, ui::staffcredit::REGION_ASIA,   ui::staffcredit::REGION_ASIA,
};

static void SetUseDebugRegion(bool f) {
    Manager* manager = FindManager();
    if (manager != nullptr) {
        manager->m_UseDebugRegion = f;
        if (f) {
            manager->m_Region = manager->m_DebugRegion;
        } else {
            s64 language = (s32)sys::g_Language;
            if ((u32)language < 17) {
                manager->m_Region = s_LanguageRegion[language];
            }
        }
        as::Context::current()->done();
    }
    as::Context::current()->done();
}

static bool GetUseDebugRegion() {
    Manager* manager = FindManager();
    as::Context::current()->done();
    if (manager == nullptr) {
        return false;
    }
    return manager->m_UseDebugRegion;
}

static void DebugCreditVisible(bool f) {
    Manager* manager = FindManager();
    if (manager != nullptr) {
        manager->setCreditVisible(f);
        as::Context::current()->done();
    }
    as::Context::current()->done();
}

// The script API.
static as::RegisterNamespace s_Namespace("ui::staffcredit");
static as::RegisterGlobalProperty s_CREDIT_NONE("ui::staffcredit", "const as_s32 CREDIT_NONE", &ui::staffcredit::CREDIT_NONE);
static as::RegisterGlobalProperty s_CREDIT_PART("ui::staffcredit", "const as_s32 CREDIT_PART", &ui::staffcredit::CREDIT_PART);
static as::RegisterGlobalProperty s_CREDIT_COMPANY("ui::staffcredit", "const as_s32 CREDIT_COMPANY", &ui::staffcredit::CREDIT_COMPANY);
static as::RegisterGlobalProperty s_CREDIT_TWOPERSONS("ui::staffcredit", "const as_s32 CREDIT_TWOPERSONS", &ui::staffcredit::CREDIT_TWOPERSONS);
static as::RegisterGlobalProperty s_CREDIT_ONEPERSON("ui::staffcredit", "const as_s32 CREDIT_ONEPERSON", &ui::staffcredit::CREDIT_ONEPERSON);
static as::RegisterGlobalProperty s_CREDIT_PICTURE("ui::staffcredit", "const as_s32 CREDIT_PICTURE", &ui::staffcredit::CREDIT_PICTURE);
static as::RegisterGlobalProperty s_CREDIT_BGANIMATION("ui::staffcredit", "const as_s32 CREDIT_BGANIMATION", &ui::staffcredit::CREDIT_BGANIMATION);
static as::RegisterGlobalProperty s_CREDIT_BACKTREEFADE("ui::staffcredit", "const as_s32 CREDIT_BACKTREEFADE", &ui::staffcredit::CREDIT_BACKTREEFADE);
static as::RegisterGlobalProperty s_CREDIT_FRONTTREEFADE("ui::staffcredit", "const as_s32 CREDIT_FRONTTREEFADE", &ui::staffcredit::CREDIT_FRONTTREEFADE);
static as::RegisterGlobalProperty s_CREDIT_KARTMOVE("ui::staffcredit", "const as_s32 CREDIT_KARTMOVE", &ui::staffcredit::CREDIT_KARTMOVE);
static as::RegisterGlobalProperty s_CREDIT_COMMAND("ui::staffcredit", "const as_s32 CREDIT_COMMAND", &ui::staffcredit::CREDIT_COMMAND);
static as::RegisterGlobalProperty s_LOCATION_RIGHT("ui::staffcredit", "const as_s32 LOCATION_RIGHT", &ui::staffcredit::LOCATION_RIGHT);
static as::RegisterGlobalProperty s_LOCATION_CENTER("ui::staffcredit", "const as_s32 LOCATION_CENTER", &ui::staffcredit::LOCATION_CENTER);
static as::RegisterGlobalProperty s_LOCATION_LEFT("ui::staffcredit", "const as_s32 LOCATION_LEFT", &ui::staffcredit::LOCATION_LEFT);
static as::RegisterGlobalProperty s_ALIGN_RIGHT("ui::staffcredit", "const as_s32 ALIGN_RIGHT", &ui::staffcredit::ALIGN_RIGHT);
static as::RegisterGlobalProperty s_ALIGN_CENTER("ui::staffcredit", "const as_s32 ALIGN_CENTER", &ui::staffcredit::ALIGN_CENTER);
static as::RegisterGlobalProperty s_ALIGN_LEFT("ui::staffcredit", "const as_s32 ALIGN_LEFT", &ui::staffcredit::ALIGN_LEFT);
static as::RegisterGlobalProperty s_REGION_JAPAN("ui::staffcredit", "const as_s32 REGION_JAPAN", &ui::staffcredit::REGION_JAPAN);
static as::RegisterGlobalProperty s_REGION_AMERICA("ui::staffcredit", "const as_s32 REGION_AMERICA", &ui::staffcredit::REGION_AMERICA);
static as::RegisterGlobalProperty s_REGION_EUROPE("ui::staffcredit", "const as_s32 REGION_EUROPE", &ui::staffcredit::REGION_EUROPE);
static as::RegisterGlobalProperty s_REGION_ASIA("ui::staffcredit", "const as_s32 REGION_ASIA", &ui::staffcredit::REGION_ASIA);
static as::RegisterGlobalFunction s_Create("ui::staffcredit", asFUNCTION(Create), "void Create()");
static as::RegisterGlobalFunction s_GetCurrentCreditType("ui::staffcredit", asFUNCTION(GetCurrentCreditType), "int GetCurrentCreditType()");
static as::RegisterGlobalFunction s_GetCurrentCreditLabel("ui::staffcredit", asFUNCTION(GetCurrentCreditLabel), "::string GetCurrentCreditLabel()");
static as::RegisterGlobalFunction s_GetCurrentCreditNameLabel("ui::staffcredit", asFUNCTION(GetCurrentCreditNameLabel), "::string GetCurrentCreditNameLabel()");
static as::RegisterGlobalFunction s_GetCurrentCreditAnime("ui::staffcredit", asFUNCTION(GetCurrentCreditAnime), "::string GetCurrentCreditAnime()");
static as::RegisterGlobalFunction s_GetCurrentCreditLocation("ui::staffcredit", asFUNCTION(GetCurrentCreditLocation), "int GetCurrentCreditLocation()");
static as::RegisterGlobalFunction s_GetCurrentCreditStartTime("ui::staffcredit", asFUNCTION(GetCurrentCreditStartTime), "float GetCurrentCreditStartTime()");
static as::RegisterGlobalFunction s_GetCurrentCreditStart("ui::staffcredit", asFUNCTION(GetCurrentCreditStart), "math::Vec2 GetCurrentCreditStart()");
static as::RegisterGlobalFunction s_GetCurrentCreditEnd("ui::staffcredit", asFUNCTION(GetCurrentCreditEnd), "math::Vec2 GetCurrentCreditEnd()");
static as::RegisterGlobalFunction s_GetCurrentCreditLifeTime("ui::staffcredit", asFUNCTION(GetCurrentCreditLifeTime), "float GetCurrentCreditLifeTime()");
static as::RegisterGlobalFunction s_GetCurrentCreditSpeed("ui::staffcredit", asFUNCTION(GetCurrentCreditSpeed), "float GetCurrentCreditSpeed()");
static as::RegisterGlobalFunction s_GetCurrentCreditRotZ("ui::staffcredit", asFUNCTION(GetCurrentCreditRotZ), "float GetCurrentCreditRotZ()");
static as::RegisterGlobalFunction s_GetCurrentCreditScale("ui::staffcredit", asFUNCTION(GetCurrentCreditScale), "float GetCurrentCreditScale()");
static as::RegisterGlobalFunction s_GetCurrentCreditAppearRate("ui::staffcredit", asFUNCTION(GetCurrentCreditAppearRate), "float GetCurrentCreditAppearRate()");
static as::RegisterGlobalFunction s_GetCurrentCreditBaseX("ui::staffcredit", asFUNCTION(GetCurrentCreditBaseX), "float GetCurrentCreditBaseX()");
static as::RegisterGlobalFunction s_GetCurrentCreditAlign("ui::staffcredit", asFUNCTION(GetCurrentCreditAlign), "int GetCurrentCreditAlign()");
static as::RegisterGlobalFunction s_GetCurrentCreditMoveType("ui::staffcredit", asFUNCTION(GetCurrentCreditMoveType), "int GetCurrentCreditMoveType()");
static as::RegisterGlobalFunction s_GetCurrentCreditAnimeChannel("ui::staffcredit", asFUNCTION(GetCurrentCreditAnimeChannel), "int GetCurrentCreditAnimeChannel()");
static as::RegisterGlobalFunction s_GetCurrentCreditId("ui::staffcredit", asFUNCTION(GetCurrentCreditId), "int GetCurrentCreditId()");
static as::RegisterGlobalFunction s_GetCurrentCreditStartFrame("ui::staffcredit", asFUNCTION(GetCurrentCreditStartFrame), "float GetCurrentCreditStartFrame()");
static as::RegisterGlobalFunction s_CorrectCurrentCredit("ui::staffcredit", asFUNCTION(CorrectCurrentCredit), "void CorrectCurrentCredit()");
static as::RegisterGlobalFunction s_Next("ui::staffcredit", asFUNCTION(Next), "bool Next()");
static as::RegisterGlobalFunction s_GetScrollSpeed("ui::staffcredit", asFUNCTION(GetScrollSpeed), "float GetScrollSpeed()");
static as::RegisterGlobalFunction s_GetCenterSpace("ui::staffcredit", asFUNCTION(GetCenterSpace), "float GetCenterSpace()");
static as::RegisterGlobalFunction s_GetStaffCreditTime("ui::staffcredit", asFUNCTION(GetStaffCreditTime), "float GetStaffCreditTime()");
static as::RegisterGlobalFunction s_SetPlayTimeFrame("ui::staffcredit", asFUNCTION(SetPlayTimeFrame), "void SetPlayTimeFrame(float frame)");
static as::RegisterGlobalFunction s_Begin("ui::staffcredit", asFUNCTION(Begin), "void Begin()");
static as::RegisterGlobalFunction s_End("ui::staffcredit", asFUNCTION(End), "void End()");
static as::RegisterGlobalFunction s_Reload("ui::staffcredit", asFUNCTION(Reload), "void Reload()");
static as::RegisterGlobalFunction s_ChangeDebugRegion("ui::staffcredit", asFUNCTION(ChangeDebugRegion), "void ChangeDebugRegion(int region)");
static as::RegisterGlobalFunction s_GetRegion("ui::staffcredit", asFUNCTION(GetRegion), "int GetRegion()");
static as::RegisterGlobalFunction s_SetUseDebugRegion("ui::staffcredit", asFUNCTION(SetUseDebugRegion), "void SetUseDebugRegion(bool f)");
static as::RegisterGlobalFunction s_GetUseDebugRegion("ui::staffcredit", asFUNCTION(GetUseDebugRegion), "bool GetUseDebugRegion()");
static as::RegisterGlobalFunction s_DebugCreditVisible("ui::staffcredit", asFUNCTION(DebugCreditVisible), "void DebugCreditVisible(bool f)");
