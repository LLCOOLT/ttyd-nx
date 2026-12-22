// The static tables of a debug curve editor (1.0.0: 0x71003d8900-0x71003dae3c, _GLOBAL__sub_I_curve_editor.cpp).
// Nothing in main reads them. A unit of its own, after wld/chr/sync_bones (whose throw stubs end at
// 0x71003d88fc), and built at -O1 (configure.py): main keeps every copy loop of the braced lists
// rolled and the dead zero stores of the vectors before their allocation, which -O3 removes.

#include <string>
#include <vector>

#include "wld/fld/player/plane_mode_statics.h"
#include "wld/fld/player/state.h"

namespace wld {

namespace {

// A curve type of the editor's list (0x38 bytes): the Japanese and English names, the number of
// control points and of extra parameters.
struct BonePair {
    BonePair(std::string label, std::string name, s32 pointCount, s32 paramCount) {
        m_Label = label;
        m_Name = name;
        m_PointCount = pointCount;
        m_ParamCount = paramCount;
    }

    std::string m_Label;  // 0x00
    std::string m_Name;   // 0x18
    s32 m_PointCount;     // 0x30
    s32 m_ParamCount;     // 0x34
};

// A curve and easing type pair of the editor (0x18 bytes).
struct BoneMap {
    BoneMap(s32 curveType, s32 easeType)
        : m_CurveType(curveType), m_EaseType(easeType), m_Values(nullptr), m_ValueCount(0) {}

    s32 m_CurveType;      // 0x00: math::bezier CurveType_*
    s32 m_EaseType;       // 0x04: math::bezier EaseType_*, -1 for none
    const f32* m_Values;  // 0x08
    s32 m_ValueCount;     // 0x10
};

// A colour of the editor's lists (0x10 bytes).
struct EditColor {
    f32 r;
    f32 g;
    f32 b;
    f32 a;
};

// An entry of the editor's two (always empty) target lists (0x38 bytes, polymorphic).
struct EditTarget {
    virtual ~EditTarget();

    u8 pad_8[0x38 - 8];
};

}  // namespace

static const std::string s_Tag = "KP";  // 0x7102546348

// The curve types (0x7102546360), in CurveType_* order.
static const std::vector<BonePair> s_CurveTypes = {
    BonePair("\xe7\x9b\xb4\xe7\xb7\x9a", "Linear", 2, 0),                     // 直線
    BonePair("\xe4\xba\x8c\xe6\xac\xa1\xe6\x9b\xb2\xe7\xb7\x9a", "Quadratic", 3, 0),  // 二次曲線
    BonePair("\xe4\xb8\x89\xe6\xac\xa1\xe6\x9b\xb2\xe7\xb7\x9a", "Cubic", 4, 0),      // 三次曲線
    BonePair("\xe5\x9b\x9b\xe6\xac\xa1\xe6\x9b\xb2\xe7\xb7\x9a", "Quartic", 5, 0),    // 四次曲線
    BonePair("\xe4\xba\x94\xe6\xac\xa1\xe6\x9b\xb2\xe7\xb7\x9a", "Quintic", 6, 0),    // 五次曲線
    BonePair("\xe6\xad\xa3\xe5\xbc\xa6\xe6\x9b\xb2\xe7\xb7\x9a", "Sine", 3, 0),       // 正弦曲線
    BonePair("\xe6\x8c\x87\xe6\x95\xb0\xe6\x9b\xb2\xe7\xb7\x9a", "Exponential", 3, 0),  // 指数曲線
    BonePair("\xe5\x86\x86\xe6\x9b\xb2\xe7\xb7\x9a", "Circular", 3, 0),               // 円曲線
    BonePair("\xe6\x88\xbb\xe3\x82\x8b\xe6\x9b\xb2\xe7\xb7\x9a", "Back", 3, 1),       // 戻る曲線
    BonePair("\xe5\xbc\xbe\xe6\x80\xa7\xe6\x9b\xb2\xe7\xb7\x9a", "Elastic", 3, 2),    // 弾性曲線
    BonePair("\xe8\xb7\xb3\xe3\x81\xad\xe8\xbf\x94\xe3\x82\x8a", "Bounce", 3, 3),     // 跳ね返り
};

// The easing types (0x7102546378), in EaseType_* order.
static const std::vector<std::string> s_EaseTypes = {"Custom", "Ease In", "Ease Out", "Ease In Out"};

// Every curve with every easing (0x7102546390) and their count (0x71025463a8).
static const std::vector<BoneMap> s_CurveEasings = {
    {0, -1}, {0, -1}, {0, -1}, {5, 1}, {5, 2}, {5, 3}, {1, 1}, {1, 2}, {1, 3}, {2, 1}, {2, 2},
    {2, 3},  {3, 1},  {3, 2},  {3, 3}, {4, 1}, {4, 2}, {4, 3}, {6, 1}, {6, 2}, {6, 3}, {7, 1},
    {7, 2},  {7, 3},  {8, 1},  {8, 2}, {8, 3}, {9, 1}, {9, 2}, {9, 3}, {10, 1}, {10, 2}, {10, 3},
};
static const s32 s_CurveEasingCount = static_cast<s32>(s_CurveEasings.size());

// Default control values (0x71025463b0, 0x71025463c8).
static const std::vector<std::vector<f32>> s_DefaultValues = {
    {0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
    {0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
};
static const std::vector<std::vector<f32>> s_DefaultValues2 = {
    {0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
    {0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
};

static const std::vector<EditColor> s_CurveColors = {{1.0f, 1.0f, 1.0f, 1.0f}};  // 0x71025463e0
static const std::vector<EditColor> s_PointColors = {{1.0f, 1.0f, 1.0f, 1.0f}};  // 0x71025463f8

// Sizes (0x7102546410).
static const std::vector<std::vector<f32>> s_Sizes = {
    {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f},
    {2.0f, 2.0f, 2.0f, 2.0f}, {4.0f, 4.0f, 4.0f, 4.0f}, {4.0f, 4.0f, 4.0f, 4.0f},
};

static const std::vector<EditColor> s_BackColors = {{0.0f, 0.0f, 0.0f, 0.0f}};  // 0x7102546428

// The editor's modes (0x7102546440): 無効, 通常モード, 組立モード.
static const std::vector<std::string> s_Modes = {
    "\xe7\x84\xa1\xe5\x8a\xb9",
    "\xe9\x80\x9a\xe5\xb8\xb8\xe3\x83\xa2\xe3\x83\xbc\xe3\x83\x89",
    "\xe7\xb5\x84\xe7\xab\x8b\xe3\x83\xa2\xe3\x83\xbc\xe3\x83\x89",
};

// The editor's menus (0x7102546458): カーブ選択, メインメニュー.
static const std::vector<std::string> s_Menus = {
    "\xe3\x82\xab\xe3\x83\xbc\xe3\x83\x96\xe9\x81\xb8\xe6\x8a\x9e",
    "\xe3\x83\xa1\xe3\x82\xa4\xe3\x83\xb3\xe3\x83\xa1\xe3\x83\x8b\xe3\x83\xa5\xe3\x83\xbc",
};

// One curve being edited (0x68 bytes).
struct CurveSlot {
    CurveSlot() {
        m_Curve = -1;
        m_Values.resize(6);
        for (s32 i = 0; i < 6; i++) {
            m_In[i] = 0.0f;
            m_Out[i] = 0.0f;
            m_Values[i] = 0.0f;
        }
        m_ScaleX = 1.0f;
        m_ScaleY = 1.0f;
        m_Flags = 0;
        m_Ease = 0;
        m_Count = 1;
    }

    s32 m_Curve;               // 0x00
    s32 m_Ease;                // 0x04
    s32 m_Count;               // 0x08
    f32 m_In[6];               // 0x0c
    f32 m_Out[6];              // 0x24
    std::vector<f32> m_Values; // 0x40
    f32 m_ScaleX;              // 0x58
    f32 m_ScaleY;              // 0x5c
    s32 m_Flags;               // 0x60
};

static CurveSlot s_Slots[10];  // 0x7102546470 (destroyed by 0x71003d8b50)

static std::vector<EditTarget> s_Targets;      // 0x7102546880
static std::vector<EditTarget> s_TargetsPrev;  // 0x7102546898

}  // namespace wld

namespace wld {
namespace fld {
namespace player {
namespace state {

// The util::Property slots of PlaneMode::Params, emitted in this file.
// 0x71003dae18
const char* PlaneMode::Params::GetName() const { return ""; }

// 0x71003dae24
const char* PlaneMode::Params::GetGroup() const { return ""; }

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
