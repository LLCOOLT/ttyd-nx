// The script namespace `yuu_02`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "fake.h"
#include "math/vector.h"
#include "script/game.h"
#include "pouch/pouch.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/item/item.h"
#include "wld/fld/manager.h"
#include <cmath>
#include <string>

using pouch::g_PouchData;

/**
 * Drops the item `handle` onto the floor below it: steps of 0.1 down (or to the floor hit) while it stays
 * above 0.
 */
static void putFloor(wld::fld::item::ItemHandle handle) {
    math::Vec3 pos = handle.get()->m_Position;
    wld::fld::g_Manager->m_GmapManager->getGmap();
    f32 step = 0.1f;
    bool hit;
    do {
        hit = false;
        f32 length = (math::Vec3::Zero() - math::Vec3(0.0f, -1.0f, 0.0f)).Length();
        if (std::isnan(length)) {
            length = 0.0f;
        }
        f32 next = step;
        if (length * length == 0.0f) {
        } else {
            math::Vec3 start(pos.get_x(), pos.get_y(), pos.get_z());
            math::Vec3 move;
            move = math::Vec3(0.0f, -1.0f, 0.0f) * step;
            math::Vec3 end;
            end = start + move;
            // FAKE: no code; from here on the compiler may not use what it knew about `end._v`.
            FAKE_VALUE_FP(end._v);
            CollisionSegment segment;
            FAKE_VALUE_FP(start._v);
            segment.m_Start = start;
            segment.m_End = end;
            CollisionResult result;
            hit = g_CollisionScene->checkSegment(&result, segment, nullptr, COLLISION_MASK_FLOOR);
            if (hit) {
                next = result.m_Distance;
            }
        }
        step = next;
        pos.set_y(pos.get_y() - step);
        if (pos.get_y() < 0.0f) {
            break;
        }
    } while (!hit);
    handle.get()->m_Position = pos;
    as::Context::current()->done();
}

/** How often the casino game yuu_02 was played. */
static s32 getPlayCount() {
    as::Context::current()->done();
    return g_PouchData->yuugijouWork.yuu02PlayCount;
}

/** Sets how often the casino game yuu_02 was played. */
static void setPlayCount(s32 v) {
    g_PouchData->yuugijouWork.yuu02PlayCount = v;
    as::Context::current()->done();
}

/** Entry `idx` of the game's ranking: rank, record, casino medals and the date. */
static void getRanking(s32 idx, s32& rank, f32& record, s32& monte, as::string& date) {
    as::Context::current()->done();
    rank = g_PouchData->yuugijouWork.yuu02Ranking[idx].rank;
    record = g_PouchData->yuugijouWork.yuu02Ranking[idx].record;
    monte = g_PouchData->yuugijouWork.yuu02Ranking[idx].monte;
    date = as::string(g_PouchData->yuugijouWork.yuu02Ranking[idx].date.c_str());
}

/** Writes entry `idx` of the game's ranking. */
static void setRanking(s32 idx, s32 rank, f32 record, s32 monte, as::string date) {
    g_PouchData->yuugijouWork.yuu02Ranking[idx].rank = rank;
    g_PouchData->yuugijouWork.yuu02Ranking[idx].record = record;
    g_PouchData->yuugijouWork.yuu02Ranking[idx].monte = monte;
    g_PouchData->yuugijouWork.yuu02Ranking[idx].date = std::string(date.c_str());
    as::Context::current()->done();
}

/** The script API of namespace `yuu_02`. */
static as::RegisterGlobalFunction s_getPlayCount("yuu_02", asFUNCTION(getPlayCount), "int getPlayCount()");
static as::RegisterGlobalFunction s_setPlayCount("yuu_02", asFUNCTION(setPlayCount), "void setPlayCount(int v)");
static as::RegisterGlobalFunction s_getRanking("yuu_02", asFUNCTION(getRanking), "void getRanking(int idx, int& rank, float& record, int& monte, as::string& date)");
static as::RegisterGlobalFunction s_setRanking("yuu_02", asFUNCTION(setRanking), "void setRanking(int idx, int rank, float record, int monte, as::string date)");
static as::RegisterGlobalFunction s_putFloor("yuu_02", asFUNCTION(putFloor), "void putFloor(item::Handle handle)");
