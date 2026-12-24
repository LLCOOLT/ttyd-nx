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
    /** Makes a graph and adds it to those that are drawn. */
    static Graph* Create();
    /** The count of the graph's users: Release deletes the graph with the last one. */
    void AddRef();
    void Release();
    /** Hides the graph and gives it its default titles, frame, scale and colours, without points. */
    void Initialize();
    /** Shows the graph, hides it, and whether it shows. */
    void DispOn();
    void DispOff();
    bool IsDisp();
    /** Takes away or sets the title and the names of the time axis and the value axis ("level"). */
    void ClearTitle();
    void SetTitle(as::string title_name);
    void ClearTimeName();
    void SetTimeName(as::string time_name);
    void ClearLevelName();
    void SetLevelName(as::string level_name);
    /** Sets the place and the size of the graph on the screen. */
    void SetGraphOutline(f32 x, f32 y, f32 width, f32 height);
    /** Sets the marks of each axis, how many parts lie between two of them and their decimal places. */
    void SetTimeScaleMarks(f32 time_tick, s32 time_tick_divide, s32 time_after_decimal_point);
    void SetLevelScaleMarks(f32 level_tick, s32 level_tick_divide, s32 level_after_decimal_point);
    /** Sets the colours of the line, the title and the two axes; all are drawn opaque. */
    void SetLineColor(nn::util::Color4f line_color);
    void SetTitleColor(nn::util::Color4f line_color);
    void SetTimeColor(nn::util::Color4f line_color);
    void SetLevelColor(nn::util::Color4f line_color);
    /** Takes all points out of the graph. */
    void ClearAllPoint();
    /** Sets the level at `time`, or adds a point there, keeping the points sorted by time. */
    void AddPoint(f32 time, f32 level);
    /** Sets the first and the last value shown on each axis. */
    void SetTimeLimit(f32 time_start, f32 time_end);
    void SetLevelLimit(f32 level_start, f32 level_end);

    GraphData* m_Data;
    s32 m_RefCount;
};

// The data of the graphs that exist. The start-up empties the list.
extern std::vector<GraphData*> g_Graphs;

}  // namespace dbg
