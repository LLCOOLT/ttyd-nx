// wld::fld::npc::Npc: the setters the npc natives call (inlined into them at link time).

#include "wld/fld/npc/npc.h"

namespace wld {
namespace fld {
namespace npc {

void Npc::setEnemyItem(bool set) {
    m_IsEnemyItem = set;
}

void Npc::setDeleteOnEscaped(bool isDelete) {
    m_DeleteOnEscaped = isDelete;
}

void Npc::setDeleteOnDefeat(bool isDelete) {
    m_DeleteOnDefeat = isDelete;
}

void Npc::setNoAttentionTalking(bool noAttention) {
    m_NoAttentionTalking = noAttention;
}

void Npc::setDisableEventWait(bool disable) {
    m_DisableEventWait = disable;
}

void Npc::setUrouroMoving(bool flg) {
    m_UrouroMoving = flg;
}

void Npc::setTraceProwlEnd(bool inProwlEnd) {
    m_TraceProwlContinue = !inProwlEnd;
}

}  // namespace npc
}  // namespace fld
}  // namespace wld
