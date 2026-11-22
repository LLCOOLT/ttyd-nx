// The HUD's notifications (0x71006b00fc onward, inside the code the unit list calls
// wld/btl/ui/ui_layer).

#include "ui/hud/notification.h"

namespace ui {
namespace hud {

void NotificationNews::close() {
    m_Layer.playAnim("Get_Out", 0, false, false, false);
    m_State = NEWS_STATE_CLOSING;
}

}  // namespace hud
}  // namespace ui
