// The script namespace `sunlight`.

#include <cstring>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "eft/effect.h"
#include "eft/emitter.h"
#include "eft/manager.h"
#include "gfx/camera.h"
#include "gfx/srt.h"
#include "math/vector.h"
#include "script/game.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace sunlight {

/**
 * An order of a character's transform that keeps the emitters of the effect `m_Id` between the camera and
 * the character: `m_Dist` along the camera's sight from its eye, moved by `m_Offset`, with a z of at least
 * `m_LimitZ`.
 */
class SunlightObj : public gfx::SrtOrder {
public:
    explicit SunlightObj(gfx::Srt* owner)
        : gfx::SrtOrder(owner, "<?>"), m_Dist(0.0f), m_LimitZ(0.0f), m_Offset() {}
    ~SunlightObj() override {}
    void apply() override;

    as::string m_Id;      // 0x40: the effect's name
    f32 m_Dist;           // 0x58
    f32 m_LimitZ;         // 0x5c
    math::Vec3 m_Offset;  // 0x60
};

/**
 * Keeps the effect called `m_Id` at the distance `m_Dist` in front of the camera, but with a z of at least `m_LimitZ`.
 */
void SunlightObj::apply() {
    eft::Manager* manager = eft::g_Manager;
    const char* name = m_Id.c_str();
    const auto& categories = manager->m_Categories;
    for (size_t i = 0; i < categories.size(); i++) {
        eft::Category* category = categories[i].get();
        for (eft::Effect& effect : category->m_Effects) {
            if (effect.m_Name[0] == '\0' || std::strcmp(effect.m_Name, name) != 0) {
                continue;
            }
            gfx::cam::View* view = g_Wld->m_GfxObj->getCamera3d()->m_View;
            math::Vec3 dir(view->m_At);
            math::Vec3 eye(view->m_Eye);
            dir -= eye;
            dir.Normalize();
            math::Vec3 pos = m_Offset + (eye + dir * m_Dist);
            if (pos.get_z() < m_LimitZ) {
                pos.set_z(m_LimitZ);
            }
            // FAKE: no code; from here on the compiler may not use what it knew about `pos._v`.
            FAKE_VALUE_FP(pos._v);
            for (u32 i = 0; i < static_cast<u32>(effect.m_EmitterCount); i++) {
                if (effect.m_EmitterCount <= static_cast<s32>(i)) {
                    continue;
                }
                if (effect.m_Emitters[static_cast<s32>(i)] != nullptr) {
                    effect.m_Emitters[static_cast<s32>(i)]->m_Translate->set(pos);
                }
            }
            *m_OwnerDirty = true;
            return;
        }
    }
}

}  // namespace sunlight

/** Binds the sunlight effect `id` to the transform of `handle`'s model. */
static void Setup(wld::chr::ChrHandle handle, const as::string& id, f32 dist, f32 limit_z, const math::Vec3& offset) {
    wld::base::Model* model = handle.get()->m_ModelLoads.m_Model.get();
    gfx::Srt* srt = &model->getSrt();
    // FAKE: no code; the owner of the order is worked out before the memory is taken.
    __builtin_assume(srt != nullptr);
    sunlight::SunlightObj* order = new sunlight::SunlightObj(srt);
    model->getSrt().m_Orders.push_back(*order);
    order->m_Id = id;
    order->m_Dist = dist;
    math::Vec3 off = offset;
    order->m_LimitZ = limit_z;
    order->m_Offset = off;
    as::Context::current()->done();
}

/** The script API of namespace `sunlight`. */
static as::RegisterGlobalFunction s_Setup("sunlight", asFUNCTION(Setup), "void Setup(chr::Handle handle, const string& id, float dist, float limit_z, const math::Vec3& offset)");
