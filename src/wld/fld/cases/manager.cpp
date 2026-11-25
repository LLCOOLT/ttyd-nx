// The field's event cases: wld::fld::cases::Manager (0x710056c38c-0x710056cfec).

#include "wld/fld/cases/manager.h"

namespace wld {
namespace fld {
namespace cases {

ObjHandle Manager::entry(EntryData& data) {
    Obj* obj = find(data.m_Name, data.m_Arg, data.m_Func);
    if (obj != nullptr) {
        obj->m_TypeMask |= 1u << data.m_Type;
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

ObjHandle::~ObjHandle() {}

}  // namespace cases
}  // namespace fld
}  // namespace wld
