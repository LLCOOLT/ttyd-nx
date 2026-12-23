// UILayer: a UIModel with a layout. In main its code sits in a unit of its own after UIModel's:
// ~UILayer reaches UIModel's vtable through the GOT (0x71006ad970).
#include "wld/btl/ui/ui.h"

#include "gfx/model_obj.h"
#include "gfx/srt.h"
#include "math/interp.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/os/os_Tick.h"
#include <cstddef>
#include <cstdio>
#include "fake.h"

#include "fade/fade.h"
#include "fs/manager.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/res/manager.h"
#include "wld/res/res_light.h"
#include "wld/res/res_model.h"
#include "wld/res/res_texture.h"
#include "snd/sound_signal.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/unit/state.h"
#include "sys/time/manager.h"
#include "wld/btl/ui/ui_air_gauge.h"
#include "wld/btl/ui/ui_bakugame.h"
#include "wld/btl/ui/ui_button_down.h"
#include "wld/btl/ui/ui_caption.h"
#include "wld/btl/ui/ui_deka.h"
#include "wld/btl/ui/ui_gauge_timing.h"
#include "wld/btl/ui/ui_gauge_timing2.h"
#include "wld/btl/ui/ui_genki.h"
#include "wld/btl/ui/ui_keep_left.h"
#include "wld/btl/ui/ui_monosiri_target.h"
#include "wld/btl/ui/ui_muki.h"
#include "wld/btl/ui/ui_none.h"
#include "wld/btl/ui/ui_pendulum_crane_timing.h"
#include "wld/btl/ui/ui_power_gauge.h"
#include "wld/btl/ui/ui_power_gauge_lv2.h"
#include "wld/btl/ui/ui_repeat_dly.h"
#include "wld/btl/ui/ui_repeat_dly_lv.h"
#include "wld/btl/ui/ui_scissor.h"
#include "wld/btl/ui/ui_shot.h"
#include "wld/btl/ui/ui_shot_target.h"
#include "wld/btl/ui/ui_signal_timing.h"
#include "wld/btl/ui/ui_suki.h"
#include "wld/btl/ui/ui_timing_a.h"
#include "wld/btl/ui/ui_timing_wide.h"
#include "wld/btl/ui/ui_zubastar.h"
#include "wld/btl/ui/ui_guard.h"
#include "wld/btl/ui/ui_monosiri_view.h"
#include "wld/base/srt.h"

#include <cstring>

#include "fs/gfx_file.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/scissor_obj.h"
#include "gfx/scene_obj.h"
#include "msg/lms.h"
#include "msg/manager.h"
#include "msg/message.h"
#include "msg/text_writer.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/gfx/gfx_Texture.h"
#include "ui/ui.h"
#include "wld/fld/item/data.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"


namespace ui {
namespace hud {
// The index of the icon called `name` in the HUD's icon archive (0x710096db60).
s32 IconGetIndex(const char* name, bool is3d);
}  // namespace hud
}  // namespace ui

namespace wld {
namespace btl {
namespace ui {

void UILayer::entry() {
    UIModel::entry();
}

// A frame of the layer.
void UILayer::update() {
    UIModel::update();
}

const UIType* UILayer::getType() {
    return GetStaticType();
}


// The icon archive the battle UI shows item icons from (0x7102604830; the command list and the
// enemy names read it too). Name invented.
extern fs::BntxFile* g_BattleIconFile;

namespace {

// UILayer::setText's `flags`: how the text is aligned (none: centred), and black instead of
// white.
const u32 TEXT_FLAG_LEFT = 1 << 0;
const u32 TEXT_FLAG_RIGHT = 1 << 1;
const u32 TEXT_FLAG_TOP_LEFT = 1 << 4;
const u32 TEXT_FLAG_TOP = 1 << 5;
const u32 TEXT_FLAG_BLACK = 1 << 17;

// The writer of the text locator `pane` of `layout`; it must exist.
inline msg::TextWriter* GetPaneWriter(::ui::SceneNode* layout, const char* pane) {
    ::ui::UI* ui = layout->m_UIs;
    while (std::strcmp(ui->m_Name, pane) != 0) {
        ui = ui->m_Next;
    }
    return ui->m_TextPane.get()->m_Writer.get();
}

// Aligns the writer's text as `flags` ask and puts its cursor at the origin.
inline void SetTextAlign(msg::TextWriter* writer, u32 flags) {
    if (flags & TEXT_FLAG_LEFT) {
        writer->SetDrawFlag(0x100);
    } else if (flags & TEXT_FLAG_RIGHT) {
        writer->SetDrawFlag(0x122);
    } else if (flags & TEXT_FLAG_TOP_LEFT) {
        writer->SetDrawFlag(0);
    } else if (flags & TEXT_FLAG_TOP) {
        writer->SetDrawFlag(0x11);
    } else {
        writer->SetDrawFlag(0x111);
    }
    // FAKE: cursor through the writer: main stores the cursor off the writer itself, not off its
    // font base (whose address it forms only for StartPrint).
    f32* cursor = reinterpret_cast<f32*>(reinterpret_cast<u8*>(writer) + 0x1c);
    cursor[0] = writer->m_OriginX;
    cursor[1] = writer->m_OriginY;
}

// The colour `flags` ask for.
inline nn::util::Color4u8 GetTextColor(u32 flags) {
    return msg::GetBlackOrWhite((flags & TEXT_FLAG_BLACK) != 0);
}

// Scales the writer's font by `scale` (y flipped) and colours it.
inline void SetTextScale(msg::TextWriter* writer, nn::util::Color4u8 color, f32 scale) {
    writer->m_BaseScaleX = scale;
    writer->m_BaseScaleY = -scale;
    writer->SetTextColor(color);
    writer->SetScale(writer->GetFontSize() * (writer->m_WidthRatio * scale), writer->GetFontSize() * -scale);
}

// Prints `length` units of `text` from the writer's cursor through a copy of its base, whose
// cursor the writer takes after.
inline void PrintText(msg::TextWriter* writer, const char16_t* text, s32 length) {
    nn::font::TextWriterBase<u16> printer = *writer;
    printer.PrintImpl(reinterpret_cast<const u16*>(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
}

// Expands `label` with `values` into `buffer` and prints it in the text pane `pane` of `layout`.
// FAKE: always_inline forces inlining into all four UILayer::setText overloads, matching main.
__attribute__((always_inline)) inline void SetExpandedText(UILayer* layer, const char* label,
                                                           const msg::pm2::InsertValues& values, char16_t* buffer,
                                                           s32 size, const char* pane, u32 flags, f32 scale) {
    s32 length = msg::pm2::ExpandText(values, buffer, size, label);
    msg::TextWriter* writer = GetPaneWriter(layer->m_Layout.get(), pane);
    SetTextAlign(writer, flags);
    SetTextScale(writer, GetTextColor(flags), scale);
    writer->StartPrint();
    msg::SetTextStyle(writer, label);
    PrintText(writer, buffer, length);
    writer->EndPrint();
}

}  // namespace

// 0x71006ad090
UILayer::~UILayer() {
    release();
}

// 0x71006ad430
void UILayer::release() {
    while (!m_LocatorModels.empty()) {
        std::unique_ptr<LocatorModel>& entry = m_LocatorModels.front();
        if (entry->m_Object != nullptr) {
            entry.reset();
            m_LocatorModels.remove(entry);
        }
    }
    while (!m_Follows.empty()) {
        std::unique_ptr<Follow>& entry = m_Follows.front();
        if (entry->m_Target != nullptr) {
            entry.reset();
            m_Follows.remove(entry);
        }
    }
    while (!m_LocatorTexts.empty()) {
        std::unique_ptr<LocatorText>& entry = m_LocatorTexts.front();
        if (entry->m_Target != nullptr) {
            entry.reset();
            m_LocatorTexts.remove(entry);
        }
    }
    if (m_Layout != nullptr) {
        m_Layout.reset();
    }
    if (m_Scissor != nullptr) {
        m_Scissor->destroy();
    }
    if (m_ScissorOff != nullptr) {
        m_ScissorOff->destroy();
    }
    UIModel::release();
}

// 0x71006addbc
void UILayer::draw() {
    UIModel::draw();
    if (!m_ModelCreated) {
        return;
    }
    base::Model* model = m_Model.get();
    if (m_LocatorModels.empty() && m_Follows.empty() && m_LocatorTexts.empty()) {
        return;
    }
    // The locators must be up to date: compute the animations now if calc has not.
    gfx::models::DefaultObj* obj = model->getObj();
    if (!obj->m_SkipsAnim) {
        model->calc();
        obj = model->getObj();
        obj->calcAnim();
        obj->m_SkipsAnim = true;
    }
    for (const std::unique_ptr<LocatorModel>& entry : m_LocatorModels) {
        if (entry->m_Locator != nullptr && entry->m_Object != nullptr) {
            nn::util::MatrixRowMajor4x3fType mtx =
                entry->m_Locator->m_Skeleton->GetWorldMtxArray()[entry->m_Locator->m_BoneIndex];
            // Inline Srt::setWorldMatrix's natural struct copy (Srt::setWorldMatrix uses a
            // word-copy fake for its out-of-line match).
            gfx::Srt* srt = entry->m_Object;
            srt->m_IsDirty = true;
            srt->m_IsMatrixSet = true;
            srt->m_WorldMatrix = mtx;
            srt->m_IsIdentity = srt->isIdentity();
        }
    }
    for (const std::unique_ptr<Follow>& entry : m_Follows) {
        if (entry->m_Locator != nullptr && entry->m_Target != nullptr) {
            UIBase* target = entry->m_Target;
            const float32x4x4_t& world =
                entry->m_Locator->m_Skeleton->GetWorldMtxArray()[entry->m_Locator->m_BoneIndex]._m;
            float32x4x4_t mtx;
            mtx.val[0] = world.val[0];
            mtx.val[1] = world.val[1];
            mtx.val[2] = world.val[2];
            mtx.val[3] = world.val[3];
            float32x4_t offset = target->m_FollowOffset._v;
            target->m_FixAngle = true;
            mtx.val[3] = vaddq_f32(mtx.val[3], offset);
            target->m_Matrix._m = mtx;
            entry->m_Target->m_Position = math::Vec3(mtx.val[3]);
        }
    }
    for (const std::unique_ptr<LocatorText>& entry : m_LocatorTexts) {
        if (entry->m_Locator != nullptr && entry->m_Target != nullptr) {
            UIBase* target = entry->m_Target;
            const float32x4x4_t& world =
                entry->m_Locator->m_Skeleton->GetWorldMtxArray()[entry->m_Locator->m_BoneIndex]._m;
            float32x4x4_t mtx;
            mtx.val[0] = world.val[0];
            mtx.val[1] = world.val[1];
            mtx.val[2] = world.val[2];
            mtx.val[3] = world.val[3];
            float32x4_t offset = target->m_FollowOffset._v;
            target->m_FixAngle = true;
            mtx.val[3] = vaddq_f32(mtx.val[3], offset);
            target->m_Matrix._m = mtx;
            entry->m_Target->m_Position = math::Vec3(mtx.val[3]);
        }
    }
}

// 0x71006ae0bc
void UILayer::load(const char* name, const char* folder, const char* layout) {
    UIModel::loadLayout(name, folder, layout);
    if (!m_ModelCreated) {
        return;
    }
    m_Layout.reset(::ui::g_SceneNodes->addNode(name));
    m_Layout->addUIs(m_Model->getCurrentObj());
}

// 0x71006ae2cc
void UILayer::loadFront(const char* name, const char* folder, const char* layout) {
    UIModel::loadFront(name, folder, layout);
    if (!m_ModelCreated) {
        return;
    }
    m_Layout.reset(::ui::g_SceneNodes->addNode(name));
    m_Layout->addUIs(m_Model->getCurrentObj());
}

// Loads the layout like load(), and makes its text nodes at once if the model is ready.
// 0x71006ae4dc
void UILayer::loadModel(const char* name, const char* folder, const char* layout) {
    UIModel::load(name, folder, layout);
    if (!m_ModelCreated) {
        return;
    }
    m_Layout.reset(::ui::g_SceneNodes->addNode(name));
    m_Layout->addUIs(m_Model->getCurrentObj());
}

// 0x71006ae6ec
void UILayer::setFollow(const char* name, UIBase* target, bool posOnly) {
    for (std::list<std::unique_ptr<Follow> >::iterator it = m_Follows.begin(); it != m_Follows.end(); ++it) {
        if ((*it)->m_Target == target) {
            target->m_FixAngle = false;
            it->reset();
            m_Follows.remove(*it);
            break;
        }
    }
    Follow* follow = new Follow();
    follow->m_Target = target;
    follow->m_Locator = getModel()->getObj()->m_Locators->find(name);
    follow->m_PosOnly = posOnly;
    m_Follows.push_back(std::unique_ptr<Follow>(follow));
}

// 0x71006ae82c
void UILayer::setFollowLocator(const char* name, UIBase* target) {
    for (std::list<std::unique_ptr<LocatorText> >::iterator it = m_LocatorTexts.begin();
         it != m_LocatorTexts.end(); ++it) {
        if ((*it)->m_Target == target) {
            target->m_FixAngle = false;
            LocatorText* text = it->get();
            text->m_Target = nullptr;
            text->m_Locator = nullptr;
            m_LocatorTexts.remove(*it);
            break;
        }
    }
    LocatorText* entry = new LocatorText();
    entry->m_Target = target;
    entry->m_Locator = getModel()->getObj()->m_Locators->find(name);
    m_LocatorTexts.push_back(std::unique_ptr<LocatorText>(entry));
}

// 0x71006ae930
void UILayer::clearFollowAll() {
    while (!m_LocatorTexts.empty()) {
        std::unique_ptr<LocatorText>& entry = m_LocatorTexts.front();
        entry->m_Target->m_FixAngle = false;
        entry.reset();
        m_LocatorTexts.remove(entry);
    }
    clearFollows();
    while (!m_LocatorModels.empty()) {
        std::unique_ptr<LocatorModel>& entry = m_LocatorModels.front();
        entry.reset();
        m_LocatorModels.remove(entry);
    }
}

// 0x71006aea70
void UILayer::setText(const char* label, const char* pane, u32 flags, f32 scale) {
    msg::TextWriter* writer = GetPaneWriter(m_Layout.get(), pane);
    SetTextAlign(writer, flags);
    SetTextScale(writer, GetTextColor(flags), scale);
    writer->StartPrint();
    msg::CalcLabelWidth(writer, label);
    writer->EndPrint();
}

// 0x71006aebf0
void UILayer::setTextLines(const char* label, const char* pane, u32 flags, f32 scale) {
    msg::TextWriter* writer = GetPaneWriter(m_Layout.get(), pane);
    SetTextAlign(writer, flags);
    SetTextScale(writer, GetTextColor(flags), scale);
    writer->StartPrint();
    msg::CalcLabelLinesWidth(writer, label, 0, 2, "", "");
    writer->EndPrint();
}

// 0x71006aed84
void UILayer::setText(const char* label, s32 value, char16_t* buffer, s32 size, const char* pane, u32 flags,
                      f32 scale) {
    msg::pm2::InsertValues values;
    values.values[0] = value;
    SetExpandedText(this, label, values, buffer, size, pane, flags, scale);
}

// 0x71006af030
void UILayer::setText(const char* label, s32 value0, s32 value1, char16_t* buffer, s32 size, const char* pane,
                      u32 flags, f32 scale) {
    msg::pm2::InsertValues values;
    values.values[0] = value0;
    values.values[1] = value1;
    SetExpandedText(this, label, values, buffer, size, pane, flags, scale);
}

// FAKE: inline helper: main allocates the temporary text Value below the insert values on the
// stack, which the assignment only gets when it is inlined from a helper.
static inline void SetTextValue(msg::pm2::InsertValues& values, s32 index, const char* text) {
    values.values[index] = text;
}

// FAKE: inline helper: with the slot as a parameter, the zeroed text of the temporary is cleared
// through a pointer to the slot, as in main, and not through the insert values.
static inline void SetIntValue(msg::Value& slot, s32 value) {
    slot = value;
}

// 0x71006af2f0
void UILayer::setText(const char* label, const char* text, char16_t* buffer, s32 size, const char* pane,
                      u32 flags, f32 scale) {
    msg::pm2::InsertValues values;
    SetTextValue(values, 0, text);
    SetExpandedText(this, label, values, buffer, size, pane, flags, scale);
}

// 0x71006af624
void UILayer::setText(const char* label, const char* text, s32 value, char16_t* buffer, s32 size,
                      const char* pane, u32 flags, f32 scale) {
    msg::pm2::InsertValues values;
    SetTextValue(values, 0, text);
    SetIntValue(values.values[1], value);
    SetExpandedText(this, label, values, buffer, size, pane, flags, scale);
}

// 0x71006af9b4
void UILayer::setTextUpTo(const char* label, s32 count, const char* pane, u32 flags, f32 scale) {
    msg::TextWriter* writer = GetPaneWriter(m_Layout.get(), pane);
    SetTextAlign(writer, flags);
    SetTextScale(writer, GetTextColor(flags), scale);
    writer->resetCursor();
    writer->StartPrint();
    msg::SetTextStyle(writer, label);
    // FIXME: msg/text_writer.h calls 0x71002a55bc a width; here it prints the first `count`
    // characters.
    msg::CalcCharWidth(writer, label, count, 0);
    writer->EndPrint();
}

// 0x71006afb5c
void UILayer::createScissor() {
    gfx::SceneObj* scene = m_Scene;
    if (scene == nullptr || m_Scissor != nullptr) {
        return;
    }
    {
        gfx::models::ScissorObj::InitArg arg;
        arg.m_Enable = true;
        arg.m_Name = "ScissorObj";
        arg.m_Scissor[0] = 0;
        arg.m_Scissor[1] = 0;
        arg.m_Scissor[2] = 1920;
        arg.m_Scissor[3] = 1080;
        gfx::models::ScissorObj* scissor = new gfx::models::ScissorObj(scene->m_Manager, scene, arg);
        scene->addModel(scissor);
        m_Scissor = scissor;
        scissor->m_HideFlags |= 1;
    }

    {
        gfx::models::ScissorObj::InitArg arg;
        arg.m_Name = "ScissorObj";
        arg.m_Scissor[0] = 0;
        arg.m_Scissor[1] = 0;
        arg.m_Scissor[2] = 1920;
        arg.m_Scissor[3] = 1080;
        arg.m_Enable = false;
        gfx::SceneObj* scene2 = m_Scene;
        gfx::models::ScissorObj* scissor = new gfx::models::ScissorObj(scene2->m_Manager, scene2, arg);
        scene2->addModel(scissor);
        m_ScissorOff = scissor;
        scissor->m_HideFlags |= 1;
    }
}

// 0x71006afc6c
void UILayer::changeItemIcon(const char* itemId, const char* mtName) {
    if (!m_ModelCreated) {
        return;
    }
    gfx::models::DefaultObj* obj = m_Model->getCurrentObj();
    const fld::item::ItemData* item = fld::item::GetData(itemId);
    if (item->icon == nullptr) {
        return;
    }
    s32 index = ::ui::hud::IconGetIndex(item->icon, false);
    if (index < 0) {
        return;
    }
    nn::gfx::ResTexture* texture =
        nn::gfx::ResTextureFile::ResCast(g_BattleIconFile->getData())->GetResTexture(index);
    nn::g3d::TextureRef ref;
    ref.pTextureView = texture->GetTextureView();
    ref.descriptorSlot = texture->GetUserDescriptorSlot();
    s32 count = static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetMaterialCount();
    for (s32 i = 0; i < count; i++) {
        nn::g3d::MaterialObj* material = static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetMaterial(i);
        if (std::strcmp(material->GetResource()->GetName(), mtName) == 0) {
            material->SetTexture(0, ref);
            return;
        }
    }
}

// 0x71006afdd8
void UILayer::createModel() {
    UIModel::createModel();
    if (!m_ModelCreated) {
        return;
    }
    m_Model->getObj()->m_VisibilityAnimToScale = true;
    m_Layout.reset(::ui::g_SceneNodes->addNode(m_Name));
    m_Layout->addUIs(m_Model->getCurrentObj());
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
