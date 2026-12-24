// UILayer: a UIModel with a layout. In main its code sits in a unit of its own after UIModel's: ~UILayer
// reaches UIModel's vtable through the GOT.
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
/** The index of the icon called `name` in the HUD's icon archive. */
s32 IconGetIndex(const char* name, bool is3d);
}  // namespace hud
}  // namespace ui

namespace wld {
namespace btl {
namespace ui {

/** Forgets the animations and faces the layout forward. */
void UILayer::entry() {
    UIModel::entry();
}

/** A frame of the layer. */
void UILayer::update() {
    UIModel::update();
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UILayer::getType() {
    return GetStaticType();
}


/**
 * The icon archive the battle UI shows item icons from (the command list and the enemy names read it too).
 */
extern fs::BntxFile* g_BattleIconFile;

namespace {

/** UILayer::setText's `flags`: how the text is aligned (none: centred), and black instead of white. */
const u32 TEXT_FLAG_LEFT = 1 << 0;
const u32 TEXT_FLAG_RIGHT = 1 << 1;
const u32 TEXT_FLAG_TOP_LEFT = 1 << 4;
const u32 TEXT_FLAG_TOP = 1 << 5;
const u32 TEXT_FLAG_BLACK = 1 << 17;

/** The writer of the text locator `pane` of `layout`; it must exist. */
inline msg::TextWriter* GetPaneWriter(::ui::SceneNode* layout, const char* pane) {
    ::ui::UI* ui = layout->m_UIs;
    while (std::strcmp(ui->m_Name, pane) != 0) {
        ui = ui->m_Next;
    }
    return ui->m_TextPane.get()->m_Writer.get();
}

/** Aligns the writer's text as `flags` ask and puts its cursor at the origin. */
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
    // FAKE: cursor through the writer: main stores the cursor off the writer itself, not off its font base
    // (whose address it forms only for StartPrint).
    f32* cursor = reinterpret_cast<f32*>(reinterpret_cast<u8*>(writer) + 0x1c);
    cursor[0] = writer->m_OriginX;
    cursor[1] = writer->m_OriginY;
}

/** The colour `flags` ask for. */
inline nn::util::Color4u8 GetTextColor(u32 flags) {
    return msg::GetBlackOrWhite((flags & TEXT_FLAG_BLACK) != 0);
}

/** Scales the writer's font by `scale` (y flipped) and colours it. */
inline void SetTextScale(msg::TextWriter* writer, nn::util::Color4u8 color, f32 scale) {
    writer->m_BaseScaleX = scale;
    writer->m_BaseScaleY = -scale;
    writer->SetTextColor(color);
    writer->SetScale(writer->GetFontSize() * (writer->m_WidthRatio * scale), writer->GetFontSize() * -scale);
}

/**
 * Prints `length` units of `text` from the writer's cursor through a copy of its base, whose cursor the
 * writer takes after.
 */
inline void PrintText(msg::TextWriter* writer, const char16_t* text, s32 length) {
    nn::font::TextWriterBase<u16> printer = *writer;
    printer.PrintImpl(msg::AsU16(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
}

/** Expands `label` with `values` into `buffer` and prints it in the text pane `pane` of `layout`. */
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

UILayer::~UILayer() {
    release();
}

/** Frees the layout and what follows it. */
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

/** Places the followers, then draws. */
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

/** Loads layout `layout` of folder `folder` as the layer called `name`. */
void UILayer::load(const char* name, const char* folder, const char* layout) {
    UIModel::loadLayout(name, folder, layout);
    if (!m_ModelCreated) {
        return;
    }
    m_Layout.reset(::ui::g_SceneNodes->addNode(name));
    m_Layout->addUIs(m_Model->getCurrentObj());
}

/** Loads the layout like load, in scene 3 or as a model in scene 5 with its light. */
void UILayer::loadFront(const char* name, const char* folder, const char* layout) {
    UIModel::loadFront(name, folder, layout);
    if (!m_ModelCreated) {
        return;
    }
    m_Layout.reset(::ui::g_SceneNodes->addNode(name));
    m_Layout->addUIs(m_Model->getCurrentObj());
}

/** Loads the layout like load, and makes its text nodes at once if the model is ready. */
void UILayer::loadModel(const char* name, const char* folder, const char* layout) {
    UIModel::load(name, folder, layout);
    if (!m_ModelCreated) {
        return;
    }
    m_Layout.reset(::ui::g_SceneNodes->addNode(name));
    m_Layout->addUIs(m_Model->getCurrentObj());
}

/**
 * Makes `target` follow the locator `name` of the layout (only its position if `posOnly`;
 * btl::ui::SetFollowUI).
 */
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

/** The same in the second list of followers, placed in draw before the first. */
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

/** Stops following every object. */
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

/**
 * Writes message `label` in the text pane `pane` at `scale` (`flags` choose the alignment and the colour).
 */
void UILayer::setText(const char* label, const char* pane, u32 flags, f32 scale) {
    msg::TextWriter* writer = GetPaneWriter(m_Layout.get(), pane);
    SetTextAlign(writer, flags);
    SetTextScale(writer, GetTextColor(flags), scale);
    writer->StartPrint();
    msg::CalcLabelWidth(writer, label);
    writer->EndPrint();
}

/** Writes a message over two lines. */
void UILayer::setTextLines(const char* label, const char* pane, u32 flags, f32 scale) {
    msg::TextWriter* writer = GetPaneWriter(m_Layout.get(), pane);
    SetTextAlign(writer, flags);
    SetTextScale(writer, GetTextColor(flags), scale);
    writer->StartPrint();
    msg::CalcLabelLinesWidth(writer, label, 0, 2, "", "");
    writer->EndPrint();
}

/** The same with one number inserted; the message is expanded into `buffer`, `size` units long. */
void UILayer::setText(const char* label, s32 value, char16_t* buffer, s32 size, const char* pane, u32 flags,
                      f32 scale) {
    msg::pm2::InsertValues values;
    values.values[0] = value;
    SetExpandedText(this, label, values, buffer, size, pane, flags, scale);
}

/** The same with two numbers. */
void UILayer::setText(const char* label, s32 value0, s32 value1, char16_t* buffer, s32 size, const char* pane,
                      u32 flags, f32 scale) {
    msg::pm2::InsertValues values;
    values.values[0] = value0;
    values.values[1] = value1;
    SetExpandedText(this, label, values, buffer, size, pane, flags, scale);
}

/** Sets value `index` of a message to `text`. */
// FAKE: inline helper: main allocates the temporary text Value below the insert values on the stack, which
// the assignment only gets when it is inlined from a helper.
static inline void SetTextValue(msg::pm2::InsertValues& values, s32 index, const char* text) {
    values.values[index] = text;
}

/** Sets a value of a message to a number. */
// FAKE: inline helper: with the slot as a parameter, the zeroed text of the temporary is cleared through a
// pointer to the slot, as in main, and not through the insert values.
static inline void SetIntValue(msg::Value& slot, s32 value) {
    slot = value;
}

/** The same with a text. */
void UILayer::setText(const char* label, const char* text, char16_t* buffer, s32 size, const char* pane,
                      u32 flags, f32 scale) {
    msg::pm2::InsertValues values;
    SetTextValue(values, 0, text);
    SetExpandedText(this, label, values, buffer, size, pane, flags, scale);
}

/** The same with a text and a number. */
void UILayer::setText(const char* label, const char* text, s32 value, char16_t* buffer, s32 size,
                      const char* pane, u32 flags, f32 scale) {
    msg::pm2::InsertValues values;
    SetTextValue(values, 0, text);
    SetIntValue(values.values[1], value);
    SetExpandedText(this, label, values, buffer, size, pane, flags, scale);
}

/**
 * Writes the message `label` up to character `count` in the text pane `pane` (the message types itself out).
 */
void UILayer::setTextUpTo(const char* label, s32 count, const char* pane, u32 flags, f32 scale) {
    msg::TextWriter* writer = GetPaneWriter(m_Layout.get(), pane);
    SetTextAlign(writer, flags);
    SetTextScale(writer, GetTextColor(flags), scale);
    writer->resetCursor();
    writer->StartPrint();
    msg::SetTextStyle(writer, label);
    // Measuring the character moves the cursor over the characters before it, printing them.
    msg::CalcCharWidth(writer, label, count, 0);
    writer->EndPrint();
}

/** Creates the scissor that clips it. */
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
        scissor->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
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
        scissor->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    }
}

/** Replaces the item icon with `itemId`'s on material `mtName`. */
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

/** Builds the layout once its resources are loaded. */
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
