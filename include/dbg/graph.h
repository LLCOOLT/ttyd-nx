#pragma once

// A debug graph (script type dbg::Graph): points over time drawn on the debug screen. The script
// object is a reference-counted handle (0x10 bytes) to the graph's data (0xf0 bytes); the graphs
// that exist are listed in g_Graphs.
//
// The members are defined with the natives in src/script/dbg.cpp, which does not decompile them
// yet.

#include <vector>

#include "as/string.h"
#include "nn/util/util_Color.h"
#include "types.h"

namespace dbg {

// FAKE: hidden visibility stands in for the members' definitions in src/script/dbg.cpp (see
// dbg::DebugWindow).
class __attribute__((visibility("hidden"))) Graph {
public:
    static Graph* Create();
    void AddRef();
    void Release();
    void Initialize();
    void DispOn();
    void DispOff();
    bool IsDisp();
    void ClearTitle();
    void SetTitle(as::string title_name);
    void ClearTimeName();
    void SetTimeName(as::string time_name);
    void ClearLevelName();
    void SetLevelName(as::string level_name);
    void SetGraphOutline(f32 x, f32 y, f32 width, f32 height);
    void SetTimeScaleMarks(f32 time_tick, s32 time_tick_divide, s32 time_after_decimal_point);
    void SetLevelScaleMarks(f32 level_tick, s32 level_tick_divide, s32 level_after_decimal_point);
    void SetLineColor(nn::util::Color4f line_color);
    void SetTitleColor(nn::util::Color4f line_color);
    void SetTimeColor(nn::util::Color4f line_color);
    void SetLevelColor(nn::util::Color4f line_color);
    void ClearAllPoint();
    void AddPoint(f32 time, f32 level);
    void SetTimeLimit(f32 time_start, f32 time_end);
    void SetLevelLimit(f32 level_start, f32 level_end);

    void* m_Data;
    s32 m_RefCount;
};

// The graphs that exist (0x71025f2cf0; start-up and the field read it too).
extern std::vector<Graph*> g_Graphs;

}  // namespace dbg
