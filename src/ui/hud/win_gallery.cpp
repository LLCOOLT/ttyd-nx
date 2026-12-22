// The pause menu log's art and sound galleries (WinWork + 0x15a0 on).
// FIXME: in main these functions follow wld::fld::maplink::ctrl::LinkBeroDoor and the log's memo
// code; data/units.csv joins them to the unit wld/fld/maplink/ctrl/link_bero_door by call
// affinity only. The file name is invented.

// The gfx headers complete the types ui::Layer points to. With one left incomplete here the ThinLTO
// import cannot unify this unit's Layer with ui/layer.cpp's, and the calls into Layer take a cast.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "fake.h"
#include "gfx/anim/skeletal_blend.h"
#include "gfx/camera.h"
#include "gfx/frame_buffer.h"
#include "gfx/memory_pool_set.h"
#include "gfx/scene_obj.h"
#include "gfx/script_targets.h"
#include "gfx/shapes/text_pane.h"
#include "math/bezier.h"
#include "math/random.h"
#include "msg/manager.h"
#include "msg/text_writer.h"
#include "nn/gfx/gfx_Texture.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "snd/custom_bgm.h"
#include "snd/fade.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "ui/hud/hud.h"
#include "ui/hud/hud_3.h"
#include "ui/hud/items.h"
#include "ui/hud/win_model.h"
#include "ui/layer.h"
#include "ui/manager.h"
#include "wld/fld/data/ui_data.h"
#include "wld/fld/item/data.h"

namespace ui {
namespace hud {

namespace {

// The tune buttons the sound list shows at once, and the art units (four to a row).
const s32 SOUND_BUTTON_COUNT = WIN_SOUND_BUTTON_COUNT;
const s32 ART_COLUMN_COUNT = 4;
// The chapters of a gallery, and the pouch's gallery slots each takes.
const s32 GALLERY_CHAPTER_COUNT = 10;
const s32 GALLERY_CHAPTER_SIZE = pouch::GALLERY_GROUP_SIZE;
// The log's states that show the galleries (WinWork::logState), and its button of the sound
// gallery.
const s32 WIN_LOG_STATE_ART = 7;
const s32 WIN_LOG_STATE_SOUND = 8;
const s32 WIN_LOG_STATE_CLOSING = 12;
const s32 WIN_LOG_BUTTON_SOUND = 7;
// The menu's keys for the galleries' other buttons (the GC PAD bits, as WIN_KEY_*).
const u32 WIN_KEY_Y = 0x800;
const u32 WIN_KEY_ZL = 0x1000 | 0x4000;
const u32 WIN_KEY_ZR = 0x2000 | 0x8000;
const u32 WIN_KEY_L = 0x10;
const u32 WIN_KEY_R = 0x20;

// The heard flag of tune slot `slot` in the normal and in the arranged list.
// FAKE: read through a PouchStatus reference parameter (docs/FAKES.md), as ArtOpen in link_bero_door.cpp.
inline bool& SoundOpen(pouch::PouchStatus& status, s64 slot) {
    return status.gallerySoundOpen[slot];
}

inline bool& SoundNostalgicOpen(pouch::PouchStatus& status, s64 slot) {
    return status.gallerySoundNostalgicOpen[slot];
}

// Stops the music box over `fade` milliseconds.
inline void StopMusicBox(f32 fade) {
    snd::CustomBGM* bgm = snd::g_GogoS->GetBGM();
    if (bgm->m_MusicBox.isValid()) {
        bgm->m_MusicBox.Get<snd::Voice>()->Stop(snd::Fade(fade), false);
    }
}

// In the repeat mode the music box keeps playing its tune; otherwise its state is brought up to
// date for the player to move on once the tune ends.
inline void KeepMusicBox(s32 mode) {
    snd::CustomBGM* bgm = snd::g_GogoS->GetBGM();
    if (mode == WIN_SOUND_PLAY_REPEAT) {
        bgm->m_KeepMusicBox = true;
    } else {
        bgm->m_KeepMusicBox = false;
        if (bgm->m_MusicBox.isValid()) {
            bgm->m_MusicBox.Get<snd::Voice>()->UpdatePlayState();
        }
    }
}

// Shuffles the player's tunes: each swaps with one picked at random.
inline void ShuffleTracks(std::vector<WinSoundTrack>& tracks) {
    s32 count = static_cast<s32>(tracks.size());
    for (s32 i = 0; i < count; i++) {
        s32 other = std::uniform_int_distribution<s32>(0, count - 1)(math::g_RandomEngine);
        WinSoundTrack track = tracks[i];
        tracks[i] = tracks[other];
        tracks[other] = track;
    }
}

// The number of the player's tunes.
inline s32 TrackCount(const std::vector<WinSoundTrack>& tracks) {
    return static_cast<s32>(tracks.size());
}

// The sound list's button `button`, or null outside those it shows.
inline Layer* SoundButton(u32 button) {
    return button >= SOUND_BUTTON_COUNT ? nullptr : &g_WinModel.m_SoundButtons[static_cast<s32>(button)];
}

// Stops the speed of the animation on channel `channel` of the model on locator `part`.
inline void StopPartAnim(Layer& layer, const char* part, s32 channel) {
    BindModel* model = layer.findPartModel(part);
    if (model != nullptr) {
        gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[channel].get();
        if (anim != nullptr) {
            anim->m_Speed = 0.0f;
        }
    }
}

// The animation of a tune button, by whether it is selected and whether its tune is locked.
inline const char* SoundButtonAnim(bool selected, bool locked) {
    if (locked) {
        return selected ? "Btn_Select_SoundGallery_DisableSelect" : "Btn_Select_SoundGallery_Disable";
    }
    return selected ? "Btn_Select_SoundGallery_Select" : "Btn_Select_SoundGallery_Default";
}

// Whether chapter `chapter` of the art or sound gallery is open: the story has passed it and its
// star pieces (art) or shine sprites (sound) are all found; the specials need neither.
template <typename Chapter = s32>
inline bool IsChapterOpen(Chapter chapter, bool sound) {
    s32 current = winGetChapter();
    s32 gallery = winGetGalleryChapter();
    if (chapter + 1 < gallery || current == 10) {
        if (chapter > 8) {
            return true;
        }
        return sound ? wld::fld::data::IsShineAllGot(chapter) : wld::fld::data::IsStarpieceAllGot(chapter);
    }
    return false;
}

// Whether a picture of art chapter `chapter` has not been seen yet.
inline bool ArtChapterHasNew(s32 chapter) {
    return !pouch::g_PouchData->isGalleryArtAllOpen(chapter);
}

// Sets the explanation of chapter `chapter` of the art or sound gallery.
inline void ChapterExplainSet(WinWork* wp, s32 chapter, bool sound) {
    char label[0x20];
    std::sprintf(label, "MainMenuLog_Gallery_Btn_%02d", chapter);
    const char* text;
    const char* text2;
    if (IsChapterOpen(chapter, sound)) {
        text = sound ? "msg_menu_kiroku_soundgallery_open" : "msg_menu_kiroku_artgallery_open";
        // FAKE: both FAKE_VALUEs (docs/FAKES.md): main keeps each arm's texts in a block of its own.
        FAKE_VALUE(text);
        text2 = "";
    } else {
        const char* unopen = sound ? "msg_menu_kiroku_soundgallery_unopen" : "msg_menu_kiroku_artgallery_unopen";
        const char* stg = chapter == 8 ? "msg_menu_kiroku_gallery_unopen_stg8" : unopen;
        text = chapter == 0 ? (sound ? "msg_menu_kiroku_soundgallery_unopen_1" : "msg_menu_kiroku_artgallery_unopen_1") : stg;
        text2 = sound ? "MainMenuMario_Info3_04" : "MainMenuMario_Info3_03";
        // FAKE: FAKE_VALUE (docs/FAKES.md): main keeps the second text apart in this arm.
        FAKE_VALUE(text2);
    }
    winExplainSet(wp, 0, text, label, text2, -1);
}

}  // namespace

// The button of gallery chapter `index`.
// FAKE: weak (docs/FAKES.md): it is inlined only at the link, so the art gallery's loop keeps its s32 index until then.
__attribute__((weak)) Layer& winGalleryButton(s32 index) {
    return g_WinModel.m_GalleryButtons[index];
}

namespace {

// Layer::show written out for the sound gallery's buttons: main's winLogSoundOpen has the parts'
// begin/end loads above the i >= chapters test, which the call into Layer::show keeps below it.
static inline void ShowLayer(Layer& layer) {
    for (const std::unique_ptr<BindModel>& part : layer.m_Parts) {
        part->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
    }
    if (layer.m_ScissorTop != nullptr) {
        layer.m_ScissorTop->m_Flags &= ~Layer::OBJECT_DIRTY;
    }
    if (layer.m_ScissorBottom != nullptr) {
        layer.m_ScissorBottom->m_Flags &= ~Layer::OBJECT_DIRTY;
    }
}

// Shows the chapter buttons of the art or sound gallery, `current` selected: open, locked or
// hidden past the story, each with its new mark.
// FAKE: always_inline (docs/FAKES.md); main inlines it into winLogArtOpen and winLogSoundOpen.
// The sound gallery's copy counts with an s64 index (main's winLogSoundOpen keeps it 64-bit).
template <typename Index, typename Current = s32>
__attribute__((always_inline)) inline void ChapterButtonsShow(WinWork* wp, Current current, bool sound) {
    // FAKE: the call takes `wp` (docs/FAKES.md): main has the window in x0 at this call, which takes nothing.
    s32 chapters = reinterpret_cast<s32 (*)(WinWork*)>(&winGetChapter)(wp);
    for (Index i = 0; i < GALLERY_CHAPTER_COUNT; i++) {
        // FAKE: the art gallery's buttons are looked up once per arm through winGalleryButton (docs/FAKES.md).
        if (!sound && i >= chapters) {
            [[clang::nomerge]] winGalleryButton(i).refresh();
            continue;
        }
        Layer& button = sound ? g_WinModel.m_GalleryButtons[i] : winGalleryButton(i);
        if (sound && i >= chapters) {
            button.refresh();
            continue;
        }
        if (sound) {
            ShowLayer(button);
        } else {
            button.show();
        }
        char label[0x20];
        s32 no = i;
        bool open = IsChapterOpen<Index>(i, sound);
        button.playAnim(open ? "Btn_Common_Gallery_Type_Unlock" : "Btn_Common_Gallery_Type_Lock", 0, false, false,
                        false);
        if (open) {
            button.playAnim(i == current ? "Btn_Common_Gallery_Select" : "Btn_Common_Gallery_Default", 1, false, false,
                            false);
        } else {
            button.playAnim(i == current ? "Btn_Common_Gallery_Disable_Select" : "Btn_Common_Gallery_Disable_Default",
                            1, false, false, false);
        }
        std::sprintf(label, "MainMenuLog_Gallery_Btn_%02d", no);
        button.setText("Txt_Btn", label);
        button.setText("Txt_Btn_Sdw", label);
        bool isNew = open && (sound ? winSoundGalleryHasNew(wp, i) : ArtChapterHasNew(i));
        button.playPartAnim("Lct_New", isNew ? "Info_New_On" : "Info_New_Off", 0, false, false, false);
    }
}

// Puts the menu's cursor finger at `pos`, unless it is there already or not a number; a place
// far off the screen is pulled to its edge.
inline void CursorFingerSet(WinWork* wp, f32 x, f32 y) {
    if (wp->cursorX == x && wp->cursorY == y) {
        return;
    }
    if (std::isnan(x) || std::isnan(y)) {
        return;
    }
    if (x > 3840.0f || x < -3840.0f || y > 2160.0f || y < -2160.0f) {
        x = std::fmax(std::fmin(x, 1920.0f), -1920.0f);
        y = std::fmax(std::fmin(y, 1080.0f), -1080.0f);
    }
    wp->cursorX = x;
    wp->cursorY = y;
}

// The texture of the music badge's icon (null without one).
inline const char* MusicBadgeTexture() {
    Manager* manager = g_Manager;
    const wld::fld::item::ItemData* badge = wld::fld::item::GetData("ITEM_BADGE_MUSIC_CHANGE");
    if (badge == nullptr || badge->icon == nullptr) {
        return nullptr;
    }
    const char* iconName =
        std::strcmp(badge->icon, "ICON_ID_EVENT_ENGAEDGE_RING_S") == 0 ? "ICON_ID_EVENT_ENGAEDGE_RING" : badge->icon;
    s32 index = IconGetIndex(iconName, false);
    nn::gfx::ResTextureFile* texFile = nn::gfx::ResTextureFile::ResCast(manager->m_Files[0]->getData());
    return texFile->GetTextureName(index);
}

// The log's page window opens.
inline void LogWindowIn() {
    g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_In", 0, false, false, false);
    snd::se::Play("", "SE_SYS_Menu_Record_Window_In", snd::Fade(0.0f), 0.0f, 1.0f);
}

// The log's page window closes over a thin black fade.
inline void LogWindowOut() {
    if (!g_WinModel.m_Fade.m_Parts.empty()) {
        g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
    }
    g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
    snd::se::Play("", "SE_SYS_Menu_Record_Window_Out", snd::Fade(0.0f), 0.0f, 1.0f);
}

// The gallery's layout shown in front of the log's page.
inline void GalleryShow() {
    Layer& gallery = g_WinModel.m_LogGallery;
    gallery.show();
    if (gallery.m_Model != nullptr) {
        gallery.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, 121.0f)._v;
    }
}

// The music box stops and the field's music comes back, as the sound list closes.
inline void SoundListLeave(WinWork* wp) {
    StopMusicBox(0.0f);
    snd::g_GogoS->GetBGM()->ResumeForMusicBox(1000.0f);
    wp->soundTrack = nullptr;
    wp->soundPaused = false;
}

// The zoom's eased progress at `time` (0 to 1), easing out along curve `type`.
inline f32 ZoomEase(s32 type, f32 time) {
    math::bezier::EasingParam ease(type, math::bezier::EaseType_EaseOut);
    return math::bezier::Evaluate<f32>(time, 1.0f, ease);
}

}  // namespace

// 0x7100ab0b10
void winLogArtOpen(WinWork* wp) {
    wp->galleryState = 0;
    wp->logState = WIN_LOG_STATE_ART;
    wp->artSelected = -1;
    wp->artZoomed = false;
    wp->artZoomTime = 0.0f;
    wp->artView = nullptr;
    static const nn::util::Vector3f s_Zero = nn::util::Vector3f::ConstantZero;
    wp->logPos = s_Zero;
    winLogPagesHide(wp);
    LogWindowIn();
    GalleryShow();
    Layer& gallery = g_WinModel.m_LogGallery;
    gallery.playAnim("MainMenu_Log_Gallery_Type_Art", 0, false, false, false);
    gallery.playAnim("MainMenu_Log_Gallery_Art_Out", 1, false, false, false);
    gallery.setAnimEnd(1);
    gallery.playAnim("MainMenu_Log_Gallery_Artview_Hide", 2, false, false, false);
    gallery.playPartAnim("Lct_Artview", "Unit_Artview_Hide", 0, false, false, false);
    gallery.playPartAnim("Lct_Scroll_Art", "Scroll_L_Type_Log", 0, false, false, false);
    gallery.findLocator("Lct_Artview")->m_IsEnabled = true;
    s32 chapter = wp->artChapter;
    ChapterButtonsShow<s32>(wp, chapter, false);
    ChapterExplainSet(wp, chapter, false);
}

// 0x7100aaf780
s32 winArtViewMain(WinWork* wp) {
    s32 chapter = wp->artChapter;
    WinGalleryList& list = wp->artLists[chapter];
    s32 cursor = list.cursor;
    u32 trigger = wp->trigger;
    Layer& gallery = g_WinModel.m_LogGallery;
    if (trigger & WIN_KEY_B) {
        // Back to the list.
        snd::se::Play("", "SE_SYS_Menu_ArtGallery_Art_Out", snd::Fade(0.0f), 0.0f, 1.0f);
        wp->galleryState = 2;
        wp->artView = nullptr;
        g_WinWork.flags &= ~WIN_CLOSING;
        gallery.playAnim("MainMenu_Log_Gallery_Artview_Out", 2, false, false, false);
        gallery.playPartAnim("Lct_Artview", "Unit_Artview_Out", 0, false, false, false);
        g_WinModel.m_SystemKey.playAnim("Info_System_Key_Out", 0, false, false, false);
        s32 top = list.top;
        s32 row = list.row;
        for (Layer& unit : g_WinModel.m_ArtUnits) {
            if (!unit.m_Parts.empty()) {
                unit.playAnim("Unit_ArtGallery_Default", 0, false, false, false);
            }
        }
        u32 selected = cursor - row * ART_COLUMN_COUNT + ART_COLUMN_COUNT;
        u32 prev = wp->artLists[wp->artChapter].selected;
        if (prev < WIN_ART_UNIT_COUNT) {
            g_WinModel.m_ArtUnits[prev].playAnim("Unit_ArtGallery_Default", 0, false, false, false);
        }
        if (selected < WIN_ART_UNIT_COUNT) {
            g_WinModel.m_ArtUnits[selected].playAnim("Unit_ArtGallery_Select", 0, false, false, false);
        }
        wp->artLists[wp->artChapter].selected = selected;
        winScrollBar(gallery.findPartModel("Lct_Scroll_Art"), top, (wp->galleryCount - 1) / ART_COLUMN_COUNT + 1, 1,
                     "Scroll_L");
        s32 shown = wp->artChapter;
        g_WinModel.m_GalleryButtons[shown].playPartAnim("Lct_New", ArtChapterHasNew(shown) ? "Info_New_On" : "Info_New_Off",
                                                        0, false, false, false);
        return 0;
    }
    if (trigger & WIN_KEY_Y) {
        // Zoom in or out.
        bool zoomed = wp->artZoomed;
        wp->artZoomed = !zoomed;
        wp->artZoomTime = 0.0f;
        wp->galleryState = 4;
        snd::se::Play("", zoomed ? "SE_SYS_Menu_ArtGallery_Art_ZoomOut" : "SE_SYS_Menu_ArtGallery_Art_ZoomIn", snd::Fade(0.0f), 0.0f, 1.0f);
        return 0;
    }
    s32 next = cursor;
    if (trigger & WIN_KEY_ZL) {
        next = (cursor > 0 ? cursor : wp->galleryCount) - 1;
        snd::se::Play("", "SE_SYS_Menu_ArtGallery_Art_Select_L", snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (trigger & WIN_KEY_ZR) {
        next = cursor + 1 < wp->galleryCount ? cursor + 1 : 0;
        snd::se::Play("", "SE_SYS_Menu_ArtGallery_Art_Select_R", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    if (wp->artZoomed) {
        s8 stickX = pouch::g_PouchData->stickX[0];
        s8 stickY = pouch::g_PouchData->stickY[0];
        if ((stickX | stickY) != 0) {
            f32 speed = msg::g_Manager->m_ArtViewPanSpeed;
            gfx::lct::Locator* view = gallery.findLocator("Lct_Artview");
            if (view != nullptr) {
                f32 scaleX = view->m_Scale->m_Vec[0];
                f32 scaleY = view->m_Scale->m_Vec[1];
                if (scaleX > 1920.0f || scaleY > 1080.0f) {
                    nn::util::Vector3f delta = math::Vec3Static::Zero();
                    delta.SetX(static_cast<f32>(stickX));
                    delta.SetY(static_cast<f32>(stickY));
                    nn::util::Vector3f pos = wp->logPos - math::Vec3(delta) * speed;
                    f32 maxX = std::max((scaleX - 1920.0f) * 0.5f, 0.0f);
                    f32 maxY = std::max((scaleY - 1080.0f) * 0.5f, 0.0f);
                    pos.SetX(std::clamp(pos.GetX(), -maxX, maxX));
                    pos.SetY(std::clamp(pos.GetY(), -maxY, maxY));
                    view->m_Translate->set(pos);
                    wp->logPos = pos;
                }
            }
        }
    }
    if (next == cursor) {
        return 0;
    }
    // Another picture: shown unzoomed at the middle.
    wp->artZoomed = false;
    wp->logPos = math::Vec3Static::Zero();
    gfx::lct::Locator* view = gallery.findLocator("Lct_Artview");
    if (view != nullptr) {
        view->m_Translate->set(wp->logPos);
    }
    list.cursor = next;
    wp->artView = wld::fld::data::GetGalleryArt(chapter, next);
    if (wp->artView != nullptr) {
        auto* model = gallery.findPartModel("Lct_Artview")->m_Obj->getG3dModel();
        g_Manager->bindTexture(nn::gfx::ResTextureFile::ResCast(g_Manager->m_Files[2]->getData()), "Cmn_Dummy_AM",
                               wp->artView->picture, model);
        const nn::gfx::TextureInfo* texture = static_cast<const nn::gfx::TextureInfo*>(g_Manager->findTexture(
            nn::gfx::ResTextureFile::ResCast(g_Manager->m_Files[2]->getData()), wp->artView->picture));
        f32 width = static_cast<f32>(texture->GetWidth());
        f32 height = static_cast<f32>(texture->GetHeight());
        f32 fit = texture->GetWidth() <= 1920 ? 1.0f : 1920.0f / width;
        if (texture->GetHeight() > 1080) {
            fit = std::min(fit, 1080.0f / height);
        }
        view = gallery.findLocator("Lct_Artview");
        view->m_Scale->setX(fit * width);
        view->m_Scale->setY(fit * height);
    }
    bool& seen = pouch::g_PouchData->galleryArtOpen[chapter * GALLERY_CHAPTER_SIZE + next];
    if (!seen) {
        seen = true;
        g_WinModel.m_ArtUnits[next - list.row * ART_COLUMN_COUNT + ART_COLUMN_COUNT].playPartAnim(
            "Lct_New", "Info_New_Off", 0, false, false, false);
    }
    // The list follows: its row keeps the picture in sight.
    WinGalleryList& now = wp->artLists[wp->artChapter];
    s32 row = now.row;
    while (now.cursor < row * ART_COLUMN_COUNT) {
        row--;
    }
    while (now.cursor > (row * ART_COLUMN_COUNT | 3)) {
        row++;
    }
    now.row = row;
    s32 unit = now.cursor - row * ART_COLUMN_COUNT + ART_COLUMN_COUNT;
    Layer& shown = g_WinModel.m_ArtUnits[unit];
    if (shown.m_Model == nullptr || shown.m_Model->m_Obj->isHidden()) {
        return 0;
    }
    gfx::lct::Locator* center = shown.findLocator("Lct_C_");
    f32 x = (center != nullptr ? center->m_WorldPos : nn::util::Vector3f::ConstantZero).GetX();
    gfx::lct::Locator* first = gallery.findLocator("Lct_ArtTmb_1");
    f32 firstY = (first != nullptr ? first->m_WorldPos : nn::util::Vector3f::ConstantZero).GetY();
    gfx::lct::Locator* third = gallery.findLocator("Lct_ArtTmb_3");
    f32 rowHeight = (third != nullptr ? third->m_WorldPos : nn::util::Vector3f::ConstantZero).GetY() - firstY;
    f32 y = firstY + (rowHeight * static_cast<f32>(unit / ART_COLUMN_COUNT) - rowHeight);
    CursorFingerSet(wp, x, y);
    return 0;
}

// 0x7100ab0750
s32 winArtViewZoomMain(WinWork* wp) {
    const wld::fld::data::UIGalleryArtData* art = wp->artView;
    bool zoomed = wp->artZoomed;
    f32 zoomScale = art != nullptr ? art->zoomScale : 0.0f;
    math::Vec3 pos = math::Vec3::Zero();
    f32 t;
    if (!zoomed) {
        t = 1.0f - ZoomEase(math::bezier::CurveType_Quintic, wp->artZoomTime);
    } else {
        t = ZoomEase(math::bezier::CurveType_Back, wp->artZoomTime);
    }
    // Where the zoom is at `t`.
    pos = wp->logPos * t;
    // Worked out before the test, so the 1.0 is shared with the compare (the else path is a sunk edge block).
    f32 scale = zoomScale * t + 1.0f;
    wp->artZoomTime += pouch::g_PouchData->fieldTimeStep * 0.05f;
    if (wp->artZoomTime >= 1.0f) {
        // The zoom is over: back to the picture shown.
        wp->galleryState = 3;
        scale = zoomed ? zoomScale + 1.0f : 1.0f;
        const math::Vec3* src = zoomed ? &wp->logPos : &math::Vec3::Zero();
        // FAKE: main reloads the position through the picked pointer (docs/FAKES.md).
        FAKE_VALUE(src);
        pos = *src;
    }
    // The picture fits the screen.
    const nn::gfx::TextureInfo* texture = static_cast<const nn::gfx::TextureInfo*>(g_Manager->findTexture(
        nn::gfx::ResTextureFile::ResCast(g_Manager->m_Files[2]->getData()), wp->artView->picture));
    s32 texWidth = texture->GetWidth();
    s32 texHeight = texture->GetHeight();
    f32 width = static_cast<f32>(texWidth);
    f32 fit = 1.0f;
    if (texWidth > 1920) {
        fit = 1920.0f / width;
    }
    f32 height = static_cast<f32>(texHeight);
    if (texHeight > 1080) {
        f32 fitHeight = 1080.0f / height;
        if (fit > fitHeight) {
            fit = fitHeight;
        }
    }
    gfx::lct::Locator* view = g_WinModel.m_LogGallery.findLocator("Lct_Artview");
    view->m_Scale->setX(scale * (fit * width));
    view->m_Scale->setY(scale * (fit * height));
    view = g_WinModel.m_LogGallery.findLocator("Lct_Artview");
    if (view != nullptr) {
        view->m_Translate->set(pos);
    }
    return 0;
}

// 0x7100ab1ba0
void winArtGalleryScroll(WinWork* wp) {
    Layer& gallery = g_WinModel.m_LogGallery;
    gfx::lct::Locator* lct = gallery.findLocator("Lct_ArtTmb_1");
    math::Vec3 first = math::Vec3((lct != nullptr ? lct->m_WorldPos : nn::util::Vector3f::ConstantZero)._v);
    lct = gallery.findLocator("Lct_ArtTmb_2");
    // FAKE (run10-7, docs/FAKES.md): x read as a plain float, so it is loaded here (a lane of the vector
    // load would be sunk past the next call and the vector spilled).
    f32 secondX = *reinterpret_cast<const f32*>(&(lct != nullptr ? lct->m_WorldPos : nn::util::Vector3f::ConstantZero));
    lct = gallery.findLocator("Lct_ArtTmb_3");
    f32 thirdY = lct != nullptr ? lct->m_WorldPos.GetY() : nn::util::Vector3f::ConstantZero.GetY();
    // The height of a row, from the first and the next row's units.
    f32 rowGap = std::fabs(thirdY - first.get_y());
    if (rowGap < 1.0f) {
        return;
    }
    f32 rowHeight = thirdY - first.get_y();
    WinGalleryList& list = wp->artLists[wp->artChapter];
    s32 row = list.row;
    f32 scroll = list.scroll;
    s32 cursor = list.cursor;
    // A quarter of the way towards the row, there once within a pixel.
    f32 step = (rowHeight * row - scroll) * 0.25f;
    f32 next = std::fabs(step) > 1.0f ? scroll + step : rowHeight * row;
    f32 wrapped = std::fabs(next);
    while (wrapped > rowGap) {
        wrapped -= rowGap;
    }
    f32 shift = next < 0.0f ? -wrapped : wrapped;
    f32 margin = rowHeight * 0.5f + 10.0f;
    f32 base = first.get_y() - rowHeight;
    f32 offset = base - shift;
    f32 limit = base - margin;
    f32 back = rowHeight > 0.0f ? -rowHeight : rowHeight;
    while (offset >= limit) {
        offset += back;
    }
    s32 prevTop = static_cast<s32>((rowHeight + (scroll - margin)) / rowHeight);
    s32 top = static_cast<s32>((rowHeight + (next - margin)) / rowHeight);
    if (prevTop != top) {
        winArtUnitsSet(wp, top);
        s32 rows = (wp->galleryCount - 1) / ART_COLUMN_COUNT + 1;
        winScrollBar(gallery.findPartModel("Lct_Scroll_Art"), row, rows, 1, "Scroll_L");
        if (std::abs(top - row) < 2) {
            u32 selected = cursor - top * ART_COLUMN_COUNT + ART_COLUMN_COUNT;
            u32 prev = wp->artLists[wp->artChapter].selected;
            // FAKE (run10-7, docs/FAKES.md): the old unit's reset written in both arms of the new one's
            // test, as main's blocks are laid out; the first arm's test negated for its branch sense.
            if (selected >= WIN_ART_UNIT_COUNT) {
                if (!(prev >= WIN_ART_UNIT_COUNT)) {
                    g_WinModel.m_ArtUnits[prev].playAnim("Unit_ArtGallery_Default", 0, false, false, false);
                }
            } else {
                if (prev < WIN_ART_UNIT_COUNT) {
                    g_WinModel.m_ArtUnits[prev].playAnim("Unit_ArtGallery_Default", 0, false, false, false);
                }
                g_WinModel.m_ArtUnits[selected].playAnim("Unit_ArtGallery_Select", 0, false, false, false);
            }
            wp->artLists[wp->artChapter].selected = selected;
        }
    }
    f32 width = secondX - first.get_x();
    f32 y = (offset - base) - rowHeight;
    for (s32 i = 0; i < WIN_ART_UNIT_COUNT; i++) {
        Layer& unit = g_WinModel.m_ArtUnits[i];
        if (!unit.m_Parts.empty()) {
            s32 column = i % ART_COLUMN_COUNT;
            s32 line = i / ART_COLUMN_COUNT;
            math::Vec3 pos(width * static_cast<f32>(column), y + rowHeight * static_cast<f32>(line), 0.0f);
            gallery.attach("Lct_ArtTmb_1", &unit, pos);
        }
    }
    wp->artLists[wp->artChapter].scroll = next;
    wp->artLists[wp->artChapter].top = top;
}

// 0x7100ab1600
bool winSoundIsLocked(WinWork* wp, const wld::fld::data::UIGallerySoundData* sound) {
    if (wp->soundArranged && sound->both) {
        return true;
    }
    if (sound->flag != nullptr && !pouch::g_Switch->getGswf(sound->flag)) {
        return true;
    }
    return false;
}

// 0x7100ab1650
void winSoundPlayModeChange(WinWork* wp) {
    s32 playing = wp->soundTrack != nullptr ? wp->soundTrack->index : -1;
    wp->soundPlayMode++;
    if (wp->soundPlayMode > WIN_SOUND_PLAY_REPEAT) {
        wp->soundPlayMode = WIN_SOUND_PLAY_ORDER;
    }
    KeepMusicBox(wp->soundPlayMode);
    std::vector<WinSoundTrack>& tracks = wp->soundTracks;
    switch (wp->soundPlayMode) {
    case WIN_SOUND_PLAY_ORDER:
    case WIN_SOUND_PLAY_ALL:
        // The comparator takes the tracks by value: the copy of `*--last` keeps that pointer used
        // in the two-element case's compare block, so its swap shares the three-element tail
        // with `sub x8, last, #0x40` as in main's __insertion_sort_incomplete (0x7100ab7590).
        std::sort(tracks.begin(), tracks.end(),
                  [](WinSoundTrack a, WinSoundTrack b) { return a.index < b.index; });
        break;
    case WIN_SOUND_PLAY_SHUFFLE:
        ShuffleTracks(tracks);
        break;
    }
    g_WinModel.m_LogGallery.setPartAnimFrame("Lct_Player", 3, static_cast<f32>(wp->soundPlayMode));
    // The tune playing is found again in the new order.
    for (size_t i = 0; i < tracks.size(); i++) {
        if (playing == tracks[i].index) {
            wp->soundTrack = &tracks[i];
            return;
        }
    }
}

// 0x7100ab1890
void winSoundTrackPlay(const WinSoundTrack* track) {
    const char* music = track->data.music;
    const char* localized = track->data.musicLocalized;
    bool lang = sys::g_Language != 0;
    if (localized != nullptr && lang) {
        music = localized;
    }
    snd::g_GogoS->GetBGM()->PlayMusicBox(music, 0.0f);
}

// 0x7100ab18c0
void winSoundTrackChange(WinWork* wp, s32 step) {
    s32 mode = wp->soundPlayMode;
    wp->soundTitleScroll = 0.0f;
    const WinSoundTrack* track = wp->soundTrack;
    if (track == nullptr) {
        return;
    }
    if (mode == WIN_SOUND_PLAY_REPEAT) {
        // The same tune again.
        StopMusicBox(200.0f);
        winSoundTrackPlay(track);
        wp->soundPaused = false;
        return;
    }
    std::vector<WinSoundTrack>& tracks = wp->soundTracks;
    wp->soundTrack = nullptr;
    s32 count = TrackCount(tracks);
    for (s32 i = 0; i < count; i++) {
        s32 index = tracks.at(i).index;
        if (track->index != index) {
            continue;
        }
        // In order the player stops at either end; the other modes go round.
        s32 next = i + step;
        if (next < count) {
            if (next >= 0) {
                wp->soundTrack = &tracks.at(next);
            } else if (mode != WIN_SOUND_PLAY_ORDER) {
                wp->soundTrack = &tracks.back();
            }
        } else if (mode != WIN_SOUND_PLAY_ORDER) {
            wp->soundTrack = &tracks.front();
        }
        break;
    }
    StopMusicBox(200.0f);
    s32 chapter = wp->soundChapter;
    wp->soundPaused = false;
    s32 row = wp->soundLists[chapter].row;
    u32 index = track->index;
    s32 offset = 1 - row;
    Layer* unit = SoundButton(offset + index);
    if (unit != nullptr) {
        unit->playAnim("Btn_Select_SoundGallery_Icon_Off", 1, false, false, false);
        unit->playAnim("Btn_Select_SoundGallery_Icon_Stop", 2, false, false, false);
    }
    Layer& gallery = g_WinModel.m_LogGallery;
    track = wp->soundTrack;
    if (track != nullptr) {
        winSoundTrackPlay(track);
        gallery.playPartAnim("Lct_Player", "Unit_Player_Record_In", 1, true, false, false);
        gallery.playPartAnim("Lct_Player", "Unit_Player_Record_Type", 6, false, false, false);
        gallery.setPartAnimFrame("Lct_Player", 6, static_cast<f32>(track->data.recordType));
        StopPartAnim(gallery, "Lct_Player", 6);
        index = track->index;
        u32 button = index + offset;
        pouch::PouchData* pouch = pouch::g_PouchData;
        bool arranged = wp->soundArranged;
        s32 tune = chapter * GALLERY_CHAPTER_SIZE + static_cast<s32>(index);
        bool& heard = arranged ? pouch->gallerySoundNostalgicOpen[tune] : pouch->gallerySoundOpen[tune];
        if (!heard) {
            heard = true;
        }
        unit = SoundButton(button);
        if (unit != nullptr) {
            unit->playAnim("Btn_Select_SoundGallery_Icon_On", 1, false, false, false);
            unit->playAnim("Btn_Select_SoundGallery_Icon_Loop", 2, false, false, false);
            unit->playPartAnim("Lct_New", "Info_New_Off", 0, false, false, false);
        }
        snd::se::Play("", "SE_SYS_Menu_SoundGallery_Record_In", snd::Fade(0.0f), 0.0f, 1.0f);
    } else {
        // The player's record comes out.
        // FIXME: 0x71002edb3c is declared as setText(node, msgLabel, text0..text4); its arguments
        // here read as the part, the node, the message and one text.
        gallery.setText("Lct_Player", "Txt_Title", "MainMenuLog_Gallery_Sound_Title_Play", "", nullptr, nullptr,
                        nullptr);
        gallery.playPartAnim("Lct_Player", "Unit_Player_Record_Out", 1, false, false, false);
        gallery.playPartAnim("Lct_Player", "Unit_Player_Btn_Out", 7, false, false, false);
        snd::se::Play("", "SE_SYS_Menu_SoundGallery_Record_Out", snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

// 0x7100ab1e70
void winSoundButtonSelect(WinWork* wp, s32 button) {
    s32 chapter = wp->soundChapter;
    WinGalleryList& list = wp->soundLists[chapter];
    u32 prev = list.selected;
    s32 prevTune = prev + list.row - 1;
    s32 cursor = list.cursor;
    if (static_cast<u32>(button) >= SOUND_BUTTON_COUNT) {
        if (prev < SOUND_BUTTON_COUNT) {
            const wld::fld::data::UIGallerySoundData* sound =
                wld::fld::data::GetGallerySound(wp->soundChapter, wp->soundArranged, prevTune);
            if (sound != nullptr) {
                g_WinModel.m_SoundButtons[prev].playAnim(SoundButtonAnim(false, winSoundIsLocked(wp, sound)), 0,
                                                         false, false, false);
            }
        }
    } else {
        Layer* buttons = g_WinModel.m_SoundButtons;
        Layer& next = buttons[button];
        if (prev < SOUND_BUTTON_COUNT) {
            const wld::fld::data::UIGallerySoundData* sound =
                wld::fld::data::GetGallerySound(wp->soundChapter, wp->soundArranged, prevTune);
            if (sound != nullptr) {
                buttons[prev].playAnim(SoundButtonAnim(false, winSoundIsLocked(wp, sound)), 0, false, false, false);
            }
        }
        const wld::fld::data::UIGallerySoundData* sound =
            wld::fld::data::GetGallerySound(wp->soundChapter, wp->soundArranged, cursor);
        if (sound != nullptr) {
            next.playAnim(SoundButtonAnim(true, winSoundIsLocked(wp, sound)), 0, false, false, false);
        }
    }
    list.selected = button;
}

// 0x7100ab2070
void winSoundButtonsUpdate(WinWork* wp, s32 top) {
    s32 chapter = wp->soundChapter;
    s32 playing = wp->soundTrack != nullptr ? wp->soundTrack->index : -1;
    s32 count = wp->galleryCount;
    s32 firstTune = top - 1;
    const s32& cursor = wp->soundLists[chapter].cursor;
    for (s32 i = 0; i < SOUND_BUTTON_COUNT; i++) {
        Layer& button = g_WinModel.m_SoundButtons[i];
        if (button.m_Parts.empty()) {
            continue;
        }
        // FAKE: the double negation (docs/FAKES.md): main widens the button number signed, as the tune's
        // sign extension asks; `firstTune + i` has the button's address decide first.
        s32 tune = firstTune - (-i);
        if (tune < 0 || tune >= count) {
            button.refresh();
            continue;
        }
        button.show();
        const wld::fld::data::UIGallerySoundData* sound =
            wld::fld::data::GetGallerySound(wp->soundChapter, wp->soundArranged, tune);
        if (sound == nullptr) {
            continue;
        }
        // The new mark: a tune of both lists counts as heard in the arranged one.
        pouch::PouchData* pouch = pouch::g_PouchData;
        bool arranged = wp->soundArranged;
        s32 first = chapter * GALLERY_CHAPTER_SIZE;
        bool& nostalgic = SoundNostalgicOpen(*pouch, first + tune);
        bool& open = SoundOpen(*pouch, first + tune);
        bool seen = arranged ? nostalgic : open;
        if (!seen && arranged && sound->both) {
            nostalgic = true;
            seen = true;
        }
        bool hidden = false;
        if (sound->flag != nullptr && !pouch::g_Switch->getGswf(sound->flag)) {
            // FAKE: FAKE_BARRIER_VOLATILE (docs/FAKES.md): main keeps this arm as a branch, not `eor #1`.
            hidden = true;
            FAKE_BARRIER_VOLATILE();
        }
        button.playPartAnim("Lct_New", seen || hidden ? "Info_New_Off" : "Info_New_On", 0, false, false, false);
        bool selected = cursor == tune;
        button.playAnim(SoundButtonAnim(selected, winSoundIsLocked(wp, sound)), 0, false, false, false);
        if (hidden) {
            button.setText("Txt_", "MainMenuLog_Gallery_Sound_Title_Unknown", sound->name, nullptr, nullptr, nullptr);
            button.setText("Txt_SoundOn", "MainMenuLog_Gallery_Sound_Title_Unknown", sound->name, nullptr, nullptr,
                           nullptr);
        } else {
            button.setText("Txt_", sound->title, 0, 0, 0, 0, 0);
            button.setText("Txt_SoundOn", sound->title, 0, 0, 0, 0, 0);
        }
        if (playing >= 0 && playing == tune) {
            bool paused = wp->soundPaused;
            button.playAnim("Btn_Select_SoundGallery_Icon_On", 1, false, false, false);
            if (paused) {
                button.playAnim("Btn_Select_SoundGallery_Icon_Stop", 2, false, false, false);
            } else {
                button.playAnim("Btn_Select_SoundGallery_Icon_Loop", 2, false, false, false);
            }
        } else {
            button.playAnim("Btn_Select_SoundGallery_Icon_Off", 1, false, false, false);
            button.playAnim("Btn_Select_SoundGallery_Icon_Stop", 2, false, false, false);
        }
    }
}

// 0x7100ab2500
void winSoundListOpen(WinWork* wp) {
    s32 chapter = wp->soundChapter;
    wp->galleryState = 1;
    KeepMusicBox(wp->soundPlayMode);
    Layer& gallery = g_WinModel.m_LogGallery;
    {
        char label[0x20];
        std::sprintf(label, "MainMenuLog_Gallery_Btn_%02d", chapter);
        gallery.setText("Txt_Sound_Stage_title", "MainMenuLog_Gallery_Sound_Stage", label, nullptr, nullptr, nullptr);
    }
    s32 count = wld::fld::data::GetGallerySoundCount(chapter, wp->soundArranged);
    wp->galleryCount = count;
    const WinGalleryList& list = wp->soundLists[chapter];
    s32 cursor = list.cursor;
    s32 top = list.top;
    s32 row = list.row;
    winScrollBar(gallery.findPartModel("Lct_Scroll_Sound"), top, count, 5, "Scroll_L");
    gallery.playAnim("MainMenu_Log_Gallery_Sound_In", 1, false, false, false);
    gallery.playPartAnim("Lct_Player", wp->soundArranged ? "Unit_Player_Type_Change" : "Unit_Player_Type_Default", 0,
                         false, false, false);
    gallery.playPartAnim("Lct_Player", "Unit_Player_Loop_Play", 2, false, false, false);
    StopPartAnim(gallery, "Lct_Player", 2);
    gallery.playPartAnim("Lct_Player", "Unit_Player_Record_Out", 1, true, true, false);
    gallery.playPartAnim("Lct_Player", "Unit_Player_Mode", 3, false, false, false);
    StopPartAnim(gallery, "Lct_Player", 3);
    gallery.setPartAnimFrame("Lct_Player", 3, static_cast<f32>(wp->soundPlayMode));
    gallery.playPartAnim("Lct_Player", "Unit_Player_Push_Y_Play", 4, false, false, false);
    gallery.playPartAnim("Lct_Player", "Unit_Player_Btn_Hide", 7, false, false, false);
    winSoundButtonsUpdate(wp, top);
    winSoundButtonSelect(wp, (cursor - row) + 1);
    // The player's tunes: those of the chapter that can be played, in the order of the mode.
    std::vector<WinSoundTrack>& tracks = wp->soundTracks;
    tracks.clear();
    for (s32 i = 0; i < count; i++) {
        const wld::fld::data::UIGallerySoundData* sound =
            wld::fld::data::GetGallerySound(wp->soundChapter, wp->soundArranged, i);
        if (sound != nullptr && !winSoundIsLocked(wp, sound)) {
            WinSoundTrack track;
            track.data = *sound;
            track.index = i;
            tracks.emplace_back(track);
        }
    }
    if (wp->soundPlayMode == WIN_SOUND_PLAY_SHUFFLE) {
        ShuffleTracks(tracks);
    }
    wp->soundTitleScroll = 0.0f;
    gallery.setText("Lct_Player", "Txt_Title", "MainMenuLog_Gallery_Sound_Title_Play", "", nullptr, nullptr,
                    nullptr);
    snd::se::Play("", "SE_SYS_Menu_SoundGallery_In_Board", snd::Fade(0.0f), 0.0f, 1.0f);
}

// 0x7100ab2d30
s32 winSoundChapterCursorMove(WinWork* wp, s32 dx, s32 dy, bool wrap) {
    s32 chapter = wp->soundChapter;
    s32 row = chapter / 2;
    s32 column = chapter % 2;
    s32 count = winGetChapter();
    // The last row of the button's column and the last column; past either end the cursor stops,
    // or wraps round with `wrap`.
    s32 lastColumn = count > 1 ? 1 : 0;
    s32 lastRow = (count - column - 1) / 2;
    s32 next = chapter;
    s32 prev = chapter;
    do {
        if (dx != 0) {
            s32 to = column + dx;
            column = to < 0 ? (wrap ? lastColumn : 0) : (to > lastColumn ? (wrap ? 0 : lastColumn) : to);
        }
        if (dy != 0) {
            s32 to = row + dy;
            row = to < 0 ? (wrap ? lastRow : 0) : (to > lastRow ? (wrap ? 0 : lastRow) : to);
        }
        next = column + row * 2;
        if (next == prev) {
            next = chapter;
            break;
        }
        prev = next;
    } while (next >= count);
    if (chapter != next) {
        snd::se::Play("", "SE_SYS_Menu_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        return next;
    }
    if (wrap) {
        snd::se::Play("", "SE_SYS_Menu_Cursor_NG", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    return chapter;
}

// 0x7100ab2f40
s32 winSoundChapterMain(WinWork* wp) {
    s32 chapter = wp->soundChapter;
    s32 next;
    Layer* button;
    u32 trigger = wp->trigger;
    if (trigger & WIN_KEY_B) {
        // Back to the log's pages.
        g_WinWork.flags |= WIN_CLOSING;
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        snd::se::Play("", "SE_SYS_Menu_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
        wp->logState = WIN_LOG_STATE_CLOSING;
        winLogWindowSlideOut();
        bool isNew;
        isNew = false;
        for (s32 i = 0; i < GALLERY_CHAPTER_COUNT; i++) {
            if (IsChapterOpen(i, true) && winSoundGalleryHasNew(wp, i)) {
                isNew = true;
                break;
            }
        }
        g_WinModel.m_LogButtons[WIN_LOG_BUTTON_SOUND].playPartAnim("Lct_New", isNew ? "Info_New_On" : "Info_New_Off",
                                                                    0, false, false, false);
        // FAKE: the choice that did not move is reached here by goto (docs/FAKES.md), which puts it before
        // the moves for the register coalescer.
    stay:
        button = &g_WinModel.m_GalleryButtons[chapter];
    } else if (trigger & WIN_KEY_PAD_LEFT) {
        // The whole log closes.
        snd::se::Play("", "SE_SYS_Menu_SoundGallery_Out", snd::Fade(0.0f), 0.0f, 1.0f);
        LogWindowOut();
        return -2;
    } else {
        u32 stick = wp->stickRepeat;
        if (stick & WIN_KEY_STICK_UP) {
            next = winSoundChapterCursorMove(wp, 0, -1, (wp->repeat & WIN_KEY_STICK_UP) != 0);
        } else if (stick & WIN_KEY_STICK_DOWN) {
            next = winSoundChapterCursorMove(wp, 0, 1, (wp->repeat & WIN_KEY_STICK_DOWN) != 0);
        } else if (stick & WIN_KEY_STICK_LEFT) {
            next = winSoundChapterCursorMove(wp, -1, 0, (wp->repeat & WIN_KEY_STICK_LEFT) != 0);
        } else if (stick & WIN_KEY_STICK_RIGHT) {
            next = winSoundChapterCursorMove(wp, 1, 0, (wp->repeat & WIN_KEY_STICK_RIGHT) != 0);
        } else if (trigger & WIN_KEY_A) {
            // Into the chapter's list.
            bool open = winMemoShineChapterComplete(wp, chapter);
            g_WinModel.m_GalleryButtons[chapter].playAnim(open ? "Btn_Common_Gallery_Push" : "Btn_Common_Gallery_Disable_Push",
                                                          1, true, false, false);
            if (open) {
                winSoundListOpen(wp);
                snd::se::Play("", "SE_SYS_Menu_SoundGallery_In", snd::Fade(0.0f), 0.0f, 1.0f);
                snd::g_GogoS->GetBGM()->PauseForMusicBox(1000.0f);
                wp->soundTrack = nullptr;
                wp->soundPaused = false;
                return 0;
            }
            snd::se::Play("", "SE_SYS_Menu_NG", snd::Fade(0.0f), 0.0f, 1.0f);
            return 0;
        } else {
            goto stay;
        }
        button = &g_WinModel.m_GalleryButtons[next];
        if (chapter != next) {
            button->playAnim(
                IsChapterOpen(next, true) ? "Btn_Common_Gallery_Select" : "Btn_Common_Gallery_Disable_Select", 1,
                false, false, false);
            g_WinModel.m_GalleryButtons[chapter].playAnim(
                IsChapterOpen(chapter, true) ? "Btn_Common_Gallery_Default" : "Btn_Common_Gallery_Disable_Default", 1,
                false, false, false);
            ChapterExplainSet(wp, next, true);
            chapter = next;
        }
    }
    // The cursor finger on the chosen chapter.
    gfx::lct::Locator* lct = button->findLocator("Lct_C_");
    winLogStoneCenterSet(wp, lct != nullptr ? lct->m_WorldPos : nn::util::Vector3f::ConstantZero);
    wp->soundChapter = chapter;
    return 0;
}

// 0x7100ab3800
void winSoundNewClear(WinWork* wp) {
    s32 chapter = wp->soundChapter;
    const WinGalleryList& list = wp->soundLists[chapter];
    s32 cursor = list.cursor;
    s32 row = list.row;
    const wld::fld::data::UIGallerySoundData* sound =
        wld::fld::data::GetGallerySound(chapter, wp->soundArranged, cursor);
    if (sound != nullptr && winSoundIsLocked(wp, sound)) {
        return;
    }
    pouch::PouchData* pouch = pouch::g_PouchData;
    bool arranged = wp->soundArranged;
    s32 idx = chapter * GALLERY_CHAPTER_SIZE + cursor;
    bool& heard = arranged ? pouch->gallerySoundNostalgicOpen[idx] : pouch->gallerySoundOpen[idx];
    if (!heard) {
        u32 button = (cursor - row) + 1;
        heard = true;
        if (button >= SOUND_BUTTON_COUNT) {
            return;
        }
        g_WinModel.m_SoundButtons[button].playPartAnim("Lct_New", "Info_New_Off", 0, false, false, false);
    }
}

// 0x7100ab3920
s32 winSoundListMain(WinWork* wp) {
    s32 chapter = wp->soundChapter;
    s32 count = wp->galleryCount;
    WinGalleryList& list = wp->soundLists[chapter];
    s32 cursor = list.cursor;
    bool settled = list.settled;
    Layer& gallery = g_WinModel.m_LogGallery;
    // The explanation of the tune under the cursor: new, hidden, or the window put away.
    const wld::fld::data::UIGallerySoundData* sound = wld::fld::data::GetGallerySound(chapter, wp->soundArranged, cursor);
    if (sound != nullptr) {
        bool hidden = sound->flag != nullptr && !pouch::g_Switch->getGswf(sound->flag);
        if (!hidden && (!wp->soundArranged || !sound->both)) {
            g_Manager->m_Explain->out(1);
        } else {
            winExplainSet(wp, 0, hidden ? "msg_menu_kiroku_soundgallery_hidden" : "msg_menu_kiroku_soundgallery_new", "",
                          "", -1);
            Explain* explain = g_Manager->m_Explain;
            explain->m_InRequested = true;
            explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
            explain->m_Ending = true;
            explain->m_Shown = true;
        }
    }
    u32 trigger = wp->trigger;
    if (trigger & WIN_KEY_B) {
        // Back to the chapters.
        winSoundNewClear(wp);
        snd::se::Play("", "SE_SYS_Menu_SoundGallery_List_Out", snd::Fade(0.0f), 0.0f, 1.0f);
        snd::se::Play("", "SE_SYS_Menu_SoundGallery_Out_Board", snd::Fade(0.0f), 0.0f, 1.0f);
        wp->galleryState = 0;
        ChapterExplainSet(wp, wp->soundChapter, true);
        Explain* explain = g_Manager->m_Explain;
        explain->m_InRequested = true;
        explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
        explain->m_Ending = true;
        explain->m_Shown = true;
        gallery.playAnim("MainMenu_Log_Gallery_Sound_Out", 1, false, false, false);
        g_WinModel.m_GalleryButtons[chapter].playPartAnim(
            "Lct_New", winSoundGalleryHasNew(wp, chapter) ? "Info_New_On" : "Info_New_Off", 0, false, false, false);
        SoundListLeave(wp);
        return 0;
    }
    if (trigger & WIN_KEY_PAD_LEFT) {
        // The whole log closes.
        winSoundNewClear(wp);
        LogWindowOut();
        SoundListLeave(wp);
        return -2;
    }
    u32 stick = wp->stickRepeat;
    s32 next = cursor;
    if (stick & WIN_KEY_STICK_UP) {
        u32 repeat = wp->repeat;
        if (repeat & WIN_KEY_STICK_UP) {
            winSoundNewClear(wp);
        }
        next = cursor > 0 ? cursor - 1 : ((repeat & WIN_KEY_STICK_UP) ? count - 1 : 0);
    } else if (stick & WIN_KEY_STICK_DOWN) {
        u32 repeat = wp->repeat;
        if (repeat & WIN_KEY_STICK_DOWN) {
            winSoundNewClear(wp);
        }
        next = cursor + 1 < count ? cursor + 1 : ((repeat & WIN_KEY_STICK_DOWN) ? 0 : count - 1);
    } else if (stick & WIN_KEY_L) {
        // A page up.
        u32 repeat = wp->repeat;
        if (repeat & WIN_KEY_L) {
            winSoundNewClear(wp);
        }
        next = cursor > 5 ? cursor - 6 : ((cursor == 0 && (repeat & WIN_KEY_L)) ? count - 1 : 0);
    } else if (stick & WIN_KEY_R) {
        // A page down.
        u32 repeat = wp->repeat;
        if (repeat & WIN_KEY_R) {
            winSoundNewClear(wp);
        }
        next = cursor + 6 < count ? cursor + 6 : ((cursor == count - 1 && (repeat & WIN_KEY_R)) ? 0 : count - 1);
    } else {
        if (settled && (trigger & WIN_KEY_A)) {
            // The tune under the cursor: played, or paused and resumed.
            u32 button = (cursor - wp->soundLists[wp->soundChapter].row) + 1;
            Layer* unitp = button < SOUND_BUTTON_COUNT ? &g_WinModel.m_SoundButtons[button] : nullptr;
            if (button >= SOUND_BUTTON_COUNT) {
                return 0;
            }
            Layer& unit = *unitp;
            sound = wld::fld::data::GetGallerySound(wp->soundChapter, wp->soundArranged, cursor);
            if (sound == nullptr) {
                return 0;
            }
            if (winSoundIsLocked(wp, sound)) {
                unit.playAnim("Btn_Select_SoundGallery_DisablePush", 0, true, false, false);
                return 0;
            }
            const WinSoundTrack* playing = wp->soundTrack;
            for (WinSoundTrack& track : wp->soundTracks) {
                if (track.index != cursor) {
                    continue;
                }
                wp->soundTrack = &track;
                snd::GogoS* gogo = snd::g_GogoS;
                if (playing == nullptr) {
                    // The first tune: the player's record comes in.
                    snd::se::Play("", "SE_SYS_Menu_SoundGallery_List_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
                    wp->soundPaused = false;
                    winSoundTrackPlay(&track);
                    gallery.setPartAnimSpeed("Lct_Player", 2, 1.0f);
                    gallery.playPartAnim("Lct_Player", "Unit_Player_Record_In", 1, false, false, false);
                    gallery.playPartAnim("Lct_Player", "Unit_Player_Push_Y_ToPause", 4, false, false, false);
                    gallery.playPartAnim("Lct_Player", "Unit_Player_Btn_In", 7, false, false, false);
                    gallery.playPartAnim("Lct_Player", "Unit_Player_Record_Type", 6, false, false, false);
                    gallery.setPartAnimFrame("Lct_Player", 6, static_cast<f32>(track.data.recordType));
                    gallery.setPartAnimSpeed("Lct_Player", 6, 0.0f);
                    unit.playAnim("Btn_Select_SoundGallery_Icon_On", 1, false, false, false);
                    unit.playAnim("Btn_Select_SoundGallery_Icon_Loop", 2, false, false, false);
                } else if (track.index != playing->index) {
                    // Another tune.
                    snd::se::Play("", "SE_SYS_Menu_SoundGallery_Record_In", snd::Fade(0.0f), 0.0f, 1.0f);
                    snd::se::Play("", "SE_SYS_Menu_SoundGallery_List_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
                    gogo->StopMusicBox(200.0f);
                    winSoundTrackPlay(&track);
                    wp->soundPaused = false;
                    gallery.playPartAnim("Lct_Player", "Unit_Player_Push_Y_ToPause", 4, false, false, false);
                    gallery.playPartAnim("Lct_Player", "Unit_Player_Record_In", 1, true, false, false);
                    gallery.playPartAnim("Lct_Player", "Unit_Player_Record_Type", 6, false, false, false);
                    gallery.setPartAnimFrame("Lct_Player", 6, static_cast<f32>(track.data.recordType));
                    gallery.setPartAnimSpeed("Lct_Player", 6, 0.0f);
                    gallery.setPartAnimSpeed("Lct_Player", 2, 1.0f);
                    u32 old = (playing->index - list.row) + 1;
                    if (old < SOUND_BUTTON_COUNT) {
                        g_WinModel.m_SoundButtons[old].playAnim("Btn_Select_SoundGallery_Icon_Off", 1, false, false, false);
                        g_WinModel.m_SoundButtons[old].playAnim("Btn_Select_SoundGallery_Icon_Stop", 2, false, false, false);
                    }
                    unit.playAnim("Btn_Select_SoundGallery_Icon_On", 1, false, false, false);
                    unit.playAnim("Btn_Select_SoundGallery_Icon_Loop", 2, false, false, false);
                    wp->soundTitleScroll = 0.0f;
                } else {
                    // The same tune: paused or resumed.
                    bool paused = wp->soundPaused;
                    wp->soundPaused = !paused;
                    if (paused) {
                        snd::se::Play("", "SE_SYS_Menu_SoundGallery_List_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
                        gogo->ResumeMusicBox(200.0f);
                        gallery.setPartAnimSpeed("Lct_Player", 2, 1.0f);
                        gallery.playPartAnim("Lct_Player", "Unit_Player_Push_Y_ToPause", 4, false, false, false);
                        unit.playAnim("Btn_Select_SoundGallery_Icon_On", 1, false, false, false);
                        unit.playAnim("Btn_Select_SoundGallery_Icon_Loop", 2, false, false, false);
                    } else {
                        snd::se::Play("", "SE_SYS_Menu_SoundGallery_List_Decide_Stop", snd::Fade(0.0f), 0.0f, 1.0f);
                        gogo->PauseMusicBox(200.0f);
                        gallery.setPartAnimSpeed("Lct_Player", 2, 0.0f);
                        gallery.playPartAnim("Lct_Player", "Unit_Player_Push_Y_ToPlay", 4, false, false, false);
                        unit.playAnim("Btn_Select_SoundGallery_Icon_On", 1, false, false, false);
                        unit.playAnim("Btn_Select_SoundGallery_Icon_Stop", 2, false, false, false);
                    }
                }
                unit.playAnim("Btn_Select_SoundGallery_Push", 0, true, false, false);
                winSoundNewClear(wp);
                return 0;
            }
            wp->soundTrack = nullptr;
            return 0;
        }
        if (settled && (trigger & WIN_KEY_Y)) {
            // Y pauses or resumes the tune playing.
            if (wp->soundTrack != nullptr) {
                u32 button = (wp->soundTrack->index - wp->soundLists[wp->soundChapter].row) + 1;
                bool paused = wp->soundPaused;
                wp->soundPaused = !paused;
                if (!paused) {
                    snd::se::Play("", "SE_SYS_Menu_SoundGallery_Stop", snd::Fade(0.0f), 0.0f, 1.0f);
                    snd::g_GogoS->PauseMusicBox(200.0f);
                    gallery.setPartAnimSpeed("Lct_Player", 2, 0.0f);
                    gallery.playPartAnim("Lct_Player", "Unit_Player_Push_Y_ToPlay", 4, false, false, false);
                    if (button < SOUND_BUTTON_COUNT) {
                        g_WinModel.m_SoundButtons[button].playAnim("Btn_Select_SoundGallery_Icon_On", 1, false, false,
                                                                   false);
                        g_WinModel.m_SoundButtons[button].playAnim("Btn_Select_SoundGallery_Icon_Stop", 2, false, false,
                                                                   false);
                    }
                } else {
                    snd::se::Play("", "SE_SYS_Menu_SoundGallery_Play", snd::Fade(0.0f), 0.0f, 1.0f);
                    snd::g_GogoS->ResumeMusicBox(200.0f);
                    gallery.setPartAnimSpeed("Lct_Player", 2, 1.0f);
                    gallery.playPartAnim("Lct_Player", "Unit_Player_Push_Y_ToPause", 4, false, false, false);
                    if (button < SOUND_BUTTON_COUNT) {
                        g_WinModel.m_SoundButtons[button].playAnim("Btn_Select_SoundGallery_Icon_On", 1, false, false,
                                                                   false);
                        g_WinModel.m_SoundButtons[button].playAnim("Btn_Select_SoundGallery_Icon_Loop", 2, false, false,
                                                                   false);
                    }
                }
            }
        } else if (trigger & WIN_KEY_X) {
            // X changes the play mode.
            winSoundPlayModeChange(wp);
            snd::se::Play("", "SE_SYS_Menu_SoundGallery_Mode", snd::Fade(0.0f), 0.0f, 1.0f);
        } else if (settled && (trigger & WIN_KEY_ZL) && wp->soundTrack != nullptr) {
            gallery.playPartAnim("Lct_Player", "Unit_Player_Push_ZL", 5, true, false, false);
            winSoundTrackChange(wp, -1);
            snd::se::Play("", "SE_SYS_Menu_SoundGallery_Change_L", snd::Fade(0.0f), 0.0f, 1.0f);
            gallery.setPartAnimSpeed("Lct_Player", 2, 1.0f);
            gallery.playPartAnim("Lct_Player", "Unit_Player_Push_Y_ToPause", 4, false, false, false);
            return 0;
        } else if (settled && (trigger & WIN_KEY_ZR) && wp->soundTrack != nullptr) {
            gallery.playPartAnim("Lct_Player", "Unit_Player_Push_ZR", 5, true, false, false);
            winSoundTrackChange(wp, 1);
            snd::se::Play("", "SE_SYS_Menu_SoundGallery_Change_R", snd::Fade(0.0f), 0.0f, 1.0f);
            gallery.setPartAnimSpeed("Lct_Player", 2, 1.0f);
            gallery.playPartAnim("Lct_Player", "Unit_Player_Push_Y_ToPause", 4, false, false, false);
            return 0;
        }
    }
    {
        list.cursor = next;
        if (next != cursor) {
            snd::se::Play("", "SE_SYS_Menu_SoundGallery_List_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
            const WinGalleryList& now = wp->soundLists[chapter];
            winSoundButtonSelect(wp, std::abs(now.top - now.row) < 2 ? (next - now.top) + 1 : -1);
        }
    }
    // The list's row keeps the cursor in the middle five buttons.
    WinGalleryList& now = wp->soundLists[wp->soundChapter];
    s32 row = now.row;
    if (now.cursor > row + 4) {
        row = now.cursor - 4;
    } else if (now.cursor < row) {
        row = now.cursor;
    }
    now.row = row;
    u32 btnIdx = static_cast<u32>((now.cursor - row) + 1);
    Layer* btn = btnIdx < SOUND_BUTTON_COUNT ? &g_WinModel.m_SoundButtons[btnIdx] : nullptr;
    if (btn->m_Model != nullptr && !btn->m_Model->m_Obj->isHidden()) {
        gfx::lct::Locator* finger = btn->findLocator("Lct_C_");
        f32 x = finger != nullptr ? math::Vec3(finger->m_WorldPos).get_x() : 0.0f;
        gfx::lct::Locator* b0 = gallery.findLocator("Lct_Btn_Sound_0");
        f32 y0 = b0 != nullptr ? math::Vec3(b0->m_WorldPos).get_y() : 0.0f;
        gfx::lct::Locator* b1 = gallery.findLocator("Lct_Btn_Sound_1");
        f32 y1 = b1 != nullptr ? math::Vec3(b1->m_WorldPos).get_y() : 0.0f;
        f32 step = y1 - y0;
        f32 y = y0 + (step * static_cast<f32>(btnIdx) - step);
        CursorFingerSet(wp, x, y);
    }
    if (wp->soundTrack != nullptr) {
        // The playing tune's title scrolls by, 2 a frame, round once it has passed.
        UI* title = gallery.findUI("Lct_Player", "Txt_Title");
        if (title != nullptr) {
            f32 width = msg::CalcTextSize(title->m_TextPane.get()->m_Writer.get(), wp->soundTrack->data.title).x;
            f32 scroll = wp->soundTitleScroll + 2.0f;
            wp->soundTitleScroll = scroll <= std::fabs(width) + 400.0f ? scroll : 0.0f;
            gallery.setText("Lct_Player", "Txt_Title", "MainMenuLog_Gallery_Sound_Title_Play", 400.0f - wp->soundTitleScroll,
                            0.0f, wp->soundTrack->data.title, nullptr, nullptr, nullptr);
        }
        // The next tune once the music box has stopped.
        snd::CustomBGM* bgm = snd::g_GogoS->GetBGM();
        if (bgm->m_MusicBox.isValid() && bgm->m_MusicBox.Get<snd::Voice>()->IsActive()) {
            return 0;
        }
        winSoundTrackChange(wp, 1);
    }
    return 0;
}

// 0x7100ab4cb0
void winLogSoundOpen(WinWork* wp) {
    wp->galleryState = 0;
    wp->logState = WIN_LOG_STATE_SOUND;
    winLogPagesHide(wp);
    LogWindowIn();
    GalleryShow();
    // The music badge, equipped, lets the gallery list the arranged tunes.
    s32 musicBadges = pouch::g_PouchData->equipCheckBadge("ITEM_BADGE_MUSIC_CHANGE");
    wp->soundArranged = musicBadges > 0;
    Layer& gallery = g_WinModel.m_LogGallery;
    gallery.playAnim(musicBadges > 0 ? "MainMenu_Log_Gallery_Type_Sound_Change" : "MainMenu_Log_Gallery_Type_Sound_Default",
                     0, false, false, false);
    // The badge's icon on the gallery.
    g_Manager->setIconTexture(gallery.m_Model->m_Obj->getG3dModel(), "Cmn_Dummy_AM", MusicBadgeTexture());
    gallery.playAnim("MainMenu_Log_Gallery_Sound_Out", 1, false, false, false);
    gallery.setAnimEnd(1);
    gallery.playPartAnim("Lct_Scroll_Sound", "Scroll_L_Type_Log", 0, false, false, false);
    u32 chapter = wp->soundChapter;
    ChapterButtonsShow<s64, u32>(wp, chapter, true);
    ChapterExplainSet(wp, chapter, true);
}

// 0x7100ab5360
void winSoundGalleryScroll(WinWork* wp) {
    Layer& gallery = g_WinModel.m_LogGallery;
    gfx::lct::Locator* lct = gallery.findLocator("Lct_Btn_Sound_0");
    const nn::util::Vector3f& pos0 = lct != nullptr ? lct->m_WorldPos : nn::util::Vector3f::ConstantZero;
    f32 firstY = pos0.GetY();
    lct = gallery.findLocator("Lct_Btn_Sound_1");
    const nn::util::Vector3f& pos1 = lct != nullptr ? lct->m_WorldPos : nn::util::Vector3f::ConstantZero;
    f32 secondY = pos1.GetY();
    f32 rowGap = std::fabs(secondY - firstY);
    if (rowGap < 1.0f) {
        return;
    }
    f32 rowHeight = secondY - firstY;
    WinGalleryList& list = wp->soundLists[wp->soundChapter];
    s32 row = list.row;
    f32 scroll = list.scroll;
    // Read here with the row (as winArtGalleryScroll does): the load sinks into the scroll block but keeps
    // the list's address from above, where a read in that block recomputes it.
    s32 cursor = list.cursor;
    f32 target = rowHeight * row;
    f32 step = (target - scroll) * 0.25f;
    f32 next = std::fabs(step) > 1.0f ? scroll + step : target;
    f32 wrapped = std::fabs(next);
    while (wrapped > rowGap) {
        wrapped -= rowGap;
    }
    // The limit before the offset: it then takes its register while the shift is live, and the step back
    // reuses the shift's register (which keeps it after the offset's subtraction).
    f32 shift = next < 0.0f ? -wrapped : wrapped;
    f32 margin = rowHeight * 0.5f + 5.0f;
    f32 base = firstY - rowHeight;
    f32 limit = base - margin;
    f32 offset = base - shift;
    f32 back = rowHeight > 0.0f ? -rowHeight : rowHeight;
    while (offset >= limit) {
        offset += back;
    }
    s32 prevTop = static_cast<s32>((rowHeight + (scroll - margin)) / rowHeight);
    s32 top = static_cast<s32>((rowHeight + (next - margin)) / rowHeight);
    if (prevTop != top) {
        winSoundButtonsUpdate(wp, top);
        // Read before the part lookup, which main inlines after this load.
        s32 count = wp->galleryCount;
        winScrollBar(gallery.findPartModel("Lct_Scroll_Sound"), row, count, 5, "Scroll_L");
        if (std::abs(top - row) < 2) {
            winSoundButtonSelect(wp, (cursor - top) + 1);
        }
    }
    f32 y = (offset - base) - rowHeight;
    for (s32 i = 0; i < SOUND_BUTTON_COUNT; i++) {
        Layer& button = g_WinModel.m_SoundButtons[i];
        if (!button.m_Parts.empty()) {
            gallery.attach("Lct_Btn_Sound_0", &button, math::Vec3(0.0f, rowHeight * i + y, 0.0f));
        }
    }
    WinGalleryList& done = wp->soundLists[wp->soundChapter];
    done.scroll = next;
    done.top = top;
    done.settled = std::fabs(next - target) < 42.0f;
}

}  // namespace hud
}  // namespace ui
