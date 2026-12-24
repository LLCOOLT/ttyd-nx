// The script namespace `mri`: the Great Tree's Jabbi lines and the Punies' victory.

#include "as/context.h"
#include "as/register.h"
#include "math/vector.h"
#include "wld/fld/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/sentai/puni/manager.h"

using mri::Puni;

/** The state function of a Jabbi in a line: keep close to the one in front. */
static void FollowLeader(Puni* puni) {
    math::Vec3 diff;
    diff = puni->m_Leader->m_Pos - puni->m_Pos;
    f32 distance = math::Vec3Static::Distance(math::Vec3Static::Zero(), diff);
    puni->m_LeaderDistance = distance;
    if (distance > puni->m_Radius + puni->m_Leader->m_Radius + 0.2f + 0.3f) {
        math::Vec3 dir = diff;
        dir.Normalize();
        math::Vec3 flat;
        flat = dir;
        flat.set_y(0.0f);
        math::Vec3 step;
        step = flat * 0.1f;
        puni->m_Speed = 0.3f;
        puni->m_Velocity = puni->m_Velocity + step;
    }
}

/** The move function of a Jabbi in a line. */
static void TurnInLine(Puni* puni) {
    wld::fld::g_Manager->m_PuniManager->turn(puni);
}

/** The state function of a Puni that jumps for joy (PuniWinAttack). */
static void WinJump(Puni* puni) {
    if (puni->m_SubMode == 0) {
        u64 now = pouch::g_PouchData->fieldTime;
        puni->m_JumpA = -7.2000003f;
        puni->m_JumpB = 7.2000003f;
        puni->m_RouteEnd = 0;
        puni->m_JumpBaseY = puni->m_Pos.get_y();
        puni->m_SubMode = 1;
        puni->m_StartTime = now;
    } else if (puni->m_SubMode != 1) {
        return;
    }
    pouch::PouchData* pouch = pouch::g_PouchData;
    u64 start = puni->m_StartTime;
    nn::os::Tick tick = {static_cast<int64_t>(pouch->fieldTime - start)};
    s32 msec = nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
    if (msec > 100 && puni->m_RouteEnd == 0) {
        puni->m_JumpFrame = 0;
        puni->m_RouteEnd = 1;
    }
    if (msec < 200) {
        f32 t = msec / 200.0f;
        f32 rise = t * (t * puni->m_JumpA + puni->m_JumpB);
        puni->m_Pos.set_y(puni->m_JumpBaseY + rise);
        return;
    }
    puni->m_SubMode = 0;
    puni->m_Mode = mri::PUNI_MODE_POINT;
    puni->m_Anim = mri::POSE_WLK2_NUM;
    puni->m_Pos.set_y(puni->m_JumpBaseY);
}

/** Hides every Jabbi that is out. */
static void TogeEnterInit() {
    s64 i;
    size_t offset = sizeof(Puni) * mri::TEKI_NUM;
    i = 0;
    while (i < mri::TEKI_KAZU) {
        Puni& toge = mri::PuniAt(offset);
        if (toge.m_Flags & mri::PUNI_FLAG_Active) {
            toge.m_Pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            toge.m_Mode = mri::PUNI_MODE_CUSTOM;
            toge.m_Anim = mri::POSE_NOM_NUM;
            toge.m_Flags &= ~mri::PUNI_FLAG_Option;
        }
        offset += sizeof(Puni);
        i++;
    }
    as::Context::current()->done();
}

/** Lines the Jabbies child_start to child_end up behind the Jabbi `parent`, at `pos`. */
static void TogeMakeRetsu(const math::Vec3& pos, s32 parent, s32 child_start, s32 child_end) {
    math::Vec3 at = pos;
    s16 parentIndex = parent;
    s16 start = child_start;
    Puni& leader = mri::g_Punis[parentIndex];
    // FAKE: no code; from here on the compiler may not use what it knew about `start`.
    s32 start4 = __builtin_annotation(static_cast<s32>(start), "start4");
    s32 end4 = static_cast<s16>(__builtin_annotation(child_end, "end4"));
    bool ok = start4 <= end4;
    leader.m_StateFunc = nullptr;
    leader.m_MoveFunc = nullptr;
    leader.m_Pos = at;
    leader.m_Side = leader.m_Number;
    leader.m_Anim = mri::POSE_WLK_NUM;
    leader.m_Flags |= mri::PUNI_FLAG_Parent;
    if (ok) {
        // FAKE: no code; from here on the compiler may not use what it knew about `parentIndex`.
        s32 parentIdx = __builtin_annotation(static_cast<s32>(parentIndex), "p");
        u32 mask = __builtin_annotation(mri::PUNI_FLAG_Parent | mri::PUNI_FLAG_Active, "mask");
        s64 i = start;
        do {
            Puni& child = mri::g_Punis[i];
            child.m_StateFunc = FollowLeader;
            child.m_MoveFunc = TurnInLine;
            child.m_Anim = mri::POSE_WLK_NUM;
            child.m_Pos = at;
            child.m_Flags |= mri::PUNI_FLAG_Parent;
            s16 order = 10000;
            Puni* last = nullptr;
            Puni* togePtr = &mri::g_Punis[mri::TEKI_NUM];
            for (s64 j = 0; j < mri::TEKI_END - mri::TEKI_NUM + 1; j++, togePtr++) {
                Puni& toge = *togePtr;
                if ((toge.m_Flags & mask) == mask &&
                    toge.m_Side == parentIdx && toge.m_Follower == nullptr && &toge != &child &&
                    toge.m_Order < order) {
                    order = toge.m_Order + 1;
                    last = &toge;
                }
            }
            if (order != 10000) {
                child.m_Leader = last;
                child.m_Order = order;
                child.m_Side = last->m_Side;
                last->m_Follower = &child;
            }
        } while (i++ != static_cast<s64>(static_cast<s16>(child_end)));
    }
    as::Context::current()->done();
}

/** Breaks up the line of `parent` and its children. */
static void TogeRetsuStop(s32 parent, s32 child_start, s32 child_end) {
    Puni& leader = mri::g_Punis[parent];
    leader.m_Anim = mri::POSE_NOM_NUM;
    leader.m_StateFunc = nullptr;
    leader.m_MoveFunc = nullptr;
    leader.m_Flags &= ~mri::PUNI_FLAG_Parent;
    for (s32 i = child_start; i <= child_end; i++) {
        Puni& child = mri::g_Punis[i];
        child.m_Anim = mri::POSE_NOM_NUM;
        child.m_StateFunc = nullptr;
        child.m_MoveFunc = nullptr;
        child.m_Flags &= ~mri::PUNI_FLAG_Parent;
    }
    as::Context::current()->done();
}

/** Heals the Punies; those still standing take the victory pose. */
static void PuniWinInit() {
    size_t offset = sizeof(Puni) * mri::MIKATA_NUM;
    s64 i = 0;
    while (i < mri::MIKATA_KAZU) {
        Puni& puni = mri::PuniAt(offset);
        if (puni.m_Flags & mri::PUNI_FLAG_Active) {
            if (puni.m_Hp > 0) {
                puni.m_Mode = mri::PUNI_MODE_ATTACK;
                puni.m_SubMode = 2;
                puni.m_Anim = mri::POSE_NOM2_NUM;
            }
            puni.m_Hp = puni.m_MaxHp;
            puni.m_Roll = 0.0f;
            puni.m_RollPivotY = 0.0f;
            puni.m_OffsetY = 0.0f;
            puni.m_Flags2 &= ~mri::PUNI_FLAG2_HPUP;
        }
        offset += sizeof(Puni);
        i++;
    }
    as::Context::current()->done();
}

/**
 * The Punies walk to `start` and on to `end`; those beaten in the fight get up and jump for joy first (WinJump).
 */
static void PuniWinAttack(const math::Vec3& start, const math::Vec3& end) {
    mri::PuniSystem* system = mri::g_PuniSystem;
    system->m_WinState = 2;  // nothing reads it
    // The start may be the system's own vector.
    static_cast<math::Vec3&>(system->m_WinStart) = start;
    system->m_WinStartReachSq = 0.1f;
    static_cast<math::Vec3&>(system->m_WinEnd) = end;
    system->m_WinEndReachSq = 0.1f;
    size_t offset = sizeof(Puni) * mri::MIKATA_NUM;
    s64 i = 0;
    while (i < mri::MIKATA_KAZU) {
        Puni& puni = mri::PuniAt(offset);
        if (puni.m_Flags & mri::PUNI_FLAG_Active) {
            mri::ResetPuni(&puni);
            puni.m_Anim = mri::POSE_WLK2_NUM;
            puni.m_SubMode = 0;
            if (puni.m_Flags & mri::PUNI_FLAG_Dead) {
                puni.m_Flags &= ~mri::PUNI_FLAG_Dead;
                puni.m_Mode = mri::PUNI_MODE_CUSTOM;
                puni.m_StateFunc = WinJump;
                puni.m_MoveFunc = mri::MovePuniDefault;
            } else {
                puni.m_Mode = mri::PUNI_MODE_POINT;
            }
        }
        offset += sizeof(Puni);
        i++;
    }
    as::Context::current()->done();
}

/** The Punies gather around `start` and set off for `end`. */
static void PuniWinEnd(const math::Vec3& start, const math::Vec3& end) {
    mri::g_PuniSystem->m_Attack = mri::PUNI_MODEALL_NORMAL;
    size_t offset = sizeof(Puni) * mri::MIKATA_NUM;
    s64 i = 0;
    while (i < mri::MIKATA_KAZU) {
        Puni& puni = mri::PuniAt(offset);
        if (puni.m_Flags & mri::PUNI_FLAG_Active) {
            mri::ResetPuni(&puni);
            f32 x;
            f32 z;
            if (end.get_x() > 0.0f) {
                x = mri::RandRange(-1.0f, 1.0f);
                z = mri::RandRange(-1.0f, 1.0f);
            } else {
                x = mri::RandRange(-3.5f, 1.5f);
                z = mri::RandRange(-1.5f, 1.5f);
            }
            puni.m_Pos.set_x(x + start.get_x());
            puni.m_Pos.set_y(start.get_y());
            puni.m_Pos.set_z(z + start.get_z());
            puni.m_MoveStart.set_x(x + end.get_x());
            puni.m_MoveStart.set_y(end.get_y());
            f32 endZ = end.get_z();
            puni.m_Anim = mri::POSE_NOM_NUM;
            puni.m_Mode = mri::PUNI_MODE_FREE;
            puni.m_SubMode = 0;
            puni.m_MoveStart.set_z(z + endZ);
        }
        offset += sizeof(Puni);
        i++;
    }
    as::Context::current()->done();
}

/** The script API of namespace `mri`. */
static as::RegisterGlobalFunction s_TogeEnterInit("mri", asFUNCTION(TogeEnterInit), "void TogeEnterInit(void)");
static as::RegisterGlobalFunction s_TogeMakeRetsu("mri", asFUNCTION(TogeMakeRetsu), "void TogeMakeRetsu(const math::Vec3& pos, int parent, int child_start, int child_end)");
static as::RegisterGlobalFunction s_TogeRetsuStop("mri", asFUNCTION(TogeRetsuStop), "void TogeRetsuStop(int parent, int child_start, int child_end)");
static as::RegisterGlobalFunction s_PuniWinInit("mri", asFUNCTION(PuniWinInit), "void PuniWinInit(void)");
static as::RegisterGlobalFunction s_PuniWinAttack("mri", asFUNCTION(PuniWinAttack), "void PuniWinAttack(const math::Vec3& start, const math::Vec3& end)");
static as::RegisterGlobalFunction s_PuniWinEnd("mri", asFUNCTION(PuniWinEnd), "void PuniWinEnd(const math::Vec3& start, const math::Vec3& end)");
