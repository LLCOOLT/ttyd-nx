#include "eft/srt.h"

#include <math.h>
#include <string.h>

#include "eft/effect.h"
#include "eft/emitter.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/util/util_MathTypes.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"

namespace eft {

Srt::Srt() : m_Bind(nullptr), m_Translate(nullptr), m_Scale(nullptr), m_Rotate(nullptr),
        m_Matrix(nullptr) {
    m_BindWork = operator new(WORK_SIZE);
    m_WorldMatrix = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    u8* work = static_cast<u8*>(m_BindWork) + ORDERS_OFFSET;
    m_Scale = createSrtOrder_MulScaleVec3(work);
    m_Scale->m_Name = "スケール（１）";
    work += (m_Scale->m_PlacementSize + 0xfu) & ~0xfu;
    m_Rotate = createSrtOrder_MulRotateVec3(0, work);
    m_Rotate->m_Name = "回転（１）";
    work += (m_Rotate->m_PlacementSize + 0xfu) & ~0xfu;
    m_Translate = createSrtOrder_MulTranslateVec3(work);
    m_Translate->m_Name = "座標（１）";
}

Srt::~Srt() {
    clearOrders();
    operator delete(m_BindWork);
}

/** Makes the transform follow a bone of a character's model or of a model; `flags` are the bind order's. */
void Srt::bind(const wld::chr::ChrHandle& chr, const char* bone, u8 flags) {
    createBind();
    m_Bind->bind(chr, bone);
    m_Bind->m_BindFlags = flags;
}

/** Follows the bone `bone` of the model a character shows. */
void SrtBind::bind(const wld::chr::ChrHandle& chr, const char* bone) {
    m_IsBound = true;
    m_FollowsChr = true;
    m_Chr = chr;
    if (bone != nullptr) {
        strcpy(m_BoneName, bone);
        m_BoneIndex = -1;
        if (m_Chr.get() != nullptr) {
            gfx::models::DefaultObj* obj = m_Chr->m_ModelLoads.m_Model->getCurrentObj();
            if (obj != nullptr) {
                m_BoneIndex = obj->m_Locators->findBoneIndex(m_BoneName);
            }
        }
    } else {
        m_BoneName[0] = 0;
        m_BoneIndex = -1;
    }
}

/** Makes an order follow the bone `bone` of a model. */
static void BindModel(SrtBind* bind, const gfx::Handle<gfx::models::DefaultObj>& model,
                      const char* bone) {
    bind->m_FollowsChr = false;
    bind->m_IsBound = true;
    bind->m_Model.assign(model.get());
    gfx::models::DefaultObj* obj = static_cast<gfx::models::DefaultObj*>(model.get());
    bind->m_BoneIndex =
        obj != nullptr && bone != nullptr ? obj->m_Locators->findBoneIndex(bone) : -1;
}

/** Makes the transform follow the bone `bone` of `model`; `flags` tells which parts it takes. */
void Srt::bind(const gfx::Handle<gfx::models::DefaultObj>& model, const char* bone, u8 flags) {
    createBind();
    BindModel(m_Bind, model, bone);
    m_Bind->m_BindFlags = flags;
}

/** Follows the bound model or character; false once it is gone. */
bool SrtBind::update() {
    if (!m_IsBound || m_IsUpdated) {
        return false;
    }
    if (m_HasMatrix && m_KeepsMatrix) {
        return true;
    }
    gfx::models::DefaultObj* obj;
    if (m_FollowsChr) {
        wld::chr::Chr* chr = m_Chr.get();
        if (chr == nullptr) {
            return lose();
        }
        obj = chr->m_ModelLoads.m_Model->getCurrentObj();
        gfx::Handle<gfx::ModelObj> old;
        old = m_Model;
        m_Model.assign(obj);
        if (m_BoneIndex >= 0 && old.get() != m_Model.get()) {
            s32 index;
            if (m_BoneName[0] == 0 ||
                (index = obj->m_Locators->findBoneIndex(m_BoneName)) < 0) {
                m_Model.m_Index = util::HANDLE_INDEX_NONE;
                m_Model.m_Type = util::HANDLE_TYPE_NONE;
                m_IsUpdated = true;
                m_Model.m_Serial = 0;
                m_Model.m_Object = nullptr;
                m_BoneIndex = -1;
                return false;
            }
            if (m_BoneIndex >=
                static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetSkeleton()->GetBoneCount()) {
                m_BoneIndex = index;
            }
        }
        Emitter* emitter = static_cast<Emitter*>(m_Srt);
        if (emitter->m_Effect != nullptr) {
            bool visible = chr->isActive();
            emitter = static_cast<Emitter*>(m_Srt);
            if (visible) {
                visible = emitter->m_Effect->isShown();
            }
            emitter->m_IsFinished = visible;
        }
    } else {
        obj = static_cast<gfx::models::DefaultObj*>(m_Model.get());
        if (obj == nullptr) {
            return lose();
        }
        Emitter* emitter = static_cast<Emitter*>(m_Srt);
        Effect* effect = emitter->m_Effect;
        if (effect != nullptr) {
            bool visible = false;
            if (!obj->isHidden() && effect->isShown()) {
                if (m_BoneIndex < 0) {
                    visible = true;
                } else {
                    visible = obj->m_Locators->isBoneVisible(m_BoneIndex, true);
                    emitter = static_cast<Emitter*>(m_Srt);
                }
            }
            emitter->m_IsFinished = visible;
        }
    }
    if (m_BoneIndex < 0) {
        m_BoneMatrix = obj->m_Srt->m_WorldMatrix;
    } else {
        const nn::g3d::SkeletonObj* skeleton =
            static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetSkeleton();
        memmove(&m_BoneMatrix, &skeleton->GetWorldMtxArray()[m_BoneIndex], sizeof(m_BoneMatrix));
    }
    m_HasMatrix = true;
    return true;
}

namespace {

/** One over the length of an axis (0 for a zero axis). */
inline f32 InverseLength(f32 x, f32 y, f32 z) {
    f32 length = x * x + y * y + z * z;
    if (length != 0.0f) {
        length = 1.0f / sqrtf(length);
    }
    return length;
}

/** One over the length of each axis of the bone matrix: its columns (x, y, z of the three rows). */
struct AxisScales {
    f32 x;
    f32 y;
    f32 z;
};
/** One over the length of each column of the 3x3 matrix with the rows r0, r1 and r2. */
inline AxisScales InverseAxisLengths(const nn::util::Float3& r0, const nn::util::Float3& r1,
                                     const nn::util::Float3& r2) {
    AxisScales s;
    s.x = InverseLength(r0.x, r1.x, r2.x);
    s.y = InverseLength(r0.y, r1.y, r2.y);
    s.z = InverseLength(r0.z, r1.z, r2.z);
    return s;
}

/** The row as a vector (w 0). */
inline float32x4_t LoadRow(const nn::util::Float3& row) {
    float32x2_t xy = vld1_f32(&row.x);
    float32x2_t z = vcreate_f32(*reinterpret_cast<const u32*>(&row.z));
    return vcombine_f32(xy, z);
}

/** The x and y of a row as one word, y in the high half. */
inline u64 LoadXy(const nn::util::Float3& row) {
    u64 xy;
    memcpy(&xy, &row, sizeof(xy));
    return xy;
}
/** The x and y of `row` as one 64-bit value. */
inline u64 GetXy(float32x4_t row) {
    return vget_lane_u64(vreinterpret_u64_f32(vget_low_f32(row)), 0);
}

/** Stores the bits of a float in the y of `row`. */
inline void SetYBits(nn::util::Float3* row, u32 bits) {
    reinterpret_cast<u32*>(row)[1] = bits;
}

}  // namespace

/**
 * Multiplies the owner's world matrix by the parts of the bone matrix m_BindFlags picks: bit 0 the
 * translation, bit 1 the rotation, bit 2 the scale. The scale parts are one over each axis' length (the axes
 * are the columns of the 3x3 part).
 */
void SrtBind::apply() {
    if (!m_IsBound) {
        return;
    }
    // FAKE: the whole byte m_BindFlags is in, not the 3-bit field: the original masks it at each use.
    u8 flags = *(reinterpret_cast<const u8*>(&m_IsBound) - 1);
    *m_OwnerDirty = true;
    if ((m_BindFlags & 7) == 0) {
        return;
    }
    // FAKE: alignas(8) on two of the rows puts the four where the original has them on the stack.
    alignas(8) nn::util::Float3 boneX;
    nn::util::Float3 boneY;
    alignas(8) nn::util::Float3 boneZ;
    nn::util::Float3 boneW;
    float32x4_t row0 = m_BoneMatrix._m.val[0];
    float32x4_t row1 = m_BoneMatrix._m.val[1];
    nn::util::VectorStore(&boneX, reinterpret_cast<const nn::util::Vector3fType&>(row0));
    nn::util::VectorStore(&boneY, reinterpret_cast<const nn::util::Vector3fType&>(row1));
    float32x4_t row2 = m_BoneMatrix._m.val[2];
    float32x4_t row3 = m_BoneMatrix._m.val[3];
    nn::util::VectorStore(&boneZ, reinterpret_cast<const nn::util::Vector3fType&>(row2));
    nn::util::VectorStore(&boneW, reinterpret_cast<const nn::util::Vector3fType&>(row3));
    const nn::util::Float3* axisX = &boneX;
    const nn::util::Float3* axisY = &boneY;
    const nn::util::Float3* axisZ = &boneZ;
    const nn::util::Float3* axisW = &boneW;
    nn::util::Float3 x;
    nn::util::Float3 y;
    nn::util::Float3 z;
    nn::util::Float3 w;
    // FAKE: the annotation (no code) keeps the test on the inverted flags, as the original's mvn + tst;
    // otherwise it becomes a compare of the switch's value with 7.
    s32 missing = __builtin_annotation(~static_cast<s32>(flags), "fake");
    if ((missing & 7) != 0) {
        switch (static_cast<u64>(flags) & 7) {
        case 0:
            return;
        case 1: {  // translation
            // FAKE: w's y comes from the row's vector here and from the stored row in case 5: the original
            // moves the pair to a general register once more in this case.
            u64 xy = GetXy(row3);
            x.x = 1.0f;
            y.x = 0.0f;
            y.y = 1.0f;
            x.y = 0.0f;
            z.x = 0.0f;
            z.y = 0.0f;
            x.z = 0.0f;
            y.z = 0.0f;
            z.z = 1.0f;
            w.x = boneW.x;
            SetYBits(&w, static_cast<u32>(xy >> 32));
            w.z = boneW.z;
            break;
        }
        case 2: {  // rotation
            AxisScales scales = InverseAxisLengths(boneX, boneY, boneZ);
            x.x = boneX.x * scales.x;
            y.x = boneY.x * scales.x;
            z.x = boneZ.x * scales.x;
            x.y = boneX.y * scales.y;
            y.y = boneY.y * scales.y;
            z.y = boneZ.y * scales.y;
            x.z = boneX.z * scales.z;
            y.z = boneY.z * scales.z;
            z.z = boneZ.z * scales.z;
            w.z = 0.0f;
            w.x = 0.0f;
            w.y = 0.0f;
            break;
        }
        case 3: {  // rotation and translation
            AxisScales scales = InverseAxisLengths(boneX, boneY, boneZ);
            w = boneW;
            x.x = boneX.x * scales.x;
            y.x = boneY.x * scales.x;
            z.x = boneZ.x * scales.x;
            x.y = boneX.y * scales.y;
            y.y = boneY.y * scales.y;
            z.y = boneZ.y * scales.y;
            x.z = boneX.z * scales.z;
            y.z = boneY.z * scales.z;
            z.z = boneZ.z * scales.z;
            break;
        }
        case 4: {  // scale
            AxisScales scales = InverseAxisLengths(boneX, boneY, boneZ);
            x.x = scales.x;
            x.y = 0.0f;
            z.x = 0.0f;
            z.y = 0.0f;
            y.x = 0.0f;
            y.y = scales.y;
            x.z = 0.0f;
            y.z = 0.0f;
            z.z = scales.z;
            w.z = 0.0f;
            w.x = 0.0f;
            w.y = 0.0f;
            break;
        }
        case 5: {  // scale and translation
            AxisScales scales;
            scales.x = InverseLength(boneX.x, boneY.x, boneZ.x);
            // FAKE: read between the lengths, where the original has the shift.
            u32 wy = static_cast<u32>(LoadXy(boneW) >> 32);
            scales.y = InverseLength(boneX.y, boneY.y, boneZ.y);
            scales.z = InverseLength(boneX.z, boneY.z, boneZ.z);
            x.x = scales.x;
            x.y = 0.0f;
            z.x = 0.0f;
            z.y = 0.0f;
            y.x = 0.0f;
            y.y = scales.y;
            x.z = 0.0f;
            y.z = 0.0f;
            z.z = scales.z;
            w.x = boneW.x;
            SetYBits(&w, wy);
            w.z = boneW.z;
            break;
        }
        case 6:  // scale and rotation
            x = boneX;
            y = boneY;
            z = boneZ;
            w.z = 0.0f;
            w.x = 0.0f;
            w.y = 0.0f;
            break;
        default:  // 7 keeps the bone matrix as it is
            __builtin_unreachable();
        }
        axisX = &x;
        axisY = &y;
        axisZ = &z;
        axisW = &w;
    }
    float32x4x4_t bind = {{LoadRow(*axisX), LoadRow(*axisY), LoadRow(*axisZ), LoadRow(*axisW)}};
    m_Matrix->_m = nn::util::neon::MatrixMultiply4x3(m_Matrix->_m, bind);
}

// FAKE: the bodies of ~ChrHandle (src/wld/chr/chr_handle.cpp) and ~SrtOrderModelObjBind (src/gfx/srt.cpp)
// under their own symbols, only for inlining (gnu_inline: never emitted here). With them the deleting
// destructor drops both vptr stores before the builtin delete. Inline destructors in the classes would also
// move the vtables into this file.
extern "C" const void* const SrtOrderModelObjBind_Vtable[]
    __asm__("_ZTVN3gfx20SrtOrderModelObjBindE");
extern "C" void SrtOrderModelObjBind_Destruct(const void** self) noexcept
    __asm__("_ZN3gfx20SrtOrderModelObjBindD2Ev");
extern "C" inline __attribute__((gnu_inline)) void SrtOrderModelObjBind_Destruct(
        const void** self) noexcept {
    *self = SrtOrderModelObjBind_Vtable + 2;  // past the offset to top and the type info
}
extern "C" void ChrHandle_Destruct(void* self) noexcept __asm__("_ZN3wld3chr9ChrHandleD1Ev");
extern "C" inline __attribute__((gnu_inline)) void ChrHandle_Destruct(void*) noexcept {}

SrtBind::~SrtBind() {}

/** Nothing to give back. */
void SrtBind::finalize() {}

}  // namespace eft
