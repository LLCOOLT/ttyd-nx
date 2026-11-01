#pragma once

// HUD items that the ui::hud natives drive (RTTI ui::hud::Caption, Explain, UseItem, KpaUI, Status,
// Skip, Keyboard, TouRanking, Model; each derives from ui::hud::Item). Only the members the
// natives use are mapped; the methods are not decompiled yet.

#include "types.h"

namespace ui {
namespace hud {

// The caption at the top of the screen (0x71009915f0).
class Caption {
public:
    // Opens the caption (0x7100991ce4).
    void open(s32 kind, s32 param, bool isEvent);

    u8 pad_0[0x1d2];
    bool m_Stopped;
    u8 pad_1d3;
    // 4 and above: closing or closed.
    s32 m_State;
};

const s32 CAPTION_STATE_CLOSE = 4;

// The explanation window (0x71009968bc).
class Explain {
public:
    void out(s32 mode);  // 0x7100997730

    u8 pad_0[0x249];
    bool m_ControlEnabled;
};

// The item-use window.
class UseItem {
public:
    u8 pad_0[0x494];
    s32 m_Result;
};

// The key and button guides of the HUD (0x71009a3218).
class KpaUI {
public:
    void show();               // 0x71009a37d8
    void keySettingHide();     // 0x71009a3aa4
    void keySettingGround();   // 0x71009a3bb4
    void keySettingSea();      // 0x71009a3cfc
    void keySettingPlane();    // 0x71009a3e3c
    void keySettingRoll();     // 0x71009a3f7c
    void keySettingPaper();    // 0x71009a40c0
};

// The status bar: HP, FP, coins and the counters next to them (0x71009a4568).
class Status {
public:
    void itemOn(s32 kind);                       // 0x71009a541c
    void shineOn();                              // 0x71009a5584
    void starPieceOn();                          // 0x71009a56f0
    void monteOn(bool show, bool onlyLayout);    // 0x71009a4e4c

    u8 pad_0[0x334];
    s32 m_MonteChanging;
};

// The "skip" prompt of cut scenes (0x71009b60a4).
class Skip {
public:
    void on();  // 0x71009b665c

    u8 pad_0[0x20];
    // Set to have the HUD destroy the prompt.
    bool m_Destroy;
};

// The on-screen keyboard (0x71009ab980).
class Keyboard {
public:
    void setupToOffScreen();  // 0x71009ac450
};

// A HUD layout that a script shows (script handle ui::model, unit 0x710097fb58).
class Model {
public:
    u8 pad_0[0x1d1];
    bool m_Visible;
};

}  // namespace hud
}  // namespace ui
