// The HUD manager's unit (0x71006a1c94 onward, inside the code the unit list calls
// wld/btl/ui/ui_layer): the base of the HUD items and the HUD manager.

#include "ui/manager.h"

#include <functional>

#include <algorithm>
#include <cstring>

#include "as/handle.h"
#include "as/string.h"
#include "fs/file.h"
#include "fs/gfx_file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "gfx/manager.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/gfx/gfx_Texture.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "sys/proc/proc.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "ui/hud/balloon.h"
#include "ui/hud/item.h"
#include "ui/hud/win_model.h"
#include "ui/layer.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace sys {
// Sets or clears system flag `flag` (0x71003298a0).
void SetSystemFlag(u32 flag, bool on);
}  // namespace sys

namespace ui {
namespace hud {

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

// Whether a button of the field (0x7bc0f) is held or a stick is tilted (inline in main).
static inline bool IsPlayerInput() {
    return (hid::g_Manager->m_PadHold & 0x7bc0f) != 0 || vgetq_lane_f32(hid::g_Manager->m_Sticks, 0) != 0.0f ||
           vgetq_lane_f32(hid::g_Manager->m_Sticks, 1) != 0.0f || vgetq_lane_f32(hid::g_Manager->m_Sticks, 2) != 0.0f;
}

// Stopped and restarting (inline in main).
static inline bool IsRestarting(const wld::fld::player::StopWait* stopWait) {
    bool stopped = stopWait->stopped;
    bool restarting = stopWait->restarting;
    return !stopped || restarting;
}

// Whether Mario's stop or his talk state keeps the status bar from counting down (inline in
// main).
static inline bool IsStatusHold(wld::fld::player::Player* mario) {
    wld::fld::player::State* state = mario->m_StateManager->m_Current;
    if (!mario->m_StopWait->isStop() && (state == nullptr || state->m_Id != 0xb)) {
        return false;
    }
    if (mario->m_SystemCtrl->type == 6 || (mario->m_StopWait->flags & 0x200)) {
        return false;
    }
    if (mario->m_SystemCtrl->type != 0 && mario->m_StopWait->priority >= 200) {
        return false;
    }
    return mario->m_StopWait->priority != 200;
}

// 0x71006a1e90
void Manager::main() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario != nullptr && m_StatusAuto) {
        if (IsPlayerInput()) {
            if (IsRestarting(mario->m_StopWait.get())) {
                m_StatusTimer = 0;
            }
        }
        if (m_MapId != pouch::g_PouchData->coin) {
            m_MapId = pouch::g_PouchData->coin;
            pad_fe = false;
            m_MapChangeTimer = 120;
        }
        if (m_MapChangeTimer != 0) {
            s32 step = static_cast<s32>(sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate);
            m_MapChangeTimer = std::max(0, m_MapChangeTimer - step);
        }
        if (!(sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU)) {
            bool stopped = mario->m_StopWait->isStop();
            bool runTimer = !IsStatusHold(mario);
            if (runTimer) {
                // The input test first and written out: main tests the sticks as "not all zero" without
                // branches and joins that with the stop flag (an inline helper returning it does not).
                const auto& sticks = hid::g_Manager->m_Sticks;
                if (((hid::g_Manager->m_PadHold & 0x7bc0f) != 0 ||
                     !(vgetq_lane_f32(sticks, 0) == 0.0f && vgetq_lane_f32(sticks, 1) == 0.0f &&
                       vgetq_lane_f32(sticks, 2) == 0.0f)) &&
                    !stopped) {
                    m_StatusTimer = 180;
                }
                if (m_StatusTimer != 0) {
                    s32 step = static_cast<s32>(sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate);
                    m_StatusTimer = std::max(0, m_StatusTimer - step);
                }
            }
        }
    }
    if (!m_ItemsPrepared) {
        bool ready = true;
        for (fs::File* file : m_FileLists[0]) {
            if (!file->isFlag(fs::File::FLAG_READY)) {
                ready = false;
                break;
            }
        }
        if (ready && m_Files[0] != nullptr && !m_Files[0]->isFlag(fs::File::FLAG_READY)) {
            ready = false;
        }
        if (ready && m_Files[1] != nullptr && !m_Files[1]->isFlag(fs::File::FLAG_READY)) {
            ready = false;
        }
        if (ready) {
            for (ItemList::iterator it = m_Items.begin(); it != m_Items.end(); ++it) {
                if (!it->prepare()) {
                    ready = false;
                    break;
                }
            }
        }
        if (ready) {
            m_ItemsPrepared = true;
        }
    }
    for (ItemList::iterator it = m_Items.begin(); it != m_Items.end(); ++it) {
        it->update();
    }
    for (ItemList::iterator it = m_Items.begin(); it != m_Items.end();) {
        Item& item = *it;
        ++it;
        if (item.m_Destroy && item.IsLinked()) {
            item.m_Manager->m_Items.erase(item);
            delete &item;
        }
    }
}

// FAKE: the event is built field by field in a function of its own: main clears its start only
// after the renderer is loaded.
static gfx::SceneDrawEvent makeResetSceneDrawEvent(s32 arg) {
    gfx::SceneDrawEvent ev;
    ev.m_Width = 0.0f;
    ev.m_Height = 0.0f;
    ev.m_Param0 = 0.0f;
    ev.m_Param1 = 0.0f;
    ev.m_Param2 = 0.0f;
    ev.m_Param3 = 0.0f;
    ev.pad_18[0] = 0;
    ev.pad_18[1] = 0;
    ev.m_Arg = arg;
    return ev;
}

// 0x71006a219c
void Manager::reset() {
    while (!m_Items.empty()) {
        Item& item = m_Items.back();
        if (item.IsLinked()) {
            m_Items.erase(item);
            delete &item;
        }
    }
    m_Balloon = nullptr;
    m_MonosiriBalloon = nullptr;
    m_Caption = nullptr;
    m_Telop = nullptr;
    m_Explain = nullptr;
    m_UseItem = nullptr;
    m_PuniCounter = nullptr;
    m_Timer = nullptr;
    m_KpaUI = nullptr;
    m_Status = nullptr;
    m_Skip = nullptr;
    m_SelectWindow = nullptr;
    pad_d0 = 0;
    m_MailNotice = nullptr;
    pad_e0 = 0;
    m_ItemsPrepared = false;
    pad_ec = 0;
    releaseFiles();

    wld::GfxObj* gfx = g_Wld->m_GfxObj;
    gfx::g_Manager->m_Renderer->sendEvent(0xe, &static_cast<const gfx::SceneDrawEvent&>(makeResetSceneDrawEvent(1)));
    gfx->m_Scenes[0].m_Scene2dEarly->setHiddenByScript(gfx->m_SceneIndex);
    gfx->m_Scenes[1].m_Scene2dEarly->setHiddenByScript(gfx->m_SceneIndex ^ 1);
}

// 0x71006a2300
void Manager::releaseFiles() {
    for (s32 i = 0; i < 3; i++) {
        if (m_Files[i] != nullptr) {
            m_Files[i]->m_Manager->release(m_Files[i]);
            m_Files[i] = nullptr;
        }
    }
    for (s32 i = 0; i < 2; i++) {
        for (fs::File* file : m_FileLists[i]) {
            file->m_Manager->release(file);
        }
        m_FileLists[i].clear();
        m_FileLists[i].shrink_to_fit();
    }
}

// 0x71006a2444
void Manager::loadIconFile(u32 index) {
    // The texture archive of each chapter's gallery page, and the special one (a lookup table of
    // the names at 0x7100edc538, indexed after the range test).
    std::string path;
    switch (index) {
    case 0:
        path.assign("contents:/ui/gallery/stage0.bntx");
        break;
    case 1:
        path.assign("contents:/ui/gallery/stage1.bntx");
        break;
    case 2:
        path.assign("contents:/ui/gallery/stage2.bntx");
        break;
    case 3:
        path.assign("contents:/ui/gallery/stage3.bntx");
        break;
    case 4:
        path.assign("contents:/ui/gallery/stage4.bntx");
        break;
    case 5:
        path.assign("contents:/ui/gallery/stage5.bntx");
        break;
    case 6:
        path.assign("contents:/ui/gallery/stage6.bntx");
        break;
    case 7:
        path.assign("contents:/ui/gallery/stage7.bntx");
        break;
    case 8:
        path.assign("contents:/ui/gallery/stage8.bntx");
        break;
    case 9:
        path.assign("contents:/ui/gallery/special.bntx");
        break;
    default:
        break;
    }
    if (!path.empty()) {
        m_Files[2] = fs::g_Manager->open<fs::BntxFile>(path.c_str(), &fs::g_Memory);
    }
}

// 0x71006a251c
void Manager::setIconTexture(void* model, const char* material, const char* sampler, const char* texture) {
    s32 index = nn::gfx::ResTextureFile::ResCast(m_Files[0]->m_Data.get())->GetTextureDic()->FindIndex(texture);
    if (index == -1) {
        return;
    }
    nn::gfx::ResTexture* tex = nn::gfx::ResTextureFile::ResCast(m_Files[0]->m_Data.get())->GetResTexture(index);
    nn::g3d::TextureRef ref;
    ref.descriptorSlot = tex->GetUserDescriptorSlot();
    ref.pTextureView = tex->GetTextureView();
    nn::g3d::ModelObj* modelObj = static_cast<nn::g3d::ModelObj*>(model);
    for (s32 i = 0; i < modelObj->GetMaterialCount(); i++) {
        nn::g3d::MaterialObj* mat = modelObj->GetMaterial(i);
        const nn::g3d::ResMaterial* resMat = mat->GetResource();
        if (std::strcmp(resMat->GetName(), material) == 0) {
            for (s32 j = 0; j < resMat->GetTextureCount(); j++) {
                if (std::strcmp(resMat->GetTextureName(j), sampler) == 0) {
                    mat->SetTexture(j, ref);
                    return;
                }
            }
        }
    }
}

// 0x71006a2740
void Manager::setIconTexture(void* model, const char* sampler, const char* texture) {
    s32 index = nn::gfx::ResTextureFile::ResCast(m_Files[0]->m_Data.get())->GetTextureDic()->FindIndex(texture);
    if (index == -1) {
        return;
    }
    nn::gfx::ResTexture* tex = nn::gfx::ResTextureFile::ResCast(m_Files[0]->m_Data.get())->GetResTexture(index);
    nn::g3d::TextureRef ref;
    ref.descriptorSlot = tex->GetUserDescriptorSlot();
    ref.pTextureView = tex->GetTextureView();
    nn::g3d::ModelObj* modelObj = static_cast<nn::g3d::ModelObj*>(model);
    s32 matCount = modelObj->GetMaterialCount();
    for (s32 i = 0; i < matCount; i++) {
        nn::g3d::MaterialObj* mat = modelObj->GetMaterial(i);
        s32 texCount = mat->GetResource()->GetTextureCount();
        for (s32 j = 0; j < texCount; j++) {
            if (std::strcmp(mat->GetResource()->GetTextureName(j), sampler) == 0) {
                mat->SetTexture(j, ref);
            }
        }
    }
}

// 0x71006a2968
void* Manager::findTexture(void* file, const char* name) {
    nn::gfx::ResTextureFile* texFile = static_cast<nn::gfx::ResTextureFile*>(file);
    s32 index = texFile->GetTextureDic()->FindIndex(name);
    if (index == -1) {
        return nullptr;
    }
    nn::gfx::ResTexture* tex = texFile->GetResTexture(index);
    return tex != nullptr ? const_cast<nn::gfx::TextureInfo*>(&tex->GetTextureInfo()) : nullptr;
}

// 0x71006a2a88
void Manager::bindTexture(void* model, const char* sampler, const char* texture, void* file) {
    nn::gfx::ResTextureFile* texFile = static_cast<nn::gfx::ResTextureFile*>(file);
    s32 index = texFile->GetTextureDic()->FindIndex(texture);
    if (index == -1) {
        return;
    }
    nn::gfx::ResTexture* tex = texFile->GetResTexture(index);
    nn::g3d::TextureRef ref;
    ref.descriptorSlot = tex->GetUserDescriptorSlot();
    ref.pTextureView = tex->GetTextureView();
    nn::g3d::ModelObj* modelObj = static_cast<nn::g3d::ModelObj*>(model);
    s32 matCount = modelObj->GetMaterialCount();
    for (s32 i = 0; i < matCount; i++) {
        nn::g3d::MaterialObj* mat = modelObj->GetMaterial(i);
        s32 texCount = mat->GetResource()->GetTextureCount();
        for (s32 j = 0; j < texCount; j++) {
            if (std::strcmp(mat->GetResource()->GetTextureName(j), sampler) == 0) {
                mat->SetTexture(j, ref);
            }
        }
    }
}

// 0x71006a2c98
const char* Manager::getIconTextureName(const char* icon, bool large) {
    const char* name = icon;
    if (large && strcmp(icon, "ICON_ID_EVENT_ENGAEDGE_RING_S") == 0) {
        name = "ICON_ID_EVENT_ENGAEDGE_RING";
    }
    s32 index = IconGetIndex(name, false);
    nn::gfx::ResTextureFile* file = nn::gfx::ResTextureFile::ResCast(m_Files[0]->m_Data.get());
    return file->GetTextureName(index);
}

// 0x71006a2d08
void Manager::loadFiles() {
    m_Files[0] = fs::g_Manager->open<fs::BntxFile>("contents:/ui/icon/icon.bntx", &fs::g_Memory);
    m_Files[1] = fs::g_Manager->open<fs::BntxFile>("contents:/ui/icon/monosiri.bntx", &fs::g_Memory);
    m_StatusAuto = true;
    pad_fc[0] = 0;
    pad_fc[1] = 0;
    if (m_Balloon == nullptr) {
        Balloon* item = new Balloon(this);
        m_Items.push_back(*item);
        m_Balloon = item;
    }
    if (m_MonosiriBalloon == nullptr) {
        MonosiriBalloon* item = new MonosiriBalloon(this);
        m_Items.push_back(*item);
        m_MonosiriBalloon = item;
    }
    if (m_Caption == nullptr) {
        Caption* item = new Caption(this);
        m_Items.push_back(*item);
        m_Caption = item;
    }
    if (m_Telop == nullptr) {
        Telop* item = new Telop(this);
        m_Items.push_back(*item);
        m_Telop = item;
    }
    if (m_Explain == nullptr) {
        Explain* item = new Explain(this);
        m_Items.push_back(*item);
        m_Explain = item;
    }
    if (m_UseItem == nullptr) {
        UseItem* item = new UseItem(this);
        m_Items.push_back(*item);
        m_UseItem = item;
    }
    if (m_PuniCounter == nullptr) {
        PuniCounter* item = new PuniCounter(this);
        m_Items.push_back(*item);
        m_PuniCounter = item;
    }
    if (m_Timer == nullptr) {
        Timer* item = new Timer(this);
        m_Items.push_back(*item);
        m_Timer = item;
    }
    if (m_KpaUI == nullptr) {
        KpaUI* item = new KpaUI(this);
        m_Items.push_back(*item);
        m_KpaUI = item;
    }
    if (m_Status == nullptr) {
        Status* item = new Status(this);
        m_Items.push_back(*item);
        m_Status = item;
    }
    if (m_Skip == nullptr) {
        Skip* item = new Skip(this);
        m_Items.push_back(*item);
        m_Skip = item;
    }
    if (m_SelectWindow == nullptr) {
        SelectWindow* item = new SelectWindow(this);
        m_Items.push_back(*item);
        m_SelectWindow = item;
    }
    if (pad_d0 == 0) {
        PartySelect* item = new PartySelect(this);
        m_Items.push_back(*item);
        pad_d0 = reinterpret_cast<u64>(item);
    }
    if (m_MailNotice == nullptr) {
        Incoming* item = new Incoming(this);
        m_Items.push_back(*item);
        m_MailNotice = item;
    }
}

// The page the pause menu opens on and the request to open it (0x710255ad80; read by the menu's
// frame, winMain). Hidden: main reaches it directly.
struct MenuOpenRequest {
    s32 page;      // MENU_PAGE_*
    bool request;  // true: open
};
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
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
    g_MenuOpenRequest.request = true;
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario == nullptr) {
        return false;
    }
    sys::SetSystemFlag(0x10, true);
    return mario->m_StopWait->requestStop(mario, "Menu", as::ContextHandle(), true, true, 0x400, true, true, true,
                                          true);
}

// 0x71006a345c
void Manager::openMenu(s32 page) {
    RequestMenu(page);
}

// 0x71006a3514
// The party page, when a partner has joined and is not away.
void Manager::openPartyMenu() {
    if (pouch::g_PouchData->getPartyCount() > 0) {
        RequestMenu(MENU_PAGE_PARTY);
    }
}

// 0x71006a3674
void Manager::openItemMenu() {
    RequestMenu(MENU_PAGE_ITEM);
}

// 0x71006a372c
// The item page on the item `item`.
void Manager::openItemMenu(const as::string& item) {
    g_MenuOpenItem = reinterpret_cast<const std::string&>(item);
    RequestMenu(MENU_PAGE_ITEM);
}

// 0x71006a37f0
// The badge page, once the story has passed STG0_17 and Mario has a badge.
void Manager::openBadgeMenu() {
    // FIXME: the story test calls pouch::GswEvent::CompareNo (0x71006593fc); main passes no
    // GswEvent object.
    const pouch::GswEvent* gsw;
    if (static_cast<u32>(gsw->CompareNo(as::string("STG0_17").c_str())) < 2 ||
        pouch::g_PouchData->getHaveBadgeCount() > 0) {
        RequestMenu(MENU_PAGE_BADGE);
    }
}

// 0x71006a3998
void Manager::openJournalMenu() {
    RequestMenu(MENU_PAGE_JOURNAL);
}

}  // namespace hud
}  // namespace ui
