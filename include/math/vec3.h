#pragma once

// Intersection tests of segments, rays and boxes with triangles and planes (collision/collision_world, next to the
// capsule-triangle test of global/c_collision_scene.h). The names are invented.

#include "math/vector.h"
#include "types.h"

/** Whether the segment from `p` to `q` crosses the front of the triangle a, b, c; `t` gets where along it. */
bool IntersectSegmentTriangle(const nn::util::Vector3fType* p, const nn::util::Vector3fType* q,
                              const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                              const nn::util::Vector3fType* c, f32* t);
/** The same with the triangle's normal and whether both sides count; neither is used. */
bool IntersectSegmentTriangle(const nn::util::Vector3fType* p, const nn::util::Vector3fType* q,
                              const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                              const nn::util::Vector3fType* c, const nn::util::Vector3fType* normal, f32* t,
                              bool twoSided);
/** The same for both sides of the triangle. */
bool IntersectSegmentTriangleTwoSided(const nn::util::Vector3fType* p, const nn::util::Vector3fType* q,
                                      const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                                      const nn::util::Vector3fType* c, f32* t);
/** Whether the ray from `p` along `dir` meets the box `center` +- `extent`; `hit` gets the first point. */
bool IntersectRayAABB(const nn::util::Vector3fType* p, const nn::util::Vector3fType* dir,
                      const nn::util::Vector3fType* center, const nn::util::Vector3fType* extent,
                      nn::util::Vector3fType* hit);
/**
 * Whether the box of half size `extent` at `center` (the origin when null) crosses the plane of the points whose dot
 * product with `normal` is `distance`; `depth` gets how far the box must move along the normal to leave it.
 */
bool TestAABBPlane(f32 distance, const nn::util::Vector3fType* extent, const nn::util::Vector3fType* center,
                   const nn::util::Vector3fType* normal, f32* depth);
/**
 * Whether the box of half size `halfSize` at `center` (the origin when null) overlaps the triangle a, b, c with the
 * normal `planeNormal`, by separating axes; `depth` gets what TestAABBPlane gives for the triangle's plane.
 */
bool TestAABBTriangle(const nn::util::Vector3fType* halfSize, const f32* center, const nn::util::Vector3fType* a,
                      const nn::util::Vector3fType* b, const nn::util::Vector3fType* c, f32* planeNormal, f32* depth);
