// wld::chr::color: the badge colours of Mario's paper model.

#include "wld/chr/color.h"

#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <string_view>

#include "fake.h"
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
    target->changeAnime(target->m_ModelLoads.m_AnimeNames[0].c_str(), 0, 0.0f, true, true);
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

// Whether the lookup found the texture.
bool IsValid(const nn::g3d::TextureRef& ref) {
    return ref.pTextureView != nullptr && ref.descriptorSlot.IsValid();
}

// Whether `name` starts with `prefix`.
bool StartsWith(std::string_view name, std::string_view prefix) {
    return name.size() >= prefix.size() && name.compare(0, prefix.size(), prefix) == 0;
}

}  // namespace

// Gives the paper model's plane, ship and transform objects the "_gold" textures while the gold
// emblem badge is equipped. Only inlined copies exist (the state that starts the ship mode).
void SetGoldTexture(ChrHandle handle) {
    Chr* chr = handle.get();
    if (chr == nullptr) {
        return;
    }
    // 0x710095cd98
    chr->notifyEvent([](ModelCtrl& loads) {
        // FAKE: `loads` escapes (docs/FAKES.md), so ArgumentPromotion does not turn the handle's
        // fields into values loaded at the call; main loads them in the lookup's order.
        FAKE_USE_VOLATILE(&loads);
        base::Model* model = loads.m_Model.operator->();
        s32 count = model->m_Objs.size();
        for (s32 i = 0; i < count; i++) {
            gfx::models::DefaultObj* obj = model->m_Objs[i]->obj;
            nn::g3d::ResFile* file = obj->m_G3dFile;
            const char* name = file->GetName();
            std::string_view nameView(name);
            if (!StartsWith(nameView, "MAR_Transform") && !StartsWith(nameView, "MAR_Plane") &&
                !StartsWith(nameView, "MAR_Ship")) {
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
                    // The texture of the model's own texture files, else of the texture archive
                    // embedded in its g3d file as "<file name>.bntx".
                    nn::g3d::TextureRef ref = {nullptr, nn::gfx::DescriptorSlot()};
                    if (obj->m_TextureFiles[0] != nullptr || obj->m_TextureFiles[1] != nullptr ||
                        obj->m_TextureFiles[2] != nullptr || obj->m_TextureFiles[3] != nullptr) {
                        ref = obj->findTexture(texture.c_str());
                    }
                    if (!IsValid(ref)) {
                        char archive[0x40];
                        std::snprintf(archive, sizeof(archive), "%s.bntx", file->GetName());
                        const nn::g3d::ResDic* externalDic = file->GetExternalFileDic();
                        if (externalDic != nullptr) {
                            s32 extIdx = externalDic->FindIndex(archive);
                            if (extIdx != -1) {
                                nn::g3d::ResFile::ExternalFile* external = file->GetExternalFile(extIdx);
                                if (external != nullptr) {
                                    nn::gfx::ResTextureFile* textures =
                                        nn::gfx::ResTextureFile::ResCast(external->data);
                                    s32 index = textures->GetTextureDic()->FindIndex(texture.c_str());
                                    if (index != -1) {
                                        nn::gfx::ResTexture* res = textures->GetResTexture(index);
                                        ref.pTextureView = res->GetTextureView();
                                        ref.descriptorSlot = res->GetUserDescriptorSlot();
                                    }
                                }
                            }
                        }
                    }
                    if (IsValid(ref)) {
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
