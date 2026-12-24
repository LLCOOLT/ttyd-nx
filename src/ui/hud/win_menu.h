#pragma once

// Helpers shared by the pause menu's files (src/ui/hud/win_root.cpp, win_mario.cpp, win_item.cpp, win_log.cpp),
// each of which has its own copy.

#include <cstring>

#include "msg/manager.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "ui/hud/win_root.h"
#include "ui/hud/win_model.h"
#include "ui/layer.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/data/ui_mail_data.h"
#include "wld/fld/item/data.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res.h"

namespace ui {
namespace hud {
namespace {

/** Plays a menu sound effect. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void PlayMenuSe(const char* name) {
    snd::se::Play("", name, snd::Fade(0.0f), 0.0f, 1.0f);
}

/** The item data of item `id` (an index into the item table), or null when the table is missing. */
inline const wld::fld::item::ItemData* GetItemData(s16 id) {
    const wld::fld::item::ItemData* data = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    return data != nullptr ? &data[id] : nullptr;
}

/** The item data of item `index`, an int here (GetItemData takes the item's 16-bit id). */
inline const wld::fld::item::ItemData* GetItemDataAt(s32 index) {
    const wld::fld::item::ItemData* data = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    return data != nullptr ? &data[index] : nullptr;
}

/** Orders two items by their kind, first to last. */
inline s32 CompareKind(s16 a, s16 b) {
    if (GetItemData(a)->kindOrder > GetItemData(b)->kindOrder) {
        return 1;
    }
    return -(GetItemData(a)->kindOrder < GetItemData(b)->kindOrder);
}

/** Orders two items by their kind, last to first. */
inline s32 CompareKindReverse(s16 a, s16 b) {
    if (GetItemData(a)->kindOrder < GetItemData(b)->kindOrder) {
        return 1;
    }
    return -(GetItemData(a)->kindOrder > GetItemData(b)->kindOrder);
}

/** Moves the layout of menu `menu` to the place of sheet `index` of the stack, at depth `z`, once it is built. */
inline void SetMenuPos(s32 menu, const WinWork* wp, s32 index, f32 z) {
    if (static_cast<u32>(menu) < WIN_MENU_COUNT && !g_WinModel.m_Menus[menu].m_Parts.empty() &&
        g_WinModel.m_Menus[menu].m_Model != nullptr) {
        const WinSheet& sheet = wp->sheets[index];
        float32x4_t pos = {sheet.x, sheet.y, z, 0.0f};
        g_WinModel.m_Menus[menu].m_Model->m_Translate = pos;
    }
}

/** Moves the layout of menu `menu` to (x, y, z) once it is built. */
inline void SetMenuPos(s32 menu, f32 x, f32 y, f32 z) {
    if (static_cast<u32>(menu) < WIN_MENU_COUNT && !g_WinModel.m_Menus[menu].m_Parts.empty() &&
        g_WinModel.m_Menus[menu].m_Model != nullptr) {
        float32x4_t pos = {x, y, z, 0.0f};
        g_WinModel.m_Menus[menu].m_Model->m_Translate = pos;
    }
}

/** Moves the layout of menu `menu` to the place of `sheet`, at depth `z`, once it is built. */
inline void SetMenuPos(s32 menu, const WinSheet& sheet, f32 z) {
    if (static_cast<u32>(menu) < WIN_MENU_COUNT && !g_WinModel.m_Menus[menu].m_Parts.empty() &&
        g_WinModel.m_Menus[menu].m_Model != nullptr) {
        float32x4_t pos = {sheet.x, sheet.y, z, 0.0f};
        g_WinModel.m_Menus[menu].m_Model->m_Translate = pos;
    }
}

/** Prints message `label` on text node `node` of the part on locator `part` of `layer`. */
inline void SetPartLabel(Layer* layer, const char* part, const char* node, const char* label) {
    UI* ui = layer->findUI(part, node);
    if (ui != nullptr) {
        msg::TextWriter* writer = ui->m_TextPane.operator->()->m_Writer.get();
        writer->StartPrint();
        writer->resetCursor();
        msg::PrintLabel(writer, label);
        writer->EndPrint();
    }
}

/** The data of the letter called `name`, or null. */
inline const wld::fld::data::UIMailData* FindMailData(const char* name) {
    if (name == nullptr) {
        return nullptr;
    }
    fs::ElfFile* file = g_Wld->m_UiData.getAs<wld::res::ResElf>()->m_File;
    if (file == nullptr) {
        return nullptr;
    }
    const wld::fld::data::UIMailData* data =
        static_cast<const wld::fld::data::UIMailData*>(file->getSymbol("wld::fld::data::s_UIMailData"));
    if (data == nullptr) {
        return nullptr;
    }
    for (; data->name != nullptr; data++) {
        if (std::strcmp(data->name, name) == 0) {
            return data;
        }
    }
    return nullptr;
}

/** Shows the layer and its parts (a copy of Layer::show). */
// FAKE: a copy in this header is inlined earlier, so that the callers read the layer's model again after it.
inline void ShowLayer(Layer& layer) {
    for (const std::unique_ptr<BindModel>& part : layer.m_Parts) {
        part->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
    }
    if (layer.m_ScissorTop != nullptr) {
        layer.m_ScissorTop->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
    if (layer.m_ScissorBottom != nullptr) {
        layer.m_ScissorBottom->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
}

/** Shows the thin black fade just behind a window at depth `z` and fades it in. */
inline void FadeInBehind(f32 z) {
    Layer& fade = g_WinModel.m_Fade;
    if (fade.m_Parts.empty()) {
        return;
    }
    if (!fade.isShown()) {
        ShowLayer(fade);
    }
    if (fade.m_Model != nullptr) {
        fade.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, z - 1.0f, 0.0f};
    }
    fade.playAnim("Fade_Thin_Black_In", 0, false, false, false);
}

/** What GetItemIndex returns for a name the item table does not have: -1 once it is an int. */
const u32 ITEM_INDEX_NONE = 0xffffffff;

/** The index of the item called `name` in the item table, or ITEM_INDEX_NONE. */
inline size_t GetItemIndex(const char* name) {
    typedef snd::fnd::StringFind<const wld::fld::item::ItemData> Table;
    const Table& table = wld::fld::data::g_ItemFind;
    if (table.m_Sorted == nullptr) {
        return ITEM_INDEX_NONE;
    }
    u32 hash = snd::fnd::CalcCrc32(name, 0);
    Table::SearchData** found = Table::Search(table.m_Sorted, table.m_Count, hash, name, 0);
    if (found == nullptr) {
        return ITEM_INDEX_NONE;
    }
    // The distance in bytes is divided as an unsigned number.
    const u8* first = reinterpret_cast<const u8*>(table.m_SearchData);
    return static_cast<size_t>(reinterpret_cast<const u8*>(*found) - first) / sizeof(Table::SearchData);
}

}  // namespace
}  // namespace hud
}  // namespace ui
