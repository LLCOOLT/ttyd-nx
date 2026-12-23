#pragma once

// gfx::FinalObj (RTTI name): the last screen pass, which copies the finished scene into the
// display's colour target with the "final" shader. Member names are invented
// (NAME_PROVENANCE.md).

#include <memory>

#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "nn/gfx/gfx_Sampler.h"
#include "types.h"

namespace gfx {

class FinalObj : public ScreenSpaceObj {
public:
    explicit FinalObj(Manager& manager);  // 0x7100358a58
    ~FinalObj() override;                 // 0x7100358b8c

    void calc() override;                                 // 0x7100358cac: empty
    void draw(CommandBuffer& buffer) override;            // 0x7100358cb0
    bool onEvent(s32 event, const void* arg) override;    // 0x7100358efc: handles none

    u8 pad_614[0x618 - 0x614];
    std::shared_ptr<Shader> m_Shader;       // 0x618: "final"/"final"
    nn::gfx::Sampler m_Sampler;             // 0x628
    nn::gfx::DescriptorSlot m_SamplerSlot;  // 0x6a0
};
static_assert(sizeof(FinalObj) == 0x6b0, "FinalObj layout");
static_assert(offsetof(FinalObj, m_Shader) == 0x618, "FinalObj layout");
static_assert(offsetof(FinalObj, m_SamplerSlot) == 0x6a0, "FinalObj layout");

}  // namespace gfx
