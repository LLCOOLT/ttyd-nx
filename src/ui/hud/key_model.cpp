// ui::hud::KeyModel's setup, a key of the on-screen keyboard (unit ui/hud/key_model). Only the
// lambda it gives its layer is kept here; Keyboard::update inlines the call.

#include "ui/hud/items.h"

#include "gfx/shapes/text_pane.h"
#include "msg/text_writer.h"
#include "nn/font/font_TextWriterBase.h"
#include "ui/ui.h"

namespace ui {
namespace hud {

namespace {

// Prints `length` units of `text` on the text locator `node` of `layer`'s model, from the
// writer's origin.
inline void PrintKeyText(Layer* layer, const char* node, const u16* text, s32 length) {
    UI* ui = layer->findUI(node);
    if (ui == nullptr) {
        return;
    }
    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer;
    writer->StartPrint();
    writer->resetCursor();
    nn::font::TextWriterBase<u16> printer(*writer);
    printer.PrintImpl(text, length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
    writer->EndPrint();
}

}  // namespace

// Inlined into Keyboard::update; the lambda's operator() is below, the rest of its
// std::function is generated.
void KeyModel::setup(Layer* layer) {
    // 0x71009af7ac
    layer->setOnLoaded([this, layer] {
        layer->hide();
        layer->playAnim("Unit_Keyboard_Default", 0, false, false, false);
        layer->findLocator("Lct_C_");
        if (m_TextLength < 1 || layer->m_Model == nullptr) {
            return;
        }
        // The key's character, and its shadow.
        PrintKeyText(layer, "Txt_Word", m_Text, m_TextLength);
        if (layer->m_Model == nullptr) {
            return;
        }
        PrintKeyText(layer, "Txt_Word_N", m_Text, m_TextLength);
    });
}

}  // namespace hud
}  // namespace ui
