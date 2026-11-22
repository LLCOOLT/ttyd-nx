// The type nodes of the battle UI classes that the btl::ui natives cast to.

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// FAKE: a second module that refers to the nodes, so that the natives and the getUI
// specializations (ui_layer.cpp) reach them through the GOT as in main.
__attribute__((used)) static const UIType* (*const s_StaticTypes[])() = {
    UIBase::GetStaticType,
    UIModel::GetStaticType,
    UILayer::GetStaticType,
    UIScript::GetStaticType,
    UIRingCommand::GetStaticType,
    UICommandList::GetStaticType,
    UIEnemyName::GetStaticType,
    UIEnemyHP::GetStaticType,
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
    UIGuard::GetStaticType,
    UIAudienceAttack::GetStaticType,
    UIAC::GetStaticType,
    UIDamage::GetStaticType,
};

}  // namespace ui
}  // namespace btl
}  // namespace wld
