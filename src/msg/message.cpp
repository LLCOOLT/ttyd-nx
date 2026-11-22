// msg::Message: the states of a message window and the queries on them.

#include "msg/message.h"

#include <string.h>

namespace msg {

static IconData s_IconData[] = {
    {"black_key", "ICON_ID_EVENT_BLACK_KEY", 10.0f, 40.0f, {}, nullptr, {}},
    {"c_kuri_h", "ICON_ID_C_KURI_H", -10.0f, -20.0f, {}, nullptr, {}},
    {"c_peach", "ICON_ID_C_PEACH", -10.0f, -45.0f, {}, nullptr, {}},
    {"c_puni", "ICON_ID_C_PUNI", -10.0f, 0.0f, {}, nullptr, {}},
    {"c_m_ojo", "ICON_ID_C_M_OJO_WAKA", -20.0f, -30.0f, {}, nullptr, {}},
    {"c_m_waka", "ICON_ID_C_M_OJO_WAKA", -20.0f, -30.0f, {}, nullptr, {}},
    {"star_point", "ICON_ID_C_SP", 0.0f, 10.0f, {}, "SE_EVT_gor_StarPoint_Hint_Icon", {}},
    {"monoshiri_x", "ICON_ID_MONOSHIRI_X", 0.0f, 10.0f, {}, nullptr, {}},
};

const IconData* SearchIconData(const char* name) {
    for (IconData& data : s_IconData) {
        if (strcmp(data.name, name) == 0) {
            return &data;
        }
    }
    return nullptr;
}

void Message::setValue(s32 no, const char* text) { m_Values[no] = Value(text); }

void Message::stateReady() {
    if (m_OpenRequest) {
        m_State = STATE_OPEN;
    } else if (m_CloseRequest) {
        m_State = STATE_FINISH;
    }
}

void Message::statePageDelay() {
    if (m_WaitFrame != 0) {
        m_WaitFrame--;
        return;
    }
    if (m_PageWaitMsec > 0) {
        m_PageTimerMsec = m_PageWaitMsec;
        m_State = STATE_PAGE_TIMER;
        return;
    }
    m_State = STATE_TEXT_END;
}

void Message::stateTextEnd() {}

void Message::stateFinish() {
    if (m_StopOnFinish) {
        m_StopOnFinish = false;
        m_Stopped = true;
    }
}

void Message::stateNextDelay() {
    if (m_WaitFrame == 0) {
        clearIcons();
        m_State = STATE_NEXT_PAGE;
        return;
    }
    m_WaitFrame--;
}

void Message::stateIdle() {}

void Message::stateScrollDelay() {
    if (m_WaitFrame != 0) {
        m_WaitFrame--;
        return;
    }
    m_State = STATE_SCROLL_OUT;
}

bool Message::isEchoOrEnding() const {
    const char* name = m_Style->name;
    return strcmp(name, "Echo") == 0 || strcmp(name, "Ending") == 0;
}

bool Message::isTextEnd() const { return m_State == STATE_TEXT_END; }

bool Message::isPageKeyWait() const {
    if (m_KeyLock > 0) {
        return false;
    }
    return m_State == STATE_PAGE_KEY || m_State == STATE_KEY;
}

bool Message::isKeyWait() const {
    if (m_KeyLock > 0) {
        return false;
    }
    return m_State == STATE_PAGE_KEY || m_State == STATE_KEY || m_State == STATE_NEXT_KEY;
}

bool Message::isNextPageWait() const { return m_State == STATE_NEXT_KEY || m_State == STATE_NEXT_PAGE; }

bool Message::isFinish() const { return m_State == STATE_FINISH; }

bool Message::isSelect() const { return m_State == STATE_SELECT_WAIT || m_State == STATE_SELECT; }

}  // namespace msg
