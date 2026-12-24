#pragma once

// The animations a gfx::models::DefaultObj plays; deleted with the model. The game does not show the set's
// name.

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "math/vector.h"
#include "sys/time/manager.h"

#include "nn/g3d/g3d_AnimObj.h"
#include "types.h"

namespace fs {
class File;
class LightResFile;
class ResFile;
}  // namespace fs
namespace nn {
namespace g3d {
class CameraAnimObj;
class FogAnimObj;
class LightAnimObj;
class ModelObj;
class ResFile;
class ResSceneAnim;
}  // namespace g3d
}  // namespace nn

namespace gfx {

struct LightInfo;

namespace models {
class DefaultObj;
}
namespace anim {
class SkeletalBlend;
}

struct ModelAnimSet;

namespace anim {

/** One animation bound to a model (gfx::anim::Anim; 0x310 bytes, owned by its ModelAnimSet). */
class Anim {
public:
    /** What ModelAnimSet::play creates an animation from. */
    struct CreateArg {
        ModelAnimSet* m_Owner;        // 0x00
        models::DefaultObj* m_Model;  // 0x08
        void* m_ModelObj;             // 0x10: the model's nn::g3d::ModelObj
        nn::g3d::ResFile* m_ResFile;  // 0x18
        const char* m_Name;           // 0x20
        // The animations of the file it plays, one of each kind (AnimTableEntry::m_Indices), -1 for none.
        s32 m_SkeletalIndex;          // 0x28
        s32 m_BoneVisibilityIndex;    // 0x2c
        s32 m_MaterialIndex;          // 0x30
        s32 m_ShapeIndex;             // 0x34
        s32 m_SceneIndex;             // 0x38
    };

    /** Binds the animation `arg.m_Name` of the resource file to the model. */
    explicit Anim(const CreateArg& arg);
    virtual ~Anim();
    /** Evaluates the bound non-skeletal animations. */
    void calc();

    /**
     * Whether the animation has nothing left to play: no frame control, or it ended. The HUD's layers test it
     * (the end of ui::Layer's part test).
     */
    bool isEnd() const { return m_FrameCtrl == nullptr || m_IsEnded; }

    /** Puts the animation at `frame`, as its play policy places it. */
    void setFrame(f32 frame) {
        AnimFrameCtrl* ctrl = m_FrameCtrl;
        ctrl->m_Frame = ctrl->m_PlayPolicy(frame, ctrl->m_StartFrame, ctrl->m_EndFrame, ctrl->m_UserData);
        m_IsEnded = false;
        m_IsLooped = false;
    }

    /** Applies the bone visibility, shape and visibility animations that have a resource to m_ModelObj. */
    void applyModelAnims() {
        /**
         * Slot 7 of the animation's function table is called indirectly (a member's own virtual call would be
         * resolved at compile time).
         */
        struct Caller {
            static void ApplyTo(nn::g3d::ModelAnimObj& anim, nn::g3d::ModelObj* model) {
                reinterpret_cast<void (*)(nn::g3d::ModelAnimObj*, nn::g3d::ModelObj*)>(
                    (*reinterpret_cast<void***>(&anim))[7])(&anim, model);
            }
        };
        if (m_BoneVisibilityAnim.HasResource()) {
            Caller::ApplyTo(m_BoneVisibilityAnim, m_ModelObj);
        }
        if (m_MaterialAnim.HasResource()) {
            Caller::ApplyTo(m_MaterialAnim, m_ModelObj);
        }
        if (m_ShapeAnim.HasResource()) {
            Caller::ApplyTo(m_ShapeAnim, m_ModelObj);
        }
    }

    /** Takes the animation off its model before it is deleted. */
    void unbind();
    /** Undoes the bone visibility animation on the model. */
    void unbindVisibleBones();

    ModelAnimSet* m_Owner;          // 0x08
    models::DefaultObj* m_Model;    // 0x10
    nn::g3d::ModelObj* m_ModelObj;  // 0x18: the model the animations are bound to
    nn::g3d::ResFile* m_ResFile;    // 0x20
    char m_Name[0x40];  // 0x28: the animation's name (its length is not known)
    char m_Kinds[0x20];  // 0x68: the kinds it plays, as text ("sk vb ma sh sc ")
    nn::g3d::SkeletalAnimObj m_SkeletalAnim;  // 0x88
    // undoes the bone visibility one.
    nn::g3d::BoneVisibilityAnimObj m_BoneVisibilityAnim;  // 0x118
    nn::g3d::MaterialAnimObj m_MaterialAnim;              // 0x198
    nn::g3d::ShapeAnimObj m_ShapeAnim;                    // 0x238
    // The cameras, lights and fogs of the scene animation, m_*Count of each (arrays allocated with a
    // count cookie).
    nn::g3d::CameraAnimObj* m_CameraAnims;      // 0x2c0
    nn::g3d::LightAnimObj* m_LightAnims;        // 0x2c8
    nn::g3d::FogAnimObj* m_FogAnims;            // 0x2d0
    const nn::g3d::ResSceneAnim* m_pSceneAnim;  // 0x2d8
    s32 m_CameraAnimCount;                      // 0x2e0
    s32 m_LightAnimCount;                       // 0x2e4
    s32 m_FogAnimCount;                         // 0x2e8
    u8 pad_2ec[0x2f0 - 0x2ec];
    AnimFrameCtrl* m_FrameCtrl;  // 0x2f0
    f32 m_Speed;  // 0x2f8
    u8 pad_2fc[0x300 - 0x2fc];
    bool m_IsPaused;  // 0x300
    // Cleared when the frame is set by hand.
    bool m_IsEnded;     // 0x301
    bool m_IsLooped;    // 0x302
    u8 pad_303;
    // Counts the frames since it was bound, up to 2.
    s32 m_BoundFrames;  // 0x304
    // Its entry in the animation table's collect boxes, or -1.
    s32 m_CollectBoxIndex;  // 0x308
    u8 pad_30c[0x310 - 0x30c];
};
static_assert(sizeof(Anim) == 0x310, "Anim layout");
static_assert(offsetof(Anim, m_MaterialAnim) == 0x198, "Anim layout");
static_assert(offsetof(Anim, m_FogAnimCount) == 0x2e8, "Anim layout");
static_assert(offsetof(Anim, m_CollectBoxIndex) == 0x308, "Anim layout");
static_assert(sizeof(Anim::CreateArg) == 0x40, "Anim::CreateArg layout");
static_assert(offsetof(Anim::CreateArg, m_SkeletalIndex) == 0x28, "Anim::CreateArg layout");
static_assert(offsetof(Anim::CreateArg, m_SceneIndex) == 0x38, "Anim::CreateArg layout");

}  // namespace anim

typedef anim::Anim ModelAnim;

/** One collect box of an animation (0x1c bytes): whether it is used and its two corners. */
struct AnimCollectBox {
    bool m_IsValid;  // 0x00
    f32 m_Min[3];    // 0x04
    f32 m_Max[3];    // 0x10
};
static_assert(sizeof(AnimCollectBox) == 0x1c, "AnimCollectBox layout");
static_assert(offsetof(AnimCollectBox, m_Max) == 0x10, "AnimCollectBox layout");

/** The collect boxes of one animation in the animation table (0x20 bytes). */
struct AnimCollectBoxes {
    s32 m_AnimIndex;  // 0x00: of the skeletal animation whose user data held them
    std::vector<AnimCollectBox> m_Boxes;  // 0x08
};
static_assert(sizeof(AnimCollectBoxes) == 0x20, "AnimCollectBoxes layout");
static_assert(offsetof(AnimCollectBoxes, m_Boxes) == 0x8, "AnimCollectBoxes layout");

/** What the animation table holds about one name: the animation of each kind that has it. */
struct AnimTableEntry {
    /** The animation kinds of AnimTable::addAnim, the bits of m_Kinds. */
    enum Kind {
        KIND_SKELETAL = 0,
        KIND_BONE_VISIBILITY = 1,
        KIND_MATERIAL = 2,
        KIND_SHAPE = 3,
        KIND_SCENE = 4,
        KIND_COUNT = 5,
    };

    AnimTableEntry() : m_Kinds(0), m_Hash(0) {
        for (s32 i = 0; i < KIND_COUNT; i++) {
            m_Indices[i] = -1;
        }
    }

    std::string m_Name;      // 0x00: up to the first '.'
    std::string m_Extra;     // 0x18: left empty by addAnim
    u32 m_Kinds;             // 0x30: 1 << Kind for each kind the name has
    u32 m_Hash;              // 0x34: CalcNameHash of m_Name
    // The index of each kind's animation in the resource, -1 for a kind the name does not have.
    s32 m_Indices[KIND_COUNT];  // 0x38
    // 0x4c: tail padding (sizeof 0x50); not a member, so moves copy only the data.
};
static_assert(sizeof(AnimTableEntry) == 0x50, "AnimTableEntry layout");
static_assert(offsetof(AnimTableEntry, m_Indices) == 0x38, "AnimTableEntry layout");

/** The animation table of a model resource (0x70 bytes; a model group shares one). */
struct AnimTable {
    /**
     * Lists the animations of `res` (of `file`'s data when null) by name and reads the collect boxes of the
     * skeletal ones.
     */
    AnimTable(fs::ResFile* file, nn::g3d::ResFile* res);
    /** An empty table of `file`. */
    explicit AnimTable(fs::ResFile* file);
    ~AnimTable();
    /** Adds animation `index` of kind `kind` (AnimTableEntry::Kind) under `name` up to its first '.'. */
    void addAnim(const char* name, u64 kind, s32 index);

    fs::ResFile* m_File;                         // 0x00
    std::vector<AnimTableEntry> m_AnimEntries;   // 0x08
    u8 pad_20[0x28 - 0x20];
    s32 m_AnimCount;                             // 0x28: of every kind in the file
    s32 m_EntryCount;                            // 0x2c: of distinct names
    // The entries by the hash of the animation name.
    std::unordered_map<u32, AnimTableEntry*> m_Entries;  // 0x30
    std::vector<AnimCollectBoxes> m_CollectBoxes;        // 0x58
};
static_assert(sizeof(AnimTable) == 0x70, "AnimTable layout");
static_assert(offsetof(AnimTable, m_CollectBoxes) == 0x58, "AnimTable layout");

/** A callback that follows one channel of animation (0x40 bytes). */
struct AnimChannelCallback {
    std::function<void(AnimChannelCallback&)> m_Func;  // 0x00
    s32 m_Frame;    // 0x30
    s32 m_Channel;  // 0x34: -1 until a channel plays
    u8 pad_38[0x40 - 0x38];
};
static_assert(sizeof(AnimChannelCallback) == 0x40, "AnimChannelCallback layout");
static_assert(offsetof(AnimChannelCallback, m_Channel) == 0x34, "AnimChannelCallback layout");

/** The animations of a model object (gfx::ModelAnimSet). */
struct ModelAnimSet {
    /** What a model creates its animation set from. */
    struct CreateArg {
        models::DefaultObj* m_Model;     // 0x00
        nn::g3d::ResFile* m_ResFile;     // 0x08: the model's g3d file (DefaultObj::m_G3dFile)
    };

    /**
     * Eight channels, the animation table and the skeletal blend; binds every animation of the resource file
     * to the model.
     */
    explicit ModelAnimSet(const CreateArg& arg);
    /** Deletes the table unless the model group shares it; the members' destructors free the rest. */
    ~ModelAnimSet();
    /** Steps each channel frame, then runs the channel callbacks. */
    void calc();
    /** Whether the model has an animation called `name`. */
    bool hasAnime(const char* name);
    /** The animation playing on channel `index`, null when there is none. */
    ModelAnim* getAnime(s32 index) const;
    /**
     * Plays the animation called `name` on channel `index` (bits 0-4 of `flags` keep the resource frame range
     * and flags instead of the table ones).
     */
    ModelAnim* play(const char* name, s32 index, u64 flags);
    /**
     * Whether the animation on the first channel has collect box `index`; getCollectBox reads the box's corners.
     */
    bool hasCollectBox(s32 index) const;
    void getCollectBox(math::Vec3* box, s32 index) const;
    /** Resizes the channels. */
    void setChannelCount(s32 count);

    models::DefaultObj* m_Model;      // 0x00: the model animated
    nn::g3d::ResFile* m_ResFile;      // 0x08: the model's g3d file (CreateArg's)
    void* m_ModelObj;                 // 0x10: the model nn::g3d::ModelObj
    // One animation per channel.
    std::vector<std::unique_ptr<ModelAnim>> m_Anims;  // 0x18
    std::vector<f32> m_Alphas;        // 0x30: the blend alpha of each animation (chr::SetAnimeAlpha)
    std::unique_ptr<anim::SkeletalBlend> m_SkeletalBlend;  // 0x48: what DefaultObj::calcAnim runs
    std::vector<AnimChannelCallback> m_Callbacks;  // 0x50
    const sys::time::Timer* m_Timer;  // 0x68: whose rate the frames step by
    AnimTable* m_Table;               // 0x70: owned unless the model group shares one
};
static_assert(sizeof(ModelAnimSet) == 0x78, "ModelAnimSet layout");
static_assert(offsetof(ModelAnimSet, m_Table) == 0x70, "ModelAnimSet layout");
static_assert(sizeof(ModelAnimSet::CreateArg) == 0x10, "ModelAnimSet::CreateArg layout");
static_assert(offsetof(ModelAnimSet::CreateArg, m_ResFile) == 0x8, "ModelAnimSet::CreateArg layout");

/**
 * One light animation of a model object: a scene animation of the light file, one g3d animation object per
 * light, all sharing the first one's frame controller.
 */
struct LightAnim {
    LightAnim()
        : m_IsPlaying(false), m_Name(), m_AnimObjs(nullptr), m_LightHashes(nullptr), m_AnimObjCount(0), m_FrameCtrl(nullptr), m_Speed(1.0f), m_IsPaused(false), m_IsLooped(false), m_IsEnd(false) {}
    ~LightAnim() {
        u32* hashes = m_LightHashes;
        m_LightHashes = nullptr;
        delete[] hashes;
        nn::g3d::LightAnimObj* objs = m_AnimObjs;
        m_AnimObjs = nullptr;
        delete[] objs;
    }

    /** Frees the animation objects' work memory and resets the controls. */
    void stop();

    bool m_IsPlaying;  // 0x00
    // The name of the scene animation played (DefaultObj::updateLightAnim's target).
    char m_Name[0x20];  // 0x01
    u8 pad_21[0x28 - 0x21];
    nn::g3d::LightAnimObj* m_AnimObjs;  // 0x28: one per light of the model (new[])
    // The CRC-32 of each light animation's name: the light it animates.
    u32* m_LightHashes;  // 0x30 (new[])
    s32 m_AnimObjCount;  // 0x38: those bound to the scene animation
    u8 pad_3c[0x40 - 0x3c];
    AnimFrameCtrl* m_FrameCtrl;  // 0x40
    f32 m_Speed;       // 0x48 (chr::SetLightAnimeSpeed)
    bool m_IsPaused;   // 0x4c: the frame does not move
    bool m_IsLooped;   // 0x4d: set with m_IsEnd and kept
    bool m_IsEnd;      // 0x4e: a one-shot animation reached its end (chr::WaitLightAnimeEnd)
    u8 pad_4f;
};
static_assert(sizeof(LightAnim) == 0x50, "LightAnim layout");
static_assert(offsetof(LightAnim, m_AnimObjs) == 0x28, "LightAnim layout");
static_assert(offsetof(LightAnim, m_IsEnd) == 0x4e, "LightAnim layout");

/** The frame step of the light animations: the model's animation clock (ModelAnimSet + 0x68). */
struct AnimClock {
    u8 pad_00[0x10];
    f32 m_Step;  // 0x10
};
static_assert(sizeof(AnimClock) == 0x14, "AnimClock layout");
static_assert(offsetof(AnimClock, m_Step) == 0x10, "AnimClock layout");

/** The light animations of a model object (DefaultObj + 0x7a8; 0xc8 bytes): two channels. */
struct LightAnimSet {
    static const s32 CHANNEL_COUNT = 2;

    /**
     * Allocates the animation objects of both channels for the lights of the file's first scene animation
     * (DefaultObj::createLights).
     */
    explicit LightAnimSet(fs::LightResFile* const& file);
    ~LightAnimSet();  // (LightGroup::removeLightAnim deletes the set)

    /** Moves both channels' frames (DefaultObj::calcAnim). */
    void calc();
    /** Plays the scene animation called `name` on channel `channel`. */
    bool play(const char* name, s32 channel);
    /** Binds the scene animation `animIndex` of the file to channel `channel`. */
    bool bindAnim(s32 animIndex, s32 channel);
    /** Plays the file's first scene animation on channel 0. */
    bool playDefault();
    /**
     * Writes the colour and intensity of the light whose name has the CRC-32 `nameHash` into `info`; false
     * when no channel animates it.
     */
    bool applyTo(LightInfo* info, u32 nameHash) const;
    /** Whether the file has a scene animation called `name`. */
    bool hasAnim(const char* name) const;
    /** The name of the scene animation channel `channel` plays, or "". */
    std::string getAnimName(s32 channel) const;

    fs::File* m_File;  // 0x00: the animation file, released by LightGroup::removeLightAnim
    const AnimClock* m_Clock;  // 0x08
    LightAnim m_Anims[CHANNEL_COUNT];  // 0x10: 0x50 bytes each
    // Whether each light is animated: the "Enable" user data of the last scene animation bound.
    std::vector<s32> m_Enables;  // 0xb0
};
static_assert(sizeof(LightAnimSet) == 0xc8, "LightAnimSet layout");
static_assert(offsetof(LightAnimSet, m_Enables) == 0xb0, "LightAnimSet layout");

}  // namespace gfx
