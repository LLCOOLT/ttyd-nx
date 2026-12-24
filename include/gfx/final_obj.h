#pragma once

// gfx::FinalObj: the last screen pass, which copies the finished scene into the
// display's colour target with the "final" shader. Member names are invented.

#include <memory>

#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "nn/gfx/gfx_Sampler.h"
#include "types.h"

namespace gfx {

/** Copies the finished picture into the display's colour target. */
class FinalObj : public ScreenSpaceObj {
public:
    explicit FinalObj(Manager& manager);
    ~FinalObj() override;

    void calc() override;  // empty
    void draw(CommandBuffer& buffer) override;
    bool onEvent(s32 event, const void* arg) override;  // handles none

    u8 pad_614[0x618 - 0x614];
    std::shared_ptr<Shader> m_Shader;       // 0x618: "final"/"final"
    nn::gfx::Sampler m_Sampler;             // 0x628
    nn::gfx::DescriptorSlot m_SamplerSlot;  // 0x6a0
};
static_assert(sizeof(FinalObj) == 0x6b0, "FinalObj layout");
static_assert(offsetof(FinalObj, m_Shader) == 0x618, "FinalObj layout");
static_assert(offsetof(FinalObj, m_SamplerSlot) == 0x6a0, "FinalObj layout");

}  // namespace gfx
