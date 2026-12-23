// ui::hud::Model, the HUD layouts the ui::model natives drive (RTTI ui::hud::Model). Its members are a unit
// of their own in main, before the natives (after the previous unit's throw stubs, and the natives call them
// out of line).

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

/** The numbers the status bar would show now (src/ui/hud/status_bar.cpp). */
void GetStatusValues(StatusValues* values);

/** The index of icon `name` in the HUD's icon archive (src/ui/hud/win_main.cpp). */
s32 IconGetIndex(const char* name, bool is3d);

/**
 * The scene called `name` of the renderer, or null (src/ui/hud/select_window.cpp: inlined only at the link,
 * so the member addresses computed before the call stay before its loop).
 */
gfx::SceneObj* FindScene(const char* name);

namespace {

/** The text locator called `node` of `model` in `root`; it must exist. */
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

/** The text writer of a text locator. */
inline msg::TextWriter* GetWriter(UI* ui) { return ui->m_TextPane.get()->m_Writer.get(); }

/** The size of the buffer a message is expanded into. */
const s32 TEXT_SIZE = 0x100;

/** Prints `length` units of `text` on `writer` from its origin, in the style of `msgLabel`. */
inline void PrintText(msg::TextWriter* writer, const char* msgLabel, const char16_t* text, s32 length) {
    writer->resetCursor();
    writer->StartPrint();
    msg::SetTextStyle(writer, msgLabel);
    {
        nn::font::TextWriterBase<u16> printer(*writer);
        printer.PrintImpl(msg::AsU16(text), length, 0, nullptr, nullptr);
        writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
    }
    writer->EndPrint();
}

/** The locators of the coin counter's digits, the highest first. */
// FAKE: used keeps the absolute pointers.
__attribute__((used)) static const char* s_CoinDigitLocators[] = {"Lct_01", "Lct_02", "Lct_03", "Lct_04", "Lct_05", "Lct_06"};
const s32 COIN_DIGIT_COUNT = 6;

}  // namespace

Model::Model(Manager* manager) : Item(manager), m_Node(nullptr) {
    m_Loading = false;
    m_Visible = false;
    m_LayoutReady = false;
    m_Node = g_SceneNodes->addNode("Model");
    m_CloseOnMapChange = true;
}

Model::~Model() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

/** Starts loading layout `name`, into the fade scene when `priority`, else into the field's 2D scene. */
void Model::setup(const char* name, bool priority) {
    m_Name = name;
    SceneNode* root = m_Node;
    gfx::SceneObj* scene = priority ? FindScene("fade_scene") : g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
    m_Layer.setup(name, root, scene, true);
    m_Loading = true;
}

/** Starts loading layout `name` into the fade scene. */
void Model::setupToFadeScene(const char* name) {
    m_Name = name;
    m_Layer.setup(name, m_Node, FindScene("fade_scene"), true);
    m_Loading = true;
}

/** Asks the HUD manager to delete the layout. */
void Model::close() {
    m_Loading = false;
    m_Destroy = true;
}

/** Builds the layout once it has loaded; true when that is done. */
bool Model::prepare() {
    if (m_LayoutReady) {
        return true;
    }
    if (!m_Layer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    m_Layer.hide();
    m_LayoutReady = true;
    return true;
}

/** Shows the icon of item `itemId` on the layout. */
void Model::itemTextureReplace(const char* itemId) {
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

/** Makes a locator on bone `lctNode` of the model on locator `node`. */
void Model::createLocator(const char* node, const char* lctNode) {
    m_Layer.getPartModel(node)->createLocator(lctNode);
}

/** The world position of locator `node` of the model on locator `lct`, zero when there is none. */
math::Vec3 Model::getLocatorWorldPos(const char* lct, const char* node) {
    BindModel* part = m_Layer.getPartModel(lct);
    gfx::lct::Locator* locator = part->m_Obj->m_Locators->findLocator(node);
    if (locator != nullptr) {
        return locator->m_WorldPos;
    }
    return math::Vec3Static::Zero();
}

/** Sets where text node `node` starts to print. */
void Model::setTextCursor(const char* node, f32 x, f32 y) {
    GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node))->setOrigin(x, y);
}

/** Aligns text node `node` to the left. */
void Model::setTextDrawFlagLeft(const char* node) {
    // nn::font's vertical-middle flag with the lines left-aligned.
    GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node))->SetDrawFlag(0x100);
}

/** Sets the height of a line of text node `node`. */
void Model::setTextLineHeight(const char* node, s32 height) {
    msg::TextWriter* writer = GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node));
    const nn::font::Font* font = writer->GetFont();
    f32 lineFeed = font != nullptr ? static_cast<f32>(font->GetLineFeed()) : 0.0f;
    writer->SetLineSpace(static_cast<f32>(height) - lineFeed * writer->GetScaleY());
}

/** The width of message `msgLabel` on text node `node`. */
s32 Model::calcTextWidth(const char* node, const char* msgLabel) {
    const u16* text = msg::g_Manager->getText(msgLabel);
    s32 size = msg::g_Manager->getTextSize(msgLabel);
    nn::font::Rectangle rect;
    msg::TextWriter* writer = GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node));
    rect = {};
    writer->CalcStringRect(&rect, text, size >> 1);
    return static_cast<s32>(rect.right - rect.left);
}

/** Prints message `msgLabel` on text node `node`. */
void Model::setText(const char* node, const char* msgLabel) {
    msg::pm2::InsertValues values;
    char16_t text[TEXT_SIZE];
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), msgLabel);
    PrintText(GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node)), msgLabel, text, length);
}

/** The same with one number inserted. */
void Model::setText(const char* node, const char* msgLabel, s32 value) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(value);
    char16_t text[TEXT_SIZE];
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), msgLabel);
    PrintText(GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node)), msgLabel, text, length);
}

/** The same with two numbers. */
void Model::setText(const char* node, const char* msgLabel, s32 value1, s32 value2) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(value1);
    values.values[1] = msg::Message::Value(value2);
    char16_t text[TEXT_SIZE];
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), msgLabel);
    PrintText(GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node)), msgLabel, text, length);
}

/** The same with three numbers. */
void Model::setText(const char* node, const char* msgLabel, s32 value1, s32 value2, s32 value3) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(value1);
    values.values[1] = msg::Message::Value(value2);
    values.values[2] = msg::Message::Value(value3);
    char16_t text[TEXT_SIZE];
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), msgLabel);
    PrintText(GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node)), msgLabel, text, length);
}

/** The same with a text and a number. */
void Model::setText(const char* node, const char* msgLabel, const char* value1, s32 value2) {
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(value1);
    // FAKE: the move assignment of a Value written out byte by byte: main clears the slot's string as the older
    // libc++ does (its flag, then 23 bytes), and the type's address lives on past the delete.
    bool hasHeap = (reinterpret_cast<u8*>(&values.values[1])[0x10] & 1) != 0;
    const std::type_info* ti = &typeid(s32);
    values.values[1].type = ti;
    values.values[1].intValue = value2;
    if (hasHeap) {
        // FAKE: an empty asm reads `ti` here, so that it stays live up to this point.
        FAKE_USE_VOLATILE(ti);
        ::operator delete(reinterpret_cast<void* const*>(&values.values[1])[4]);
    }
    reinterpret_cast<u8*>(&values.values[1])[0x10] = 0;
    u8* v1 = reinterpret_cast<u8*>(__builtin_annotation(reinterpret_cast<uintptr_t>(&values.values[1]), "fake"));
    std::memset(v1 + 0x11, 0, 8);
    std::memset(v1 + 0x18, 0, 8);
    reinterpret_cast<u64*>(&values.values[1])[4] = 0;
    char16_t text[TEXT_SIZE];
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), msgLabel);
    PrintText(GetWriter(GetTextUI(m_Layer.m_Model, m_Layer.m_Root, node)), msgLabel, text, length);
}

/** Prints message `msgLabel` with three numbers on node `node` of the model on locator `lct`. */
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

/**
 * Shows digit `digit` (0 the highest) of the coin counter as `value`, or moves it out of sight for a negative
 * value.
 */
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

/** Shows `num` coins on the layout's digits, at most 999999. */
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
    // FAKE: the digit loop comes after the hiding loop, so its early return is the
    // block right after the bound check (cmp #5; b.ge in main).
    s32 next;
    s32 digit = COIN_DIGIT_COUNT - digits;
    if (coins != 0) {
        goto put_digits;
    }
    setCoinDigit(4, 0);
    next = 5;
hide_rest:
    for (; next < COIN_DIGIT_COUNT; next++) {
        setCoinDigit(next, -1);
    }
    return;
put_digits:
    do {
        setCoinDigit(digit, coins % 10);
        coins /= 10;
        digit++;
    } while (coins != 0);
    if (digit < COIN_DIGIT_COUNT) {
        next = digit;
        goto hide_rest;
    }
}

/** One frame of the layout, shown or hidden as m_Visible says. */
void Model::update() {
    if (!prepare()) {
        return;
    }
    if (m_Visible) {
        m_Layer.show();
    } else {
        m_Layer.hideOutOfLine();
    }
    m_Layer.update();
}

}  // namespace hud
}  // namespace ui
