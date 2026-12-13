// math::RoundedNonuniformSpline: a rounded nonuniform spline (RNS) through a list of nodes. Each
// segment is a cubic Hermite curve; build() gives every inner node a unit velocity that splits
// the angle between its neighbours, and the end velocities follow from the segment next to them.

#include "math/rounded_nonuniform_spline.h"

#include "math/matrix.h"

namespace math {

namespace {

// The velocity of the first node, from the second node's.
Vec3 GetStartVelocity(const std::vector<RoundedNonuniformSpline::Node>& nodes, s32 index) {
    Vec3 temp = 3.0f * (Vec3(nodes[index + 1].position) - nodes[index].position) / nodes[index].length;
    return (temp - nodes[index + 1].tangent) * 0.5f;
}

// The velocity of the last node, from the one before.
Vec3 GetEndVelocity(const std::vector<RoundedNonuniformSpline::Node>& nodes, s32 index) {
    // Both nodes taken first, the last one before its predecessor.
    const RoundedNonuniformSpline::Node& cur = nodes[index];
    const RoundedNonuniformSpline::Node& prev = nodes[index - 1];
    Vec3 temp = 3.0f * (Vec3(cur.position) - prev.position) / prev.length;
    return (temp - prev.tangent) * 0.5f;
}

Vec4 ToVec4(const nn::util::Vector3f& v) { return Vec4(v.GetX(), v.GetY(), v.GetZ(), 0.0f); }

}  // namespace

// The Hermite blend of the two end points and velocities, with the weights `basis` applies to
// (t^3, t^2, t, 1). The positions are the nodes' own, read here after the weights (in the
// callers' inlined copies too): the function has external linkage (inline), so its reference
// parameters are not promoted to values loaded at the call.
inline Vec3 GetOnCubic(const Mtx44& basis, const nn::util::Vector3f& startPos, const Vec3& startVel,
                const nn::util::Vector3f& endPos, const Vec3& endVel, f32 time) {
    f32 time2 = time * time;
    // FAKE: inline Vector4Transform/matrix build (docs/FAKES.md): Mtx44::Set and Mtx44::Transform
    // live in matrix.cpp (in main they share this unit); keeping them out of line leaves 140 IR
    // instructions in getPosition/getVelocity/getAcceleration, above ThinLTO's 100-inst import
    // limit, blocking inlining into script/chr_3.cpp.
    Vec4 weights(nn::util::neon::Vector4Transform(Vec4(time * time2, time2, time, 1.0f)._v, basis._m));
    float32x4x4_t m = {{ToVec4(startPos)._v, ToVec4(endPos)._v, ToVec4(startVel)._v, ToVec4(endVel)._v}};
    Vec4 result(nn::util::neon::Vector4Transform(weights._v, m));
    return Vec3(result.get_x(), result.get_y(), result.get_z());
}

void RoundedNonuniformSpline::addNode(const Vec3& pos) {
    if (m_Nodes->empty()) {
        m_Distance = 0.0f;
    } else {
        size_t last = m_Nodes->size() - 1;
        (*m_Nodes)[last].length = (Vec3((*m_Nodes)[last].position) - pos).Length();
        m_Distance += (*m_Nodes)[last].length;
    }
    m_Nodes->push_back(Node(pos));
}

// 0x7100277524
void RoundedNonuniformSpline::build() {
    s32 count = m_Nodes->size();
    for (s32 i = 1; i < count - 1; i++) {
        std::vector<Node>& nodes = *m_Nodes;
        Vec3 next = Vec3(nodes[i + 1].position) - nodes[i].position;
        Vec3 prev = Vec3(nodes[i - 1].position) - nodes[i].position;
        next.Normalize();
        prev.Normalize();
        nodes[i].tangent = next - prev;
        Node& node = (*m_Nodes)[i];
        f32 lengthSquared;
        node.tangent._v = nn::util::neon::VectorNormalize(&lengthSquared, node.tangent._v);
    }
    (*m_Nodes)[0].tangent = GetStartVelocity(*m_Nodes, 0);
    m_Nodes->back().tangent = GetEndVelocity(*m_Nodes, m_Nodes->size() - 1);
}

Vec3 RoundedNonuniformSpline::getPosition(f32 time) {
    time = time > 1.0f ? 1.0f : time;
    time = time < 0.0f ? 0.0f : time;
    f32 distance = time * m_Distance;
    const std::vector<Node>& nodes = *m_Nodes;
    f32 current = 0.0f;
    size_t i = 0;
    for (; i < nodes.size() && current + nodes[i].length < distance; i++) {
        current += nodes[i].length;
    }
    f32 t = (distance - current) / nodes[i].length;
    Vec3 startVel = Vec3(nodes[i].tangent) * nodes[i].length;
    Vec3 endVel = Vec3(nodes[i + 1].tangent) * nodes[i].length;
    const Mtx44 hermite(2.0f, -2.0f, 1.0f, 1.0f, -3.0f, 3.0f, -2.0f, -1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                        0.0f);
    return GetOnCubic(hermite, nodes[i].position, startVel, nodes[i + 1].position, endVel, t);
}

Vec3 RoundedNonuniformSpline::getAcceleration(f32 time) {
    time = time > 1.0f ? 1.0f : time;
    time = time < 0.0f ? 0.0f : time;
    f32 distance = time * m_Distance;
    const std::vector<Node>& nodes = *m_Nodes;
    f32 current = 0.0f;
    size_t i = 0;
    for (; i < nodes.size() && current + nodes[i].length < distance; i++) {
        current += nodes[i].length;
    }
    f32 t = (distance - current) / nodes[i].length;
    Vec3 startVel = Vec3(nodes[i].tangent) * nodes[i].length;
    Vec3 endVel = Vec3(nodes[i + 1].tangent) * nodes[i].length;
    const Mtx44 hermite(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 12.0f, -12.0f, 6.0f, 6.0f, -6.0f, 6.0f, -4.0f,
                        -2.0f);
    return GetOnCubic(hermite, nodes[i].position, startVel, nodes[i + 1].position, endVel, t);
}

Vec3 RoundedNonuniformSpline::getVelocity(f32 time) {
    time = time > 1.0f ? 1.0f : time;
    time = time < 0.0f ? 0.0f : time;
    f32 distance = time * m_Distance;
    const std::vector<Node>& nodes = *m_Nodes;
    f32 current = 0.0f;
    size_t i = 0;
    for (; i < nodes.size() && current + nodes[i].length < distance; i++) {
        current += nodes[i].length;
    }
    f32 t = (distance - current) / nodes[i].length;
    Vec3 startVel = Vec3(nodes[i].tangent) * nodes[i].length;
    Vec3 endVel = Vec3(nodes[i + 1].tangent) * nodes[i].length;
    const Mtx44 hermite(0.0f, 0.0f, 0.0f, 0.0f, 6.0f, -6.0f, 3.0f, 3.0f, -6.0f, 6.0f, -4.0f, -2.0f, 0.0f, 0.0f, 1.0f,
                        0.0f);
    return GetOnCubic(hermite, nodes[i].position, startVel, nodes[i + 1].position, endVel, t);
}

// 0x7100277a90
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) f32 RoundedNonuniformSpline::getLength(s32 division) {
    size_t count = m_Nodes->size();
    size_t samples = count + (count - 1) * (division - 1);
    f32 total = static_cast<f32>(samples - 1);
    f32 length = 0.0f;
    Vec3 prev = getPosition(0.0f);
    for (size_t i = 1; i < samples; i++) {
        f32 time = static_cast<f32>(i) / total;
        Vec3 pos = getPosition(time > 1.0f ? 1.0f : time);
        length += (prev - pos).Length();
        prev = pos;
    }
    return length;
}

}  // namespace math
