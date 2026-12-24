// The field's event cases: wld::fld::cases::Manager.

#include "wld/fld/cases/manager.h"

#include <math.h>
#include <new>

#include "as/context.h"
#include "script/game.h"
#include "sys/system.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace cases {

void Manager::checkPlayer(player::Player* player) {
    Obj* current = m_Current;
    if (current != nullptr) {
        as::Context* context = current->m_Running.get();
        if (context == nullptr || context->m_State != as::Context::STATE_RUNNING) {
            u32 systemFlags = current->m_Flags & Obj::FLAG_SYSTEM_FLAGS_MASK;
            if (systemFlags != 0 && m_KeepsSystemBusy) {
                sys::g_SystemFlagsIgnored |= systemFlags >> Obj::FLAG_SYSTEM_FLAGS_SHIFT;
                m_KeepsSystemBusy = false;
            }
            m_Current = nullptr;
        }
        return;
    }

    player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
    u32 count = 0;
    for (u32 i = 0; i < OBJ_NUM; i++) {
        Obj* obj = m_Active[i];
        if (obj != nullptr && obj->checkPlayer(player)) {
            m_Hits[count++] = m_Active[i];
        }
    }
    if (count != 0) {
        // Of the locking cases the one with the lowest priority value runs; at a draw, the nearer to Mario when both
        // want it. Without a locking one all of them run.
        s32 lowest = PRIORITY_END;
        for (u32 i = 0; i < count; i++) {
            Obj* obj = m_Hits[i];
            if ((obj->m_Flags & Obj::FLG_LOCK) == 0) {
                continue;
            }
            if (lowest > obj->m_Priority) {
                lowest = obj->m_Priority;
                m_Current = obj;
            } else if (mario != nullptr && lowest == obj->m_Priority &&
                       (m_Current->m_Flags & Obj::FLG_PLAYER_NEAR) != 0 &&
                       (obj->m_Flags & Obj::FLG_PLAYER_NEAR) != 0) {
                f32 cx = m_Current->m_HitPos.get_x();
                f32 cz = m_Current->m_HitPos.get_z();
                f32 mx = mario->m_Position.get_x();
                f32 mz = mario->m_Position.get_z();
                // FAKE: hides the two values, so that the differences are taken one by one and not as vectors.
                FAKE_VALUE_FP(mx);
                FAKE_VALUE_FP(mz);
                float32x2_t cxv = vset_lane_f32(cx - mx, vdup_n_f32(0.0f), 0);
                float32x2_t czv = vset_lane_f32(cz - mz, vdup_n_f32(0.0f), 0);
                f32 currentDist = math::Vec3(vcombine_f32(cxv, czv)).Length();
                f32 ox = obj->m_HitPos.get_x();
                f32 oz = obj->m_HitPos.get_z();
                float32x2_t oxv = vset_lane_f32(ox - mx, vdup_n_f32(0.0f), 0);
                float32x2_t ozv = vset_lane_f32(oz - mz, vdup_n_f32(0.0f), 0);
                f32 objDist = math::Vec3(vcombine_f32(oxv, ozv)).Length();
                if (isnan(currentDist)) {
                    currentDist = 0.0f;
                }
                if (isnan(objDist)) {
                    objDist = 0.0f;
                }
                if (currentDist > objDist) {
                    m_Current = obj;
                }
            }
        }
        if (m_Current == nullptr) {
            for (u64 i = 0; i != count; i++) {
                m_Hits[i]->run();
            }
            return;
        }
    } else {
        if (m_Current == nullptr) {
            return;
        }
    }
    u32 systemFlags = m_Current->m_Flags & Obj::FLAG_SYSTEM_FLAGS_MASK;
    if (systemFlags != 0 && !m_KeepsSystemBusy) {
        m_KeepsSystemBusy = true;
        sys::SetSystemFlag(systemFlags >> Obj::FLAG_SYSTEM_FLAGS_SHIFT, true);
    }
    m_Current->run();
}

ObjHandle Manager::entry(EntryData& data) {
    Obj* obj = find(data.m_Name, data.m_Arg, data.m_Func);
    if (obj != nullptr) {
        obj->m_TypeMask |= 1u << data.m_Type;
        // FAKE: makes the handle below read the case's index again, instead of reusing the one find() read.
        FAKE_CLOBBER();
    } else {
        m_FreeCount--;
        for (u32 i = 0; i < OBJ_NUM; i++) {
            if (m_Active[i] == nullptr) {
                m_Active[i] = m_Free[m_FreeCount];
                break;
            }
        }
        Obj* unused = m_Free[m_FreeCount];
        obj = static_cast<Obj*>(util::g_HandleSlots[unused->m_Type][unused->m_Index].object);
        obj->setup(data);
    }
    return ObjHandle(obj);
}

void Manager::cancel(const char* name, const void* arg, const char* func) {
    if (func != nullptr) {
        for (u32 i = 0; i < OBJ_NUM; i++) {
            Obj* obj = m_Active[i];
            if (obj == nullptr) {
                continue;
            }
            u32 flags = obj->m_Flags;
            if ((flags & Obj::FLAG_ENABLED) != 0 && obj->isSame(name, arg) && strcmp(obj->m_Func, func) == 0 &&
                (flags & Obj::FLAG_KEEP) == 0) {
                obj->m_Flags = flags & ~Obj::FLAG_ENABLED;
                obj->m_Check->onCancel(obj);
            }
        }
    } else {
        for (u32 i = 0; i < OBJ_NUM; i++) {
            Obj* obj = m_Active[i];
            if (obj == nullptr) {
                continue;
            }
            u32 flags = obj->m_Flags;
            if ((flags & Obj::FLAG_ENABLED) != 0 && obj->isSame(name, arg) && (flags & Obj::FLAG_KEEP) == 0) {
                obj->m_Flags = flags & ~Obj::FLAG_ENABLED;
                obj->m_Check->onCancel(obj);
            }
        }
    }
}

/** Takes back the cancel of the cases of `name` and `arg`: only those that run `func`, or all when it is null. */
void Manager::uncancel(const char* name, const void* arg, const char* func) {
    if (func != nullptr) {
        for (u32 i = 0; i < OBJ_NUM; i++) {
            Obj* obj = m_Active[i];
            if (obj == nullptr) {
                continue;
            }
            u32 flags = obj->m_Flags;
            if ((flags & Obj::FLAG_ENABLED) == 0 && obj->isSame(name, arg) && strcmp(obj->m_Func, func) == 0) {
                obj->m_Flags = flags | Obj::FLAG_ENABLED;
                obj->m_Check->onUncancel(obj);
            }
        }
    } else {
        for (u32 i = 0; i < OBJ_NUM; i++) {
            Obj* obj = m_Active[i];
            if (obj == nullptr) {
                continue;
            }
            u32 flags = obj->m_Flags;
            if ((flags & Obj::FLAG_ENABLED) == 0 && obj->isSame(name, arg)) {
                obj->m_Flags = flags | Obj::FLAG_ENABLED;
                obj->m_Check->onUncancel(obj);
            }
        }
    }
}

void Manager::initialize(u32 num) {
    for (u32 i = 0; i < OBJ_NUM; i++) {
        Obj* obj = m_Objs[i];
        if (obj != nullptr) {
            obj->~Obj();
            m_ObjAlloc.Free(obj);
            m_Objs[i] = nullptr;
        }
    }
    for (u32 i = 0; i < num; i++) {
        m_Objs[i] = new (m_ObjAlloc.Alloc()) Obj();
    }
    memset(m_Active, 0, sizeof(m_Active));
    m_FreeCount = 0;
    for (u32 i = 0; i < OBJ_NUM; i++) {
        if (m_Objs[i] != nullptr) {
            m_Free[m_FreeCount] = m_Objs[i];
            m_Free[m_FreeCount]->reset();
            m_FreeCount++;
        }
    }
    for (u32 i = m_FreeCount; i < OBJ_NUM; i++) {
        m_Free[i] = nullptr;
    }
    m_Current = nullptr;
    m_KeepsSystemBusy = false;
}

Manager::Manager() : m_FreeCount(0), m_KeepsSystemBusy(false), m_IsSystemBusy(false) {
    m_ObjAlloc.Initialize(OBJ_NUM, 0x20);
    m_Current = nullptr;
    m_FreeCount = 0;
    m_KeepsSystemBusy = false;
    memset(m_Objs, 0, sizeof(m_Objs) + sizeof(m_Active) + sizeof(m_Free));
}

/** The members' destructors only (the slots' pool). */
Manager::~Manager() {
    m_ObjAlloc.Finalize();
}

ObjHandle::~ObjHandle() {}

}  // namespace cases
}  // namespace fld
}  // namespace wld
