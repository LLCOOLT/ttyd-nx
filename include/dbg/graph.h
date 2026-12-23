#pragma once

// A debug graph (script type dbg::Graph): points over time drawn on the debug screen. The script
// object is a reference-counted handle (0x10 bytes) to the graph's data (0xf0 bytes); the data of
// the graphs that exist are listed in g_Graphs.
//
// The members are defined with the natives in src/script/dbg.cpp.

#include <utility>
#include <vector>

#include "as/string.h"
#include "math/vector.h"
#include "nn/util/util_Color.h"
#include "types.h"

namespace dbg {

// What a graph draws (0xf0 bytes from the debug heap).
struct GraphData {
    // The points (time, level), sorted by time.
    std::vector<std::pair<f32, f32> > m_Points;
    as::string m_Title;
    as::string m_TimeName;
    as::string m_LevelName;
    // The graph's outline on the screen.
    math::Vec2 m_Pos;
    math::Vec2 m_Size;
    f32 m_TimeTick;
    s32 m_TimeTickDivide;
    s32 m_TimeAfterDecimalPoint;
    f32 m_LevelTick;
    s32 m_LevelTickDivide;
    s32 m_LevelAfterDecimalPoint;
    nn::util::Color4f m_LineColor;
    nn::util::Color4f m_TitleColor;
    nn::util::Color4f m_TimeColor;
    nn::util::Color4f m_LevelColor;
    f32 m_TimeStart;
    f32 m_TimeEnd;
    f32 m_LevelStart;
    f32 m_LevelEnd;
    bool m_IsDisp;
};
static_assert(sizeof(GraphData) == 0xf0, "GraphData layout");

// Kept (possibly original): hidden visibility: src/script/dbg.cpp takes the members' addresses directly (see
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

    GraphData* m_Data;
    s32 m_RefCount;
};

// The data of the graphs that exist (0x71025f2cf0; start-up and the field read it too).
extern std::vector<GraphData*> g_Graphs;

}  // namespace dbg
