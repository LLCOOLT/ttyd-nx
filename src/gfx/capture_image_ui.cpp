// gfx::CaptureImageUI.

#include "gfx/element.h"
#include "gfx/script_targets.h"

namespace gfx {

static_assert(offsetof(CaptureImageUI, m_Scene) == 0x630, "");

CaptureImageUI::~CaptureImageUI() {
    m_Finalizer.finalize();
}

void CaptureImageUI::calc() {
    ScreenSpaceObj::calc();
}

// Incomplete: only the element query is written; the drawing into the "CaptureImage" target is
// not decompiled yet, so the function stays U.
void CaptureImageUI::draw(CommandBuffer& buffer) {
    m_Scene->m_ElementManager->pickup(
        [](const element::Element* e) { return (e->m_CollectType & 0x80) != 0; }, 1);
}

}  // namespace gfx
