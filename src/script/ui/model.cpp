// The script namespaces `ui::model`, `ui::hud` and `ui::kpa`: HUD layouts and the HUD, and the
// layout item the ui::model natives drive (ui::hud::Model).

// FAKE: see StringFind::Search (the item search's hash escapes, so UseItemOpen's done() is no tail call).
#define SND_FND_STRING_FIND_HASH_ESCAPES
#include <algorithm>
#include <cstring>
#include <string>

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "gfx/shapes/text_pane.h"
#include "msg/message.h"
#include "msg/text_writer.h"
#include "nn/gfx/gfx_ResTexture.h"
#include "ui/ui.h"
#include "wld/fld/data/ui_data.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/res.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "math/vector.h"
#include "msg/manager.h"
#include "pouch/pouch.h"
#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/model_component.h"
#include "gfx/util/model.h"
#include "gfx/vat_component.h"
#include "gfx/virtual_render_component.h"
#include "script/game.h"
#include "ui/hud/hud.h"
#include "ui/hud/items.h"
#include "ui/manager.h"
#include "util/color.h"
#include "pouch/switch.h"
#include "wld/btl/data/unit_data.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/data.h"

namespace ui {
namespace hud {

// Script constants (registered by address).
const s32 GOR2EKI = 0;
const s32 EKI2PIK = 1;
const s32 PIK2EKI = 2;
const s32 EKI2GOR = 3;
const s32 Ranperu_NoKey = 0;
const s32 Ranperu_HaveKey = 1;
const s32 Password = 2;
const s32 Ranking = 0;
const s32 Exhibition = 1;
const s32 UseItemResult_None = 0;
const s32 UseItemResult_Decide = 1;
const s32 UseItemResult_Cancel = 2;
const s32 UseItemResult_Menu = 3;

// The numbers the status bar would show now (0x710096c9c0, src/ui/hud_4.cpp).
void GetStatusValues(StatusValues* values);

// The index of icon `name` in the HUD's icon archive (src/ui/hud.cpp).
s32 IconGetIndex(const char* name, bool is3d);

// The scene called `name` of the renderer, or null (as in the HUD's other files).
inline gfx::SceneObj* FindScene(const char* name) {
    std::vector<gfx::Renderer::Entry>& scenes = gfx::g_Manager->m_Renderer->m_Entries;
    std::vector<gfx::Renderer::Entry>::iterator it = std::find_if(
        scenes.begin(), scenes.end(),
        [name](const gfx::Renderer::Entry& s) { return strcmp(s.m_Name, name) == 0; });
    if (it != scenes.end() && it->m_Obj != nullptr) {
        return dynamic_cast<gfx::SceneObj*>(it->m_Obj.get());
    }
    return nullptr;
}

namespace {

// The text locator called `node` of `model` in `root`; it must exist.
inline UI* GetTextUI(BindModel* model, SceneNode* root, const char* node) {
    gfx::models::DefaultObj* obj = model->m_Obj;
    UI* ui = root->m_UIs;
    if (obj == nullptr) {
        while (strcmp(ui->m_Name, node) != 0) {
            ui = ui->m_Next;
        }
    } else {
        while (ui->m_Owner != obj || strcmp(ui->m_Name, node) != 0) {
            ui = ui->m_Next;
        }
    }
    return ui;
}

inline msg::TextWriter* GetWriter(UI* ui) { return ui->m_TextPane.get()->m_Writer; }

// The size of the buffer a message is expanded into.
const s32 TEXT_SIZE = 0x100;

// Prints `length` units of `text` on `writer` from its origin, in the style of `msgLabel`.
inline void PrintText(msg::TextWriter* writer, const char* msgLabel, const char16_t* text, s32 length) {
    writer->resetCursor();
    writer->StartPrint();
    msg::SetTextStyle(writer, msgLabel);
    {
        nn::font::TextWriterBase<u16> printer(*writer);
        printer.PrintImpl(reinterpret_cast<const u16*>(text), length, 0, nullptr, nullptr);
        writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
    }
    writer->EndPrint();
}

// The locators of the coin counter's digits, the highest first.
// FAKE: used keeps the absolute pointers.
__attribute__((used)) static const char* s_CoinDigitLocators[] = {"Lct_01", "Lct_02", "Lct_03", "Lct_04", "Lct_05", "Lct_06"};
const s32 COIN_DIGIT_COUNT = 6;

}  // namespace

// 0x710097fb58
// FAKE: noinline (docs/FAKES.md): main keeps it out of line in the Create* script natives.
__attribute__((noinline)) Model::Model(Manager* manager) : Item(manager), m_Node(nullptr) {
    m_Loading = false;
    m_Visible = false;
    m_LayoutReady = false;
    m_Node = g_SceneNodes->addNode("Model");
    m_CloseOnMapChange = true;
}

// 0x710097fcc4
Model::~Model() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

// 0x710097ffb4
// FAKE: noinline (docs/FAKES.md): main keeps it out of line in the Create script natives.
__attribute__((noinline)) void Model::setup(const char* name, bool priority) {
    m_Name = name;
    SceneNode* root = m_Node;
    gfx::SceneObj* scene = priority ? FindScene("fade_scene") : g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
    m_Layer.setup(name, root, scene, true);
    m_Loading = true;
}

// 0x71009800b8
// FAKE: noinline (docs/FAKES.md): main keeps it out of line from CreateToFadeScene.
__attribute__((noinline)) void Model::setupToFadeScene(const char* name) {
    m_Name = name;
    SceneNode* root = m_Node;
    gfx::SceneObj* scene = FindScene("fade_scene");
    m_Layer.setup(name, root, scene, true);
    m_Loading = true;
}

// 0x71009801a4
void Model::close() {
    m_Loading = false;
    m_Destroy = true;
}

// 0x71009801b4
bool Model::prepare() {
    if (m_LayoutReady) {
        return true;
    }
    if (!m_Layer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    m_Layer.refresh();
    m_LayoutReady = true;
    return true;
}

// 0x7100980258
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Model::itemTextureReplace(const char* itemId) {
    Manager* manager = g_Manager;
    void* g3dModel = m_Layer.m_Model->m_Obj->getG3dModel();
    // The manager is read again after the model's call; its first file holds the icon textures.
    Manager* icons = g_Manager;
    const char* texture = nullptr;
    const wld::fld::item::ItemData* item = wld::fld::item::GetData(itemId);
    if (item != nullptr && item->icon != nullptr) {
        // The engagement ring's small icon is shown as the big one.
        const char* icon =
            strcmp(item->icon, "ICON_ID_EVENT_ENGAEDGE_RING_S") == 0 ? "ICON_ID_EVENT_ENGAEDGE_RING" : item->icon;
        s32 index = IconGetIndex(icon, false);
        texture = nn::gfx::ResTextureFile::ResCast(icons->m_Files[0]->getData())->GetTextureName(index);
    }
    manager->setIconTexture(g3dModel, "Cmn_Dummy_AM", texture);
}

// 0x71009803c8
math::Vec3 Model::getLocatorWorldPos(const char* lct, const char* node) {
    BindModel* part = m_Layer.getPartModel(lct);
    gfx::lct::Locator* locator = part->m_Obj->m_Locators->findLocator(node);
    if (locator != nullptr) {
        const math::Vec3& pos = locator->m_WorldPos;
        return math::Vec3(pos.get_x(), pos.get_y(), pos.get_z());
    }
    return math::Vec3Static::Zero();
}

// 0x710098050c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Model::setTextCursor(const char* node, f32 x, f32 y) {
    GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node))->setOrigin(x, y);
}

// 0x71009805c4
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Model::setTextDrawFlagLeft(const char* node) {
    // nn::font's vertical-middle flag with the lines left-aligned.
    GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node))->SetDrawFlag(0x100);
}

// 0x710098066c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from SetTextLineHeight, which
// would inline this draft otherwise once Font::GetLineFeed() is virtual.
__attribute__((noinline)) void Model::setTextLineHeight(const char* node, s32 height) {
    msg::TextWriter* writer = GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node));
    const nn::font::Font* font = writer->GetFont();
    f32 lineFeed = font != nullptr ? static_cast<f32>(font->GetLineFeed()) : 0.0f;
    writer->SetLineSpace(static_cast<f32>(height) - lineFeed * writer->GetScaleY());
}

// 0x7100980744
s32 Model::calcTextWidth(const char* node, const char* msgLabel) {
    const u16* text = msg::g_Manager->getText(msgLabel);
    s32 size = msg::g_Manager->getTextSize(msgLabel);
    msg::TextWriter* writer = GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node));
    nn::font::Rectangle rect = {};
    writer->CalcStringRect(&rect, text, size >> 1);
    return static_cast<s32>(rect.right - rect.left);
}

// 0x7100980884
void Model::setText(const char* node, const char* msgLabel) {
    msg::pm2::InsertValues values;
    char16_t text[TEXT_SIZE];
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), msgLabel);
    PrintText(GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node)), msgLabel, text, length);
}

// 0x7100980aac
void Model::setText(const char* node, const char* msgLabel, s32 value) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(value);
    char16_t text[TEXT_SIZE];
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), msgLabel);
    PrintText(GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node)), msgLabel, text, length);
}

// 0x7100980ce0
void Model::setText(const char* node, const char* msgLabel, s32 value1, s32 value2) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(value1);
    values.values[1] = msg::Message::Value(value2);
    char16_t text[TEXT_SIZE];
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), msgLabel);
    PrintText(GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node)), msgLabel, text, length);
}

// 0x7100980f20
void Model::setText(const char* node, const char* msgLabel, s32 value1, s32 value2, s32 value3) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(value1);
    values.values[1] = msg::Message::Value(value2);
    values.values[2] = msg::Message::Value(value3);
    char16_t text[TEXT_SIZE];
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), msgLabel);
    PrintText(GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node)), msgLabel, text, length);
}

// 0x7100981168
void Model::setText(const char* node, const char* msgLabel, const char* value1, s32 value2) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(value1);
    values.values[1] = msg::Message::Value(value2);
    char16_t text[TEXT_SIZE];
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), msgLabel);
    PrintText(GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node)), msgLabel, text, length);
}

// 0x7100981478
void Model::setBindText(const char* lct, const char* node, const char* msgLabel, s32 value, s32 value1,
                        s32 value2) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(value);
    values.values[1] = msg::Message::Value(value1);
    values.values[2] = msg::Message::Value(value2);
    char16_t text[TEXT_SIZE];
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), msgLabel);
    PrintText(GetWriter(m_Layer.findUI(lct, node)), msgLabel, text, length);
}

// 0x7100981694
void Model::setCoinDigit(s32 digit, s32 value) {
    const char* lct = s_CoinDigitLocators[digit];
    for (std::map<gfx::lct::Locator*, BindModel*>::iterator it = m_Layer.m_PartModels.begin();
         it != m_Layer.m_PartModels.end(); ++it) {
        if (strcmp(lct, it->first->m_Name) != 0) {
            continue;
        }
        BindModel* part = it->second;
        if (part == nullptr) {
            return;
        }
        gfx::ModelAnimSet* anims = part->m_Obj->m_AnimSet;
        gfx::ModelAnim* anim = anims->m_Anims[0].get();
        if (strcmp(anim != nullptr ? anim->m_Name : "", "Count") != 0) {
            anims->play("Count", 0, 0);
            anim = part->m_Obj->m_AnimSet->m_Anims[0].get();
        }
        // A digit not shown is moved out of sight.
        const float32x4_t hidden = {0.0f, 0.0f, -10000.0f, 0.0f};
        const float32x4_t shown = {0.0f, 0.0f, 0.0f, 0.0f};
        float32x4_t translate;
        if (anim != nullptr) {
            anim->m_Speed = 0.0f;
            anim = part->m_Obj->m_AnimSet->m_Anims[0].get();
            translate = value >= 0 ? shown : hidden;
            f32 frame = value >= 0 ? static_cast<f32>(value) : 0.0f;
            if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
                anim->setFrame(frame);
                anim->m_IsEnded = false;
                anim->m_IsLooped = false;
            }
        } else {
            translate = value >= 0 ? shown : hidden;
        }
        part->m_Translate = translate;
        return;
    }
}

// 0x7100981850
void Model::setupCoin(s32 num) {
    s32 coins = num < 0 ? 0 : num;
    if (coins > 999998) {
        coins = 999999;
    }
    s32 digits = static_cast<s32>(std::to_string(coins).size());
    if (digits < 3) {
        digits = 2;
    }
    // The leading digits beyond the number's are hidden.
    for (s32 i = 0; i < COIN_DIGIT_COUNT - digits; i++) {
        setCoinDigit(i, -1);
    }
    s32 next;
    if (coins == 0) {
        setCoinDigit(4, 0);
        next = 5;
    } else {
        s32 digit = COIN_DIGIT_COUNT - 1 - digits;
        do {
            digit++;
            setCoinDigit(digit, coins % 10);
            coins /= 10;
        } while (coins != 0);
        if (digit >= COIN_DIGIT_COUNT - 1) {
            return;
        }
        next = digit + 1;
    }
    for (; next < COIN_DIGIT_COUNT; next++) {
        setCoinDigit(next, -1);
    }
}

// 0x71009819c0
void Model::update() {
    if (!prepare()) {
        return;
    }
    if (m_Visible) {
        m_Layer.show();
    } else {
        m_Layer.hide();
    }
    m_Layer.update();
}

}  // namespace hud
}  // namespace ui

// The work of a Create native: a new layout item on the HUD's list.
inline ui::hud::Model* NewModel() {
    ui::Manager* manager = ui::g_Manager;
    ui::hud::Model* model = new ui::hud::Model(manager);
    manager->m_Items.push_back(*model);
    return model;
}

// Starts loading layout `modelID` of `model` into `scene`, as the CreateTo* natives do.
// `scene` returns the scene; it is read after the name is set.
template <class Scene>
inline void SetupModel(ui::hud::Model* model, const as::string& modelID, Scene scene) {
    const char* name = modelID.c_str();
    model->m_Name = name;
    model->m_Layer.setup(name, model->m_Node, scene(), true);
    model->m_Loading = true;
}

// The end of every Create native: waits until the model the native work keeps is prepared,
// then hands it to `work`.
inline void WaitModel(u64& work) {
    ui::hud::Model* model = static_cast<ui::hud::Model*>(as::Context::running()->m_NativeWork.getPointer());
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    work = reinterpret_cast<u64>(model);
    as::Context::current()->done();
}

// The table `name` of data_ui.elf, or null while the module is not loaded (as in the field's
// manager).
template <class T>
inline const T* GetUiTable(const char* name) {
    wld::res::ResElf* elf = g_Wld->m_UiData.getAs<wld::res::ResElf>();
    if (elf->m_File == nullptr) {
        return nullptr;
    }
    return static_cast<const T*>(elf->getSymbol(name));
}

// The entry `index` of the table `name` of data_ui.elf, or null while the module is not loaded or
// the table is missing. The two tests are one condition: that keeps the result a three-way merge
// (no select of the address), as in the original.
template <class T>
inline const T* GetUiEntry(const char* name, s32 index) {
    wld::res::ResElf* elf = g_Wld->m_UiData.getAs<wld::res::ResElf>();
    const T* table;
    if (elf->m_File != nullptr && (table = static_cast<const T*>(elf->getSymbol(name))) != nullptr) {
        return &table[index];
    }
    return nullptr;
}

// What the system keyboard returns: the text typed and whether it was decided.
struct SoftwareKeyboardResult {
    std::string text;
    bool decided = false;
};
// Shows the system keyboard for a word of up to `maxLength` characters (0x710093d280; not
// decompiled yet, name invented). FIXME: the meaning of `mode` is not traced.
SoftwareKeyboardResult ShowSoftwareKeyboard(s32 mode, s32 maxLength);
// The language Yoshi's name is typed in (0x710251c740; who sets it is not traced).
extern __attribute__((visibility("hidden"))) s32 s_KeyboardLanguage;

static bool IsCompleteMonosiri() {
    as::Context::current()->done();
    return ui::hud::IsCompleteMonosiri();
}

static bool IsCompleteBadge() {
    as::Context::current()->done();
    return ui::hud::IsCompleteBadge();
}

static bool IsCompleteCooking() {
    as::Context::current()->done();
    return ui::hud::IsCompleteCooking();
}

static void WinOpenEnable() {
    ui::hud::g_WinWork.openRequested = false;
    ui::hud::g_WinWork.flags &= ~ui::hud::WIN_OPEN_DISABLED;
    as::Context::current()->done();
}

static void WinOpenDisable() {
    ui::hud::g_WinWork.flags |= ui::hud::WIN_OPEN_DISABLED;
    as::Context::current()->done();
}

static void WaitStatus() {
    bool idle = ui::hud::StatusIsIdle();
    as::Context* context = as::Context::current();
    if (!idle) {
        context->wait();
        return;
    }
    context->done();
}

static bool WinCheck() {
    as::Context::current()->done();
    if (ui::hud::g_WinWork.flags & ui::hud::WIN_HIDDEN) {
        return false;
    }
    if (ui::hud::g_WinWork.openTimer != 0 && ui::hud::g_WinWork.openTimer < 200) {
        return true;
    }
    return ui::hud::g_WinWork.openRequested;
}

// 0x7100982000
static void StatusForceUpdate() {
    as::Context::current()->done();
    ui::hud::StatusValues values;
    ui::hud::GetStatusValues(&values);
    ui::hud::StatusValues& shown = ui::hud::g_StatusWork.shown;
    shown.hp = values.hp;
    shown.maxHp = values.maxHp;
    shown.fp = values.fp;
    shown.maxFp = values.maxFp;
    shown.apShown = shown.ap = values.ap;
    shown.maxAp = values.maxAp;
    shown.starPoint = values.starPoint;
    shown.coin = values.coin;
    shown.partyId = values.partyId;
    if (values.partyId != 0) {
        shown.partyHp = values.partyHp;
        shown.partyMaxHp = values.partyMaxHp;
    }
}

// Whether the animation on channel `channel` of the layout has ended, true when it has none.
static bool IsLayoutAnimEnd(ui::Layer* layer, s32 channel) {
    if (layer->m_Parts.empty()) {
        return true;
    }
    gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[channel].get();
    return anim == nullptr || anim->isEnd();
}

// 0x7100982100
static bool StatusCoinIsStabled() {
    as::Context::current()->done();
    ui::hud::StatusValues values;
    ui::hud::GetStatusValues(&values);
    if (ui::hud::g_StatusWork.shown.coin != values.coin) {
        return false;
    }
    if (ui::hud::g_StatusWork.blink.changed & ui::hud::STATUS_BLINK_COIN) {
        return false;
    }
    ui::Layer* status = ui::g_Manager->findBind("Info_Status");
    return IsLayoutAnimEnd(status, 5) & IsLayoutAnimEnd(status, 10);
}

// 0x7100982280
static void StatusCoinHold(bool flag) {
    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
        u16 flags = ui::hud::g_StatusWork.flags &
                    ~(ui::hud::STATUS_COIN_HOLD | ui::hud::STATUS_OPEN_PENDING | ui::hud::STATUS_CLOSE_PENDING);
        if (flag) {
            ui::hud::g_StatusWork.flags = flags | ui::hud::STATUS_COIN_HOLD | ui::hud::STATUS_OPEN_PENDING;
            ui::hud::g_StatusWork.stayFrames = 1.0f;
        } else {
            ui::hud::g_StatusWork.flags = flags | ui::hud::STATUS_CLOSE_PENDING;
        }
    }
    as::Context::current()->done();
}

static void StatusForceOpen() {
    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
        ui::hud::g_StatusWork.flags = (ui::hud::g_StatusWork.flags & 0xff05) | (ui::hud::STATUS_OPENED | ui::hud::STATUS_FORCE_OPEN);
    }
    as::Context::current()->done();
}

static void StatusForceOff() {
    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
        u32 flags = ui::hud::g_StatusWork.flags;
        if (flags & ui::hud::STATUS_OPENED) {
            flags = (flags & 0xfde0) | (ui::hud::STATUS_OPENING | ui::hud::STATUS_OPEN_PENDING);
            ui::hud::g_StatusWork.flags = flags;
        } else if (flags & ui::hud::STATUS_OPENING) {
            flags = (flags & 0xfdf0) | (ui::hud::STATUS_OPENING | ui::hud::STATUS_OPEN_PENDING);
            ui::hud::g_StatusWork.flags = flags;
        }
        if (flags & ui::hud::STATUS_CLOSED) {
            ui::hud::g_StatusWork.flags = (flags & 0xffd0) | (ui::hud::STATUS_CLOSING | ui::hud::STATUS_CLOSE_PENDING);
        } else if (flags & ui::hud::STATUS_CLOSING) {
            ui::hud::g_StatusWork.flags = (flags & 0xfff0) | (ui::hud::STATUS_CLOSING | ui::hud::STATUS_CLOSE_PENDING);
        }
    }
    as::Context::current()->done();
}

static void StatusForceClose() {
    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
        ui::hud::g_StatusWork.flags = (ui::hud::g_StatusWork.flags & 0xff0a) | (ui::hud::STATUS_CLOSED | ui::hud::STATUS_FORCE_CLOSE);
    }
    as::Context::current()->done();
}

static void StatusWinDispOn() {
    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
        ui::hud::g_StatusWork.flags = ui::hud::g_StatusWork.flags & ~ui::hud::STATUS_WIN_HIDDEN;
    }
    as::Context::current()->done();
}

static void StatusWinDispOff() {
    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
        ui::hud::g_StatusWork.flags = ui::hud::g_StatusWork.flags | ui::hud::STATUS_WIN_HIDDEN;
    }
    as::Context::current()->done();
}

static bool StatusIsClose() {
    as::Context::current()->done();
    return (ui::hud::g_StatusWork.flags & (ui::hud::STATUS_CLOSING | ui::hud::STATUS_CLOSED)) != 0;
}

static void StatusOpenStatusOnly() {
    ui::hud::g_StatusWork.flags |= ui::hud::STATUS_STATUS_ONLY;
    as::Context::current()->done();
}

static void StatusFlash(bool mario, bool party, bool fp, bool sp) {
    ui::hud::StatusFlash(mario, party, fp, sp);
    as::Context::current()->done();
}

static void StatusFlashCoin() {
    ui::hud::StatusFlashCoin();
    as::Context::current()->done();
}

static void StatusFlashStarPoint() {
    ui::hud::StatusFlashStarPoint();
    as::Context::current()->done();
}

static void StatusFlashWait() {
    bool ended = ui::hud::StatusFlashIsEnd();
    as::Context* context = as::Context::current();
    if (!ended) {
        context->wait();
        return;
    }
    context->done();
}

static void StatusMonteOn(bool onlyLayout) {
    ui::g_Manager->m_Status->monteOn(true, onlyLayout);
    as::Context::current()->done();
}

static void StatusMonteOff() {
    ui::hud::Status* status = ui::g_Manager->m_Status;
    status->m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_Type_Monte", 0, false, false, false);
    if (status->m_TokenState != 0) {
        status->m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_Out", 1, false, false, false);
        status->m_TokenState = ui::hud::TOKEN_STATE_OUT;
    }
    as::Context::current()->done();
}

static s32 StatusMonteGetChanging() {
    s32 changing = ui::g_Manager->m_Status->m_MonteChanging;
    as::Context::current()->done();
    return changing;
}

static void StatusShineOn() {
    ui::g_Manager->m_Status->shineOn();
    as::Context::current()->done();
}

static void StatusShineOff() {
    ui::hud::Status* status = ui::g_Manager->m_Status;
    if (status->m_TokenState != 0) {
        status->m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_Out", 1, false, false, false);
        status->m_TokenState = ui::hud::TOKEN_STATE_OUT;
    }
    as::Context::current()->done();
}

static void StatusStarPieceOn() {
    ui::g_Manager->m_Status->starPieceOn();
    as::Context::current()->done();
}

static void StatusStarPieceOff() {
    ui::hud::Status* status = ui::g_Manager->m_Status;
    if (status->m_TokenState != 0) {
        status->m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_Out", 1, false, false, false);
        status->m_TokenState = ui::hud::TOKEN_STATE_OUT;
    }
    as::Context::current()->done();
}

static void StatusItemOn() {
    ui::g_Manager->m_Status->itemOn(0);
    as::Context::current()->done();
}

static void StatusItemOff() {
    ui::g_Manager->m_Status->m_Layer.playPartAnim("Lct_Info_Shop_01", "Info_Shop_Out", 1, false, false, false);
    as::Context::current()->done();
}

static void StatusItemOn_yuu() {
    ui::hud::Status* status = ui::g_Manager->m_Status;
    status->m_ShopItemOn = true;
    status->setupItem();
    status->m_Layer.playPartAnim("Lct_Info_Shop_01", "Info_Shop_Type_Item", 0, false, false, false);
    status->m_Layer.playPartAnim("Lct_Info_Shop_01", "Info_Shop_In", 1, false, false, false);
    as::Context::current()->done();
}

static void StatusItemOff_yuu() {
    ui::hud::Status* status = ui::g_Manager->m_Status;
    status->m_ShopItemOn = false;
    status->m_Layer.playPartAnim("Lct_Info_Shop_01", "Info_Shop_Out", 1, false, false, false);
    as::Context::current()->done();
}

// 0x7100983720
static void ExplainSetItem(const as::string& itemId) {
    const wld::fld::item::ItemData* item = wld::fld::data::GetItemData(itemId.c_str());
    ui::hud::Explain* explain = ui::g_Manager->m_Explain;
    if (!explain->m_Ending) {
        s32 kind = item->kind;
        bool badge = kind >= wld::fld::item::ITEM_KIND_BADGE_JUMP && kind <= wld::fld::item::ITEM_KIND_BADGE_OTHER;
        explain->m_NeedBp = badge ? item->needBp : -1;
        explain->m_ShowHands = true;
        explain->m_ShowShine = false;
        explain->setTexts(item, item->contentsLabel, "", "");
        explain->updateTexts();
    }
    as::Context::current()->done();
}

static void ExplainIn() {
    ui::hud::Explain* explain = ui::g_Manager->m_Explain;
    explain->m_InRequested = true;
    explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
    explain->m_Ending = false;
    explain->m_Shown = true;
    as::Context::current()->done();
}

static void ExplainOut() {
    ui::g_Manager->m_Explain->out(0);
    as::Context::current()->done();
}

static void ExplainEnableControl(bool enable) {
    ui::g_Manager->m_Explain->m_ControlEnabled = enable;
    as::Context::current()->done();
}

static void SkipOn() {
    ui::g_Manager->m_Skip->on();
    as::Context::current()->done();
}

// 0x7100983bf0
static void SkipOff() {
    ui::g_Manager->m_Skip->m_Layer.refresh();
    as::Context::current()->done();
}

// 0x7100983d00
static void CreateSkip() {
    if (as::Context::running()->isFirstCall()) {
        ui::Manager* manager = ui::g_Manager;
        if (manager->m_Skip == nullptr) {
            ui::hud::Skip* skip = new ui::hud::Skip(manager);
            manager->m_Items.push_back(*skip);
            manager->m_Skip = skip;
        }
    }
    bool ready = ui::g_Manager->m_Skip->prepare();
    as::Context* ctx = as::Context::current();
    if (!ready) {
        ctx->wait();
        return;
    }
    ctx->done();
}

static void DestroySkip() {
    ui::Manager* manager = ui::g_Manager;
    ui::hud::Skip* skip = manager->m_Skip;
    if (skip != nullptr) {
        skip->m_Destroy = true;
        manager->m_Skip = nullptr;
    }
    as::Context::current()->done();
}

static void StartDemoIncomingMail() {
    ui::g_Manager->m_MailNotice->m_DemoMode = 1;
    as::Context::current()->done();
}

static void EndDemoIncomingMail() {
    ui::g_Manager->m_MailNotice->m_DemoMode = 0;
    as::Context::current()->done();
}

// 0x7100984110
static as::string GetCaptionCourseName() {
    as::Context::current()->done();
    std::string name = ui::g_Manager->m_Caption->getCourseName();
    return as::string(name.c_str());
}

static void OpenCaption() {
    ui::g_Manager->m_Caption->open(1, 0, false);
    as::Context::current()->done();
}

static void OpenCaptionEvent() {
    ui::g_Manager->m_Caption->open(1, 0, true);
    as::Context::current()->done();
}

static void SetCaption(const as::string& msgLabel, const as::string& stayMsgLabel, bool overwrite, bool openRequest) {
    bool hasStay = !stayMsgLabel.empty();
    ui::hud::Caption* caption = ui::g_Manager->m_Caption;
    const char* msg = msgLabel.c_str();
    const char* stay = (hasStay ? stayMsgLabel : msgLabel).c_str();
    caption->setMessage(msg, stay, overwrite, openRequest);
    as::Context::current()->done();
}

static void SetCaption(const as::string& msgLabel, bool overwrite, bool openRequest) {
    ui::hud::Caption* caption = ui::g_Manager->m_Caption;
    const char* msg = msgLabel.c_str();
    const char* stay = msgLabel.c_str();
    caption->setMessage(msg, stay, overwrite, openRequest);
    as::Context::current()->done();
}

static void CloseCaption() {
    ui::hud::Caption* caption = ui::g_Manager->m_Caption;
    if (caption->m_State < ui::hud::CAPTION_STATE_CLOSE) {
        caption->m_State = ui::hud::CAPTION_STATE_CLOSE;
    }
    as::Context::current()->done();
}

static void StopCaption(bool stop) {
    ui::g_Manager->m_Caption->m_Stopped = stop;
    as::Context::current()->done();
}

// 0x71009847c0
static void OpenTelop(const as::string& msgLabel, s32 posIndex, s32 msec) {
    ui::hud::Telop* telop = ui::g_Manager->m_Telop;
    const char* label = msgLabel.c_str();
    if (label != nullptr && label[0] != '\0') {
        if (strcmp(telop->m_MsgLabel.c_str(), label) == 0) {
            telop->m_PosIndex = posIndex;
            telop->m_Msec = msec;
            telop->m_Holding = true;
            // A banner on its way in or shown already goes on as it is.
            if (static_cast<u32>(telop->m_State - 1) < 3) {
                goto done;
            }
        } else {
            telop->m_MsgLabel = label;
            telop->m_PosIndex = posIndex;
            telop->m_Msec = msec;
            telop->m_Holding = true;
        }
        telop->m_State = 1;
    }
done:
    as::Context::current()->done();
}

static s32 GetLectureWait() {
    as::Context::current()->done();
    return msg::g_Manager->m_LectureWait;
}

// 0x71009849d0
static as::string ShowKeyboard() {
    s32 language = s_KeyboardLanguage;
    pouch::g_Switch->setGsw("GSW_YOSHI_NAME_LANGUAGE", language);
    SoftwareKeyboardResult result;
    // The system keyboard is shown again until a name is decided.
    do {
        result = ShowSoftwareKeyboard(0, 8);
    } while (!result.decided);
    as::Context::current()->done();
    return as::string(result.text.c_str());
}

// 0x7100984b70
static void BeginKeyboard(s32 type) {
    bool first = as::Context::running()->isFirstCall();
    ui::Manager* manager = ui::g_Manager;
    ui::hud::Keyboard* keyboard = manager->m_Keyboard;
    if (first) {
        if (keyboard == nullptr) {
            keyboard = new ui::hud::Keyboard(manager);
            manager->m_Items.push_back(*keyboard);
            manager->m_Keyboard = keyboard;
            keyboard = ui::g_Manager->m_Keyboard;
        }
        keyboard->m_Type = type;
        as::Context::current()->wait();
        return;
    }
    if (keyboard == nullptr || !keyboard->prepare()) {
        as::Context::current()->wait();
        return;
    }
    as::Context::current()->done();
}

// 0x7100984d50
static as::string WaitKeyboard() {
    bool first = as::Context::running()->isFirstCall();
    ui::Manager* manager = ui::g_Manager;
    if (first) {
        manager->m_Keyboard->m_Waited = true;
    }
    bool finished = manager->m_Keyboard->m_Finished;
    as::Context* ctx = as::Context::current();
    if (!finished) {
        ctx->wait();
        return as::string("");
    }
    ctx->done();
    std::string word = ui::g_Manager->m_Keyboard->getInputWord();
    return as::string(word.c_str());
}

static void EndKeyboard() {
    ui::Manager* manager = ui::g_Manager;
    ui::hud::Keyboard* keyboard = manager->m_Keyboard;
    if (keyboard != nullptr) {
        keyboard->close();
        manager->m_Keyboard = nullptr;
    }
    as::Context::current()->done();
}

static void SetupToOffScreenKeyboard() {
    ui::g_Manager->m_Keyboard->setupToOffScreen();
    as::Context::current()->done();
}

// 0x71009850c0
static void BeginTouRanking(s32 type) {
    bool first = as::Context::running()->isFirstCall();
    ui::Manager* manager = ui::g_Manager;
    ui::hud::TouRanking* ranking = manager->m_TouRanking;
    if (first) {
        if (ranking == nullptr) {
            ranking = new ui::hud::TouRanking(manager);
            manager->m_Items.push_back(*ranking);
            manager->m_TouRanking = ranking;
            ranking = ui::g_Manager->m_TouRanking;
        }
        ranking->m_Type = type;
        as::Context::current()->wait();
        return;
    }
    if (ranking == nullptr || !ranking->prepare()) {
        as::Context::current()->wait();
        return;
    }
    as::Context::current()->done();
}

static s32 WaitTouRanking() {
    bool finished = ui::g_Manager->m_TouRanking->m_Finished;
    as::Context* context = as::Context::current();
    if (!finished) {
        context->wait();
        return -1;
    }
    context->done();
    return ui::g_Manager->m_TouRanking->m_Result;
}

static void EndTouRanking() {
    ui::Manager* manager = ui::g_Manager;
    ui::hud::TouRanking* ranking = manager->m_TouRanking;
    if (ranking != nullptr) {
        ranking->close();
        manager->m_TouRanking = nullptr;
    }
    as::Context::current()->done();
}

// 0x7100985470
static as::string GetAcMasterMessage(s32 dex) {
    const wld::fld::data::UIAcMasterData* data =
        GetUiEntry<wld::fld::data::UIAcMasterData>("wld::fld::data::s_UIAcMasterData", dex);
    as::Context::current()->done();
    return as::string(data->message);
}

// 0x7100985570
static bool IsAcMasterAllOpen() {
    const wld::fld::data::UIAcMasterData* table =
        GetUiTable<wld::fld::data::UIAcMasterData>("wld::fld::data::s_UIAcMasterData");
    s32 count = 0;
    s32 opened = 0;
    if (table != nullptr && table->name != nullptr) {
        for (const wld::fld::data::UIAcMasterData* data = table; data->name != nullptr; data++) {
            count++;
        }
        for (s32 i = 0; i < count; i++) {
            opened += wld::fld::data::IsAcMasterOpen(i);
        }
    }
    as::Context::current()->done();
    return opened == count;
}

static void AcMasterSetFlag() {
    ui::hud::SetAcMasterFlag();
    as::Context::current()->done();
}

// 0x7100985770
static s32 GetAcMasterPictureIndex(s32 dex) {
    const wld::fld::data::UIAcMasterData* data =
        GetUiEntry<wld::fld::data::UIAcMasterData>("wld::fld::data::s_UIAcMasterData", dex);
    as::Context::current()->done();
    return data->pictureIndex;
}

// 0x7100985860
static void OpenMap(const as::string& mapId) {
    {
        std::string area(mapId.c_str());
        s32 index = wld::fld::data::GetAreaIndex(area);
        // The map log opens up to the furthest group seen.
        if (pouch::g_Switch->getGsw("GSW_LOG_MAP_OPEN") < index) {
            pouch::g_Switch->setGsw("GSW_LOG_MAP_OPEN", index);
        }
    }
    as::Context::current()->done();
}

// 0x7100985a10
// The index of the item called `name` in the item table, or -1 (wld::fld::data::GetItemIndex,
// inlined here with the hash on this function's stack).
inline s32 FindItemIndex(const char* name) {
    typedef snd::fnd::StringFind<wld::fld::data::ItemData> Table;
    const Table& table = wld::btl::data::g_ItemDataTable;
    if (table.m_Sorted == nullptr) {
        return -1;
    }
    u32 hash = snd::fnd::CalcCrc32(name, 0);
    Table::SearchData** found = Table::Search(table.m_Sorted, table.m_Count, hash, name, 0);
    if (found == nullptr) {
        return -1;
    }
    const u8* first = reinterpret_cast<const u8*>(table.m_SearchData);
    return static_cast<size_t>(reinterpret_cast<const u8*>(*found) - first) / sizeof(Table::SearchData);
}

static void UseItemOpen(const as::string& itemId) {
    ui::hud::UseItem* use = ui::g_Manager->m_UseItem;
    use->m_Item = FindItemIndex(itemId.c_str());
    // Opened from a script, the window sits a little below the item.
    ui::Manager* manager = ui::g_Manager;
    use = manager->m_UseItem;
    use->m_WindowOffset = math::Vec3(0.0f, -38.0f, 0.0f);
    if (use->m_Window.m_Model != nullptr) {
        use->m_Window.m_Model->m_Translate = vaddq_f32(use->m_Pos, use->m_WindowOffset._v);
    }
    manager->m_UseItem->open(false);
    as::Context::current()->done();
}

static void UseItemWait() {
    s32 busy = ui::g_Manager->m_UseItem->m_Busy;
    as::Context* context = as::Context::current();
    if (busy != 0) {
        context->wait();
        return;
    }
    context->done();
}

static s32 UseItemGetResult() {
    as::Context::current()->done();
    return ui::g_Manager->m_UseItem->m_Result;
}

static void UseItemClose() {
    ui::g_Manager->m_UseItem->close();
    as::Context::current()->done();
}

// 0x7100985df0
static void Create(u64& work, const as::string& modelID, bool priority) {
    if (as::Context::running()->isFirstCall()) {
        ui::hud::Model* model = NewModel();
        model->setup(modelID.c_str(), priority);
        as::Context::current()->m_NativeWork.refPointer() = model;
    }
    WaitModel(work);
}

// 0x71009860c0
static u64 Create(const as::string& modelID, bool priority) {
    if (as::Context::running()->isFirstCall()) {
        ui::hud::Model* model = NewModel();
        model->setup(modelID.c_str(), priority);
        as::Context::current()->m_NativeWork.refPointer() = model;
    }
    ui::hud::Model* model = static_cast<ui::hud::Model*>(as::Context::running()->m_NativeWork.getPointer());
    if (!model->prepare()) {
        as::Context::running()->wait();
        return 0;
    }
    as::Context::current()->done();
    return reinterpret_cast<u64>(model);
}

// 0x7100986360
static void CreateToEarlyScene(u64& work, const as::string& modelID) {
    if (as::Context::running()->isFirstCall()) {
        ui::hud::Model* model = NewModel();
        SetupModel(model, modelID, [] { return g_Wld->m_GfxObj->m_Scenes[0].m_Scene2dEarly; });
        as::Context::current()->m_NativeWork.refPointer() = model;
    }
    WaitModel(work);
}

// 0x7100986680
static void CreateToMonitorScene(u64& work, const as::string& modelID) {
    if (as::Context::running()->isFirstCall()) {
        ui::hud::Model* model = NewModel();
        // FIXME: GfxObj + 0x340 is mapped as the provisional m_MapObj; here it is the monitor's scene.
        SetupModel(model, modelID, [] { return static_cast<gfx::SceneObj*>(g_Wld->m_GfxObj->m_MapObj); });
        as::Context::current()->m_NativeWork.refPointer() = model;
    }
    WaitModel(work);
}

// 0x71009869a0
static void CreateTo3DScene(u64& work, const as::string& modelID) {
    if (as::Context::running()->isFirstCall()) {
        ui::hud::Model* model = NewModel();
        SetupModel(model, modelID, [] { return g_Wld->m_GfxObj->getSceneObj(); });
        as::Context::current()->m_NativeWork.refPointer() = model;
    }
    WaitModel(work);
}

// 0x7100986cd0
static void CreateToOffScreenScene(u64& work, const as::string& modelID) {
    if (as::Context::running()->isFirstCall()) {
        ui::hud::Model* model = NewModel();
        SetupModel(model, modelID, [] { return g_Wld->m_GfxObj->m_OffscreenScene; });
        as::Context::current()->m_NativeWork.refPointer() = model;
    }
    WaitModel(work);
}

static bool IsDebugHideDemoBln() {
    as::Context::current()->done();
    return msg::g_Manager->m_DebugHideDemoBalloon;
}

// 0x71009870b0
static void CreateToFadeScene(u64& work, const as::string& modelID) {
    if (as::Context::running()->isFirstCall()) {
        ui::hud::Model* model = NewModel();
        model->setupToFadeScene(modelID.c_str());
        as::Context::current()->m_NativeWork.refPointer() = model;
    }
    WaitModel(work);
}

// 0x7100987370
static void CreateToVirtualScene(u64& work, const as::string& modelID) {
    if (as::Context::running()->isFirstCall()) {
        ui::hud::Model* model = NewModel();
        // SetupModel's steps with the name set twice; the layout makes its second pass over the
        // model.
        const char* name = modelID.c_str();
        model->m_Name = name;
        model->m_Name = name;
        model->m_Layer.setup(name, model->m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, true);
        model->m_Loading = true;
        model->m_Layer.m_ExtraSetup = true;
        as::Context::current()->m_NativeWork.refPointer() = model;
    }
    WaitModel(work);
}

static void Show(u64& work) {
    reinterpret_cast<ui::hud::Model*>(work)->m_Visible = true;
    as::Context::current()->done();
}

static void Hide(u64& work) {
    reinterpret_cast<ui::hud::Model*>(work)->m_Visible = false;
    as::Context::current()->done();
}

static void SetPos(u64& work, f32 x, f32 y, f32 z) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->m_Layer.m_Model->m_Translate = math::Vec3(x, y, z)._v;
    as::Context::current()->done();
}

static void SetPos(u64& work, math::Vec3& pos) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    math::Vec3 value(pos);
    model->m_Layer.m_Model->m_Translate = value._v;
    as::Context::current()->done();
}

static void SetPos(u64& work, const as::string& node, math::Vec3& pos) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    const char* name = node.c_str();
    math::Vec3 value(pos);
    model->m_Layer.getPartModel(name)->m_Translate = value._v;
    as::Context::current()->done();
}

static void SetScale(u64& work, math::Vec3& scale) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    math::Vec3 value(scale);
    model->m_Layer.m_Model->m_Scale = value._v;
    as::Context::current()->done();
}

static void SetRot(u64& work, f32 x, f32 y, f32 z) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->m_Layer.m_Model->m_Rotate = (math::Vec3(x, y, z) * 0.017453292f)._v;
    as::Context::current()->done();
}

static void SetRot(u64& work, math::Vec3& rotate) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->m_Layer.m_Model->m_Rotate = (rotate * 0.017453292f)._v;
    as::Context::current()->done();
}

static void SetRot(u64& work, const as::string& node, math::Vec3& rotate) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    const char* name = node.c_str();
    math::Vec3 value(rotate);
    model->m_Layer.getPartModel(name)->m_Rotate = (value * 0.017453292f)._v;
    as::Context::current()->done();
}

static void SetTextLineHeight(u64& work, const as::string& node, s32 height) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->setTextLineHeight(node.c_str(), -height);
    as::Context::current()->done();
}

static void SetTextCursor(u64& work, const as::string& node, f32 x, f32 y) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->setTextCursor(node.c_str(), x, y);
    as::Context::current()->done();
}

static void SetTextDrawFlagLeft(u64& work, const as::string& node) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->setTextDrawFlagLeft(node.c_str());
    as::Context::current()->done();
}

static void SetText(u64& work, const as::string& node, const as::string& msgLabel) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->setText(node.c_str(), msgLabel.c_str());
    as::Context::current()->done();
}

static void SetText(u64& work, const as::string& node, const as::string& msgLabel, s32 value) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->setText(node.c_str(), msgLabel.c_str(), value);
    as::Context::current()->done();
}

static void SetText(u64& work, const as::string& node, const as::string& msgLabel, s32 value1, s32 value2) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->setText(node.c_str(), msgLabel.c_str(), value1, value2);
    as::Context::current()->done();
}

static void SetText(u64& work, const as::string& node, const as::string& msgLabel, s32 value1, s32 value2, s32 value3) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->setText(node.c_str(), msgLabel.c_str(), value1, value2, value3);
    as::Context::current()->done();
}

static void SetText(u64& work, const as::string& node, const as::string& msgLabel, const as::string& value1, s32 value2) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->setText(node.c_str(), msgLabel.c_str(), value1.c_str(), value2);
    as::Context::current()->done();
}

// 0x7100988da0
static f32 SetBindTextChar(u64& work, const as::string& lct, const as::string& node, const as::string& msgLabel, s32 count, s32 value0) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return 0.0f;
    }
    const char* lctName = lct.c_str();
    const char* nodeName = node.c_str();
    const char* label = msgLabel.c_str();
    msg::TextWriter* writer = ui::hud::GetWriter(model->m_Layer.findUI(lctName, nodeName));
    writer->resetCursor();
    writer->StartPrint();
    msg::SetTextStyle(writer, label);
    f32 width = msg::CalcCharWidth(writer, label, count, value0);
    writer->EndPrint();
    as::Context::current()->done();
    return width;
}

// 0x7100988f90
static void SetBindText(u64& work, const as::string& lct, const as::string& node, const as::string& msgLabel) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    const char* lctName = lct.c_str();
    const char* nodeName = node.c_str();
    const char* label = msgLabel.c_str();
    msg::TextWriter* writer = ui::hud::GetWriter(model->m_Layer.findUI(lctName, nodeName));
    writer->resetCursor();
    writer->StartPrint();
    writer->printLabel(label);
    writer->EndPrint();
    as::Context::current()->done();
}

static void SetBindText(u64& work, const as::string& lct, const as::string& node, const as::string& msgLabel, s32 value, s32 value1, s32 value2) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->setBindText(lct.c_str(), node.c_str(), msgLabel.c_str(), value, value1, value2);
    as::Context::current()->done();
}

static s32 CalcTextWidth(u64& work, const as::string& node, const as::string& msgLabel) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    bool ready = model->prepare();
    as::Context* context = as::Context::current();
    if (!ready) {
        context->wait();
        return 0;
    }
    context->done();
    return model->calcTextWidth(node.c_str(), msgLabel.c_str());
}

static void ChangeAnime(u64& work, const as::string& anime, s32 index, bool force) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    const char* animeName = anime.c_str();
    model->m_Visible = true;
    model->m_Layer.playAnim(animeName, index, force, false, false);
    as::Context::current()->done();
}

static void ChangeAnime(u64& work, const as::string& lct, const as::string& anime, s32 index, bool force) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    const char* lctName = lct.c_str();
    const char* animeName = anime.c_str();
    model->m_Visible = true;
    model->m_Layer.playPartAnim(lctName, animeName, index, force, false, false);
    as::Context::current()->done();
}

static void SetAnimeSpeed(u64& work, f32 speed, s32 index) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    if (!model->m_Layer.m_Parts.empty()) {
        gfx::ModelAnim* anim = model->m_Layer.m_Model->m_Obj->m_AnimSet->m_Anims[index].get();
        if (anim != nullptr) {
            anim->m_Speed = speed;
        }
    }
    as::Context::current()->done();
}

static void SetAnimeSpeed(u64& work, const as::string& lct, f32 step, s32 dex) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    ui::BindModel* bound = model->m_Layer.findPartModel(lct.c_str());
    if (bound != nullptr) {
        gfx::ModelAnim* anim = bound->m_Obj->m_AnimSet->m_Anims[dex].get();
        if (anim != nullptr) {
            anim->m_Speed = step;
        }
    }
    as::Context::current()->done();
}

static void SetAnimeFrame(u64& work, f32 frame, s32 index) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    if (!model->m_Layer.m_Parts.empty()) {
        gfx::ModelAnim* anim = model->m_Layer.m_Model->m_Obj->m_AnimSet->m_Anims[index].get();
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            gfx::AnimFrameCtrl* ctrl = anim->m_FrameCtrl;
            ctrl->m_Frame = ctrl->m_PlayPolicy(frame, ctrl->m_StartFrame, ctrl->m_EndFrame, ctrl->m_UserData);
            anim->m_IsEnded = false;
            anim->m_IsLooped = false;
        }
    }
    as::Context::current()->done();
}

static void SetAnimeFrame(u64& work, const as::string& lct, f32 frame, s32 dex) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    const char* name = lct.c_str();
    model->m_Layer.setPartAnimFrame(name, dex, frame);
    as::Context::current()->done();
}

static f32 GetAnimeFrameNum(u64& work, s32 index) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    f32 frameNum = 0.0f;
    if (model->prepare() && !model->m_Layer.m_Parts.empty()) {
        gfx::ModelAnim* anim = model->m_Layer.m_Model->m_Obj->m_AnimSet->m_Anims[index].get();
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            frameNum = anim->m_FrameCtrl->m_EndFrame;
        }
    }
    as::Context::current()->done();
    return frameNum;
}

static f32 GetAnimeFrameNum(u64& work, const as::string& lct, s32 dex) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    f32 frameNum = 0.0f;
    if (model->prepare()) {
        ui::BindModel* bound = model->m_Layer.findPartModel(lct.c_str());
        if (bound != nullptr) {
            gfx::ModelAnim* anim = bound->m_Obj->m_AnimSet->m_Anims[dex].get();
            if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
                frameNum = anim->m_FrameCtrl->m_EndFrame;
            }
        }
    }
    as::Context::current()->done();
    return frameNum;
}

static bool HasAnime(u64& work, const as::string& name) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return false;
    }
    const char* animeName = name.c_str();
    bool result = model->m_Layer.m_Model->m_Obj->m_AnimSet->hasAnime(animeName);
    as::Context::current()->done();
    return result;
}

static void WaitAnimeEnd(u64& work, s32 dex) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    bool playing = false;
    if (!model->m_Layer.m_Parts.empty()) {
        gfx::ModelAnim* anim = model->m_Layer.m_Model->m_Obj->m_AnimSet->m_Anims[dex].get();
        if (anim != nullptr) {
            gfx::AnimFrameCtrl* ctrl = anim->m_FrameCtrl;
            bool ended = anim->m_IsEnded;
            playing = ctrl != nullptr && !ended;
        }
    }
    if (playing) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

static void WaitAnimeEnd(u64& work, const as::string& lct, s32 dex) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    bool playing = false;
    ui::BindModel* bound = model->m_Layer.findPartModel(lct.c_str());
    if (bound != nullptr) {
        gfx::ModelAnim* anim = bound->m_Obj->m_AnimSet->m_Anims[dex].get();
        if (anim != nullptr) {
            gfx::AnimFrameCtrl* ctrl = anim->m_FrameCtrl;
            bool ended = anim->m_IsEnded;
            playing = ctrl != nullptr && !ended;
        }
    }
    if (playing) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

static void ChangeImage(u64& work, const as::string& label) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    const char* image = label.c_str();
    model->m_Layer.m_Model->m_Obj->replaceTexture("Main_Albedo", image);
    as::Context::current()->done();
}

static void ItemTextureReplace(u64& work, const as::string& itemId) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->itemTextureReplace(itemId.c_str());
    as::Context::current()->done();
}

// 0x710098a710
static void Show(u64& work, const as::string& node) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    const char* name = node.c_str();
    gfx::lct::Locator* locator = model->m_Layer.m_Model->m_Obj->m_Locators->findLocator(name);
    if (locator == nullptr) {
        locator = model->m_Layer.m_Model->m_Obj->m_Locators->createLocator(name);
    }
    if (locator != nullptr && !locator->m_IsVisible) {
        if (!locator->m_IsEnabled) {
            locator->m_IsEnabled = true;
        }
        locator->m_IsVisible = true;
    }
    as::Context::current()->done();
}

// 0x710098a8f0
static void Hide(u64& work, const as::string& node) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    const char* name = node.c_str();
    gfx::lct::Locator* locator = model->m_Layer.m_Model->m_Obj->m_Locators->findLocator(name);
    if (locator == nullptr) {
        locator = model->m_Layer.m_Model->m_Obj->m_Locators->createLocator(name);
    }
    if (locator != nullptr) {
        if (!locator->m_IsEnabled) {
            locator->m_IsEnabled = true;
        }
        locator->m_IsVisible = false;
    }
    as::Context::current()->done();
}

static gfx::models::DefaultObj* GetObj(u64& work) {
    return reinterpret_cast<ui::hud::Model*>(work)->m_Layer.m_Model->m_Obj;
}

static void ChangeLayer(u64& work) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->m_Layer.m_Model->m_Obj->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_LAYER;
    as::Context::current()->done();
}

static void SetupCoin(u64& work, s32 num) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->setupCoin(num);
    as::Context::current()->done();
}

static void CreateLocator(u64& work, const as::string& node) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    const char* name = node.c_str();
    model->m_Layer.m_Model->m_Obj->m_Locators->createLocator(name);
    as::Context::current()->done();
}

static void CreateLocator(u64& work, const as::string& node, const as::string& lctNode) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->createLocator(node.c_str(), lctNode.c_str());
    as::Context::current()->done();
}

// 0x710098afd0
static math::Vec3 GetLocatorWorldPos(u64& work, const as::string& node) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    bool ready = model->prepare();
    as::Context* context = as::Context::current();
    if (!ready) {
        context->wait();
        return math::Vec3Static::Zero();
    }
    context->done();
    const char* name = node.c_str();
    gfx::lct::Locator* locator = model->m_Layer.m_Model->m_Obj->m_Locators->findLocator(name);
    if (locator != nullptr) {
        const math::Vec3& pos = locator->m_WorldPos;
        return math::Vec3(pos.get_x(), pos.get_y(), pos.get_z());
    }
    return math::Vec3Static::Zero();
}

// 0x710098b1d0
static math::Vec3 GetLocatorWorldPos(u64& work, const as::string& node, const as::string& lctNode) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    bool ready = model->prepare();
    as::Context* context = as::Context::current();
    if (!ready) {
        context->wait();
        return math::Vec3Static::Zero();
    }
    context->done();
    return model->getLocatorWorldPos(node.c_str(), lctNode.c_str());
}

// 0x710098b340
static void SetLocatorPos(u64& work, const as::string& node, const math::Vec3& pos) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (model->prepare()) {
        gfx::lct::Locator* locator = model->m_Layer.m_Model->findLocator(node.c_str());
        if (locator != nullptr) {
            locator->m_IsEnabled = true;
            gfx::SrtOrderVec3* order = locator->m_Translate;
            order->setX(pos.get_x());
            order->setY(pos.get_y());
            order->setZ(pos.get_z());
        }
    }
    as::Context::current()->done();
}

// 0x710098b510
static void SetLocatorRotate(u64& work, const as::string& node, const math::Vec3& rot) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (model->prepare()) {
        gfx::lct::Locator* locator = model->m_Layer.m_Model->findLocator(node.c_str());
        if (locator == nullptr) {
            // The locator list's find, without createLocator's enabling (done below).
            ui::BindModel* bind = model->m_Layer.m_Model;
            const char* name = node.c_str();
            locator = bind->m_Obj->m_Locators->find(name);
        }
        if (locator != nullptr) {
            locator->m_IsEnabled = true;
            locator->m_Rotate->set(rot);
        }
    }
    as::Context::current()->done();
}

static void SetBillboard(u64& work) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->m_Layer.setBillboard(nullptr);
    as::Context::current()->done();
}

static void Close(u64& work) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    if (model == nullptr) {
        as::Context::current()->done();
        return;
    }
    if (!model->prepare()) {
        as::Context::running()->wait();
        return;
    }
    model->close();
    as::Context::current()->done();
}

static void ChangeLayer_Ldr(u64& work) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    model->m_Layer.m_Model->m_Obj->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_LAYER;
    model->m_Layer.m_Model->m_Obj->m_RenderPass = gfx::models::DefaultObj::RENDER_PASS_LDR;
    as::Context::current()->done();
}

static void ChangeLayer_AfterPP2D(u64& work) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    model->m_Layer.m_Model->m_Obj->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_LAYER;
    model->m_Layer.m_Model->m_Obj->m_RenderPass = gfx::models::DefaultObj::RENDER_PASS_AFTER_PP_2D;
    as::Context::current()->done();
}

static void ChangeLayer_AfterPPLate(u64& work) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    model->m_Layer.m_Model->m_Obj->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_LAYER;
    model->m_Layer.m_Model->m_Obj->m_RenderPass = gfx::models::DefaultObj::RENDER_PASS_AFTER_PP_LATE;
    as::Context::current()->done();
}

static void ChangeLayer_Default(u64& work) {
    GetObj(work)->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_DEFAULT;
    as::Context::current()->done();
}

static void SetBaseToChangeLayer(u64& work) {
    GetObj(work)->m_ChangeLayerBase = nullptr;
    as::Context::current()->done();
}

static void MaskFromGfxFilter(u64& work) {
    GetObj(work)->m_MaskFromGfxFilter = true;
    as::Context::current()->done();
}

static void UnmaskFromGfxFilter_Node(u64& work, const as::string& node) {
    const as::basic_string& name = node;
    gfx::util::SetNodeCategory(GetObj(work), std::string(name.data(), name.size()), gfx::models::NODE_CATEGORY_NONE);
    as::Context::current()->done();
}

static void MaskFromAfterUI_Node(u64& work, const as::string& node) {
    const as::basic_string& name = node;
    gfx::util::SetNodeCategory(GetObj(work), std::string(name.data(), name.size()), gfx::models::NODE_CATEGORY_AFTER_UI);
    as::Context::current()->done();
}

// 0x710098c220
static void ApplyGlowFilter(u64& work, const as::string& nodeName, bool apply) {
    gfx::models::DefaultObj* obj = GetObj(work);
    // 0x4000: the glow filter's bit of the shapes' special mask.
    gfx::util::SetSpecialMaskBit(obj, std::string(nodeName.c_str()), 0x4000, apply, nullptr);
    as::Context::current()->done();
}

static void SetTargetMonitorID(u64& work, s32 targetMonitorId) {
    ui::hud::Model* model = reinterpret_cast<ui::hud::Model*>(work);
    for (size_t i = 0; i < model->m_Layer.m_Parts.size(); i++) {
        gfx::VirtualRenderComponent* monitor =
            gfx::FindComponent<gfx::VirtualRenderComponent>(model->m_Layer.m_Parts[i]->m_Obj);
        if (monitor != nullptr) {
            monitor->m_TargetMonitorId = targetMonitorId;
        }
    }
    as::Context::current()->done();
}

// 0x710098c530
static void OffScreenBindCaptureTex(u64& work, const as::string& node, s32 captureIndex, bool isBeforeTex) {
    gfx::OffscreenComponent* part = gfx::FindComponent<gfx::OffscreenComponent>(GetObj(work));
    if (part == nullptr) {
        as::Context::running()->wait();
        return;
    }
    part->bindCaptureTex(std::string(node.c_str()), captureIndex, isBeforeTex);
    as::Context::current()->done();
}

// 0x710098c7e0
static void OffScreenSetVisible(u64& work, const as::string& node, bool isVisible) {
    gfx::OffscreenComponent* part = gfx::FindComponent<gfx::OffscreenComponent>(GetObj(work));
    if (part == nullptr) {
        as::Context::running()->wait();
        return;
    }
    part->setVisible(std::string(node.c_str()), isVisible);
    as::Context::current()->done();
}

static void OffscreenChangeRenderType(u64& work, s32 renderType) {
    gfx::OffscreenComponent* part = gfx::FindComponent<gfx::OffscreenComponent>(GetObj(work));
    if (part == nullptr) {
        as::Context::running()->wait();
        return;
    }
    part->m_RenderType = renderType;
    as::Context::current()->done();
}

static void OffscreenChangeDepthCompType(u64& work, s32 depthCompType) {
    gfx::OffscreenComponent* part = gfx::FindComponent<gfx::OffscreenComponent>(GetObj(work));
    if (part == nullptr) {
        as::Context::running()->wait();
        return;
    }
    part->m_DepthCompType = depthCompType;
    as::Context::current()->done();
}

static void Offscreen_BlendCaptureTex(u64& work, f32 blendRate, bool isBeforeTex) {
    gfx::OffscreenComponent* part = gfx::FindComponent<gfx::OffscreenComponent>(GetObj(work));
    if (part == nullptr) {
        as::Context::running()->wait();
        return;
    }
    part->m_BlendRate[!isBeforeTex] = blendRate;
    part->m_BlendRateSet = true;
    as::Context::current()->done();
}

static void Offscreen_EnableBlendToFrameBuffer(u64& work, bool enable) {
    gfx::OffscreenComponent* part = gfx::FindComponent<gfx::OffscreenComponent>(GetObj(work));
    if (part == nullptr) {
        as::Context::running()->wait();
        return;
    }
    part->m_BlendToFrameBuffer = enable;
    as::Context::current()->done();
}

static void Offscreen_BlendPixelPattern(u64& work, s32 blendPixelPattern) {
    gfx::OffscreenComponent* part = gfx::FindComponent<gfx::OffscreenComponent>(GetObj(work));
    if (part == nullptr) {
        as::Context::running()->wait();
        return;
    }
    part->m_BlendPixelPattern = blendPixelPattern;
    as::Context::current()->done();
}

static void Offscreen_NonBlendPixelAlphaType(u64& work, s32 nonBlendPixelAlphaType) {
    gfx::OffscreenComponent* part = gfx::FindComponent<gfx::OffscreenComponent>(GetObj(work));
    if (part == nullptr) {
        as::Context::running()->wait();
        return;
    }
    part->m_NonBlendPixelAlphaType = nonBlendPixelAlphaType;
    as::Context::current()->done();
}

// 0x710098d2c0
static void OffscreenSetUVScale(u64& work, math::Vec2 mulUvScale) {
    gfx::OffscreenComponent* part = gfx::FindComponent<gfx::OffscreenComponent>(GetObj(work));
    if (part == nullptr) {
        as::Context::running()->wait();
        return;
    }
    part->m_UvScale = mulUvScale;
    as::Context::current()->done();
}

// 0x710098d420
static void OffscreenSetModelScale(u64& work, math::Vec2 mulUvScale) {
    gfx::OffscreenComponent* part = gfx::FindComponent<gfx::OffscreenComponent>(GetObj(work));
    if (part == nullptr) {
        as::Context::running()->wait();
        return;
    }
    part->m_ModelScale.Set(mulUvScale.get_x(), mulUvScale.get_y());
    as::Context::current()->done();
}

static void OffscreenSetModelScaleZ(u64& work, f32 mulModelScaleZ) {
    gfx::OffscreenComponent* part = gfx::FindComponent<gfx::OffscreenComponent>(GetObj(work));
    if (part == nullptr) {
        as::Context::running()->wait();
        return;
    }
    part->m_ModelScaleZ = mulModelScaleZ;
    as::Context::current()->done();
}

// 0x710098d6e0
static void OffscreenSettingSize(u64& work, math::Vec2 offscreenSize) {
    gfx::OffscreenComponent* part = gfx::FindComponent<gfx::OffscreenComponent>(GetObj(work));
    if (part == nullptr) {
        as::Context::running()->wait();
        return;
    }
    part->m_SettingSize.Set(offscreenSize.get_x(), offscreenSize.get_y());
    part->m_SettingCenter = math::Vec2(960.0f, 540.0f);
    as::Context::current()->done();
}

// 0x710098d850
static void OffscreenClip(u64& work, math::Vec3 pos, math::Vec3 scale, bool isCalcEveryTime) {
    gfx::OffscreenComponent* part = gfx::FindComponent<gfx::OffscreenComponent>(GetObj(work));
    if (part == nullptr) {
        as::Context::running()->wait();
        return;
    }
    math::Vec3 clipPos(pos);
    math::Vec3 clipScale(scale);
    part->m_Clip.m_EveryTime = isCalcEveryTime;
    part->m_Clip.m_Pos = clipPos;
    part->m_Clip.m_Scale = clipScale;
    part->m_Clip.m_Dirty = true;
    part->updateClip();
    as::Context::current()->done();
}

// 0x710098d9d0
static void OffscreenClip_AABB(u64& work, math::Vec3 aabbMax, math::Vec3 aabbMin, bool isCalcEveryTime) {
    gfx::OffscreenComponent* part = gfx::FindComponent<gfx::OffscreenComponent>(GetObj(work));
    if (part == nullptr) {
        as::Context::running()->wait();
        return;
    }
    math::Vec3 clipPos = (aabbMax + aabbMin) * 0.5f;
    math::Vec3 clipScale = aabbMax - aabbMin;
    part->m_Clip.m_EveryTime = isCalcEveryTime;
    part->m_Clip.m_Pos = clipPos;
    part->m_Clip.m_Scale = clipScale;
    part->m_Clip.m_Dirty = true;
    part->updateClip();
    as::Context::current()->done();
}

// 0x710098db60
static void OffscreenClip_Translate(u64& work, math::Vec3 pos) {
    gfx::OffscreenComponent* part = gfx::FindComponent<gfx::OffscreenComponent>(GetObj(work));
    if (part == nullptr) {
        as::Context::running()->wait();
        return;
    }
    math::Vec3 world(pos);
    math::Vec3 screen;
    g_Wld->m_GfxObj->getSceneObj()->m_Camera->calcScreenPos(&screen, world);
    // From the centre of a 1920 x 1080 screen, y up.
    f32 x = screen.get_x() * 960.0f + 960.0f - 960.0f;
    f32 y = screen.get_y() * -540.0f + 540.0f - 540.0f;
    part->m_Translate = math::Vec2(x, y);
    part->m_TranslateRate = math::Vec2(x / 1920.0f, y / 1080.0f);
    as::Context::current()->done();
}

static void VAT_Play(u64& work, f32 timeScale) {
    gfx::VatComponent* vat = gfx::FindComponent<gfx::VatComponent>(GetObj(work));
    if (vat == nullptr) {
        as::Context::running()->wait();
        return;
    }
    vat->m_Speed = timeScale;
    vat->m_Time = 0.0f;
    vat->m_IsPlaying = true;
    vat->m_Frame = 0.0f;
    as::Context::current()->done();
}

// 0x710098ded0
static void VAT_ChangeAnime(u64& work, const as::string& animName) {
    gfx::OffscreenComponent* part = gfx::FindComponent<gfx::OffscreenComponent>(GetObj(work));
    if (part == nullptr) {
        as::Context::running()->wait();
        return;
    }
    // Every node hidden, then the animation's node and the background shown.
    part->setVisible(std::string(""), false);
    part->setVisible(std::string(animName.c_str()), true);
    part->setVisible(std::string("Evt_BG"), true);
    as::Context::current()->done();
}

// 0x710098e280
static void VAT_WaitAnimeEnd(u64& work) {
    gfx::VatComponent* vat = gfx::FindComponent<gfx::VatComponent>(GetObj(work));
    if (vat == nullptr) {
        as::Context::running()->wait();
        return;
    }
    bool atStart = vat->m_Frame <= 0.0f;
    bool atEnd = vat->m_Frame >= vat->m_LastFrame;
    bool ended = vat->m_Speed < 0.0f ? atStart : atEnd;
    if (!ended) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

static void VAT_SetFrame(u64& work, f32 frame) {
    gfx::VatComponent* vat = gfx::FindComponent<gfx::VatComponent>(GetObj(work));
    if (vat != nullptr) {
        vat->m_Frame = frame;
    }
    as::Context::current()->done();
}

static f32 VAT_CurFrame(u64& work) {
    gfx::VatComponent* vat = gfx::FindComponent<gfx::VatComponent>(GetObj(work));
    if (vat == nullptr) {
        as::Context::running()->wait();
        return 0.0f;
    }
    as::Context::current()->done();
    return vat->m_Frame;
}

static f32 VAT_EndFrame(u64& work) {
    gfx::VatComponent* vat = gfx::FindComponent<gfx::VatComponent>(GetObj(work));
    if (vat == nullptr) {
        as::Context::running()->wait();
        return 0.0f;
    }
    as::Context::current()->done();
    return vat->m_LastFrame;
}

static void Show() {
    ui::g_Manager->m_KpaUI->show();
    as::Context::current()->done();
}

// 0x710098e880
static void Hide() {
    ui::hud::KpaUI* kpa = ui::g_Manager->m_KpaUI;
    kpa->m_KeyLayer.refresh();
    kpa->m_ButtonLayer.refresh();
    as::Context::current()->done();
}

static void KeySettingHide() {
    ui::g_Manager->m_KpaUI->keySettingHide();
    as::Context::current()->done();
}

static void KeySettingGround() {
    ui::g_Manager->m_KpaUI->keySettingGround();
    as::Context::current()->done();
}

static void KeySettingSea() {
    ui::g_Manager->m_KpaUI->keySettingSea();
    as::Context::current()->done();
}

static void KeySettingPaper() {
    ui::g_Manager->m_KpaUI->keySettingPaper();
    as::Context::current()->done();
}

static void KeySettingRoll() {
    ui::g_Manager->m_KpaUI->keySettingRoll();
    as::Context::current()->done();
}

static void KeySettingPlane() {
    ui::g_Manager->m_KpaUI->keySettingPlane();
    as::Context::current()->done();
}

static void SetScore(s32 score) {
    ui::Layer& body = ui::g_Manager->m_KpaUI->m_KeyLayer;
    body.setText("Txt_Score_Num", "KPA_Info_Score_Num", score, 0, 0, 0, 0);
    body.setText("Txt_Score_Num_Sdw", "KPA_Info_Score_Num", score, 0, 0, 0, 0);
    as::Context::current()->done();
}

static void SetCoin(s32 coin) {
    ui::Layer& body = ui::g_Manager->m_KpaUI->m_KeyLayer;
    body.setText("Txt_Coin_Num", "KPA_Info_Coin_Num", coin, 0, 0, 0, 0);
    body.setText("Txt_Coin_Num_Sdw", "KPA_Info_Coin_Num", coin, 0, 0, 0, 0);
    as::Context::current()->done();
}

static void SetAnimeSpeed(f32 speed) {
    ui::hud::KpaUI* kpa = ui::g_Manager->m_KpaUI;
    if (!kpa->m_KeyLayer.m_Parts.empty()) {
        gfx::ModelAnim* anim = kpa->m_KeyLayer.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr) {
            anim->m_Speed = speed;
        }
    }
    as::Context::current()->done();
}

static void SetTime(s32 time) {
    ui::Layer& body = ui::g_Manager->m_KpaUI->m_KeyLayer;
    body.setText("Txt_Time_Num", "KPA_Info_Time_Num", time, 0, 0, 0, 0);
    body.setText("Txt_Time_Num_Sdw", "KPA_Info_Time_Num", time, 0, 0, 0, 0);
    as::Context::current()->done();
}

static void SetWorld(s32 world, s32 stage) {
    ui::Layer& body = ui::g_Manager->m_KpaUI->m_KeyLayer;
    body.setText("Txt_World_Num", "KPA_Info_World_Num", world, stage, 0, 0, 0);
    body.setText("Txt_World_Num_Sdw", "KPA_Info_World_Num", world, stage, 0, 0, 0);
    as::Context::current()->done();
}

static void DispLife(bool enable) {
    ui::hud::KpaUI* kpa = ui::g_Manager->m_KpaUI;
    kpa->m_LifeShown = enable;
    ui::Layer& body = kpa->m_KeyLayer;
    body.playAnim(enable ? "Info_kpa_Life_On" : "Info_kpa_Life_Off", 1, false, false, false);
    if (enable) {
        body.showLocator("Lct_KPA");
    } else {
        body.hideLocator("Lct_KPA");
    }
    as::Context::current()->done();
}

// The script API.
static as::RegisterNamespace s_Namespace("ui::hud");
static as::RegisterGlobalProperty s_GOR2EKI("ui::hud", "const as_s32 GOR2EKI", &ui::hud::GOR2EKI);
static as::RegisterGlobalProperty s_EKI2PIK("ui::hud", "const as_s32 EKI2PIK", &ui::hud::EKI2PIK);
static as::RegisterGlobalProperty s_PIK2EKI("ui::hud", "const as_s32 PIK2EKI", &ui::hud::PIK2EKI);
static as::RegisterGlobalProperty s_EKI2GOR("ui::hud", "const as_s32 EKI2GOR", &ui::hud::EKI2GOR);
static as::RegisterGlobalProperty s_Ranperu_NoKey("ui::hud", "const as_s32 Ranperu_NoKey", &ui::hud::Ranperu_NoKey);
static as::RegisterGlobalProperty s_Ranperu_HaveKey("ui::hud", "const as_s32 Ranperu_HaveKey", &ui::hud::Ranperu_HaveKey);
static as::RegisterGlobalProperty s_Password("ui::hud", "const as_s32 Password", &ui::hud::Password);
static as::RegisterGlobalProperty s_Ranking("ui::hud", "const as_s32 Ranking", &ui::hud::Ranking);
static as::RegisterGlobalProperty s_Exhibition("ui::hud", "const as_s32 Exhibition", &ui::hud::Exhibition);
static as::RegisterGlobalProperty s_UseItemResult_None("ui::hud", "const as_s32 UseItemResult_None", &ui::hud::UseItemResult_None);
static as::RegisterGlobalProperty s_UseItemResult_Decide("ui::hud", "const as_s32 UseItemResult_Decide", &ui::hud::UseItemResult_Decide);
static as::RegisterGlobalProperty s_UseItemResult_Cancel("ui::hud", "const as_s32 UseItemResult_Cancel", &ui::hud::UseItemResult_Cancel);
static as::RegisterGlobalProperty s_UseItemResult_Menu("ui::hud", "const as_s32 UseItemResult_Menu", &ui::hud::UseItemResult_Menu);
static as::RegisterGlobalFunction s_IsCompleteMonosiri("ui::hud", asFUNCTION(IsCompleteMonosiri), "bool IsCompleteMonosiri()");
static as::RegisterGlobalFunction s_IsCompleteBadge("ui::hud", asFUNCTION(IsCompleteBadge), "bool IsCompleteBadge()");
static as::RegisterGlobalFunction s_IsCompleteCooking("ui::hud", asFUNCTION(IsCompleteCooking), "bool IsCompleteCooking()");
static as::RegisterGlobalFunction s_WinOpenEnable("ui::hud", asFUNCTION(WinOpenEnable), "void WinOpenEnable()");
static as::RegisterGlobalFunction s_WinOpenDisable("ui::hud", asFUNCTION(WinOpenDisable), "void WinOpenDisable()");
static as::RegisterGlobalFunction s_WaitStatus("ui::hud", asFUNCTION(WaitStatus), "void WaitStatus()");
static as::RegisterGlobalFunction s_WinCheck("ui::hud", asFUNCTION(WinCheck), "bool WinCheck()");
static as::RegisterGlobalFunction s_StatusForceUpdate("ui::hud", asFUNCTION(StatusForceUpdate), "void StatusForceUpdate()");
static as::RegisterGlobalFunction s_StatusCoinIsStabled("ui::hud", asFUNCTION(StatusCoinIsStabled), "bool StatusCoinIsStabled()");
static as::RegisterGlobalFunction s_StatusCoinHold("ui::hud", asFUNCTION(StatusCoinHold), "void StatusCoinHold(bool flag)");
static as::RegisterGlobalFunction s_StatusForceOpen("ui::hud", asFUNCTION(StatusForceOpen), "void StatusForceOpen()");
static as::RegisterGlobalFunction s_StatusForceOff("ui::hud", asFUNCTION(StatusForceOff), "void StatusForceOff()");
static as::RegisterGlobalFunction s_StatusForceClose("ui::hud", asFUNCTION(StatusForceClose), "void StatusForceClose()");
static as::RegisterGlobalFunction s_StatusWinDispOn("ui::hud", asFUNCTION(StatusWinDispOn), "void StatusWinDispOn()");
static as::RegisterGlobalFunction s_StatusWinDispOff("ui::hud", asFUNCTION(StatusWinDispOff), "void StatusWinDispOff()");
static as::RegisterGlobalFunction s_StatusIsClose("ui::hud", asFUNCTION(StatusIsClose), "bool StatusIsClose()");
static as::RegisterGlobalFunction s_StatusOpenStatusOnly("ui::hud", asFUNCTION(StatusOpenStatusOnly), "void StatusOpenStatusOnly()");
static as::RegisterGlobalFunction s_StatusFlash("ui::hud", asFUNCTION(StatusFlash), "void StatusFlash(bool mario, bool party=false, bool fp=false, bool sp=false)");
static as::RegisterGlobalFunction s_StatusFlashCoin("ui::hud", asFUNCTION(StatusFlashCoin), "void StatusFlashCoin()");
static as::RegisterGlobalFunction s_StatusFlashStarPoint("ui::hud", asFUNCTION(StatusFlashStarPoint), "void StatusFlashStarPoint()");
static as::RegisterGlobalFunction s_StatusFlashWait("ui::hud", asFUNCTION(StatusFlashWait), "void StatusFlashWait()");
static as::RegisterGlobalFunction s_StatusMonteOn("ui::hud", asFUNCTION(StatusMonteOn), "void StatusMonteOn(bool onlyLayout=false)");
static as::RegisterGlobalFunction s_StatusMonteOff("ui::hud", asFUNCTION(StatusMonteOff), "void StatusMonteOff()");
static as::RegisterGlobalFunction s_StatusMonteGetChanging("ui::hud", asFUNCTION(StatusMonteGetChanging), "int StatusMonteGetChanging()");
static as::RegisterGlobalFunction s_StatusShineOn("ui::hud", asFUNCTION(StatusShineOn), "void StatusShineOn()");
static as::RegisterGlobalFunction s_StatusShineOff("ui::hud", asFUNCTION(StatusShineOff), "void StatusShineOff()");
static as::RegisterGlobalFunction s_StatusStarPieceOn("ui::hud", asFUNCTION(StatusStarPieceOn), "void StatusStarPieceOn()");
static as::RegisterGlobalFunction s_StatusStarPieceOff("ui::hud", asFUNCTION(StatusStarPieceOff), "void StatusStarPieceOff()");
static as::RegisterGlobalFunction s_StatusItemOn("ui::hud", asFUNCTION(StatusItemOn), "void StatusItemOn()");
static as::RegisterGlobalFunction s_StatusItemOff("ui::hud", asFUNCTION(StatusItemOff), "void StatusItemOff()");
static as::RegisterGlobalFunction s_StatusItemOn_yuu("ui::hud", asFUNCTION(StatusItemOn_yuu), "void StatusItemOn_yuu()");
static as::RegisterGlobalFunction s_StatusItemOff_yuu("ui::hud", asFUNCTION(StatusItemOff_yuu), "void StatusItemOff_yuu()");
static as::RegisterGlobalFunction s_ExplainSetItem("ui::hud", asFUNCTION(ExplainSetItem), "void ExplainSetItem(const as::string& item_id)");
static as::RegisterGlobalFunction s_ExplainIn("ui::hud", asFUNCTION(ExplainIn), "void ExplainIn()");
static as::RegisterGlobalFunction s_ExplainOut("ui::hud", asFUNCTION(ExplainOut), "void ExplainOut()");
static as::RegisterGlobalFunction s_ExplainEnableControl("ui::hud", asFUNCTION(ExplainEnableControl), "void ExplainEnableControl(bool enable)");
static as::RegisterGlobalFunction s_SkipOn("ui::hud", asFUNCTION(SkipOn), "void SkipOn()");
static as::RegisterGlobalFunction s_SkipOff("ui::hud", asFUNCTION(SkipOff), "void SkipOff()");
static as::RegisterGlobalFunction s_CreateSkip("ui::hud", asFUNCTION(CreateSkip), "void CreateSkip()");
static as::RegisterGlobalFunction s_DestroySkip("ui::hud", asFUNCTION(DestroySkip), "void DestroySkip()");
static as::RegisterGlobalFunction s_StartDemoIncomingMail("ui::hud", asFUNCTION(StartDemoIncomingMail), "void StartDemoIncomingMail()");
static as::RegisterGlobalFunction s_EndDemoIncomingMail("ui::hud", asFUNCTION(EndDemoIncomingMail), "void EndDemoIncomingMail()");
static as::RegisterGlobalFunction s_GetCaptionCourseName("ui::hud", asFUNCTION(GetCaptionCourseName), "const as::string GetCaptionCourseName()");
static as::RegisterGlobalFunction s_OpenCaption("ui::hud", asFUNCTION(OpenCaption), "void OpenCaption()");
static as::RegisterGlobalFunction s_OpenCaptionEvent("ui::hud", asFUNCTION(OpenCaptionEvent), "void OpenCaptionEvent()");
static as::RegisterGlobalFunction s_SetCaption("ui::hud", asFUNCTIONPR(SetCaption, (const as::string&, const as::string&, bool, bool), void), "void SetCaption(const as::string& msgLabel, const as::string& stayMsgLabel, bool overwrite=true, bool openRequest=true)");
static as::RegisterGlobalFunction s_SetCaption2("ui::hud", asFUNCTIONPR(SetCaption, (const as::string&, bool, bool), void), "void SetCaption(const as::string& msgLabel, bool overwrite=true, bool openRequest=true)");
static as::RegisterGlobalFunction s_CloseCaption("ui::hud", asFUNCTION(CloseCaption), "void CloseCaption()");
static as::RegisterGlobalFunction s_StopCaption("ui::hud", asFUNCTION(StopCaption), "void StopCaption(bool flag)");
static as::RegisterGlobalFunction s_OpenTelop("ui::hud", asFUNCTION(OpenTelop), "void OpenTelop(const as::string& msgLabel, int posIndex=3, int msec=4000)");
static as::RegisterGlobalFunction s_GetLectureWait("ui::hud", asFUNCTION(GetLectureWait), "int GetLectureWait()");
static as::RegisterGlobalFunction s_ShowKeyboard("ui::hud", asFUNCTION(ShowKeyboard), "string ShowKeyboard()");
static as::RegisterGlobalFunction s_BeginKeyboard("ui::hud", asFUNCTION(BeginKeyboard), "void BeginKeyboard(int type)");
static as::RegisterGlobalFunction s_WaitKeyboard("ui::hud", asFUNCTION(WaitKeyboard), "string WaitKeyboard()");
static as::RegisterGlobalFunction s_EndKeyboard("ui::hud", asFUNCTION(EndKeyboard), "void EndKeyboard()");
static as::RegisterGlobalFunction s_SetupToOffScreenKeyboard("ui::hud", asFUNCTION(SetupToOffScreenKeyboard), "void SetupToOffScreenKeyboard()");
static as::RegisterGlobalFunction s_BeginTouRanking("ui::hud", asFUNCTION(BeginTouRanking), "void BeginTouRanking(int type)");
static as::RegisterGlobalFunction s_WaitTouRanking("ui::hud", asFUNCTION(WaitTouRanking), "int WaitTouRanking()");
static as::RegisterGlobalFunction s_EndTouRanking("ui::hud", asFUNCTION(EndTouRanking), "void EndTouRanking()");
static as::RegisterGlobalFunction s_GetAcMasterMessage("ui::hud", asFUNCTION(GetAcMasterMessage), "as::string GetAcMasterMessage(int index)");
static as::RegisterGlobalFunction s_IsAcMasterAllOpen("ui::hud", asFUNCTION(IsAcMasterAllOpen), "bool IsAcMasterAllOpen()");
static as::RegisterGlobalFunction s_AcMasterSetFlag("ui::hud", asFUNCTION(AcMasterSetFlag), "void AcMasterSetFlag()");
static as::RegisterGlobalFunction s_GetAcMasterPictureIndex("ui::hud", asFUNCTION(GetAcMasterPictureIndex), "int GetAcMasterPictureIndex(int index)");
static as::RegisterGlobalFunction s_OpenMap("ui::hud", asFUNCTION(OpenMap), "void OpenMap(const as::string& mapId)");
static as::RegisterGlobalFunction s_UseItemOpen("ui::hud", asFUNCTION(UseItemOpen), "void UseItemOpen(const as::string& item_id)");
static as::RegisterGlobalFunction s_UseItemWait("ui::hud", asFUNCTION(UseItemWait), "void UseItemWait()");
static as::RegisterGlobalFunction s_UseItemGetResult("ui::hud", asFUNCTION(UseItemGetResult), "int UseItemGetResult()");
static as::RegisterGlobalFunction s_UseItemClose("ui::hud", asFUNCTION(UseItemClose), "void UseItemClose()");
static as::RegisterNamespace s_Namespace2("ui::model");
static as::RegisterGlobalFunction s_Create("ui::model", asFUNCTIONPR(Create, (u64&, const as::string&, bool), void), "void Create(as_u64& work, const as::string& modelID, bool priority=false)");
static as::RegisterGlobalFunction s_Create2("ui::model", asFUNCTIONPR(Create, (const as::string&, bool), u64), "as_u64 Create(const as::string& modelID, bool priority=false)");
static as::RegisterGlobalFunction s_CreateToEarlyScene("ui::model", asFUNCTION(CreateToEarlyScene), "void CreateToEarlyScene(as_u64& work, const as::string& modelID )");
static as::RegisterGlobalFunction s_CreateToMonitorScene("ui::model", asFUNCTION(CreateToMonitorScene), "void CreateToMonitorScene(as_u64& work, const as::string& modelID)");
static as::RegisterGlobalFunction s_CreateTo3DScene("ui::model", asFUNCTION(CreateTo3DScene), "void CreateTo3DScene(as_u64& work, const as::string& modelID)");
static as::RegisterGlobalFunction s_CreateToOffScreenScene("ui::model", asFUNCTION(CreateToOffScreenScene), "void CreateToOffScreenScene(as_u64& work, const as::string& modelID)");
static as::RegisterGlobalFunction s_IsDebugHideDemoBln("ui::model", asFUNCTION(IsDebugHideDemoBln), "bool IsDebugHideDemoBln()");
static as::RegisterGlobalFunction s_CreateToFadeScene("ui::model", asFUNCTION(CreateToFadeScene), "void CreateToFadeScene(as_u64& work, const as::string& modelID)");
static as::RegisterGlobalFunction s_CreateToVirtualScene("ui::model", asFUNCTION(CreateToVirtualScene), "void CreateToVirtualScene(as_u64& work, const as::string& modelID)");
static as::RegisterGlobalFunction s_Show("ui::model", asFUNCTIONPR(Show, (u64&), void), "void Show(as_u64& work)");
static as::RegisterGlobalFunction s_Hide("ui::model", asFUNCTIONPR(Hide, (u64&), void), "void Hide(as_u64& work)");
static as::RegisterGlobalFunction s_SetPos("ui::model", asFUNCTIONPR(SetPos, (u64&, f32, f32, f32), void), "void SetPos(as_u64& work, float x, float y, float z=0)");
static as::RegisterGlobalFunction s_SetPos2("ui::model", asFUNCTIONPR(SetPos, (u64&, math::Vec3&), void), "void SetPos(as_u64& work, math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetPos3("ui::model", asFUNCTIONPR(SetPos, (u64&, const as::string&, math::Vec3&), void), "void SetPos(as_u64& work, const as::string& node, math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetScale("ui::model", asFUNCTION(SetScale), "void SetScale(as_u64& work, math::Vec3& scale)");
static as::RegisterGlobalFunction s_SetRot("ui::model", asFUNCTIONPR(SetRot, (u64&, f32, f32, f32), void), "void SetRot(as_u64& work, float x, float y, float z)");
static as::RegisterGlobalFunction s_SetRot2("ui::model", asFUNCTIONPR(SetRot, (u64&, math::Vec3&), void), "void SetRot(as_u64& work, math::Vec3& rotate)");
static as::RegisterGlobalFunction s_SetRot3("ui::model", asFUNCTIONPR(SetRot, (u64&, const as::string&, math::Vec3&), void), "void SetRot(as_u64& work, const as::string& node, math::Vec3& rotate)");
static as::RegisterGlobalFunction s_SetTextLineHeight("ui::model", asFUNCTION(SetTextLineHeight), "void SetTextLineHeight(as_u64& work, const as::string& node, int height)");
static as::RegisterGlobalFunction s_SetTextCursor("ui::model", asFUNCTION(SetTextCursor), "void SetTextCursor(as_u64& work, const as::string& node, float x, float y)");
static as::RegisterGlobalFunction s_SetTextDrawFlagLeft("ui::model", asFUNCTION(SetTextDrawFlagLeft), "void SetTextDrawFlagLeft(as_u64& work, const as::string& node)");
static as::RegisterGlobalFunction s_SetText("ui::model", asFUNCTIONPR(SetText, (u64&, const as::string&, const as::string&), void), "void SetText(as_u64& work, const as::string& node, const as::string& msgLabel)");
static as::RegisterGlobalFunction s_SetText2("ui::model", asFUNCTIONPR(SetText, (u64&, const as::string&, const as::string&, s32), void), "void SetText(as_u64& work, const as::string& node, const as::string& msgLabel, int value)");
static as::RegisterGlobalFunction s_SetText3("ui::model", asFUNCTIONPR(SetText, (u64&, const as::string&, const as::string&, s32, s32), void), "void SetText(as_u64& work, const as::string& node, const as::string& msgLabel, int value1, int value2)");
static as::RegisterGlobalFunction s_SetText4("ui::model", asFUNCTIONPR(SetText, (u64&, const as::string&, const as::string&, s32, s32, s32), void), "void SetText(as_u64& work, const as::string& node, const as::string& msgLabel, int value1, int value2, int value3)");
static as::RegisterGlobalFunction s_SetText5("ui::model", asFUNCTIONPR(SetText, (u64&, const as::string&, const as::string&, const as::string&, s32), void), "void SetText(as_u64& work, const as::string& node, const as::string& msgLabel, const as::string& value1, int value2=0)");
static as::RegisterGlobalFunction s_SetBindTextChar("ui::model", asFUNCTION(SetBindTextChar), "float SetBindTextChar(as_u64& work, const as::string& lct, const as::string& node, const as::string& msgLabel, int count=0, int value0=0)");
static as::RegisterGlobalFunction s_SetBindText("ui::model", asFUNCTIONPR(SetBindText, (u64&, const as::string&, const as::string&, const as::string&), void), "void SetBindText(as_u64& work, const as::string& lct, const as::string& node, const as::string& msgLabel)");
static as::RegisterGlobalFunction s_SetBindText2("ui::model", asFUNCTIONPR(SetBindText, (u64&, const as::string&, const as::string&, const as::string&, s32, s32, s32), void), "void SetBindText(as_u64& work, const as::string& lct, const as::string& node, const as::string& msgLabel, int value, int value1=0, int value2=0)");
static as::RegisterGlobalFunction s_CalcTextWidth("ui::model", asFUNCTION(CalcTextWidth), "int CalcTextWidth(as_u64& work, const as::string& node, const as::string& msgLabel)");
static as::RegisterGlobalFunction s_ChangeAnime("ui::model", asFUNCTIONPR(ChangeAnime, (u64&, const as::string&, s32, bool), void), "void ChangeAnime(as_u64& work, const as::string& anime, int index=0, bool force=false)");
static as::RegisterGlobalFunction s_ChangeAnime2("ui::model", asFUNCTIONPR(ChangeAnime, (u64&, const as::string&, const as::string&, s32, bool), void), "void ChangeAnime(as_u64& work, const as::string& lct, const as::string& anime, int index=0, bool force=false)");
static as::RegisterGlobalFunction s_SetAnimeSpeed("ui::model", asFUNCTIONPR(SetAnimeSpeed, (u64&, f32, s32), void), "void SetAnimeSpeed(as_u64& work, float step, int index=0)");
static as::RegisterGlobalFunction s_SetAnimeSpeed2("ui::model", asFUNCTIONPR(SetAnimeSpeed, (u64&, const as::string&, f32, s32), void), "void SetAnimeSpeed(as_u64& work, const as::string& lct, float step, int index=0)");
static as::RegisterGlobalFunction s_SetAnimeFrame("ui::model", asFUNCTIONPR(SetAnimeFrame, (u64&, f32, s32), void), "void SetAnimeFrame(as_u64& work, float frame, int index=0)");
static as::RegisterGlobalFunction s_SetAnimeFrame2("ui::model", asFUNCTIONPR(SetAnimeFrame, (u64&, const as::string&, f32, s32), void), "void SetAnimeFrame(as_u64& work, const as::string& lct, float frame, int index=0)");
static as::RegisterGlobalFunction s_GetAnimeFrameNum("ui::model", asFUNCTIONPR(GetAnimeFrameNum, (u64&, s32), f32), "float GetAnimeFrameNum(as_u64& work, int index = 0)");
static as::RegisterGlobalFunction s_GetAnimeFrameNum2("ui::model", asFUNCTIONPR(GetAnimeFrameNum, (u64&, const as::string&, s32), f32), "float GetAnimeFrameNum(as_u64& work, const as::string& lct, int index = 0)");
static as::RegisterGlobalFunction s_HasAnime("ui::model", asFUNCTION(HasAnime), "bool HasAnime(as_u64& work, const as::string& name)");
static as::RegisterGlobalFunction s_WaitAnimeEnd("ui::model", asFUNCTIONPR(WaitAnimeEnd, (u64&, s32), void), "void WaitAnimeEnd(as_u64& work, int index = 0)");
static as::RegisterGlobalFunction s_WaitAnimeEnd2("ui::model", asFUNCTIONPR(WaitAnimeEnd, (u64&, const as::string&, s32), void), "void WaitAnimeEnd(as_u64& work, const as::string& lct, int index = 0)");
static as::RegisterGlobalFunction s_ChangeImage("ui::model", asFUNCTION(ChangeImage), "void ChangeImage(as_u64& work, const as::string& label)");
static as::RegisterGlobalFunction s_ItemTextureReplace("ui::model", asFUNCTION(ItemTextureReplace), "void ItemTextureReplace(as_u64& work, const as::string& item_id)");
static as::RegisterGlobalFunction s_Show2("ui::model", asFUNCTIONPR(Show, (u64&, const as::string&), void), "void Show(as_u64& work, const as::string& node)");
static as::RegisterGlobalFunction s_Hide2("ui::model", asFUNCTIONPR(Hide, (u64&, const as::string&), void), "void Hide(as_u64& work, const as::string& node)");
static as::RegisterGlobalFunction s_ChangeLayer("ui::model", asFUNCTION(ChangeLayer), "void ChangeLayer(as_u64& work)");
static as::RegisterGlobalFunction s_SetupCoin("ui::model", asFUNCTION(SetupCoin), "void SetupCoin(as_u64& work, int num)");
static as::RegisterGlobalFunction s_CreateLocator("ui::model", asFUNCTIONPR(CreateLocator, (u64&, const as::string&), void), "void CreateLocator(as_u64& work, const as::string& node)");
static as::RegisterGlobalFunction s_CreateLocator2("ui::model", asFUNCTIONPR(CreateLocator, (u64&, const as::string&, const as::string&), void), "void CreateLocator(as_u64& work, const as::string& node, const as::string& lctNode)");
static as::RegisterGlobalFunction s_GetLocatorWorldPos("ui::model", asFUNCTIONPR(GetLocatorWorldPos, (u64&, const as::string&), math::Vec3), "math::Vec3 GetLocatorWorldPos(as_u64& work, const as::string& node)");
static as::RegisterGlobalFunction s_GetLocatorWorldPos2("ui::model", asFUNCTIONPR(GetLocatorWorldPos, (u64&, const as::string&, const as::string&), math::Vec3), "math::Vec3 GetLocatorWorldPos(as_u64& work, const as::string& node, const as::string& lctNode)");
static as::RegisterGlobalFunction s_SetLocatorPos("ui::model", asFUNCTION(SetLocatorPos), "void SetLocatorPos(as_u64& work, const as::string& node, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetLocatorRotate("ui::model", asFUNCTION(SetLocatorRotate), "void SetLocatorRotate(as_u64& work, const as::string& node, const math::Vec3& rot)");
static as::RegisterGlobalFunction s_SetBillboard("ui::model", asFUNCTION(SetBillboard), "void SetBillboard(as_u64& work)");
static as::RegisterGlobalFunction s_Close("ui::model", asFUNCTION(Close), "void Close(as_u64& work)");
static as::RegisterGlobalFunction s_ChangeLayer_Ldr("ui::model", asFUNCTION(ChangeLayer_Ldr), "void ChangeLayer_Ldr( as_u64& work )");
static as::RegisterGlobalFunction s_ChangeLayer_AfterPP2D("ui::model", asFUNCTION(ChangeLayer_AfterPP2D), "void ChangeLayer_AfterPP2D( as_u64& work )");
static as::RegisterGlobalFunction s_ChangeLayer_AfterPPLate("ui::model", asFUNCTION(ChangeLayer_AfterPPLate), "void ChangeLayer_AfterPPLate( as_u64& work )");
static as::RegisterGlobalFunction s_ChangeLayer_Default("ui::model", asFUNCTION(ChangeLayer_Default), "void ChangeLayer_Default( as_u64& work )");
static as::RegisterGlobalFunction s_SetBaseToChangeLayer("ui::model", asFUNCTION(SetBaseToChangeLayer), "void SetBaseToChangeLayer( as_u64& work )");
static as::RegisterGlobalFunction s_MaskFromGfxFilter("ui::model", asFUNCTION(MaskFromGfxFilter), "void MaskFromGfxFilter(as_u64& work)");
static as::RegisterGlobalFunction s_UnmaskFromGfxFilter_Node("ui::model", asFUNCTION(UnmaskFromGfxFilter_Node), "void UnmaskFromGfxFilter_Node(as_u64& work, const ::string& node_name)");
static as::RegisterGlobalFunction s_MaskFromAfterUI_Node("ui::model", asFUNCTION(MaskFromAfterUI_Node), "void MaskFromAfterUI_Node(as_u64& work, const ::string& node_name)");
static as::RegisterGlobalFunction s_ApplyGlowFilter("ui::model", asFUNCTION(ApplyGlowFilter), "void ApplyGlowFilter(as_u64& work, const ::string& node_name, bool apply )");
static as::RegisterGlobalFunction s_SetTargetMonitorID("ui::model", asFUNCTION(SetTargetMonitorID), "void SetTargetMonitorID(as_u64& work, int targetMonitorId )");
static as::RegisterGlobalFunction s_OffScreenBindCaptureTex("ui::model", asFUNCTION(OffScreenBindCaptureTex), "void OffScreenBindCaptureTex(as_u64& work, const as::string& node, int captureIndex, bool isBeforeTex )");
static as::RegisterGlobalFunction s_OffScreenSetVisible("ui::model", asFUNCTION(OffScreenSetVisible), "void OffScreenSetVisible(as_u64& work, const as::string& node, bool isVisible )");
static as::RegisterGlobalFunction s_OffscreenChangeRenderType("ui::model", asFUNCTION(OffscreenChangeRenderType), "void OffscreenChangeRenderType( as_u64& work, int renderType )");
static as::RegisterGlobalFunction s_OffscreenChangeDepthCompType("ui::model", asFUNCTION(OffscreenChangeDepthCompType), "void OffscreenChangeDepthCompType(as_u64& work, int depthCompType )");
static as::RegisterGlobalFunction s_Offscreen_BlendCaptureTex("ui::model", asFUNCTION(Offscreen_BlendCaptureTex), "void Offscreen_BlendCaptureTex(as_u64& work, float blendRate, bool isBeforeTex)");
static as::RegisterGlobalFunction s_Offscreen_EnableBlendToFrameBuffer("ui::model", asFUNCTION(Offscreen_EnableBlendToFrameBuffer), "void Offscreen_EnableBlendToFrameBuffer(as_u64& work, bool enable )");
static as::RegisterGlobalFunction s_Offscreen_BlendPixelPattern("ui::model", asFUNCTION(Offscreen_BlendPixelPattern), "void Offscreen_BlendPixelPattern(as_u64& work, int blendPixelPattern )");
static as::RegisterGlobalFunction s_Offscreen_NonBlendPixelAlphaType("ui::model", asFUNCTION(Offscreen_NonBlendPixelAlphaType), "void Offscreen_NonBlendPixelAlphaType(as_u64& work, int nonBlendPixelAlphaType)");
static as::RegisterGlobalFunction s_OffscreenSetUVScale("ui::model", asFUNCTION(OffscreenSetUVScale), "void OffscreenSetUVScale( as_u64& work, math::Vec2 mulUvScale )");
static as::RegisterGlobalFunction s_OffscreenSetModelScale("ui::model", asFUNCTION(OffscreenSetModelScale), "void OffscreenSetModelScale( as_u64& work, math::Vec2 mulUvScale )");
static as::RegisterGlobalFunction s_OffscreenSetModelScaleZ("ui::model", asFUNCTION(OffscreenSetModelScaleZ), "void OffscreenSetModelScaleZ( as_u64& work, float mulModelScaleZ )");
static as::RegisterGlobalFunction s_OffscreenSettingSize("ui::model", asFUNCTION(OffscreenSettingSize), "void OffscreenSettingSize( as_u64& work, math::Vec2 offscreenSize )");
static as::RegisterGlobalFunction s_OffscreenClip("ui::model", asFUNCTION(OffscreenClip), "void OffscreenClip( as_u64& work, math::Vec3 pos, math::Vec3 scale, bool isCalcEveryTime = false )");
static as::RegisterGlobalFunction s_OffscreenClip_AABB("ui::model", asFUNCTION(OffscreenClip_AABB), "void OffscreenClip_AABB( as_u64& work, math::Vec3 aabbMax, math::Vec3 aabbMin, bool isCalcEveryTime = false )");
static as::RegisterGlobalFunction s_OffscreenClip_Translate("ui::model", asFUNCTION(OffscreenClip_Translate), "void OffscreenClip_Translate( as_u64& work, math::Vec3 pos )");
static as::RegisterGlobalFunction s_VAT_Play("ui::model", asFUNCTION(VAT_Play), "void VAT_Play( as_u64& work, float timeScale = 1.0f)");
static as::RegisterGlobalFunction s_VAT_ChangeAnime("ui::model", asFUNCTION(VAT_ChangeAnime), "void VAT_ChangeAnime( as_u64& work, const ::string& anim_name)");
static as::RegisterGlobalFunction s_VAT_WaitAnimeEnd("ui::model", asFUNCTION(VAT_WaitAnimeEnd), "void VAT_WaitAnimeEnd( as_u64& work )");
static as::RegisterGlobalFunction s_VAT_SetFrame("ui::model", asFUNCTION(VAT_SetFrame), "void VAT_SetFrame( as_u64& work, float frame )");
static as::RegisterGlobalFunction s_VAT_CurFrame("ui::model", asFUNCTION(VAT_CurFrame), "float VAT_CurFrame( as_u64& work )");
static as::RegisterGlobalFunction s_VAT_EndFrame("ui::model", asFUNCTION(VAT_EndFrame), "float VAT_EndFrame( as_u64& work )");
static as::RegisterNamespace s_Namespace3("ui::kpa");
static as::RegisterGlobalFunction s_Show3("ui::kpa", asFUNCTIONPR(Show, (), void), "void Show()");
static as::RegisterGlobalFunction s_Hide3("ui::kpa", asFUNCTIONPR(Hide, (), void), "void Hide()");
static as::RegisterGlobalFunction s_KeySettingHide("ui::kpa", asFUNCTION(KeySettingHide), "void KeySettingHide()");
static as::RegisterGlobalFunction s_KeySettingGround("ui::kpa", asFUNCTION(KeySettingGround), "void KeySettingGround()");
static as::RegisterGlobalFunction s_KeySettingSea("ui::kpa", asFUNCTION(KeySettingSea), "void KeySettingSea()");
static as::RegisterGlobalFunction s_KeySettingPaper("ui::kpa", asFUNCTION(KeySettingPaper), "void KeySettingPaper()");
static as::RegisterGlobalFunction s_KeySettingRoll("ui::kpa", asFUNCTION(KeySettingRoll), "void KeySettingRoll()");
static as::RegisterGlobalFunction s_KeySettingPlane("ui::kpa", asFUNCTION(KeySettingPlane), "void KeySettingPlane()");
static as::RegisterGlobalFunction s_SetScore("ui::kpa", asFUNCTION(SetScore), "void SetScore(int score)");
static as::RegisterGlobalFunction s_SetCoin("ui::kpa", asFUNCTION(SetCoin), "void SetCoin(int coin)");
static as::RegisterGlobalFunction s_SetAnimeSpeed3("ui::kpa", asFUNCTIONPR(SetAnimeSpeed, (f32), void), "void SetAnimeSpeed(float speed)");
static as::RegisterGlobalFunction s_SetTime("ui::kpa", asFUNCTION(SetTime), "void SetTime(int time)");
static as::RegisterGlobalFunction s_SetWorld("ui::kpa", asFUNCTION(SetWorld), "void SetWorld(int world, int stage)");
static as::RegisterGlobalFunction s_DispLife("ui::kpa", asFUNCTION(DispLife), "void DispLife(bool enable)");
