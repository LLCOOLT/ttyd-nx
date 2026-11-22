#pragma once

// The road the field camera follows (wld::cam::RoadData and its curves, wld::cam::CRCurve; names
// from the RTTI of RoadData's std::function lambdas). The map loads it; the gmap natives switch its
// curves on and off by name. Member names are invented (NAME_PROVENANCE.md); only what the curve
// and play-model searches use is mapped.

#include <functional>

#include "types.h"

namespace wld {
namespace cam {

// One curve of the road (0x10c bytes).
struct CRCurve {
    char m_Name[0x4c];
    // Set while the camera ignores the curve (gmap::RoadCurveOff, RoadCurveOn, ...).
    bool m_IsOff;  // 0x4c
    u8 pad_4d[0x50 - 0x4d];
    f32 m_OffsetRotateY;  // 0x50: degrees (gmap::RoadCurveSetOffsetRotY_Deg)
    u8 pad_54[0x10c - 0x54];
};

// A model the road shows or hides while the camera plays it (0x70 bytes).
struct RoadPlayModel {
    char m_Name[0x70];
};

class RoadData {
public:
    // Calls `func` on the curves called `name` (whose names start with `name` with `startWith`)
    // with false; with `exclusive` also on every other curve, with true. Without either flag it
    // stops at the first match. True when a curve matched (0x71003d6ac0).
    bool forEachCurve(const char* name, const std::function<void(CRCurve*, bool)>& func, bool startWith,
                      bool exclusive) const;
    // The same over the play models, by index. The name test is inverted: the models whose names
    // differ count as the matches (0x71003d6d00).
    bool forEachPlayModel(const char* name, const std::function<void(int, bool)>& func, bool startWith,
                          bool exclusive) const;

    // Switches the matching curves off (and with `exclusive`, the others on).
    void CurveOff(const char* name, bool startWith, bool exclusive);
    // Switches the matching curves on (and with `exclusive`, the others off).
    void CurveOn(const char* name, bool startWith, bool exclusive);
    // Sets the Y rotation offset of the matching curves.
    void CurveSetOffsetRotateY(const char* name, f32 deg, bool startWith);

    u8 pad_0[0xc8];
    s32 m_CurveCount;  // 0xc8
    u8 pad_cc[0xe8 - 0xcc];
    s32 m_PlayModelCount;  // 0xe8
    u8 pad_ec[0xf8 - 0xec];
    CRCurve* m_Curves;  // 0xf8
    u8 pad_100[0x138 - 0x100];
    RoadPlayModel* m_PlayModels;  // 0x138
};

}  // namespace cam
}  // namespace wld
