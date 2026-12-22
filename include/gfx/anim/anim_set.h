#pragma once

// The animations a gfx::models::DefaultObj plays (the object at DefaultObj + 0x7a0; deleted with
// the model by 0x7100239ebc, in the gfx::anim unit). No RTTI names the set; the names are
// invented after use by eft::ModelEmitter (NAME_PROVENANCE.md). Only what callers read is mapped.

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
}
namespace nn {
namespace g3d {
class LightAnimObj;
class ModelObj;
class ResFile;
}
}

namespace gfx {

struct LightInfo;

namespace models {
class DefaultObj;
}
namespace anim {
class SkeletalBlend;
}

// The frame controller of one model animation; m_PlayPolicy is a g3d play policy function.
struct AnimFrameCtrl {
    f32 m_Frame;       // 0x0
    f32 m_StartFrame;  // 0x4
    f32 m_EndFrame;    // 0x8
    f32 m_Step;        // 0xc: added to the frame each update (1 by default)
    f32 (*m_PlayPolicy)(f32 frame, f32 start, f32 end, void* userData);  // 0x10
    void* m_UserData;  // 0x18
};

struct ModelAnimSet;

namespace anim {

// One animation bound to a model (gfx::anim::Anim; 0x310 bytes, owned by its ModelAnimSet).
class Anim {
public:
    // What ModelAnimSet::play creates an animation from.
    struct CreateArg {
        ModelAnimSet* m_Owner;        // 0x00
        models::DefaultObj* m_Model;  // 0x08
        void* m_ModelObj;             // 0x10: the model's nn::g3d::ModelObj
        fs::File* m_ResFile;          // 0x18
        const char* m_Name;           // 0x20
        // The frame range and the flags of the animation's table entry, -1 where the play
        // flags keep the resource's own.
        s32 m_StartFrame;             // 0x28
        s32 m_EndFrame;               // 0x2c
        s32 m_LoopFrame;              // 0x30
        s32 m_BlendFrame;             // 0x34
        s32 m_Flags;                  // 0x38
    };

    // Binds the animation `arg.m_Name` of the resource file to the model (0x7100237fa4).
    explicit Anim(const CreateArg& arg);
    virtual ~Anim();  // 0x7100238c9c
    // Evaluates the bound non-skeletal animations (0x7100238f98).
    void calc();

    // Whether the animation has nothing left to play: no frame control, or it ended. The
    // HUD's layers test it (the end of ui::Layer's part test, 0x71002ebec4).
    bool isEnd() const { return m_FrameCtrl == nullptr || m_IsEnded; }

    // Puts the animation at `frame`, as its play policy places it.
    void setFrame(f32 frame) {
        AnimFrameCtrl* ctrl = m_FrameCtrl;
        ctrl->m_Frame = ctrl->m_PlayPolicy(frame, ctrl->m_StartFrame, ctrl->m_EndFrame, ctrl->m_UserData);
        m_IsEnded = false;
        m_IsLooped = false;
    }

    // Applies the bone visibility, shape and visibility animations that have a resource to
    // m_ModelObj (their virtual slot 7; only inlined copies exist, LasStarPlaneComponent's
    // initialize; name invented).
    void applyModelAnims() {
        // Slot 7 of the animation's function table is called indirectly (a member's own
        // virtual call would be resolved at compile time).
        struct Caller {
            static void ApplyTo(nn::g3d::ModelAnimObj& anim, nn::g3d::ModelObj* model) {
                reinterpret_cast<void (*)(nn::g3d::ModelAnimObj*, nn::g3d::ModelObj*)>(
                    (*reinterpret_cast<void***>(&anim))[7])(&anim, model);
            }
        };
        if (m_BoneVisibilityAnim.HasResource()) {
            Caller::ApplyTo(m_BoneVisibilityAnim, m_ModelObj);
        }
        if (m_VisibilityAnim.HasResource()) {
            Caller::ApplyTo(m_VisibilityAnim, m_ModelObj);
        }
        if (m_ShapeAnim.HasResource()) {
            Caller::ApplyTo(m_ShapeAnim, m_ModelObj);
        }
    }

    // Takes the animation off its model before it is deleted (0x71002390e8; name invented).
    void unbind();
    // Undoes the bone visibility animation on the model (0x710023986c).
    void unbindVisibleBones();

    ModelAnimSet* m_Owner;          // 0x08
    models::DefaultObj* m_Model;    // 0x10
    nn::g3d::ModelObj* m_ModelObj;  // 0x18: the model the animations are bound to
    u8 pad_020[0x28 - 0x20];
    char m_Name[0x40];  // 0x28: the animation's name (its length is not known)
    u8 pad_068[0x88 - 0x68];
    nn::g3d::SkeletalAnimObj m_SkeletalAnim;  // 0x88
    u8 pad_0f8[0x118 - 0xf8];
    // The bone visibility, visibility and shape animations (their resources at 0x180, 0x200
    // and 0x2a0; 0x710023986c applies the bone visibility one).
    nn::g3d::ModelAnimObj m_BoneVisibilityAnim;  // 0x118
    u8 pad_188[0x198 - 0x188];
    nn::g3d::ModelAnimObj m_VisibilityAnim;  // 0x198
    u8 pad_208[0x238 - 0x208];
    nn::g3d::ModelAnimObj m_ShapeAnim;  // 0x238
    u8 pad_2a8[0x2c0 - 0x2a8];
    // The material animations, m_*Count of each (arrays allocated with a count cookie).
    nn::g3d::MaterialAnimObj* m_ShaderParamAnims;    // 0x2c0
    nn::g3d::MaterialAnimObj* m_TexPatternAnims;     // 0x2c8
    nn::g3d::MaterialAnimObj* m_MatVisibilityAnims;  // 0x2d0
    u8 pad_2d8[0x2e0 - 0x2d8];
    s32 m_ShaderParamAnimCount;    // 0x2e0
    s32 m_TexPatternAnimCount;     // 0x2e4
    s32 m_MatVisibilityAnimCount;  // 0x2e8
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

}  // namespace anim

typedef anim::Anim ModelAnim;

// One collect box of an animation (0x1c bytes): whether it is used and its two corners.
struct AnimCollectBox {
    bool m_IsValid;  // 0x00
    f32 m_Min[3];    // 0x04
    f32 m_Max[3];    // 0x10
};

// The collect boxes of one animation in the animation table (0x20 bytes).
struct AnimCollectBoxes {
    s32 m_AnimIndex;  // 0x00: of the skeletal animation whose user data held them
    std::vector<AnimCollectBox> m_Boxes;  // 0x08
};

// What the animation table holds about one animation: its frame range and flags.
struct AnimTableEntry {
    // The animation kinds of AnimTable::addAnim, the bits of m_Kinds.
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
    // FIXME: AnimTable::addAnim writes these as the resource index of each kind;
    // ModelAnimSet::play reads them as a frame range.
    union {
        s32 m_Indices[KIND_COUNT];  // 0x38
        struct {
            s32 m_StartFrame;  // 0x38
            s32 m_EndFrame;    // 0x3c
            s32 m_LoopFrame;   // 0x40
            s32 m_BlendFrame;  // 0x44
            s32 m_Flags;       // 0x48
        };
    };
    // 0x4c: tail padding (sizeof 0x50); not a member, so moves copy only the data.
};

// The animation table of a model resource (0x70 bytes; a model group shares one).
struct AnimTable {
    // FIXME: the real constructor is the one below; this one keeps an older caller compiling.
    AnimTable(s32 kind, void* resFile);
    // Lists the animations of `res` (of `file`'s data when null) by name and reads the collect
    // boxes of the skeletal ones (0x7100921608).
    AnimTable(fs::ResFile* file, nn::g3d::ResFile* res);
    // An empty table of `file` (inline in the one above).
    explicit AnimTable(fs::ResFile* file);
    ~AnimTable();                        // 0x7100922664
    // Adds animation `index` of kind `kind` (AnimTableEntry::Kind, passed as 64 bits: main's
    // constructor passes the first kind as `mov x2, xzr`) under `name` up to its first
    // '.' (0x7100922124).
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

// A callback that follows one channel of animation (0x40 bytes).
struct AnimChannelCallback {
    std::function<void(AnimChannelCallback&)> m_Func;  // 0x00
    s32 m_Frame;    // 0x30
    s32 m_Channel;  // 0x34: -1 until a channel plays
    u8 pad_38[0x40 - 0x38];
};

// The animations of a model object (gfx::ModelAnimSet).
struct ModelAnimSet {
    // What a model creates its animation set from.
    struct CreateArg {
        models::DefaultObj* m_Model;     // 0x00
        nn::g3d::ResFile* m_ResFile;     // 0x08: the model's g3d file (DefaultObj::m_G3dFile)
    };

    // Eight channels, the animation table and the skeletal blend; binds every animation of the
    // resource file to the model (0x7100239b40).
    explicit ModelAnimSet(const CreateArg& arg);
    // Deletes the table unless the model group shares it; the members' destructors free the rest
    // (0x7100239ebc).
    ~ModelAnimSet();
    // Steps each channel frame, then runs the channel callbacks (0x710023a0ac).
    void calc();
    // Whether the model has an animation called `name` (0x710023a4fc).
    bool hasAnime(const char* name);
    // The animation on channel `index` (no copy in main: inlined at link time everywhere;
    // ModelCtrl::setFlat's null test goes through it).
    ModelAnim* getAnime(s32 index) const;
    // Plays the animation called `name` on channel `index` (0x710023a224; bits 0-4 of `flags`
    // keep the resource frame range and flags instead of the table ones).
    ModelAnim* play(const char* name, s32 index, u64 flags);
    // Whether the first channel animation has collect box `index`, and the box (0x710023a634,
    // 0x710023a6ac).
    bool hasCollectBox(s32 index) const;
    void getCollectBox(math::Vec3* box, s32 index) const;
    // Resizes the channels (0x710023a760).
    void setChannelCount(s32 count);

    models::DefaultObj* m_Model;      // 0x00: the model animated
    nn::g3d::ResFile* m_ResFile;      // 0x08: the model's g3d file (CreateArg's)
    void* m_ModelObj;                 // 0x10: the model nn::g3d::ModelObj
    // One animation per channel (main instantiates the vector's shrink_to_fit and __append, and
    // the destructor deletes each through its virtual destructor).
    std::vector<std::unique_ptr<ModelAnim>> m_Anims;  // 0x18
    std::vector<f32> m_Alphas;        // 0x30: the blend alpha of each animation (chr::SetAnimeAlpha)
    std::unique_ptr<anim::SkeletalBlend> m_SkeletalBlend;  // 0x48: what DefaultObj::calcAnim runs
    std::vector<AnimChannelCallback> m_Callbacks;  // 0x50
    const sys::time::Timer* m_Timer;  // 0x68: whose rate the frames step by
    AnimTable* m_Table;               // 0x70: owned unless the model group shares one
};

// One light animation of a model object: a scene animation of the light file, one g3d animation
// object per light, all sharing the first one's frame controller (the members after m_IsPlaying
// are named by DefaultObj::updateLightAnim and the fs/light_res_file unit; NAME_PROVENANCE.md).
struct LightAnim {
    LightAnim()
        : m_IsPlaying(false), m_Name(), m_AnimObjs(nullptr), m_LightHashes(nullptr), m_AnimObjCount(0),
          m_FrameCtrl(nullptr), m_Speed(1.0f), m_IsPaused(false), m_IsLooped(false), m_IsEnd(false) {}
    ~LightAnim() {
        u32* hashes = m_LightHashes;
        m_LightHashes = nullptr;
        delete[] hashes;
        nn::g3d::LightAnimObj* objs = m_AnimObjs;
        m_AnimObjs = nullptr;
        delete[] objs;
    }

    // Frees the animation objects' work memory and resets the controls (inlined into the
    // LightAnimSet functions).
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

// The frame step of the light animations: the model's animation clock (ModelAnimSet + 0x68).
struct AnimClock {
    u8 pad_00[0x10];
    f32 m_Step;  // 0x10
};

// The light animations of a model object (DefaultObj + 0x7a8; 0xc8 bytes): two channels.
struct LightAnimSet {
    static const s32 CHANNEL_COUNT = 2;

    // Allocates the animation objects of both channels for the lights of the file's first scene
    // animation (0x7100395d4c; DefaultObj::createLights).
    explicit LightAnimSet(fs::LightResFile* const& file);
    ~LightAnimSet();  // 0x710039621c (LightGroup::removeLightAnim deletes the set)

    // Moves both channels' frames (0x710039643c; DefaultObj::calcAnim).
    void calc();
    // Plays the scene animation called `name` on channel `channel` (0x7100396654).
    bool play(const char* name, s32 channel);
    // Binds the scene animation `animIndex` of the file to channel `channel` (0x7100396898).
    bool bindAnim(s32 animIndex, s32 channel);
    // Plays the file's first scene animation on channel 0 (0x7100396a98).
    bool playDefault();
    // Writes the colour and intensity of the light whose name has the CRC-32 `nameHash` into
    // `info`; false when no channel animates it (0x7100396b8c).
    bool applyTo(LightInfo* info, u32 nameHash) const;
    // Whether the file has a scene animation called `name`.
    bool hasAnim(const char* name) const;
    // The name of the scene animation channel `channel` plays, or "". Inlined at its only caller
    // (the housedoor natives' SetLightAnimAndIntensitySubMulAll) by the link.
    std::string getAnimName(s32 channel) const;

    fs::File* m_File;  // 0x00: the animation file, released by LightGroup::removeLightAnim
    const AnimClock* m_Clock;  // 0x08
    LightAnim m_Anims[CHANNEL_COUNT];  // 0x10: 0x50 bytes each
    // Whether each light is animated: the "Enable" user data of the last scene animation bound.
    std::vector<s32> m_Enables;  // 0xb0
};

}  // namespace gfx
