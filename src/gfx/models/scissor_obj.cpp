// gfx::models::ScissorObj.

#include "gfx/models/scissor_obj.h"

#include <new>
#include "gfx/command_buffer.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"

namespace gfx {
namespace models {

static_assert(offsetof(ScissorObj, m_State) == 0x5e0, "");
static_assert(offsetof(ScissorObj, m_Scissor) == 0x628, "");

// 0x71009609cc
ScissorObj::ScissorObj(Manager* manager, SceneObj* scene, const InitArg& arg)
    : ModelObj(*manager, scene, reinterpret_cast<const ModelObj::InitArg&>(arg)) {
    u8* memory = m_StateMemory;
    // FAKE: m_State is built here in the body (it is in an anonymous union, so not by the member
    // initialisers), after the address of its memory is taken: main computes that address before the
    // state's constructor call and keeps it in x22 across it.
    new (&m_State) nn::gfx::ViewportScissorState;
    m_Scissor[0] = arg.m_Scissor[0];
    m_Scissor[1] = arg.m_Scissor[1];
    m_Scissor[2] = arg.m_Scissor[2];
    m_Scissor[3] = arg.m_Scissor[3];
    // TODO: main constructs and destroys a second, unused state on the stack here.
    nn::gfx::ViewportScissorState unused;
    f32 width = m_Scene->getWidth();
    f32 height = m_Scene->getHeight();
    f32 scaleX = width / 1920.0f;
    f32 scaleY = height / 1080.0f;
    f32 viewWidth = scaleX * 1920.0f;
    f32 viewHeight = scaleY * 1080.0f;
    nn::gfx::ViewportStateInfo viewport = {};
    viewport.SetDefault();
    viewport.SetOriginX(0.0f);
    viewport.SetOriginY(0.0f);
    viewport.SetWidth(viewWidth);
    viewport.SetHeight(viewHeight);
    nn::gfx::ScissorStateInfo scissor = {};
    scissor.SetDefault();
    scissor.SetOriginX(static_cast<s32>(scaleX * static_cast<f32>(m_Scissor[0])));
    scissor.SetOriginY(static_cast<s32>(scaleY * static_cast<f32>(m_Scissor[1])));
    scissor.SetWidth(static_cast<s32>(scaleX * static_cast<f32>(m_Scissor[2])));
    scissor.SetHeight(static_cast<s32>(scaleY * static_cast<f32>(m_Scissor[3])));
    nn::gfx::ViewportScissorStateInfo info = {};
    info.SetDefault();
    info.SetScissorEnabled(arg.m_Enable);
    info.SetViewportStateInfoArray(&viewport, 1);
    info.SetScissorStateInfoArray(&scissor, 1);
    nn::gfx::Device* device = &m_Manager->m_Device;
    size_t size = nn::gfx::ViewportScissorState::GetRequiredMemorySize(info);
    m_State.SetMemory(memory, size);
    m_State.Initialize(device, info);
}

// 0x7100960d28
ScissorObj::~ScissorObj() {
    m_State.Finalize(&m_Manager->m_Device);
    // m_State is in an anonymous union (see the constructor), so its destructor is called here.
    m_State.~TViewportScissorState();
}

// Has nothing to update.
// 0x7100960ea8
void ScissorObj::calc() {}

// 0x7100960eb0
void ScissorObj::draw(CommandBuffer& buffer) {
    f32 width = m_Scene->getWidth();
    f32 height = m_Scene->getHeight();
    f32 scaleX = width / 1920.0f;
    f32 scaleY = height / 1080.0f;
    f32 viewWidth = scaleX * 1920.0f;
    f32 viewHeight = scaleY * 1080.0f;
    nn::gfx::ViewportScissorState::Data* data = m_State.ToData();
    data->viewport[0] = 0.0f;
    data->viewport[1] = 0.0f;
    data->viewport[2] = viewWidth;
    data->viewport[3] = viewHeight;
    data->scissor[0] = static_cast<s32>(scaleX * static_cast<f32>(m_Scissor[0]));
    data->scissor[1] = static_cast<s32>(scaleY * static_cast<f32>(m_Scissor[1]));
    data->scissor[2] = static_cast<s32>(scaleX * static_cast<f32>(m_Scissor[2]));
    data->scissor[3] = static_cast<s32>(scaleY * static_cast<f32>(m_Scissor[3]));
    buffer.current().SetViewportScissorState(reinterpret_cast<nn::gfx::ViewportScissorState*>(
        reinterpret_cast<u8*>(m_Scissor) - (offsetof(ScissorObj, m_Scissor) - offsetof(ScissorObj, m_State))));
}

}  // namespace models
}  // namespace gfx
