// The functions of the shape visits (include/collision/hit/shape_visit.h), each instantiated for the 11 shape
// kinds.

#include "collision/hit/shape_visit.h"
#include "fake.h"

#include "collision/hit/collision_step.h"
#include "collision/object/obj_root.h"
#include "wld/col/hammer_hit.h"

namespace collision {
namespace hit {

/** Destroys the shape held. */
void ShapeObj::ClearShape() {
    if (m_ShapeFuncs != nullptr) {
        m_ShapeFuncs->Destruct(m_Shape);
        m_ShapeKind = SHAPE_KIND_NONE;
        m_ShapeFuncs = nullptr;
    }
}

/** Destroys the shape it holds. */
ShapeObj::~ShapeObj() {
    ClearShape();
}

/** The entry whose bounding sphere an instance of CalcShapeBounds sets, from its context. */
static inline ShapeObj& BoundsOf(void* context) {
    return **static_cast<ShapeObj**>(context);
}

// CalcShapeBounds sets the bounding sphere of the shape's entry (`context` is a ShapeObj**), one for each kind.

/** A mesh's bounding sphere is the one kept with it. */
template <>
void CalcShapeBounds(SMesh& shape, void* context) {
    ShapeObj& obj = BoundsOf(context);
    const math::Vec3& center = shape.m_Center;
    obj.m_BoundsCenter.set_x(center.get_x());
    obj.m_BoundsCenter.set_y(center.get_y());
    obj.m_BoundsCenter.set_z(center.get_z());
    obj.m_BoundsRadius = shape.m_Radius;
}

/** A segment's bounding sphere: around its middle, half its length. */
template <>
void CalcShapeBounds(shape::Segment& shape, void* context) {
    ShapeObj& obj = BoundsOf(context);
    math::Vec3 half = (shape.end - shape.start) / 2.0f;
    obj.m_BoundsCenter = shape.start + half;
    obj.m_BoundsRadius = half.Length();
}

/** A sphere is its own bounding sphere. */
template <>
void CalcShapeBounds(shape::Sphere& shape, void* context) {
    ShapeObj& obj = BoundsOf(context);
    obj.m_BoundsCenter.set_x(shape.center.get_x());
    obj.m_BoundsCenter.set_y(shape.center.get_y());
    obj.m_BoundsCenter.set_z(shape.center.get_z());
    obj.m_BoundsRadius = shape.radius;
}

/** The bounding sphere of a box without rotation: out to its corners. */
template <>
void CalcShapeBounds(shape::AABB& shape, void* context) {
    ShapeObj& obj = BoundsOf(context);
    obj.m_BoundsCenter.set_x(shape.center.get_x());
    obj.m_BoundsCenter.set_y(shape.center.get_y());
    obj.m_BoundsCenter.set_z(shape.center.get_z());
    obj.m_BoundsRadius = shape.extent.Length();
}

/** The bounding sphere of an upright cylinder: around its middle, out to the edges of its caps. */
template <>
void CalcShapeBounds(shape::AACylinder& shape, void* context) {
    ShapeObj& obj = BoundsOf(context);
    obj.m_BoundsCenter = shape.center + math::Vec3(0.0f, shape.height * 0.5f, 0.0f);
    math::Vec3 extent(shape.radius, shape.height * 0.5f, 0.0f);
    // FAKE: loads the radius and the height as two floats instead of one vector.
    FAKE_KEEP_VECTOR(extent._v);
    obj.m_BoundsRadius = extent.Length();
}

/** The bounding sphere of a box turned about y: out to its corners. */
template <>
void CalcShapeBounds(shape::YAOBB& shape, void* context) {
    ShapeObj& obj = BoundsOf(context);
    obj.m_BoundsCenter = shape.GetCenter();
    obj.m_BoundsRadius = shape.extent.Length();
}

/** The bounding sphere of a turned box: out to its corners. */
template <>
void CalcShapeBounds(shape::OBB& shape, void* context) {
    ShapeObj& obj = BoundsOf(context);
    obj.m_BoundsCenter = shape.GetCenter();
    obj.m_BoundsRadius = shape.extent.Length();
}

/** The bounding sphere of an elliptic cylinder: around its foot, from both radii and the height. */
template <>
void CalcShapeBounds(shape::Ellipse& shape, void* context) {
    ShapeObj& obj = BoundsOf(context);
    obj.m_BoundsCenter = math::Vec3(shape.matrix._m.val[3]);
    math::Vec3 radii(shape.radiusX, shape.radiusZ, shape.height);
    // FAKE: loads the two radii as two floats instead of one vector.
    FAKE_KEEP_VECTOR(radii._v);
    obj.m_BoundsRadius = radii.Length();
}

/** The bounding sphere of a point has the smallest radius above 0. */
template <>
void CalcShapeBounds(shape::Point& shape, void* context) {
    ShapeObj& obj = BoundsOf(context);
    obj.m_BoundsCenter.set_x(shape.pos.get_x());
    obj.m_BoundsCenter.set_y(shape.pos.get_y());
    obj.m_BoundsCenter.set_z(shape.pos.get_z());
    obj.m_BoundsRadius = 1.1920929e-7f;
}

/** The hammer's bounding sphere: a fixed radius around the owner's position. */
template <>
void CalcShapeBounds(user::HammerShape&, void* context) {
    ShapeObj& obj = BoundsOf(context);
    obj.m_BoundsCenter = math::Vec3(0.0f, 0.0f, 0.0f);
    obj.m_BoundsRadius = 6.0f;
}

/** The spinning hammer's bounding sphere: a fixed radius around the owner's position. */
template <>
void CalcShapeBounds(user::HammerKaitenShape&, void* context) {
    ShapeObj& obj = BoundsOf(context);
    obj.m_BoundsCenter = math::Vec3(0.0f, 0.0f, 0.0f);
    obj.m_BoundsRadius = 6.0f;
}

/**
 * The owner's matrix with every axis scaled to length 1 (an axis without length becomes the
 * coordinate axis it stands for): the shapes are placed by its rotation and translation only.
 * The four rows are read before any axis is normalised.
 */
class OwnerFrame {
public:
    explicit OwnerFrame(const PlaceContext& context) : OwnerFrame(context.obj->m_Owner->m_Matrix) {}
    explicit OwnerFrame(const math::Mtx43& m)
        : OwnerFrame(m.get_axis_x(), m.get_axis_y(), m.get_axis_z(), m.get_axis_w()) {}
    OwnerFrame(math::Vec3 x, math::Vec3 y, math::Vec3 z, math::Vec3 w)
        : m_X(Axis(x, math::Vec3(1.0f, 0.0f, 0.0f))),
          m_Y(AxisY(y, math::Vec3(0.0f, 1.0f, 0.0f))),
          m_Z(Axis(z, math::Vec3(0.0f, 0.0f, 1.0f))),
          m_W(w) {}

    /** The point `p` in the world. */
    math::Vec3 Place(const math::Vec3& p) const {
        float32x4_t r = vmulq_n_f32(m_X._v, p.get_x());
        r = vfmaq_n_f32(r, m_Y._v, p.get_y());
        r = vfmaq_n_f32(r, m_Z._v, p.get_z());
        return math::Vec3(vsetq_lane_f32(0.0f, vaddq_f32(m_W._v, r), 3));
    }

    /** The frame as a 4x3 matrix's rows. */
    float32x4x4_t Rows() const {
        float32x4x4_t r;
        r.val[0] = m_X._v;
        r.val[1] = m_Y._v;
        r.val[2] = m_Z._v;
        r.val[3] = m_W._v;
        return r;
    }

    /** Scales the axes to length 1 again (the matrix shapes' rotation). */
    void NormalizeAxes() {
        m_X._v = Axis(m_X, math::Vec3(1.0f, 0.0f, 0.0f))._v;
        m_Y._v = AxisY(m_Y, math::Vec3(0.0f, 1.0f, 0.0f))._v;
        m_Z._v = Axis(m_Z, math::Vec3(0.0f, 0.0f, 1.0f))._v;
    }

private:
    /** Axis() for the Y axis: nn::util::neon::VectorNormalize with the scaling done before the zero mask. */
    static math::Vec3 AxisY(math::Vec3 axis, const math::Vec3& fallback) {
        float32x4_t v = axis._v;
        float32x2_t dot = nn::util::neon::VectorDot(v, v);
        float32x4_t lengthSquared = vcombine_f32(dot, dot);
        float32x4_t rsqrt = vrsqrteq_f32(lengthSquared);
        rsqrt = vmulq_f32(rsqrt, vrsqrtsq_f32(rsqrt, vmulq_f32(rsqrt, lengthSquared)));
        rsqrt = vmulq_f32(rsqrt, vrsqrtsq_f32(rsqrt, vmulq_f32(lengthSquared, rsqrt)));
        float32x4_t scaled = vmulq_f32(v, rsqrt);
        uint32x4_t isZero = vceqq_f32(lengthSquared, vdupq_n_f32(0.0f));
        axis._v = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(scaled), isZero));
        if (!(vget_lane_f32(dot, 0) != 0.0f)) {
            return fallback;
        }
        return axis;
    }

    /** `axis` as a unit vector, or `fallback` when it has no length. */
    static math::Vec3 Axis(math::Vec3 axis, const math::Vec3& fallback) {
        if (!axis.Normalize()) {
            return fallback;
        }
        return axis;
    }

    math::Vec3 m_X;
    math::Vec3 m_Y;
    math::Vec3 m_Z;
    math::Vec3 m_W;
};

// PlaceOnOwner puts a shape in the world by its owner's frame; the four Place visits below share these bodies.

/** Places a mesh in the world: moves its offset by the owner's position. */
static inline void PlaceOnOwner(SMesh& shape, const PlaceContext& place) {
    shape.m_Offset += place.obj->m_Owner->m_Matrix.get_axis_w();
}

/** Places a shape that starts with its position (the point and the hammers). */
template <class T>
static inline void PlaceAtStart(T& shape, const PlaceContext& place) {
    math::Vec3& pos = *reinterpret_cast<math::Vec3*>(&shape);
    pos = OwnerFrame(place).Place(pos);
}
/** Places a point in the world. */
static inline void PlaceOnOwner(shape::Point& shape, const PlaceContext& place) {
    PlaceAtStart(shape, place);
}
/** Places the hammer in the world. */
static inline void PlaceOnOwner(user::HammerShape& shape, const PlaceContext& place) {
    PlaceAtStart(shape, place);
}
/** Places the spinning hammer in the world. */
static inline void PlaceOnOwner(user::HammerKaitenShape& shape, const PlaceContext& place) {
    PlaceAtStart(shape, place);
}

/**
 * The matrix of a box or an ellipse in the world: its rows turned by the owner's rotation, its
 * translation placed.
 */
static inline void PlaceMatrix(math::Mtx43& matrix, const PlaceContext& place) {
    OwnerFrame frame(place);
    frame.NormalizeAxes();
    matrix._m = nn::util::neon::MatrixMultiply4x3(matrix._m, frame.Rows());
}
/** Places a segment in the world and makes it longer by the margin at both ends. */
static inline void PlaceOnOwner(shape::Segment& shape, const PlaceContext& place) {
    OwnerFrame frame(place);
    shape.start = frame.Place(shape.start);
    shape.end = frame.Place(shape.end);
    math::Vec3 dir = shape.end - shape.start;
    if (!dir.Normalize()) {
        dir = math::Vec3(0.0f, 0.0f, 0.0f);
    }
    dir *= place.margin;
    shape.start -= dir;
    shape.end += dir;
}
/** Places a box without rotation in the world and makes it larger by the margin. */
static inline void PlaceOnOwner(shape::AABB& shape, const PlaceContext& place) {
    shape.center = OwnerFrame(place).Place(shape.center);
    shape.extent += math::Vec3(place.margin, place.margin, place.margin);
}
/** Places a box turned about y in the world and makes it larger by the margin. */
static inline void PlaceOnOwner(shape::YAOBB& shape, const PlaceContext& place) {
    PlaceMatrix(shape.matrix, place);
    shape.extent += math::Vec3(place.margin, place.margin, place.margin);
}
/** Places a turned box in the world and makes it larger by the margin. */
static inline void PlaceOnOwner(shape::OBB& shape, const PlaceContext& place) {
    PlaceMatrix(shape.matrix, place);
    shape.extent += math::Vec3(place.margin, place.margin, place.margin);
}
/** Places an elliptic cylinder in the world and makes it wider by the margin. */
static inline void PlaceOnOwner(shape::Ellipse& shape, const PlaceContext& place) {
    PlaceMatrix(shape.matrix, place);
    f32 margin = place.margin;
    shape.radiusX += margin;
    shape.radiusZ += margin;
}

/** Places a shape with a centre and a radius, which grows by the margin. */
template <class T>
static inline void PlaceRound(T& shape, const PlaceContext& place) {
    shape.center = OwnerFrame(place).Place(shape.center);
    shape.radius += place.margin;
}
/** Places a sphere in the world and makes it larger by the margin. */
static inline void PlaceOnOwner(shape::Sphere& shape, const PlaceContext& place) {
    PlaceRound(shape, place);
}
/** Places an upright cylinder in the world and makes it wider by the margin. */
static inline void PlaceOnOwner(shape::AACylinder& shape, const PlaceContext& place) {
    PlaceRound(shape, place);
}

/**
 * Places the copy of a shape in the world by its owner's matrix (`context` is a PlaceContext). HitShapeObj
 * uses the two ShapeObj forms for its two sides, ShapeObj::isHitting the two Part forms.
 */
template <class T>
void PlaceShapeObjA(T& shape, void* context) {
    PlaceOnOwner(shape, *static_cast<PlaceContext*>(context));
}
/** The same as PlaceShapeObjA for HitShapeObj's second side. */
template <class T>
void PlaceShapeObjB(T& shape, void* context) {
    PlaceOnOwner(shape, *static_cast<PlaceContext*>(context));
}
/** The same as PlaceShapeObjA for the first side of ShapeObj::isHitting. */
template <class T>
void PlacePartA(T& shape, void* context) {
    PlaceOnOwner(shape, *static_cast<PlaceContext*>(context));
}
/** The same as PlaceShapeObjA for the second side of ShapeObj::isHitting. */
template <class T>
void PlacePartB(T& shape, void* context) {
    PlaceOnOwner(shape, *static_cast<PlaceContext*>(context));
}

/** The ShapeCategory the step files a shape of type T under. */
template <class T>
struct ShapeCategoryOf {
    static const u8 value = SHAPE_CATEGORY_SHAPE;
};
template <>
struct ShapeCategoryOf<SMesh> {
    static const u8 value = SHAPE_CATEGORY_MESH;
};
template <>
struct ShapeCategoryOf<user::HammerShape> {
    static const u8 value = SHAPE_CATEGORY_HAMMER;
};
template <>
struct ShapeCategoryOf<user::HammerKaitenShape> {
    static const u8 value = SHAPE_CATEGORY_HAMMER;
};

/**
 * Writes the ShapeCategory of the shape to a u8 (`context` is a u8**).
 */
template <class T>
void GetShapeCategory(T&, void* context) {
    **static_cast<u8**>(context) = ShapeCategoryOf<T>::value;
}

/** The std::type_info of the kind. */
template <class T>
const std::type_info* GetShapeType() {
    return &typeid(T);
}

/**
 * Tests the shape against every other plain shape of the step (`context` is a ShapePairContext).
 */
template <class T>
void CheckShapePairs(T&, void* context) {
    ShapePairContext* pairs = static_cast<ShapePairContext*>(context);
    CollisionStep* step = pairs->m_Step;
    for (ShapeObj* other : step->m_Shapes) {
        if (pairs->m_Shape != other) {
            step->checkPair(pairs->m_Shape, other, pairs->m_Flags);
        }
    }
}

// CollisionStep::checkMeshes visits its hammers with one of four functions: A in the first pass and B in the second
// when the shapes come from the grid, C and D when they are all the step's shapes. Only the hammers do something, and
// only in the second pass (B and D); `context` is a HammerContext.

/** First pass, shapes from the grid: does nothing. */
template <class T>
void CheckHitMeshA(T&, void*) {}
/** Second pass, shapes from the grid: does nothing for a shape that is not a hammer. */
template <class T>
void CheckHitMeshB(T&, void*) {}
/** First pass, all shapes: does nothing. */
template <class T>
void CheckHitMeshC(T&, void*) {}
/** Second pass, all shapes: does nothing for a shape that is not a hammer. */
template <class T>
void CheckHitMeshD(T&, void*) {}

/** Second pass, shapes from the grid: tests the hammer's swing against them. */
template <>
void CheckHitMeshB(user::HammerShape& shape, void* context) {
    HammerContext* hammer = static_cast<HammerContext*>(context);
    if (!hammer->m_Others->empty()) {
        wld::col::HitHammerMesh(shape, hammer->m_Hammer, *hammer->m_Others, hammer->m_Step->m_Results);
    }
}

/** Second pass, all shapes: tests the hammer's swing against them. */
template <>
void CheckHitMeshD(user::HammerShape& shape, void* context) {
    HammerContext* hammer = static_cast<HammerContext*>(context);
    if (!hammer->m_Others->empty()) {
        wld::col::HitHammerMesh(shape, hammer->m_Hammer, *hammer->m_Others, hammer->m_Step->m_Results);
    }
}

/** Second pass, shapes from the grid: tests the spinning hammer against them. */
template <>
void CheckHitMeshB(user::HammerKaitenShape& shape, void* context) {
    HammerContext* hammer = static_cast<HammerContext*>(context);
    wld::col::HitHammerKaitenMesh(shape, hammer->m_Hammer, *hammer->m_Others, hammer->m_Step->m_Results);
}

/** Second pass, all shapes: tests the spinning hammer against them. */
template <>
void CheckHitMeshD(user::HammerKaitenShape& shape, void* context) {
    HammerContext* hammer = static_cast<HammerContext*>(context);
    wld::col::HitHammerKaitenMesh(shape, hammer->m_Hammer, *hammer->m_Others, hammer->m_Step->m_Results);
}

#define INSTANCES(F)               \
    template F(SMesh);             \
    template F(shape::Segment);    \
    template F(shape::Sphere);     \
    template F(shape::AABB);       \
    template F(shape::AACylinder); \
    template F(shape::YAOBB);      \
    template F(shape::OBB);        \
    template F(shape::Ellipse);    \
    template F(shape::Point);      \
    template F(user::HammerShape); \
    template F(user::HammerKaitenShape)

#define CATEGORY(T) void GetShapeCategory<T>(T&, void*)
#define TYPE(T) const std::type_info* GetShapeType<T>()
#define PAIRS(T) void CheckShapePairs<T>(T&, void*)
#define MESH_A(T) void CheckHitMeshA<T>(T&, void*)
#define MESH_C(T) void CheckHitMeshC<T>(T&, void*)
#define PLACE_A(T) void PlaceShapeObjA<T>(T&, void*)
#define PLACE_B(T) void PlaceShapeObjB<T>(T&, void*)
#define PART_A(T) void PlacePartA<T>(T&, void*)
#define PART_B(T) void PlacePartB<T>(T&, void*)
#define PLACED(F) INSTANCES(F)
#define MESH_B(T) void CheckHitMeshB<T>(T&, void*)
#define MESH_D(T) void CheckHitMeshD<T>(T&, void*)

INSTANCES(CATEGORY);
INSTANCES(TYPE);
INSTANCES(PAIRS);
INSTANCES(MESH_A);
INSTANCES(MESH_C);
PLACED(PLACE_A);
PLACED(PLACE_B);
PLACED(PART_A);
PLACED(PART_B);
INSTANCES(MESH_B);
INSTANCES(MESH_D);

/** Tests every plain shape of `step` against all the others (CollisionStep::run, both passes). */
// FAKE: defined in another file than CollisionStep::run, so that it is inlined there only at the link.
void VisitShapePairs(CollisionStep* step, u32 flags) {
    for (ShapeObj* shape : step->m_Shapes) {
        void* object = shape->m_Shape;
        ShapePairContext context = {shape, step, flags};
        COLLISION_VISIT_SHAPE(CheckShapePairs, shape->m_ShapeKind, object, &context);
    }
}

}  // namespace hit
}  // namespace collision
