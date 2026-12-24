// The HUD manager and the base of the HUD items.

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
#include "wld/gfx_obj_event.h"
#include "wld/manager.h"

namespace sys {
/** Sets or clears system flag `flag`. */
void SetSystemFlag(u32 flag, bool on);
}  // namespace sys

namespace ui {
namespace hud {

Manager::Manager() {
    sys::proc::g_Manager->CreateMethodChild("hud->main", 0x20, &Manager::main, this);
}

/** A layer the manager keeps under `name`, created on first use. */
Layer* Manager::addBind(const char* name) {
    m_Binds[name] = new Layer();
    Layer* layer = m_Binds[name];
    layer->setOnLoaded([layer]() { layer->hide(); });
    return m_Binds[name];
}

/** The layer kept under `name`, or null. */
Layer* Manager::findBind(const char* name) {
    std::map<std::string, Layer*>::iterator it = m_Binds.find(name);
    return it == m_Binds.end() ? nullptr : it->second;
}

/** Releases the layer kept under `name` and forgets it. */
void Manager::removeBind(const char* name) {
    if (m_Binds.find(name) == m_Binds.end()) {
        return;
    }
    m_Binds[name]->finalize();
    m_Binds.erase(name);
}

/** Releases and deletes every layer. */
void Manager::clearBinds() {
    for (std::pair<const std::string, Layer*>& bind : m_Binds) {
        bind.second->finalize();
        delete bind.second;
    }
    m_Binds.clear();
}

/** The buttons that count as input: all but the stick buttons, plus, minus and the touch pad. */
const u32 PLAYER_INPUT_KEYS = hid::PAD_A | hid::PAD_B | hid::PAD_X | hid::PAD_Y | hid::PAD_ZL | hid::PAD_ZR |
                              hid::PAD_L | hid::PAD_R | hid::PAD_UP | hid::PAD_DOWN | hid::PAD_LEFT | hid::PAD_RIGHT;

/** Whether one of PLAYER_INPUT_KEYS is held or a stick is tilted. */
static inline bool IsPlayerInput() {
    return (hid::g_Manager->m_PadHold & PLAYER_INPUT_KEYS) != 0 || vgetq_lane_f32(hid::g_Manager->m_Sticks, 0) != 0.0f ||
           vgetq_lane_f32(hid::g_Manager->m_Sticks, 1) != 0.0f || vgetq_lane_f32(hid::g_Manager->m_Sticks, 2) != 0.0f;
}

/** Whether Mario is not stopped, or is about to go on. */
static inline bool IsRestarting(const wld::fld::player::StopWait* stopWait) {
    bool stopped = stopWait->stopped;
    bool restarting = stopWait->restarting;
    return !stopped || restarting;
}

/** Whether Mario's stop or his talk state keeps the status bar from counting down. */
static inline bool IsStatusHold(wld::fld::player::Player* mario) {
    wld::fld::player::State* state = mario->m_StateManager->m_Current;
    if (!mario->m_StopWait->isStop() && (state == nullptr || state->m_Id != wld::fld::player::STATE_STOP)) {
        return false;
    }
    if (mario->m_SystemCtrl->type == wld::fld::player::SYSTEM_CTRL_DAMAGE ||
        (mario->m_StopWait->flags & wld::fld::player::STOP_WAIT_NO_INTERRUPT)) {
        return false;
    }
    if (mario->m_SystemCtrl->type != wld::fld::player::SYSTEM_CTRL_NONE && mario->m_StopWait->priority >= 200) {
        return false;
    }
    return mario->m_StopWait->priority != 200;
}

/** One frame of the HUD: the status bar's timers, then the items. */
void Manager::main() {
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario != nullptr && m_StatusAuto) {
        if (IsPlayerInput()) {
            if (IsRestarting(mario->m_StopWait.get())) {
                m_StatusTimer = 0;
            }
        }
        if (m_CoinSeen != pouch::g_PouchData->coin) {
            m_CoinSeen = pouch::g_PouchData->coin;
            pad_fe = false;
            m_CoinTimer = 120;
        }
        if (m_CoinTimer != 0) {
            s32 step = static_cast<s32>(sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate);
            m_CoinTimer = std::max(0, m_CoinTimer - step);
        }
        if (!(sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU)) {
            bool stopped = mario->m_StopWait->isStop();
            bool runTimer = !IsStatusHold(mario);
            if (runTimer) {
                // IsPlayerInput written out, as in the original.
                const auto& sticks = hid::g_Manager->m_Sticks;
                if (((hid::g_Manager->m_PadHold & PLAYER_INPUT_KEYS) != 0 ||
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

/** A draw event that sets everything back to 0, with the argument `arg`. */
// FAKE: the event is built field by field in a function of its own: the original clears it only after the renderer
// is loaded.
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
    ev.m_ParamCount = arg;
    return ev;
}

/** Deletes the items and forgets the item pointers. */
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
    m_PartySelect = nullptr;
    m_MailNotice = nullptr;
    m_SaveEffect = nullptr;
    m_ItemsPrepared = false;
    pad_ec = 0;
    releaseFiles();

    wld::GfxObj* gfx = g_Wld->m_GfxObj;
    gfx::g_Manager->m_Renderer->sendEvent(gfx::Renderer::EVENT_BLUR,
                                          &static_cast<const gfx::SceneDrawEvent&>(makeResetSceneDrawEvent(1)));
    gfx->m_Scenes[0].m_Scene2dEarly->setHiddenByScript(gfx->m_SceneIndex);
    gfx->m_Scenes[1].m_Scene2dEarly->setHiddenByScript(gfx->m_SceneIndex ^ 1);
}

/** Releases the files of m_FileLists and m_Files. */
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

/** Opens the pictures of gallery page `index`: the prologue and chapters 1 to 8, then the special page. */
void Manager::loadIconFile(u32 index) {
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

/** Gives the material `material` of `model` the icon `texture` for its samplers called `sampler`. */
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

/** Gives every material of `model` the icon `texture` for its samplers called `sampler`. */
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

/** The texture called `name` of `file`, or null. */
void* Manager::findTexture(void* file, const char* name) {
    nn::gfx::ResTextureFile* texFile = static_cast<nn::gfx::ResTextureFile*>(file);
    s32 index = texFile->GetTextureDic()->FindIndex(name);
    if (index == -1) {
        return nullptr;
    }
    nn::gfx::ResTexture* tex = texFile->GetResTexture(index);
    return tex != nullptr ? const_cast<nn::gfx::TextureInfo*>(&tex->GetTextureInfo()) : nullptr;
}

/** Gives every material of `model` the texture `texture` of `file` for its samplers called `sampler`. */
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

/**
 * The name of the texture of icon `icon` in the icon archive, the large ring for the small one when `large`.
 */
const char* Manager::getIconTextureName(const char* icon, bool large) {
    const char* name = icon;
    if (large && strcmp(icon, "ICON_ID_EVENT_ENGAEDGE_RING_S") == 0) {
        name = "ICON_ID_EVENT_ENGAEDGE_RING";
    }
    s32 index = IconGetIndex(name, false);
    nn::gfx::ResTextureFile* file = nn::gfx::ResTextureFile::ResCast(m_Files[0]->m_Data.get());
    return file->GetTextureName(index);
}

/** Opens the two icon archives and makes the items of the HUD that are always there. */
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
    if (m_PartySelect == nullptr) {
        PartySelect* item = new PartySelect(this);
        m_Items.push_back(*item);
        m_PartySelect = item;
    }
    if (m_MailNotice == nullptr) {
        Incoming* item = new Incoming(this);
        m_Items.push_back(*item);
        m_MailNotice = item;
    }
}

/** The page the pause menu opens on and the request to open it, read by the menu's frame (winMain). */
struct MenuOpenRequest {
    s32 page;      // MENU_PAGE_*
    bool request;  // true: open
};
// Kept (possibly original): hidden visibility, here and below: the original reaches it as from its own file.
extern __attribute__((visibility("hidden"))) MenuOpenRequest g_MenuOpenRequest;
/** The item the item page opens on. */
extern __attribute__((visibility("hidden"))) std::string g_MenuOpenItem;

/** The pause menu's pages, as the open functions request them. */
const s32 MENU_PAGE_PARTY = 1;
const s32 MENU_PAGE_ITEM = 2;
const s32 MENU_PAGE_BADGE = 3;
const s32 MENU_PAGE_JOURNAL = 4;

/**
 * Asks for the pause menu on `page` and stops Mario for it ("Menu"); false when the menu cannot open now or
 * there is no Mario.
 */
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
    sys::SetSystemFlag(sys::SYSTEM_FLAG_MENU, true);
    return mario->m_StopWait->requestStop(mario, "Menu", as::ContextHandle(), true, true, 0x400, true, true, true,
                                          true);
}

/** Opens the pause menu on page `page`. */
void Manager::openMenu(s32 page) {
    RequestMenu(page);
}

/** Opens the pause menu on the party page, when a partner has joined and is not away. */
void Manager::openPartyMenu() {
    if (pouch::g_PouchData->getPartyCount() > 0) {
        RequestMenu(MENU_PAGE_PARTY);
    }
}

/** Opens the pause menu on the item page. */
void Manager::openItemMenu() {
    RequestMenu(MENU_PAGE_ITEM);
}

/** Opens the pause menu on the item page, at the item `item`. */
void Manager::openItemMenu(const as::string& item) {
    g_MenuOpenItem = reinterpret_cast<const std::string&>(item);
    RequestMenu(MENU_PAGE_ITEM);
}

/** Opens the pause menu on the badge page, once the story has passed STG0_17 and Mario has a badge. */
void Manager::openBadgeMenu() {
    // FAKE: not set: CompareNo never reads its object, and the original passes none.
    const pouch::GswEvent* gsw;
    if (static_cast<u32>(gsw->CompareNo(as::string("STG0_17").c_str())) < 2 ||
        pouch::g_PouchData->getHaveBadgeCount() > 0) {
        RequestMenu(MENU_PAGE_BADGE);
    }
}

/** Opens the pause menu on the journal page. */
void Manager::openJournalMenu() {
    RequestMenu(MENU_PAGE_JOURNAL);
}

}  // namespace hud
}  // namespace ui
