// The type nodes of the battle UI classes that the btl::ui natives cast to.

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// FAKE: a second module that refers to the nodes, so that the natives reach them through the GOT
// as in main.
__attribute__((used)) static const UIType* (*const s_StaticTypes[])() = {
    UIBase::GetStaticType,
    UIModel::GetStaticType,
    UILayer::GetStaticType,
    UIScript::GetStaticType,
};

}  // namespace ui
}  // namespace btl
}  // namespace wld
