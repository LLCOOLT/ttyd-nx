#pragma once

// Intersection tests of segments, rays and boxes with triangles and planes (math/vec3, next to
// the capsule-triangle test of global/c_collision_scene.h). The names are invented
// (NAME_PROVENANCE.md).

#include "math/vector.h"
#include "types.h"

// Whether the segment from `p` to `q` crosses the front of the triangle a, b, c; `t` gets where
// along it (0x710021b670).
bool IntersectSegmentTriangle(const nn::util::Vector3fType* p, const nn::util::Vector3fType* q,
                              const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                              const nn::util::Vector3fType* c, f32* t);
// The same with the triangle's normal, which is not used (0x710021ba60).
bool IntersectSegmentTriangle(const nn::util::Vector3fType* p, const nn::util::Vector3fType* q,
                              const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                              const nn::util::Vector3fType* c, const nn::util::Vector3fType* normal, f32* t);
// The same for both sides of the triangle (0x710021aa80).
bool IntersectSegmentTriangleTwoSided(const nn::util::Vector3fType* p, const nn::util::Vector3fType* q,
                                      const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                                      const nn::util::Vector3fType* c, f32* t);
// Whether the ray from `p` along `dir` meets the box `center` +- `extent`; `hit` gets the first
// point (0x710021b7e0).
bool IntersectRayAABB(const nn::util::Vector3fType* p, const nn::util::Vector3fType* dir,
                      const nn::util::Vector3fType* center, const nn::util::Vector3fType* extent,
                      nn::util::Vector3fType* hit);
// Whether the box of half size `extent` at `center` (the origin when null) crosses the plane
// `normal` . x = `distance`; `depth` gets how far (0x710021bbd0).
bool TestAABBPlane(f32 distance, const nn::util::Vector3fType* extent, const nn::util::Vector3fType* center,
                   const nn::util::Vector3fType* normal, f32* depth);
// Whether the box `center` +- `extent` overlaps the triangle a, b, c (separating axes); the two
// floats get the depth and the axis (0x710021bc50).
// FAKE: noescape on `center` (docs/FAKES.md) stands for what link-time optimisation infers from the body.
bool TestAABBTriangle(__attribute__((noescape)) const nn::util::Vector3fType* center, const f32* extent, const nn::util::Vector3fType* a,
                      const nn::util::Vector3fType* b, const nn::util::Vector3fType* c, f32* depth, f32* axis);
