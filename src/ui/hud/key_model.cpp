// ui::hud::KeyModel's setup, a key of the on-screen keyboard (unit ui/hud/key_model). Only the
// lambda it gives its layer is kept here; Keyboard::update inlines the call.

#include "ui/hud/items.h"

#include "gfx/shapes/text_pane.h"
#include "msg/text_writer.h"
#include "nn/font/font_TextWriterBase.h"
#include "ui/ui.h"

namespace ui {
namespace hud {

// Prints `length` units of `text` from the cursor of `writer` through a copy of its base writer
// (keyboard.cpp; declared here because ui/hud/items.h is wide). It is inlined here only after the
// link, so the copy's escape into PrintImpl does not untail the closing EndPrint.
void PrintKeyLabel(msg::TextWriter* writer, const u16* text, s32 length);

namespace {

// Prints `length` units of `text` on the text locator `node` of `layer`'s model, from the
// writer's origin.
inline void PrintKeyText(Layer* layer, const char* node, const KeyModel* key) {
    UI* ui = layer->findUI(node);
    if (ui == nullptr) {
        return;
    }
    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
    writer->StartPrint();
    writer->resetCursor();
    PrintKeyLabel(writer, key->m_Text, key->m_TextLength);
    writer->EndPrint();
}

}  // namespace

// Inlined into Keyboard::update; the lambda's operator() is below, the rest of its
// std::function is generated.
void KeyModel::setup(Layer* layer) {
    // 0x71009af7ac
    const std::function<void()> onLoaded = [this, layer] {
        layer->hide();
        layer->playAnim("Unit_Keyboard_Default", 0, false, false, false);
        layer->findLocator("Lct_C_");
        if (m_TextLength < 1) {
            return;
        }
        // The key's character, and its shadow.
        PrintKeyText(layer, "Txt_Word", this);
        PrintKeyText(layer, "Txt_Word_N", this);
    };
    layer->m_OnLoaded = onLoaded;
}

}  // namespace hud
}  // namespace ui
