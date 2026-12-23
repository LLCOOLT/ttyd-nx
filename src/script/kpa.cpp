// The script namespace `kpa`.

#include <cmath>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/anim/anim_set.h"
#include "gfx/camera.h"
#include "gfx/models/default_obj.h"
#include "gfx/srt.h"
#include "math/vector.h"
#include "script/game.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

using wld::chr::ChrHandle;

namespace kpa {

// An order of a character model's transform that scrolls a background with the field's camera:
// the character follows the camera along X (with m_IsFollowX), and its model's animation frame
// is the camera's X times m_AnimSpeed, wrapped to the animation's length (RTTI
// kpa::SortOrderCameraBind; SetupScrollBg).
class SortOrderCameraBind : public gfx::SrtOrder {
public:
    explicit SortOrderCameraBind(gfx::Srt* owner) : gfx::SrtOrder(owner, "<?>") {}
    ~SortOrderCameraBind() override;

    // Through a setter: the bool is widened at the store, not at entry.
    void setFollowX(bool isFollowX) { m_IsFollowX = isFollowX; }

    // Moves the background along with the camera, each frame.
    // 0x7100ab7630
    void apply() override {
        wld::chr::Chr* chr = m_Chr->get();
        if (chr == nullptr) {
            return;
        }
        float32x4_t eye = g_Wld->m_GfxObj->getCamera3d()->m_View->m_Eye._v;
        if (m_IsFollowX) {
            chr->m_Position.set_x(vgetq_lane_f32(eye, 0));
        }
        if (std::fabs(m_AnimSpeed) > 1.1920929e-07f) {
            wld::base::Model* model = m_Chr->get()->m_ModelLoads.m_Model.get();
            f32 length = 0.0f;
            gfx::ModelAnim* anim = model->getObj()->m_AnimSet->m_Anims[0].get();
            if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
                length = anim->m_FrameCtrl->m_EndFrame;
            }
            f32 frame = m_AnimSpeed * vgetq_lane_f32(eye, 0);
            while (frame < 0.0f) {
                frame += length;
            }
            while (frame > length) {
                frame -= length;
            }
            model->setAnimeFrame(frame, 0);
        }
        *m_OwnerDirty = true;
    }

    // FAKE: the handle is never destroyed (see util::Unowned).
    util::Unowned<ChrHandle> m_Chr;  // 0x40: the background's character
    f32 m_AnimSpeed;   // 0x60: animation frames per unit of the camera's X; 0 leaves the frame
    bool m_IsFollowX;  // 0x64
};

// 0x7100ab7604
SortOrderCameraBind::~SortOrderCameraBind() {}

}  // namespace kpa

// Binds the scrolling background order to `handle`'s model.
// 0x7100ab7370
static void SetupScrollBg(ChrHandle handle, f32 animSpeed, bool isFollowX) {
    wld::base::Model* model = handle.get()->m_ModelLoads.m_Model.get();
    gfx::Srt* srt = &model->getSrt();
    kpa::SortOrderCameraBind* order = new kpa::SortOrderCameraBind(srt);
    srt->m_Orders.push_back(*order);
    order->m_Chr->assign(handle.get());
    order->m_AnimSpeed = animSpeed;
    order->setFollowX(isFollowX);
    as::Context::current()->done();
}


// The script API of namespace `kpa`.
static as::RegisterGlobalFunction s_SetupScrollBg("kpa", asFUNCTION(SetupScrollBg), "void SetupScrollBg(chr::Handle handle, float animSpeed, bool isFollowX)");
