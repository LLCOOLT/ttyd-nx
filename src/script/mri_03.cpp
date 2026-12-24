// The script namespace `mri_03`: the Great Tree's map 3 (Punies walking a route to their parent).

#include "as/context.h"
#include "as/register.h"
#include "math/vector.h"
#include "wld/fld/item/item.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/sentai/puni/manager.h"

namespace {

/** The route's points as x, z pairs, in tenths of a unit from mri::s_Position2. */
const s32 s_Route[] = {
    -83,
    -216,
    -153,
    -195,
    -205,
    -154,
    -241,
    -95,
    -220,
    -25,
    -190,
    0,
    -160,
    40,
};

// The route's last point.
const s32 ROUTE_LAST = 6;

// Puni::m_SubMode on the route (WalkRoute).
const s32 ROUTE_STEP_START = 0;
const s32 ROUTE_STEP_WALK = 1;
const s32 ROUTE_STEP_ARRIVE = 2;
const s32 ROUTE_STEP_WAIT = 3;   // beside the parent, until puni_away
const s32 ROUTE_STEP_LEAVE = 5;  // walks away from the parent
const s32 ROUTE_STEP_LEFT = 6;   // stands again, facing the parent

}  // namespace

/** Point `index` of the route, spread sideways by the character's random number (0 to 20). */
inline math::Vec3 RoutePos(const math::Vec3& base, s32 index, const mri::Puni* puni) {
    math::Vec3 pos;
    math::Vec3 offset;
    offset.set_x(s_Route[index * 2] + puni->m_Number % 21 - 10);
    offset.set_z(s_Route[index * 2 + 1]);
    pos = base + offset * 0.1f;
    return pos;
}

/**
 * The state function puni_parent gives a puni: walk to the nearest of the route's first points, then along
 * it, then (puni_away) away from the parent.
 */
static void WalkRoute(mri::Puni* puni) {
    const math::Vec3& base = mri::s_Position2;
    switch (puni->m_SubMode) {
    case ROUTE_STEP_START: {
        s32 nearest = -1;
        f32 nearestDistance = 1000.0f;
        math::Vec3 points[4];
        for (s32 i = 0; i < 4; i++) {
            points[i] = RoutePos(base, i, puni);
        }
        for (s32 i = 0; i < 4; i++) {
            f32 distance = math::Vec3Static::Distance(points[i], puni->m_Pos);
            if (distance < nearestDistance) {
                nearest = i;
                nearestDistance = distance;
            }
        }
        puni->m_RouteIndex = nearest;
        puni->m_PrevAnim = mri::POSE_RUN_NUM;
        puni->m_SubMode = ROUTE_STEP_WALK;
    }
        [[fallthrough]];
    case ROUTE_STEP_WALK: {
        s32 index = puni->m_RouteIndex;
        math::Vec3 target = RoutePos(base, index, puni);
        if (math::Vec3Static::Distance(target, puni->m_Pos) > 1.0f) {
            math::Vec3 dir;
            dir = target - puni->m_Pos;
            dir.Normalize();
            math::Vec3 flat;
            flat = dir;
            flat.set_y(0.0f);
            math::Vec3 step;
            step = flat * 1.5f;
            puni->m_Velocity = puni->m_Velocity + step;
        } else if (index == puni->m_RouteEnd + 5) {
            puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
            puni->m_SubMode = ROUTE_STEP_ARRIVE;
        } else if (index == ROUTE_LAST) {
            puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
            puni->m_SubMode = ROUTE_STEP_ARRIVE;
        } else {
            puni->m_RouteIndex = index + 1;
        }
        break;
    }
    case ROUTE_STEP_ARRIVE:
        puni->m_PrevAnim = mri::POSE_NOM_NUM;
        puni->m_SubMode = ROUTE_STEP_WAIT;
        break;
    case ROUTE_STEP_LEAVE: {
        math::Vec3 parent(-40.0f, 0.0f, 2.0f);
        if (math::Vec3Static::Distance(parent, puni->m_Pos) < 8.5f) {
            math::Vec3 dir;
            dir = puni->m_Pos - parent;
            dir.Normalize();
            math::Vec3 flat;
            flat = dir;
            flat.set_y(0.0f);
            math::Vec3 step;
            step = flat * 0.07f;
            puni->m_Speed = 0.21f;
            puni->m_Velocity = puni->m_Velocity + step;
            // The vector is made and not used.
            wld::fld::item::SetupZeroPos();
            wld::fld::g_Manager->m_PuniManager->move(puni, 0);
            return;
        }
        puni->m_SubMode = ROUTE_STEP_LEFT;
        break;
    }
    case ROUTE_STEP_LEFT:
        puni->m_Velocity = math::Vec3(0.0f, 0.0f, 0.0f);
        if (puni->m_Pos.get_x() < -40.0f) {
            puni->m_Dir = 90.0f;
        } else {
            puni->m_Dir = 270.0f;
        }
        break;
    }
}

/**
 * Sends Puni `num` along the route on its side of the map; the context's local work 11 and 12 count the
 * Punies sent each way.
 */
static void puni_parent(s32 num) {
    mri::Puni& puni = mri::g_Punis[num];
    s32 side;
    as::Variable* count;
    f32 x = puni.m_Pos.get_x();
    as::Context* context = as::Context::current();
    if (x > -42.0f) {
        puni.m_RouteEnd = context->m_LocalWork[11].refInt() % 2;
        count = &as::Context::current()->m_LocalWork[11];
        side = 1;
    } else {
        puni.m_RouteEnd = context->m_LocalWork[12].refInt() % 2;
        count = &as::Context::current()->m_LocalWork[12];
        side = 2;
    }
    count->refInt()++;
    puni.m_Side = side;
    puni.m_SubMode = ROUTE_STEP_START;
    puni.m_Flags |= mri::PUNI_FLAG_Option;
    puni.m_Mode = mri::PUNI_MODE_CUSTOM;
    puni.m_PrevAnim = mri::POSE_XXX_NUM;
    puni.m_StateFunc = WalkRoute;
    puni.m_MoveFunc = mri::MovePuniDefault;
    as::Context::current()->done();
}

/** Sends Puni `num` away from its parent. */
static void puni_away(s32 num) {
    mri::g_Punis[num].m_SubMode = ROUTE_STEP_LEAVE;
    as::Context::current()->done();
}

/** The script API of namespace `mri_03`. */
static as::RegisterGlobalFunction s_puni_parent("mri_03", asFUNCTION(puni_parent), "void puni_parent(int num)");
static as::RegisterGlobalFunction s_puni_away("mri_03", asFUNCTION(puni_away), "void puni_away(int num)");
