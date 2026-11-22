#pragma once

// gfx::DarknessFilter (RTTI: `gfx::DarknessFilter : gfx::ScreenSpaceObj, private
// gfx::UtilMixin`): darkens the screen around a point for the darkness events, masking the shapes
// gfx::DarknessEventComponent marks. Only the states, samplers and mask passes are mapped; the
// parameters and the rest are not yet. Member names are invented (NAME_PROVENANCE.md).

#include <array>
#include <memory>
#include <vector>

#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace fs {
class File;
}

namespace gfx {

class SceneObj;

class DarknessFilter : public ScreenSpaceObj, private UtilMixin {
public:
    // The filter's settings; the constructor fills two copies, the requested and the applied ones.
    // Only the switches the decompiled code reads are mapped.
    struct Params {
        u8 pad_00[0x04];
        bool m_IsEnabled;             // 0x04 (provisional name)
        bool m_MasksNearReceivers;    // 0x05: the near filter receivers get stencil mask 2
        u8 pad_06[0x184 - 0x06];
    };

    // A file the filter loads and what was read from it (0x28 bytes; the contents' type is not
    // traced).
    struct LoadedFile {
        fs::File* m_File = nullptr;  // 0x00: released by destroy
        bool m_IsSetUp = false;      // 0x08 (provisional name)
        std::vector<u8> m_Contents;  // 0x10
    };

    explicit DarknessFilter(Manager& manager);  // 0x71003b1884
    ~DarknessFilter() override;                 // 0x71003b27fc

    bool destroy() override;                            // 0x71003b5be8
    void calc() override;                               // 0x71003b2e08
    void draw(CommandBuffer& buffer) override;          // 0x71003b4324
    bool onEvent(s32 event, const void* arg) override;  // 0x71003b5cc8
    void exchangeParams(ParamArchive& archive) override;  // 0x71003b5d48

    // Writes the stencil mask of the marked shapes (inlined into draw).
    void _writeStencilMask(CommandBuffer& buffer);
    // Draws the darkness models (inlined into draw).
    void _drawDarknessModel(CommandBuffer& buffer);

    Params m_Params;                                     // 0x630
    u8 pad_7b4[0x808 - 0x7b4];
    std::array<std::shared_ptr<Shader>, 10> m_Shaders;   // 0x808: "darkness" with "mode" 0 to 9
    nn::gfx::DepthStencilState m_ForceFarMask;           // 0x8a8: writes 1 where the far shapes are
    nn::gfx::DepthStencilState m_ForceFarTest;           // 0x8c4: passes where the stencil is not 1
    nn::gfx::DepthStencilState m_ForceFarClear;          // 0x8e0: clears the 1s
    nn::gfx::DepthStencilState m_NearReceiverMask;       // 0x8fc: writes 2 where the receivers are
    nn::gfx::DepthStencilState m_NearReceiverClear;      // 0x918: clears the 2s
    u8 pad_934[0x938 - 0x934];
    UniformBuffer m_ParamBuffer;                         // 0x938
    UniformBuffer m_ModelBuffer;                         // 0x9d8
    util::Sampler m_LinearSampler;                       // 0xa78
    util::Sampler m_ClampSampler;                        // 0xaf8: clamped vertically
    SceneObj* m_Scene = nullptr;                         // 0xb78: whose elements are masked
    void* pad_b80 = nullptr;                             // 0xb80
    ColorBuffer* m_LdrBuffer = nullptr;                  // 0xb88: "full_r8g8b8a8"
    ColorBuffer* m_R10G10B10A2Buffer = nullptr;          // 0xb90: "full_r10g10b10a2"
    nn::gfx::DepthStencilState m_DepthTest;              // 0xb98: tests, does not write
    nn::gfx::DepthStencilState m_NoDepth;                // 0xbb4
    nn::gfx::BlendState m_Blend;                         // 0xbd0: blend mode 10
    u8 pad_bf8[0xc00 - 0xbf8];
    Params m_Applied;                                    // 0xc00
    u8 pad_d84[0xe48 - 0xd84];
    std::unique_ptr<LoadedFile> m_LoadedFile;            // 0xe48
    u8 pad_e50[0x1068 - 0xe50];
};

}  // namespace gfx
