// The node of a model that holds one object built from a resource model.

#include "wld/base/model.h"

#include <typeinfo>

#include "gfx/models/pera_chara.h"
#include "gfx/scene_obj.h"
#include "wld/res/res_model.h"

namespace wld {
namespace base {

// 0x71003c91dc
Node::Node(Model* model, const char* name, res::ResModel* res, s32 type, const s32& option) {
    (void)option;
    obj = nullptr;
    gfx::SceneObj* scene = model->m_Scene;
    gfx::models::DefaultObj::CreateArg arg;
    arg.m_File = res->m_File;
    arg.m_Option = nullptr;
    arg.m_Name = name;
    arg.m_Flags = 0;
    arg.m_MemoryPoolSet = scene->m_MemoryPoolSet;
    gfx::models::DefaultObj* created;
    const std::type_info* typeInfo;
    if (type == 1) {
        created = new gfx::models::PeraChara(*scene->m_Manager, scene, arg);
        typeInfo = &typeid(gfx::models::PeraChara);
    } else {
        created = new gfx::models::DefaultObj(*scene->m_Manager, scene, arg);
        typeInfo = &typeid(gfx::models::DefaultObj);
    }
    scene->addModel(created);
    obj = created;
    m_TypeInfo = reinterpret_cast<const gfx::RuntimeTypeInfo*>(typeInfo);
}

}  // namespace base
}  // namespace wld
