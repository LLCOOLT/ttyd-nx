#pragma once

// gfx::MonitorScene (RTTI: derived from gfx::SceneObj): a scene drawn at 1280x720 into a texture of its own,
// which the scene m_SourceScene's models then show in place of their albedo (their ReplaceAlbedoComponent).
// Method names with an underscore and `update` come from the lambdas' RTTI; member names are invented.

#include "gfx/scene_obj.h"
#include "gfx/uniform_buffer.h"
#include "types.h"

namespace gfx {

class MonitorScene : public SceneObj {
public:
    /** Inlined into wld::GfxObj::initialize ("monitorScene"). */
    explicit MonitorScene(Manager& manager) : SceneObj(manager) { m_UpdateMode = UPDATE_MODE_NONE; }
    ~MonitorScene() override;

    /** Finalizes the texture, then the scene; false. */
    bool destroy() override;
    /** update(). */
    void calc() override;
    /** Empty. */
    void prepareDraw() override;
    /** Draws the scene's elements into m_Target. */
    void draw(CommandBuffer& buffer) override;
    /** The monitor's fixed size. */
    f32 getWidth() const override;
    f32 getHeight() const override;

    /**
     * Updates the scene's objects and models on the worker pool, gives the element managers the camera's view
     * and binds m_Target to m_SourceScene's models.
     */
    void update();
    /** Creates m_Target. */
    void _setupResource();

    util::TextureSet m_Target;         // 0x6e8
    SceneObj* m_SourceScene = nullptr;  // 0x780: whose models show m_Target
    bool m_Enable = false;             // 0x788: m_Target exists
};
static_assert(sizeof(MonitorScene) == 0x790, "MonitorScene layout");
static_assert(offsetof(MonitorScene, m_Target) == 0x6e8, "MonitorScene layout");
static_assert(offsetof(MonitorScene, m_Enable) == 0x788, "MonitorScene layout");

}  // namespace gfx
