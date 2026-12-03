#pragma once

// The battle UI object the Manager keeps while no menu is open (RTTI wld::btl::ui::UINone,
// vtable 0x7100ee27e0): a UIBase with nothing of its own.

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UINone : public UIBase {
public:
    using UIBase::UIBase;
    ~UINone() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }
};

}  // namespace ui
}  // namespace btl
}  // namespace wld
