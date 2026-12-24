// The type nodes of the battle UI classes that the btl::ui natives cast to.

#include <new>

#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_air_gauge.h"
#include "wld/btl/ui/ui_bakugame.h"
#include "wld/btl/ui/ui_button_down.h"
#include "wld/btl/ui/ui_caption.h"
#include "wld/btl/ui/ui_deka.h"
#include "wld/btl/ui/ui_gauge_timing.h"
#include "wld/btl/ui/ui_gauge_timing2.h"
#include "wld/btl/ui/ui_guard.h"
#include "wld/btl/ui/ui_keep_left.h"
#include "wld/btl/ui/ui_monosiri_target.h"
#include "wld/btl/ui/ui_monosiri_view.h"
#include "wld/btl/ui/ui_muki.h"
#include "wld/btl/ui/ui_pendulum_crane_timing.h"
#include "wld/btl/ui/ui_power_gauge.h"
#include "wld/btl/ui/ui_power_gauge_lv2.h"
#include "wld/btl/ui/ui_repeat_dly.h"
#include "wld/btl/ui/ui_repeat_dly_lv.h"
#include "wld/btl/ui/ui_scissor.h"
#include "wld/btl/ui/ui_shot.h"
#include "wld/btl/ui/ui_shot_target.h"
#include "wld/btl/ui/ui_suki.h"
#include "wld/btl/ui/ui_signal_timing.h"
#include "wld/btl/ui/ui_timing_a.h"
#include "wld/btl/ui/ui_zubastar.h"

/** Instantiated in src/wld/fld/mobj/mobj.cpp, as in the original. */
// Kept (possibly original): instantiated in another file, as in the original.
extern template class gfx::Handle<wld::base::Model>;

namespace wld {
namespace btl {
namespace ui {

// FAKE: a second file that refers to the type nodes, so that the natives and the getUI specializations
// (ui_model.cpp) reach them as from another file, as in the original.
__attribute__((used)) static const UIType* (*const s_StaticTypes[])() = {
    UIBase::GetStaticType,
    UIModel::GetStaticType,
    UILayer::GetStaticType,
    UIScript::GetStaticType,
    UIRingCommand::GetStaticType,
    UICommandList::GetStaticType,
    UIEnemyName::GetStaticType,
    UIEnemyHP::GetStaticType,
    UIMessage::GetStaticType,
    UIStatusIcon::GetStaticType,
    UIAudience::GetStaticType,
    UIBreakSlot::GetStaticType,
    UIStarPoint::GetStaticType,
    UIResultStarPoint::GetStaticType,
    UILevelUp::GetStaticType,
    UIMonosiriView::GetStaticType,
    UIElementAP::GetStaticType,
    UIHelpAC::GetStaticType,
    UIACEffect::GetStaticType,
    UIAcrobat::GetStaticType,
    UIKeyAssign::GetStaticType,
    UIArena::GetStaticType,
    UIAudienceAttack::GetStaticType,
    UIAC::GetStaticType,
    UIDamage::GetStaticType,
    UITimingA::GetStaticType,
    UIMonosiriTarget::GetStaticType,
    UIGaugeTiming::GetStaticType,
    UIShotTarget::GetStaticType,
    UIAirGauge::GetStaticType,
    UIPowerGauge::GetStaticType,
    UIShot::GetStaticType,
    UIPendulumCraneTiming::GetStaticType,
    UIPowerGaugeLv2::GetStaticType,
    UIScissor::GetStaticType,
    UIRepeatDly::GetStaticType,
    UIRepeatDlyLv::GetStaticType,
    UIGaugeTiming2::GetStaticType,
    UIBakugame::GetStaticType,
    UIMuki::GetStaticType,
    UIButtonDown::GetStaticType,
    UIKeepLeft::GetStaticType,
    UISignalTiming::GetStaticType,
    UIZubastar::GetStaticType,
    UIDeka::GetStaticType,
    UISuki::GetStaticType,
    UICaption::GetStaticType,
};

/** Nothing calls this. */
// FAKE: a second file that constructs the model handle, so that the displays reach its vtable as from another
// file, as in the original (there it lies with the field's map objects).
__attribute__((used)) static void ConstructModelHandle(void* handle) {
    new (handle) gfx::Handle<base::Model>();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld

/** The type of a model handle. */
// FAKE: no caller: a second copy of the function's static, so that the one in mobj.cpp is reached as from another
// file, as in the original.
__attribute__((visibility("hidden"))) const void* GetModelHandleTypeInfo() {
    return gfx::Handle<wld::base::Model>::getRuntimeTypeInfoStatic();
}
