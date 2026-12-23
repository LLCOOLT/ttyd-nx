// The HUD's notifications (inside the code the unit list calls wld/btl/ui/ui_layer).

#include "ui/hud/notification.h"

#include <algorithm>
#include <cstring>

#include "fs/gfx_file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "gfx/models/default_obj.h"
#include "math/interp.h"
#include "msg/lms.h"
#include "msg/manager.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/gfx/gfx_Texture.h"
#include "snd/data/data.h"
#include "snd/env.h"
#include "snd/snd.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "ui/manager.h"
#include "ui/ui.h"
#include "wld/fld/item/data.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace ui {
namespace hud {

/** The index of the icon called `name` in the HUD's icon archive. */
s32 IconGetIndex(const char* name, bool is3d);

/** Plays "Get_Out" and closes. */
void NotificationNews::close() {
    m_Layer.playAnim("Get_Out", 0, false, false, false);
    m_State = NEWS_STATE_CLOSING;
}


namespace {

/** The music's volume once a jingle is over, and the fade back to it in milliseconds. */
const f32 MUTE_VOLUME_OFF = 1.0f;
const f32 MUTE_FADE_BACK = 1000.0f;
/** The fade of the music down for a jingle, in milliseconds. */
const f32 MUTE_FADE_DOWN = 125.0f;
/** A frame in milliseconds. */
const f32 FRAME_MSEC = 16.666666f;

/** Turns the field music, the music and the timer's music to `volume` over `fade` milliseconds. */
inline void SetMusicMute(const f32& volume, f32 fade) {
    snd::envbgm::SetMuteVolume(volume, fade);
    snd::bgm::SetMuteVolume(volume, fade);
    snd::bgm::SetVolumeExTimer(volume, fade);
}

/** The frames a jingle's define data `name` waits (72 without it). */
inline s32 GetJingleWait(const char* name) {
    const snd::data::DefineData* data = snd::data::GetDefineData(name);
    if (data == nullptr) {
        return 72;
    }
    return static_cast<s32>(data->value.f * 0.06f);
}

/** The model the layout put on locator `name`, or null. The locator must be in the layout. */
inline BindModel* FindPartModel(Layer& layer, const char* name) {
    std::map<gfx::lct::Locator*, BindModel*>::iterator it = layer.m_PartModels.begin();
    while (std::strcmp(name, it->first->m_Name) != 0) {
        ++it;
    }
    return it->second;
}

/** The same, or null when the layout has no locator `name`. */
inline BindModel* FindPartModelOrNull(Layer& layer, const char* name) {
    for (std::map<gfx::lct::Locator*, BindModel*>::iterator it = layer.m_PartModels.begin();
         it != layer.m_PartModels.end(); ++it) {
        if (std::strcmp(name, it->first->m_Name) == 0) {
            return it->second;
        }
    }
    return nullptr;
}

/** Whether the animation on channel 0 of `obj` is running. */
inline bool IsObjAnimPlaying(gfx::models::DefaultObj* obj) {
    gfx::ModelAnim* anim = obj->m_AnimSet->m_Anims[0].get();
    return anim != nullptr && !anim->isEnd();
}

/** Whether the layout's own animation on channel 0 is running. */
inline bool IsAnimPlaying(Layer& layer) {
    return !layer.m_Parts.empty() && IsObjAnimPlaying(layer.m_Model->m_Obj);
}

/** Whether the animation on channel 0 of the model on locator `part` is running. */
inline bool IsPartAnimPlaying(Layer& layer, const char* part) {
    BindModel* model = FindPartModelOrNull(layer, part);
    return model != nullptr && IsObjAnimPlaying(model->m_Obj);
}

/**
 * The look of the key star the item `item` gets (null: none found). The costume key items (their icons keep
 * the key item's scale).
 */
inline bool IsCostume(const std::string& id) {
    return id == "X_COSTUME_KUR" || id == "X_COSTUME_SAM" || id == "X_COSTUME_DON";
}

/**
 * Which look the star behind a received item has: 2 for key items, 5 for the kind after the immediate ones,
 * otherwise by where the item can be used. 1 without an item.
 */
inline s32 GetKeyStarKind(const wld::fld::item::ItemData* item) {
    if (item == nullptr) {
        return 1;
    }
    switch (item->kind) {
    case wld::fld::item::ITEM_KIND_KEY_NORMAL:
    case wld::fld::item::ITEM_KIND_KEY_KEY:
    case wld::fld::item::ITEM_KIND_KEY_STAGE:
    case wld::fld::item::ITEM_KIND_KEY_STARSTONE:
        return 2;
    case wld::fld::item::ITEM_KIND_IMMEDIATELY + 1:
        return 5;
    }
    if (!item->statField) {
        return 0;
    }
    return item->fieldUse != 0 ? 1 : 6;
}

/** The writer of the text locator `node` of the layout's own model; it must exist. */
inline msg::TextWriter* GetWriter(Layer& layer, const char* node) {
    return layer.findUI(layer.m_Model, node)->m_TextPane.get()->m_Writer.get();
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

/** The colour of the project's label `label`. */
inline nn::util::Color4u8 GetProjectColor(const char* label) {
    msg::Manager* manager = msg::g_Manager;
    LMS_Color color;
    LMS_GetColorByLabel(manager->m_Project->m_Binary, label, &color);
    nn::util::Color4u8 result;
    result.r = color.r;
    result.g = color.g;
    result.b = color.b;
    result.a = color.a;
    return result;
}

/** Enables the locator `locator` and shows or hides it. */
inline void SetLocatorVisible(gfx::lct::Locator* locator, bool visible) {
    if (!locator->m_IsEnabled) {
        locator->m_IsEnabled = true;
    }
    locator->m_IsVisible = visible;
}

/** Sets the "opacity" parameter of every material of `obj` to `alpha`. */
inline void SetOpacity(gfx::models::DefaultObj* obj, f32 alpha) {
    nn::g3d::ModelObj& model = obj->m_G3dModel;
    nn::util::Vector3fType value = {nn::util::neon::VectorSet(alpha, 0.0f, 0.0f)};
    s32 count = model.GetMaterialCount();
    for (s32 i = 0; i < count; i++) {
        nn::g3d::MaterialObj* material = model.GetMaterial(i);
        // MaterialObj::FindShaderParamIndex, inlined.
        const nn::g3d::ResDic* dic = material->GetResource()->GetShaderParamDic();
        if (dic == nullptr) {
            continue;
        }
        s32 index = dic->FindIndex("opacity");
        if (index >= 0) {
            nn::util::VectorStore(static_cast<nn::util::Float3*>(material->EditShaderParam(index)), value);
        }
    }
}

/** The name of the icon texture of `item` in `file`: its icon's, or a stand-in by kind and name. */
inline const char* GetIconTextureName(nn::gfx::ResTextureFile* file, const wld::fld::item::ItemData* item) {
    if (item->icon != nullptr) {
        return file->GetTextureName(IconGetIndex(item->icon, false));
    }
    if (item->kind >= wld::fld::item::ITEM_KIND_KEY_NORMAL && item->kind <= wld::fld::item::ITEM_KIND_KEY_STARSTONE) {
        return "Kicon_X_MASTERKEY";
    }
    if (std::strstr(item->id, "PSV_") != nullptr) {
        return "Cicon_PSV_Battle_COM_AC";
    }
    if (std::strstr(item->id, "BOOTS") != nullptr) {
        return "Bicon_BOOTS";
    }
    return std::strstr(item->id, "HAMMER") != nullptr ? "Hicon_HAMMER" : "Iicon_KINOKO";
}

/** Binds texture `index` of `file` to every sampler of `obj` that shows the stand-in icon "Bicon_BOOTS". */
inline void SetIconTexture(nn::g3d::ModelObj* model, nn::gfx::ResTextureFile* file, s32 index) {
    if (index == -1 || model->GetMaterialCount() == 0) {
        return;
    }
    const nn::gfx::ResTexture* texture = file->GetResTexture(index);
    nn::g3d::TextureRef ref;
    ref.descriptorSlot = texture->GetUserDescriptorSlot();
    ref.pTextureView = texture->GetTextureView();
    s32 count = model->GetMaterialCount();
    for (s32 i = 0; i < count; i++) {
        nn::g3d::MaterialObj* material = model->GetMaterial(i);
        s32 textureCount = material->GetResource()->GetTextureCount();
        for (s32 j = 0; j < textureCount; j++) {
            if (std::strcmp(material->GetResource()->GetTextureName(j), "Bicon_BOOTS") == 0) {
                material->SetTexture(j, ref);
            }
        }
    }
}

}  // namespace

NotificationItem::NotificationItem(Manager* manager, gfx::SceneObj* scene)
    : Item(manager),
      m_IconFile(nullptr),
      m_Scene(scene),
      m_State(NOTIFICATION_STATE_LOAD),
      m_Use(false),
      m_MuteTimer(-1),
      m_Badge(false),
      m_WaitTimer(0),
      m_OffsetPosY(0.0f),
      m_IconScale(0.0f),
      m_Pos(math::Vec3Static::Zero()),
      m_PosSet(false),
      m_MuteVolume(0.2f),
      m_KeyStarKind(0),
      m_Quick(false),
      m_Full(false),
      m_Under(false) {
    if (m_Scene == nullptr) {
        m_Scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
    }
    m_Node = g_SceneNodes->addNode("NotificationItem");
    wld::chr::ChrHandle player(wld::fld::g_Manager->m_PlayerManager->getPlayer());
    m_Chr = player;
}

/** Sets the message `label` about item `itemId`, whose name the message inserts. */
void NotificationItem::setMessage(const char* label, const char* itemId) {
    m_Label = label;
    m_ItemId = itemId;
    if (itemId != nullptr) {
        const wld::fld::item::ItemData* item = wld::fld::item::GetData(itemId);
        if (item != nullptr && item->labelName != nullptr) {
            m_Values.values[0] = item->labelName;
        } else {
            m_Values.values[0] = itemId;
        }
    }
}

/** Plays the key star's exit and the sound of moving on, and lets the music back up early. */
void NotificationItem::close() {
    m_Layer.playPartAnim("Lct_KeyStar", "Info_KeyStar_Out", 0, false, false, false);
    m_State = NOTIFICATION_STATE_CLOSE;
    snd::se::Play("", "SE_SYS_Message_Next", snd::Fade(0.0f), 0.0f, 1.0f);
    if (m_Badge && m_MuteTimer > 0) {
        const snd::data::DefineData* data = snd::data::GetDefineData("SND_FADE_FF_AFTER");
        SetMusicMute(MUTE_VOLUME_OFF, data->value.f + static_cast<f32>(m_MuteTimer) * FRAME_MSEC);
        m_MuteTimer = 0;
    }
}

/**
 * Opens the window of `self`: the sound, the message, the look by the item's kind and the waits. External, so
 * that it is inlined only at the link and update keeps its closing tail call (the stack temporaries of the
 * sound and the text are not update's own before the link).
 */
void ShowItem(NotificationItem* self) {
    if (!self->m_SE.empty()) {
        snd::se::Play("", self->m_SE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    msg::TextWriter* writer = GetWriter(self->m_Layer, "Txt_Name");
    writer->m_BaseScaleX = 1.0f;
    writer->m_BaseScaleY = -1.0f;
    writer->SetDrawFlag(0x111);
    writer->SetScale(writer->GetFontSize() * writer->m_WidthRatio, -writer->GetFontSize());
    s32 length = msg::pm2::ExpandText(self->m_Values, self->m_Text, sizeof(self->m_Text), self->m_Label.c_str());
    writer->resetCursor();
    writer->StartPrint();
    writer->SetTextColor(msg::g_Manager->getTextColor(self->m_Label.c_str()));
    PrintText(writer, self->m_Text, length);
    writer->EndPrint();
    self->m_Layer.playAnim("Info_GetItem_In", 0, false, false, false);
    self->m_Layer.show();

    const wld::fld::item::ItemData* item = wld::fld::item::GetData(self->m_ItemId.c_str());
    // The kind of the window: 4 key item, 5 badge, 3 usable, 6 trash, 1 immediate, 2, 0.
    s32 kind = item != nullptr ? wld::fld::item::GetCollectState(item) : 0;
    // Every kind GetCollectState returns has its case.
    const char* typeAnim = nullptr;
    switch (kind) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 6:
        typeAnim = "Info_GetItem_Type_Item";
        break;
    case 5:
        typeAnim = "Info_GetItem_Type_Badge";
        break;
    case 4:
        typeAnim = "Info_GetItem_Type_KeyItem";
        break;
    }
    self->m_Layer.playAnim(typeAnim, 1, false, false, false);
    if (self->m_Under) {
        self->m_Layer.playAnim("Info_GetItem_Pos_Under", 2, false, false, false);
    }
    self->m_Layer.playPartAnim("Lct_KeyStar", "Info_KeyStar_Off", 0, false, false, false);
    self->m_KeyStarKind = GetKeyStarKind(item);

    if (kind == 5) {
        self->m_Badge = true;
        self->m_MuteTimer = GetJingleWait("SND_WAIT_BADGE");
    } else {
        self->m_Badge = false;
        self->m_MuteTimer = GetJingleWait("SND_WAIT_NORMAL");
    }
    if (item != nullptr) {
        if (kind == 5) {
            self->m_IconScale = 5.0f;
        } else {
            self->m_IconScale = 4.0f;
            // The costumes keep the key item's scale.
            if (kind == 4 && IsCostume(self->m_ItemId)) {
                self->m_IconScale = 4.0f;
            }
        }
    } else {
        self->m_IconScale = 4.0f;
    }
    self->m_WaitTimer = self->m_Quick ? msg::g_Manager->m_NotificationQuickWait : msg::g_Manager->m_NotificationWait;
    self->m_State = NOTIFICATION_STATE_OPEN;
}

/** Loads the window, shows the message, waits and closes. */
void NotificationItem::update() {
    if (m_MuteTimer > 0) {
        m_MuteTimer -= static_cast<s32>(sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate);
        if (m_MuteTimer < 1) {
            SetMusicMute(MUTE_VOLUME_OFF, MUTE_FADE_BACK);
            m_MuteTimer = 0;
        }
    }
    s32 waitTimer = m_WaitTimer;
    if (waitTimer > 0) {
        waitTimer--;
        m_WaitTimer = waitTimer;
    }

    switch (m_State) {
    case NOTIFICATION_STATE_LOAD:
        m_Layer.setup("Info_GetItem", m_Node, m_Scene, false);
        m_IconFile = fs::g_Manager->open<fs::BntxFile>("contents:/ui/icon/icon.bntx", &fs::g_Memory);
        SetMusicMute(m_MuteVolume, MUTE_FADE_DOWN);
        m_State++;
        break;
    case NOTIFICATION_STATE_BUILD: {
        if (!m_Layer.isLoaded() || !m_IconFile->isFlag(fs::File::FLAG_READY)) {
            break;
        }
        m_Layer.build();
        // The key icon is moved off the window.
        if (BindModel* icon = FindPartModelOrNull(m_Layer, "l_KeyIcon")) {
            icon->m_Translate = (float32x4_t){-100.0f, 0.0f, 0.0f, 0.0f};
        }
        m_Layer.hide();
        m_State = NOTIFICATION_STATE_SHOW;
        break;
    }
    case NOTIFICATION_STATE_SHOW:
        ShowItem(this);
        break;
    case NOTIFICATION_STATE_OPEN:
        if (IsAnimPlaying(m_Layer)) {
            break;
        }
        wld::fld::item::GetData(m_ItemId.c_str());
        m_State = NOTIFICATION_STATE_WAIT;
        break;
    case NOTIFICATION_STATE_WAIT:
        if (waitTimer > 0) {
            break;
        }
        m_Layer.playPartAnim("Lct_KeyStar", "Info_KeyStar_In", 0, false, false, false);
        m_State = NOTIFICATION_STATE_KEY_STAR;
        break;
    case NOTIFICATION_STATE_KEY_STAR:
        if (IsAnimPlaying(m_Layer) || IsPartAnimPlaying(m_Layer, "Lct_KeyStar")) {
            break;
        }
        m_Layer.playPartAnim("Lct_KeyStar", "Info_KeyStar_Wait", 0, false, false, false);
        m_State = NOTIFICATION_STATE_SHOWN;
        break;
    case NOTIFICATION_STATE_CLOSE:
        if (IsPartAnimPlaying(m_Layer, "Lct_KeyStar")) {
            break;
        }
        m_Layer.playAnim("Info_GetItem_Out", 0, false, false, false);
        m_State = NOTIFICATION_STATE_CLOSING;
        break;
    case NOTIFICATION_STATE_CLOSING:
        if (IsAnimPlaying(m_Layer)) {
            break;
        }
        m_Destroy = true;
        m_State = NOTIFICATION_STATE_END;
        break;
    default:
        break;
    }
    m_Layer.update();
}

NotificationNews::NotificationNews(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("NotificationNews");
    m_Layer.setup("Info_GetKeyItem", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_IconFile = fs::g_Manager->open<fs::BntxFile>("contents:/ui/icon/icon.bntx", &fs::g_Memory);
    m_TargetPos = math::Vec3(650.0f, -222.0f, 0.0f);
    m_CurPos = math::Vec3(1200.0f, -222.0f, 0.0f);
    m_Timer = 60;
    // The notices already open move up a row.
    getNotificationKind();
    for (Manager::ItemList::iterator it = manager->m_Items.begin(); it != manager->m_Items.end(); ++it) {
        if (it->getNotificationKind() != 0) {
            it->onNoticeOpened();
        }
    }
}

/** A newer notice opened below: moves up a row and closes sooner. */
void NotificationNews::onNoticeOpened() {
    s32 row = m_Row++;
    if (row > 1) {
        m_Timer = 0;
    }
    m_TargetPos.set_y(m_TargetPos.get_y() + (90.0f));
    m_TargetPos.set_z(m_TargetPos.get_z() - (1.0f));
}

/**
 * Sets the message `label` about item `itemId`, whose name the message inserts; with `flag` the text takes
 * the message's colour and the full-pouch note shows, without it the text is red.
 */
void NotificationNews::setMessage(const char* label, const char* itemId, bool flag) {
    m_Label = label;
    m_ItemId = itemId;
    m_Flag = flag;
    if (itemId != nullptr) {
        const wld::fld::item::ItemData* item = wld::fld::item::GetData(itemId);
        if (item != nullptr && item->labelName != nullptr) {
            m_Values.values[0] = item->labelName;
        } else {
            m_Values.values[0] = itemId;
        }
    }
}

NotificationNews::~NotificationNews() {
    m_Layer.finalize();
    if (m_Node != nullptr) {
        g_SceneNodes->removeNode(m_Node);
    }
    m_IconFile->m_Manager->release(m_IconFile);
}

/**
 * Moves the notice a quarter of the way to its target and fades it to shown, or to hidden while the menu is
 * open. Starts a fade of the opacity to `to` unless it is already headed there.
 */
static inline void FadeTo(NotificationNews::Fade& fade, f32 to) {
    if (fade.to != to) {
        fade.frame = 0.0f;
        fade.frames = 6.0f;
        fade.from = fade.value;
        fade.to = to;
        fade.type = 11;
    }
}

/** Moves the notice a quarter of the way to its place, and fades it out while the menu is open. */
void NotificationNews::step() {
    m_CurPos += (m_TargetPos - m_CurPos) / 4.0f;
    // FAKE: the translation is assigned through a nn::util::Vector3f& (see winItemWindowOpen).
    reinterpret_cast<nn::util::Vector3f&>(m_Layer.m_Model->m_Translate) = m_CurPos;
    m_Layer.m_Model->m_Scale = (float32x4_t){0.75f, 0.75f, 0.75f, 0.0f};
    if (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) {
        FadeTo(m_Fade, 0.0f);
    } else {
        FadeTo(m_Fade, 1.0f);
    }
}

/** One frame of the notice: loads it, slides it in, keeps it for its time and takes it away. */
void NotificationNews::update() {
    switch (m_State) {
    case 0: {
        if (!m_Layer.isLoaded() || !m_IconFile->isFlag(fs::File::FLAG_READY)) {
            break;
        }
        m_Layer.build();
        if (BindModel* icon = FindPartModelOrNull(m_Layer, "l_KeyIcon")) {
            icon->m_Translate = (float32x4_t){-100.0f, 0.0f, 0.0f, 0.0f};
        }
        m_Layer.hide();
        m_State = 1;
        break;
    }
    case 1: {
        step();
        msg::TextWriter* writer = GetWriter(m_Layer, "Txt_");
        writer->SetDrawFlag(0x111);
        s32 length = msg::pm2::ExpandText(m_Values, m_Text, sizeof(m_Text), m_Label.c_str());
        writer->resetCursor();
        writer->StartPrint();
        nn::util::Color4u8 color = m_Flag ? msg::g_Manager->getTextColor(m_Label.c_str()) : GetProjectColor("RED");
        // FAKE: SetTextColor written through the writer (its two colours at writer + 8 and + 12), so
        // the writer itself is used in this block and CodeGenPrepare folds the colour and the final
        // cursor stores into writer + 8 / + 0x1c (main) instead of the base subobject.
        *reinterpret_cast<nn::util::Color4u8*>(reinterpret_cast<u8*>(writer) + 8) = color;
        *reinterpret_cast<nn::util::Color4u8*>(reinterpret_cast<u8*>(writer) + 12) = color;
        PrintText(writer, m_Text, length);
        writer->EndPrint();
        m_Layer.playAnim("Get_In", 0, false, false, false);
        m_Layer.show();
        m_Layer.hideLocator("Lct_ItemFull");

        // The frame the icon sits in, by the kind of the item.
        const wld::fld::item::ItemData* item = wld::fld::item::GetData(m_ItemId.c_str());
        s32 kind = GetKeyStarKind(item);
        gfx::lct::Locator* weapon = m_Layer.m_Model->m_Obj->m_Locators->find("Lct_Weapon");
        gfx::lct::Locator* normal = m_Layer.m_Model->m_Obj->m_Locators->find("Lct_Item");
        gfx::lct::Locator* keyItem = m_Layer.m_Model->m_Obj->m_Locators->find("Lct_KeyItem");
        gfx::lct::Locator* accessory = m_Layer.m_Model->m_Obj->m_Locators->find("Lct_Accessory");
        SetLocatorVisible(weapon, false);
        SetLocatorVisible(normal, false);
        SetLocatorVisible(keyItem, false);
        SetLocatorVisible(accessory, false);
        gfx::lct::Locator* frame = weapon;
        switch (kind) {
        case 1:
        case 6:
            frame = normal;
            break;
        case 2:
        case 5:
            frame = keyItem;
            break;
        case 3:
            frame = accessory;
            break;
        }
        if (!frame->m_IsVisible) {
            SetLocatorVisible(frame, true);
        }
        if (!(m_Flag && item != nullptr)) {
            m_Layer.hideLocator("Txt_Get");
        }
        if (m_Flag) {
            m_Layer.hideLocator("Lct_ItemFull");
        }

        if (item == nullptr) {
            m_Layer.hideLocator("l_KeyIcon");
        } else {
            nn::gfx::ResTextureFile* file = nn::gfx::ResTextureFile::ResCast(m_IconFile->getData());
            gfx::models::DefaultObj* icon = FindPartModel(m_Layer, "l_KeyIcon")->m_Obj;
            SetIconTexture(static_cast<nn::g3d::ModelObj*>(icon->getG3dModel()), file, file->FindTextureIndex(GetIconTextureName(file, item)));
        }

        UI* title = nullptr;
        if (m_Layer.m_Model != nullptr && m_Layer.m_Root != nullptr) {
            title = m_Layer.findUI(m_Layer.m_Model, "Txt_Title");
        }
        SetLocatorVisible(title, false);
        m_Layer.hideLocator("Txt_Get");
        m_State = 2;
        break;
    }
    case 2:
        step();
        if (m_Timer > 0) {
            m_Timer--;
        }
        if (IsAnimPlaying(m_Layer)) {
            break;
        }
        m_State = 3;
        break;
    case 3:
        step();
        // The notice waits while the menu is open.
        if (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) {
            break;
        }
        if (m_Timer > 0 && --m_Timer != 0) {
            break;
        }
        m_State = 4;
        break;
    case 4:
        m_TargetPos.set_x(1200.0f);
        step();
        close();
        break;
    case NEWS_STATE_CLOSING:
        step();
        if (IsAnimPlaying(m_Layer)) {
            break;
        }
        m_Destroy = true;
        m_State = 6;
        break;
    default:
        break;
    }
    m_Layer.update();

    if (m_Fade.frame < m_Fade.frames) {
        m_Fade.frame = std::min(m_Fade.frame + 1.0f, m_Fade.frames);
        m_Fade.value = intplGetValue(m_Fade.type, m_Fade.from, m_Fade.to, m_Fade.frame, m_Fade.frames);
    } else {
        m_Fade.value = m_Fade.to;
    }
    if (!m_Layer.m_Parts.empty()) {
        SetOpacity(m_Layer.m_Model->m_Obj, m_Fade.value);
        SetOpacity(FindPartModel(m_Layer, "l_KeyIcon")->m_Obj, m_Fade.value);
        SetOpacity(FindPartModel(m_Layer, "Lct_ItemFull")->m_Obj, m_Fade.value);
    }
}

/** The kind of the notice. */
s32 NotificationItem::getNotificationKind() {
    return 1;
}

NotificationItem::~NotificationItem() {
    m_Layer.finalize();
    if (m_Node != nullptr) {
        g_SceneNodes->removeNode(m_Node);
    }
    if (m_IconFile != nullptr) {
        m_IconFile->m_Manager->release(m_IconFile);
    }
}

/** The kind of the notice. */
s32 NotificationNews::getNotificationKind() {
    return 2;
}

}  // namespace hud
}  // namespace ui
