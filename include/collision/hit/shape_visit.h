#pragma once

// Calling a function on the shape a ShapeObj holds, as its own type. Each place that does this has a table of
// the 11 instances of one function template, one per ShapeKind.

#include <type_traits>
#include <typeinfo>

#include "collision/hit/check_c_tree.h"
#include "collision/hit/shape_obj.h"
#include "collision/special_functions.h"
#include "types.h"
#include "wld/col/hammer_hit.h"

namespace collision {
namespace hit {

/** Calls `f` with the shape at `shape` of kind `kind`. */
template <class F>
inline void VisitShape(s32 kind, void* shape, F&& f) {
    switch (kind) {
    case SHAPE_KIND_SMESH:
        f(*static_cast<SMesh*>(shape));
        break;
    case SHAPE_KIND_SEGMENT:
        f(*static_cast<shape::Segment*>(shape));
        break;
    case SHAPE_KIND_SPHERE:
        f(*static_cast<shape::Sphere*>(shape));
        break;
    case SHAPE_KIND_AABB:
        f(*static_cast<shape::AABB*>(shape));
        break;
    case SHAPE_KIND_AACYLINDER:
        f(*static_cast<shape::AACylinder*>(shape));
        break;
    case SHAPE_KIND_YAOBB:
        f(*static_cast<shape::YAOBB*>(shape));
        break;
    case SHAPE_KIND_OBB:
        f(*static_cast<shape::OBB*>(shape));
        break;
    case SHAPE_KIND_ELLIPSE:
        f(*static_cast<shape::Ellipse*>(shape));
        break;
    case SHAPE_KIND_POINT:
        f(*static_cast<shape::Point*>(shape));
        break;
    case SHAPE_KIND_HAMMER:
        f(*static_cast<user::HammerShape*>(shape));
        break;
    case SHAPE_KIND_HAMMER_KAITEN:
        f(*static_cast<user::HammerKaitenShape*>(shape));
        break;
    }
}

/**
 * A copy of the shape of a ShapeObj, made with its special functions: the hit tests place the
 * copy in the world and test that.
 */
class ShapeCopy {
public:
    explicit ShapeCopy(const ShapeObj& obj) : m_Kind(SHAPE_KIND_NONE), m_Funcs(nullptr) {
        if (obj.m_ShapeFuncs != nullptr) {
            obj.m_ShapeFuncs->CopyConstruct(m_Shape, obj.m_Shape);
            m_Kind = obj.m_ShapeKind;
            m_Funcs = obj.m_ShapeFuncs;
        }
    }
    ~ShapeCopy() {
        if (m_Funcs != nullptr) {
            m_Funcs->Destruct(m_Shape);
        }
    }

    /** Calls `f` with the shape as its own type. */
    template <class F>
    void visit(F&& f) {
        VisitShape(m_Kind, m_Shape, f);
    }

    alignas(16) u8 m_Shape[0x50];
    s32 m_Kind;
    const util::type_traits::SpecialFunctions* m_Funcs;
};

/**
 * The context the placing functions get: the shape's entry and how much the shape grows on every side
 * (0: not at all).
 */
struct PlaceContext {
    const ShapeObj* obj;
    f32 margin;
};

/**
 * Sets the bounding sphere of the shape's entry (`context` is a ShapeObj**).
 */
template <class T>
void CalcShapeBounds(T& shape, void* context);
/**
 * Writes the ShapeCategory of the shape to a u8 (`context` is a u8**).
 */
template <class T>
void GetShapeCategory(T& shape, void* context);
/**
 * Places the copy of a shape in the world by its owner's matrix (`context` is a PlaceContext). HitShapeObj
 * uses the two ShapeObj forms for its two sides, ShapeObj::isHitting the two Part forms.
 */
template <class T>
void PlaceShapeObjA(T& shape, void* context);
template <class T>
void PlaceShapeObjB(T& shape, void* context);
template <class T>
void PlacePartA(T& shape, void* context);
template <class T>
void PlacePartB(T& shape, void* context);
/** The std::type_info of the kind. */
template <class T>
const std::type_info* GetShapeType();

// A table of the 11 instances of `OP`, indexed by the kind (no range test). `OP` is a function template `void
// OP<T>(T&, void*)`.
typedef void (*ShapeVisitFn)(void* shape, void* context);
#define COLLISION_SHAPE_TABLE(OP)                                                              \
    {                                                                                          \
        reinterpret_cast<::collision::hit::ShapeVisitFn>(&OP<::collision::SMesh>),             \
        reinterpret_cast<::collision::hit::ShapeVisitFn>(&OP<::collision::shape::Segment>),    \
        reinterpret_cast<::collision::hit::ShapeVisitFn>(&OP<::collision::shape::Sphere>),     \
        reinterpret_cast<::collision::hit::ShapeVisitFn>(&OP<::collision::shape::AABB>),       \
        reinterpret_cast<::collision::hit::ShapeVisitFn>(&OP<::collision::shape::AACylinder>), \
        reinterpret_cast<::collision::hit::ShapeVisitFn>(&OP<::collision::shape::YAOBB>),      \
        reinterpret_cast<::collision::hit::ShapeVisitFn>(&OP<::collision::shape::OBB>),        \
        reinterpret_cast<::collision::hit::ShapeVisitFn>(&OP<::collision::shape::Ellipse>),    \
        reinterpret_cast<::collision::hit::ShapeVisitFn>(&OP<::collision::shape::Point>),      \
        reinterpret_cast<::collision::hit::ShapeVisitFn>(&OP<::user::HammerShape>),            \
        reinterpret_cast<::collision::hit::ShapeVisitFn>(&OP<::user::HammerKaitenShape>)       \
    }

/**
 * Tests the shape against every other plain shape of the step (`context` is a ShapePairContext).
 */
template <class T>
void CheckShapePairs(T& shape, void* context);
/**
 * Tests a hammer against meshes and shapes (`context` is a HammerContext). CollisionStep::checkMeshes calls A in
 * the first pass and B in the second with the shapes of the grid's cells, C and D with all of them. A and C do
 * nothing, and neither does any of the four for a shape that is no hammer.
 */
template <class T>
void CheckHitMeshA(T& shape, void* context);
template <class T>
void CheckHitMeshB(T& shape, void* context);
template <class T>
void CheckHitMeshC(T& shape, void* context);
template <class T>
void CheckHitMeshD(T& shape, void* context);

// Calls `OP<T>(shape, context)` for the shape of kind `kind`, through the table.
#define COLLISION_VISIT_SHAPE(OP, kind, shape, context)                                        \
    do {                                                                                       \
        static const ::collision::hit::ShapeVisitFn visitTable_[] = COLLISION_SHAPE_TABLE(OP); \
        visitTable_[kind](shape, context);                                                     \
    } while (0)

/** The std::type_info of the shape of kind `kind`. */
inline const std::type_info* ShapeType(s32 kind) {
    static const std::type_info* (*const table[])() = {
        &GetShapeType<SMesh>,          &GetShapeType<shape::Segment>, &GetShapeType<shape::Sphere>,
        &GetShapeType<shape::AABB>,    &GetShapeType<shape::AACylinder>, &GetShapeType<shape::YAOBB>,
        &GetShapeType<shape::OBB>,     &GetShapeType<shape::Ellipse>, &GetShapeType<shape::Point>,
        &GetShapeType<user::HammerShape>, &GetShapeType<user::HammerKaitenShape>};
    return table[kind]();
}

}  // namespace hit
}  // namespace collision
