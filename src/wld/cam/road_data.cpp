#include "wld/cam/road_data.h"

#include <string.h>

namespace wld {
namespace cam {

// 0x71003d6ac0
bool RoadData::forEachCurve(const char* name, const std::function<void(CRCurve*, bool)>& func, bool startWith,
                            bool exclusive) const {
    CRCurve* curve = m_Curves;
    size_t length = startWith ? strlen(name) : 0;
    s32 count = 0;
    for (s32 i = 0; i < m_CurveCount; i++, curve++) {
        bool match = startWith ? strncmp(curve->m_Name, name, length) == 0 : strcmp(curve->m_Name, name) == 0;
        if (match) {
            func(curve, false);
            count++;
            if (!(exclusive | startWith)) {
                break;
            }
        } else if (exclusive) {
            func(curve, true);
        }
    }
    return count != 0;
}

// 0x71003d6d00
bool RoadData::forEachPlayModel(const char* name, const std::function<void(int, bool)>& func, bool startWith,
                                bool exclusive) const {
    size_t length = startWith ? strlen(name) : 0;
    s32 count = 0;
    RoadPlayModel* model = m_PlayModels;
    for (s32 i = 0; i < m_PlayModelCount; i++, model++) {
        bool match = startWith ? strncmp(model->m_Name, name, length) : strcmp(model->m_Name, name);
        if (match) {
            func(i, false);
            count++;
            if (!(startWith | exclusive)) {
                break;
            }
        } else if (exclusive) {
            func(i, true);
        }
    }
    return count != 0;
}

void RoadData::CurveOff(const char* name, bool startWith, bool exclusive) {
    forEachCurve(name, [](CRCurve* curve, bool other) { curve->m_IsOff = !other; }, startWith, exclusive);
}

void RoadData::CurveOn(const char* name, bool startWith, bool exclusive) {
    forEachCurve(name, [](CRCurve* curve, bool other) { curve->m_IsOff = other; }, startWith, exclusive);
}

void RoadData::CurveSetOffsetRotateY(const char* name, f32 deg, bool startWith) {
    forEachCurve(name,
                 [deg](CRCurve* curve, bool other) {
                     if (!other) {
                         curve->m_OffsetRotateY = deg;
                     }
                 },
                 startWith, false);
}

}  // namespace cam
}  // namespace wld
