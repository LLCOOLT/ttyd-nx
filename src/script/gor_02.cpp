// The script namespace `gor_02`: the status bar, the lecture and the tattle log flags of gor_02.

#include <stdio.h>
#include <string.h>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "ui/hud/hud.h"
#include "ui/hud/monosiri.h"

/** Opens the status bar and keeps it open, when Mario is the one playing. */
static void evt_StatusOpen() {
    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
        ui::hud::g_StatusWork.flags = (ui::hud::g_StatusWork.flags & 0xff05) | (ui::hud::STATUS_OPENED | ui::hud::STATUS_FORCE_OPEN);
    }
    as::Context::current()->done();
}

/**
 * Closes the status display at the top of the screen, but only while Mario is played, not Peach or Bowser.
 */
static void evt_StatusClose() {
    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
        u32 flags = ui::hud::g_StatusWork.flags;
        if (flags & ui::hud::STATUS_OPENED) {
            flags = (flags & 0xfde0) | (ui::hud::STATUS_OPENING | ui::hud::STATUS_OPEN_PENDING);
            ui::hud::g_StatusWork.flags = flags;
        } else if (flags & ui::hud::STATUS_OPENING) {
            flags = (flags & 0xfdf0) | (ui::hud::STATUS_OPENING | ui::hud::STATUS_OPEN_PENDING);
            ui::hud::g_StatusWork.flags = flags;
        }
        if (flags & ui::hud::STATUS_CLOSED) {
            ui::hud::g_StatusWork.flags = (flags & 0xffd0) | (ui::hud::STATUS_CLOSING | ui::hud::STATUS_CLOSE_PENDING);
        } else if (flags & ui::hud::STATUS_CLOSING) {
            ui::hud::g_StatusWork.flags = (flags & 0xfff0) | (ui::hud::STATUS_CLOSING | ui::hud::STATUS_CLOSE_PENDING);
        }
    }
    as::Context::current()->done();
}

/** Starts the lesson in which the menu is opened and explained. */
static void lectureOn() {
    ui::hud::g_WinWork.flags |= ui::hud::WIN_LECTURE_KEY_OFF | ui::hud::WIN_HIDDEN;
    ui::hud::g_WinWork.lectureStep = 0;
    as::Context::current()->done();
}

/** Whether the lesson about the menu is still going on. */
static bool lectureCheck() {
    u16 flags = ui::hud::g_WinWork.flags;
    if (!(flags & ui::hud::WIN_HIDDEN)) {
        ui::hud::g_WinWork.flags = flags & ~ui::hud::WIN_HIDDEN;
    }
    as::Context::current()->done();
    return (flags & ui::hud::WIN_HIDDEN) != 0;
}

/** Locks or unlocks the buttons during the lesson about the menu. */
static void lectureSetKeyOffFlag(bool isOn) {
    ui::hud::g_WinWork.flags =
        (ui::hud::g_WinWork.flags & ~ui::hud::WIN_LECTURE_KEY_OFF) | (isOn ? ui::hud::WIN_LECTURE_KEY_OFF : 0);
    as::Context::current()->done();
}

/** Waits until the lesson about the menu has come to step `seq`. The buttons work only meanwhile. */
static void lectureWait(s32 seq) {
    if (as::Context::running()->isFirstCall()) {
        ui::hud::g_WinWork.flags &= ~ui::hud::WIN_LECTURE_KEY_OFF;
        as::Context::current()->done();
    }
    if (ui::hud::g_WinWork.lectureStep < seq) {
        as::Context::running()->wait();
        return;
    }
    ui::hud::g_WinWork.flags |= ui::hud::WIN_LECTURE_KEY_OFF;
    as::Context::current()->done();
    as::Context::current()->done();
}

/** Whether the enemy `kind` has been tattled on. */
static bool is_monosiri(as::string kind) {
    char name[128];
    sprintf(name, "GSWF_BTL_MONOSIRI_%s", kind.c_str());
    as::Context::current()->done();
    return pouch::g_Switch->getGswf(name);
}

/** Notes that the enemy `kind` has been tattled on. */
static inline void set_monosiri(as::string kind) {
    char name[128];
    sprintf(name, "GSWF_BTL_MONOSIRI_%s", kind.c_str());
    pouch::g_Switch->setGswf(name, true);
    as::Context::current()->done();
}

/** Notes that the enemy `kind` has been tattled on, and returns its name for a message. */
static as::string monosiri_on(as::string kind) {
    set_monosiri(kind);
    const ui::hud::MonosiriData* data = ui::hud::GetMonosiriData(kind.c_str());
    as::Context::current()->done();
    if (strcmp(data->kind, "RAMPELL") == 0) {
        return "btl_un_rampell";
    }
    return data->name;
}

/** The script API of namespace `gor_02`. */
static as::RegisterGlobalFunction s_evt_StatusOpen("gor_02", asFUNCTION(evt_StatusOpen), "void evt_StatusOpen()");
static as::RegisterGlobalFunction s_evt_StatusClose("gor_02", asFUNCTION(evt_StatusClose), "void evt_StatusClose()");
static as::RegisterGlobalFunction s_lectureOn("gor_02", asFUNCTION(lectureOn), "void lectureOn()");
static as::RegisterGlobalFunction s_lectureCheck("gor_02", asFUNCTION(lectureCheck), "bool lectureCheck()");
static as::RegisterGlobalFunction s_lectureSetKeyOffFlag("gor_02", asFUNCTION(lectureSetKeyOffFlag), "void lectureSetKeyOffFlag(bool isOn)");
static as::RegisterGlobalFunction s_lectureWait("gor_02", asFUNCTION(lectureWait), "void lectureWait(int seq)");
static as::RegisterGlobalFunction s_is_monosiri("gor_02", asFUNCTION(is_monosiri), "bool is_monosiri(string kind)");
static as::RegisterGlobalFunction s_set_monosiri("gor_02", asFUNCTION(set_monosiri), "void set_monosiri(string kind)");
static as::RegisterGlobalFunction s_monosiri_on("gor_02", asFUNCTION(monosiri_on), "string monosiri_on(string kind)");
