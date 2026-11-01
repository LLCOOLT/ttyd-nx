#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace player {

void Player::setDisableJump(bool disable) {
    m_DisableJump = disable;
}

void Player::setDisableMoveStickX(bool disable) {
    m_DisableMoveStickX = disable;
}

void Player::setDisableMoveStickY(bool disable) {
    m_DisableMoveStickY = disable;
}

void Player::setDisableAccess(bool disable) {
    m_DisableAccess = disable;
}

void Player::setDisableWalk(bool disable) {
    m_DisableWalk = disable;
}

void Player::setDisableHammer(bool disable) {
    m_DisableHammer = disable;
}

void Player::setDisableMenuForParty(bool disable) {
    m_DisableMenuForParty = disable;
}

void Player::setForceEnableHelp(bool enabled) {
    m_ForceEnableHelp = enabled;
}

void Player::setMenuStopSE(bool enabled) {
    m_MenuStopSE = enabled;
}

void Player::setShortcutStopSE(bool enabled) {
    m_ShortcutStopSE = enabled;
}

void Player::setDisableCallParty(bool disable) {
    m_DisableCallParty = disable;
}

void Player::setDisableSysAnime(bool disable) {
    m_DisableSysAnime = disable;
}

void Player::setUsePushAnime(bool pushanime) {
    m_UsePushAnime = pushanime;
}

bool Player::isDisableMoveStickX() const {
    return m_DisableMoveStickX || m_DisableMoveStickXSys;
}

bool Player::isDisableMoveStickY() const {
    return m_DisableMoveStickY || m_DisableMoveStickYSys;
}

bool Player::isStar() const {
    return m_Star || m_StarRequest;
}

void Player::setDisableMenu(bool disable, bool withShortcut) {
    m_DisableMenu = disable;
    if (withShortcut) {
        m_DisableShortcut = disable;
    }
}

void Player::setDisableMoveX(bool negative, bool positive) {
    m_DisableMoveX[0] = negative;
    m_DisableMoveX[1] = positive;
}

}  // namespace player
}  // namespace fld
}  // namespace wld
