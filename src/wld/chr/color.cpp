// wld::chr::color: the badge colours of Mario's paper model.

#include "wld/chr/color.h"

#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <string_view>

#include "fs/manager.h"
#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ResFile.h"
#include "nn/gfx/gfx_Texture.h"
#include "pouch/pouch.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"

namespace wld {
namespace chr {
namespace color {

// 0x710095c500
void SetBadgeColor(ChrHandle handle) {
    if (pouch::g_PouchData->isLWEmblemEquipped()) {
        SetBadgeColor(handle, COLOR_LW);
    } else if (pouch::g_PouchData->equipCheckBadge("ITEM_BADGE_SUPER_EMBLEM_L") > 0) {
        SetBadgeColor(handle, COLOR_L);
    } else if (pouch::g_PouchData->equipCheckBadge("ITEM_BADGE_SUPER_EMBLEM_W") > 0) {
        SetBadgeColor(handle, COLOR_W);
    } else {
        SetBadgeColor(handle, COLOR_NONE);
    }
}

// 0x710095c710
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void SetBadgeColor(ChrHandle handle, Color color) {
    Chr* chr = handle.get();
    Chr* target;
    if (chr == nullptr) {
        goto done;
    }
    // 0x710095ca5c
    chr->notifyEvent([color](ModelCtrl& loads) {
        // FIXME: ModelCtrl is not mapped; m_Set and m_Model are the names of its FIXME (0x0, 0x90).
        base::Model* model = loads.m_Model.get();
        s32 count = model->m_Objs.size();
        for (s32 i = 0; i < count; i++) {
            std::string_view name = model->m_Objs[i]->obj->m_G3dFile->GetName();
            if (name.size() <= 2 || (name.compare(0, 3, "MAR") != 0 && name != "Shadowhide_MAR")) {
                continue;
            }
            if (color == COLOR_LW) {
                RequestMarioTexture(loads, i, "MAR.WL");
            } else if (color == COLOR_L) {
                RequestMarioTexture(loads, i, "MAR.L");
            } else if (color == COLOR_W) {
                RequestMarioTexture(loads, i, "MAR.W");
            } else {
                loads.resetTexture(i);
            }
        }
        loads.m_Set->applyTextures(loads.m_Model.get());
    });
    target = handle.get();
    target->changeAnime(target->m_ModelLoads.m_AnimeNames[0].c_str(), 0.0f, 0, true, true);
    // FAKE: the early-out jumps past `message` (docs/FAKES.md): clang 13 gives a local that a goto
    // bypasses no lifetime markers, so StackColoring keeps it apart from the std::function's slot
    // (main's frame 0x70, the event at sp) while `event` still shares that slot.
    ChrEvent message;
    {
        OnSetBadgeColor event;
        Chr* receiver = handle.get();
        message.data = &event;
        message.type = &typeid(OnSetBadgeColor);
        receiver->onEvent(message);
    }
done:
    return;
}

// 0x710095c850
Color GetBadgeColor() {
    if (pouch::g_PouchData->isLWEmblemEquipped()) {
        return COLOR_LW;
    }
    if (pouch::g_PouchData->equipCheckBadge("ITEM_BADGE_SUPER_EMBLEM_L") > 0) {
        return COLOR_L;
    }
    return pouch::g_PouchData->equipCheckBadge("ITEM_BADGE_SUPER_EMBLEM_W") > 0 ? COLOR_W : COLOR_NONE;
}

namespace {

// The texture `name` of the model's own texture files, else of the texture archive embedded in
// its g3d file as "<file name>.bntx"; an empty reference when neither has it.
nn::g3d::TextureRef FindGoldTexture(gfx::models::DefaultObj* obj, const char* name) {
    nn::g3d::TextureRef ref = {nullptr, nn::gfx::DescriptorSlot()};
    // FIXME: main also tests the two words after m_TextureFiles (0x720, 0x728).
    if (obj->m_TextureFiles[0] != nullptr || obj->m_TextureFiles[1] != nullptr) {
        ref = obj->findTexture(name);
        if (ref.pTextureView != nullptr && ref.descriptorSlot.IsValid()) {
            return ref;
        }
    }
    nn::g3d::ResFile* file = obj->m_G3dFile;
    char archive[0x40];
    std::snprintf(archive, sizeof(archive), "%s.bntx", file->GetName());
    s32 extIdx = file->GetExternalFileDic() != nullptr ? file->GetExternalFileDic()->FindIndex(archive) : -1;
    if (extIdx < 0) {
        return ref;
    }
    nn::g3d::ResFile::ExternalFile* external = file->GetExternalFile(extIdx);
    if (external == nullptr) {
        return ref;
    }
    nn::gfx::ResTextureFile* textures = nn::gfx::ResTextureFile::ResCast(external->data);
    s32 index = textures->GetTextureDic()->FindIndex(name);
    if (index >= 0) {
        nn::gfx::ResTexture* texture = textures->GetResTexture(index);
        ref.pTextureView = texture->GetTextureView();
        ref.descriptorSlot = texture->GetUserDescriptorSlot();
    }
    return ref;
}

}  // namespace

// Gives the paper model's plane, ship and transform objects the "_gold" textures while the gold
// emblem badge is equipped. Only inlined copies exist (the state that starts the ship mode).
void SetGoldTexture(ChrHandle handle) {
    Chr* chr = handle.get();
    if (chr == nullptr) {
        return;
    }
    // FIXME: the function's $_0 is not identified.
    // 0x710095cd98
    chr->notifyEvent([](ModelCtrl& loads) {
        base::Model* model = loads.m_Model.get();
        s32 count = model->m_Objs.size();
        for (s32 i = 0; i < count; i++) {
            gfx::models::DefaultObj* obj = model->m_Objs[i]->obj;
            const char* name = obj->m_G3dFile->GetName();
            std::string_view nameView(name);
            if (nameView.substr(0, 13) != "MAR_Transform" && nameView.substr(0, 9) != "MAR_Plane" &&
                nameView != "MAR_Ship") {
                continue;
            }
            nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(obj->getG3dModel());
            s32 materialCount = g3d->GetMaterialCount();
            for (s32 m = 0; m < materialCount; m++) {
                nn::g3d::MaterialObj* material = g3d->GetMaterial(m);
                s32 textureCount = material->GetResource()->GetTextureCount();
                for (s32 t = 0; t < textureCount; t++) {
                    std::string texture = material->GetResource()->GetTextureName(t);
                    if (pouch::g_PouchData->equipCheckBadge("ITEM_BADGE_SUPER_EMBLEM_GOLD") > 0) {
                        texture.append("_gold");
                    }
                    nn::g3d::TextureRef ref = FindGoldTexture(obj, texture.c_str());
                    if (ref.pTextureView != nullptr && ref.descriptorSlot.IsValid()) {
                        material->SetTexture(t, ref);
                    }
                }
            }
        }
    });
}

}  // namespace color
}  // namespace chr
}  // namespace wld
