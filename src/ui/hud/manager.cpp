// The HUD manager's unit (0x71006a1c94 onward, inside the code the unit list calls
// wld/btl/ui/ui_layer): the base of the HUD items and the HUD manager.

#include "ui/manager.h"

#include <functional>

#include <cstring>

#include "as/handle.h"
#include "as/string.h"
#include "fs/gfx_file.h"
#include "fs/manager.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "sys/proc/proc.h"
#include "ui/hud/item.h"
#include "ui/hud/win_model.h"
#include "ui/layer.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace sys {
// Sets or clears system flag `flag` (0x71003298a0).
void SetSystemFlag(u32 flag, bool on);
}  // namespace sys

namespace ui {
namespace hud {

s32 Item::isBusy() { return 0; }

void Item::draw() {}

Item::~Item() {}

bool Item::prepare() { return true; }

// 0x71006a1cfc
Manager::Manager() {
    sys::proc::g_Manager->CreateMethodChild("hud->main", 0x20, &Manager::main, this);
}

Layer* Manager::addBind(const char* name) {
    m_Binds[name] = new Layer();
    Layer* layer = m_Binds[name];
    layer->setOnLoaded([layer]() { layer->refresh(); });
    return m_Binds[name];
}

Layer* Manager::findBind(const char* name) {
    std::map<std::string, Layer*>::iterator it = m_Binds.find(name);
    return it == m_Binds.end() ? nullptr : it->second;
}

void Manager::removeBind(const char* name) {
    if (m_Binds.find(name) == m_Binds.end()) {
        return;
    }
    m_Binds[name]->finalize();
    m_Binds.erase(name);
}

void Manager::clearBinds() {
    for (std::pair<const std::string, Layer*>& bind : m_Binds) {
        bind.second->finalize();
        delete bind.second;
    }
    m_Binds.clear();
}

// 0x71006a1e90
void Manager::main() {
    // TODO: 780 bytes not drafted: while Mario stands still the status bar's timer m_StatusTimer
    // counts down (180 frames after a move), and m_MapChangeTimer counts down from 120 after a
    // map change (m_MapId); then, once every item is prepared, runs each item's update and
    // deletes the items that ask for it.
    for (ItemList::iterator it = m_Items.begin(); it != m_Items.end(); ++it) {
        it->update();
    }
}

// 0x71006a219c
void Manager::reset() {
    while (!m_Items.empty()) {
        Item& item = m_Items.front();
        m_Items.pop_front();
        delete &item;
    }
    m_ItemsPrepared = false;
    m_Balloon = nullptr;
    m_Caption = nullptr;
    m_Explain = nullptr;
    m_UseItem = nullptr;
    m_Timer = nullptr;
    m_KpaUI = nullptr;
    m_Status = nullptr;
    m_Skip = nullptr;
    m_SelectWindow = nullptr;
    m_Keyboard = nullptr;
    m_TouRanking = nullptr;
    m_MailNotice = nullptr;
    // TODO: then sends the renderer an event (gfx::Renderer::sendEvent) and releases the files.
    releaseFiles();
}

// 0x71006a2300
void Manager::releaseFiles() {
    for (s32 i = 0; i < 2; i++) {
        for (fs::File* file : m_FileLists[i]) {
            fs::g_Manager->release(file);
        }
        m_FileLists[i].clear();
    }
    for (s32 i = 0; i < 3; i++) {
        if (m_Files[i] != nullptr) {
            fs::g_Manager->release(m_Files[i]);
            m_Files[i] = nullptr;
        }
    }
}

// 0x71006a2444
void Manager::loadIconFile(u32 index) {
    // TODO: 216 bytes not drafted: the path of icon archive `index` (below 10; the table of names
    // is not read) is opened as a BntxFile and kept in m_FileLists[0].
    std::string path;
    if (index < 10) {
        path.assign("");
    }
    if (!path.empty()) {
        m_FileLists[0].push_back(fs::g_Manager->open<fs::BntxFile>(path.c_str(), nullptr));
    }
}

// 0x71006a251c
void Manager::setIconTexture(void* model, const char* material, const char* sampler, const char* texture) {
    // TODO: 548 bytes not drafted: finds `texture` in the icon archive (m_Files[0]) and sets it on
    // the sampler `sampler` of the material `material` of `model`.
}

// 0x71006a2740
void Manager::setIconTexture(void* model, const char* sampler, const char* texture) {
    // TODO: 552 bytes not drafted: as above, for every material of `model`.
}

// 0x71006a2968
void* Manager::findTexture(void* file, const char* name) {
    // TODO: 288 bytes not drafted: looks `name` up in the texture dictionary of `file`.
    return nullptr;
}

// 0x71006a2a88
void Manager::bindTexture(void* file, const char* material, const char* sampler, void* model) {
    // TODO: 528 bytes not drafted.
}

// 0x71006a2c98
const char* Manager::getIconTextureName(const char* icon, bool large) {
    const char* name = icon;
    if (large && strcmp(icon, "ICON_ID_EVENT_ENGAEDGE_RING_S") == 0) {
        name = "ICON_ID_EVENT_ENGAEDGE_RING";
    }
    // TODO: the icon's index (0x710096db60) picks the name in the texture dictionary of the icon
    // archive (m_Files[0]); the dictionary is not mapped.
    return name;
}

// 0x71006a2d08
void Manager::loadFiles() {
    // TODO: 1876 bytes not drafted: opens contents:/ui/icon/icon.bntx and monosiri.bntx into
    // m_Files and contents:/ui/cmn/Info_Access.bfres for the balloon, and creates the items.
}

// The page the pause menu opens on and the request to open it (0x710255ad80; read by the menu's
// frame, winMain). Hidden: main reaches it directly.
struct MenuOpenRequest {
    s32 page;     // MENU_PAGE_*
    s32 request;  // 1: open
};
extern __attribute__((visibility("hidden"))) MenuOpenRequest g_MenuOpenRequest;
// The item the item page opens on (0x710255b088).
extern __attribute__((visibility("hidden"))) std::string g_MenuOpenItem;

// The pause menu's pages, as the open functions request them.
const s32 MENU_PAGE_PARTY = 1;
const s32 MENU_PAGE_ITEM = 2;
const s32 MENU_PAGE_BADGE = 3;
const s32 MENU_PAGE_JOURNAL = 4;

// Asks for the pause menu on `page` and stops Mario for it ("Menu"); false when the menu cannot
// open now or there is no Mario.
static bool RequestMenu(s32 page) {
    if (!winCanOpen()) {
        return false;
    }
    g_MenuOpenRequest.page = page;
    g_MenuOpenRequest.request = 1;
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario == nullptr) {
        return false;
    }
    sys::SetSystemFlag(0x10, true);
    return mario->m_StopWait->requestStop(mario, "Menu", as::ContextHandle(), true, true, 0x400, true, true, true,
                                          false);
}

// 0x71006a345c
bool Manager::openMenu(s32 page) {
    return RequestMenu(page);
}

// 0x71006a3514
// The party page, when a partner has joined and is not away.
bool OpenPartyMenu() {
    s32 count = 0;
    for (s32 i = 1; i < pouch::PARTY_COUNT; i++) {
        const pouch::PouchParty& party = pouch::g_PouchData->party[i];
        if (party.joined) {
            count += !party.away;
        }
    }
    if (count == 0) {
        return false;
    }
    return RequestMenu(MENU_PAGE_PARTY);
}

// 0x71006a3674
bool OpenItemMenu() {
    return RequestMenu(MENU_PAGE_ITEM);
}

// 0x71006a372c
// The item page on the item `item`.
bool Manager::openItemMenu(const as::string& item) {
    g_MenuOpenItem = item.c_str();
    return RequestMenu(MENU_PAGE_ITEM);
}

// 0x71006a37f0
// The badge page, once the story has passed STG0_17 and Mario has a badge.
bool OpenBadgeMenu() {
    // FIXME: the story test calls pouch::GswEvent::CompareNo (0x71006593fc); the object it is
    // called on is not identified (Ghidra shows the text as both arguments).
    as::string stage("STG0_17");
    if (reinterpret_cast<const pouch::GswEvent*>(stage.c_str())->CompareNo(stage.c_str()) >= 2) {
        s32 count = 0;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (pouch::g_PouchData->haveBadges[i] != pouch::ITEM_NULL) {
                count++;
            }
        }
        if (count < 1) {
            return false;
        }
    }
    return RequestMenu(MENU_PAGE_BADGE);
}

// 0x71006a3998
bool OpenJournalMenu() {
    return RequestMenu(MENU_PAGE_JOURNAL);
}

}  // namespace hud
}  // namespace ui
