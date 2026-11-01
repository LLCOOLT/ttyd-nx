#pragma once

// The script value type math::RoundedNonuniformSpline (registered size 0x18): a spline through
// a list of nodes, sampled by distance along it. The node list is shared between copies (a
// std::shared_ptr, so script copies are cheap). The class name and math::RoundedNonuniformSpline::Node
// come from the RTTI of the shared_ptr's control block.
//
// The members that do the work (addNode 0x7100277330, build 0x7100277524, getPosition 0x7100277704,
// getAcceleration 0x7100277838, getVelocity 0x7100277960) are not decompiled yet.

#include <memory>
#include <vector>

#include "math/vector.h"
#include "types.h"

namespace math {

class RoundedNonuniformSpline {
public:
    struct Node {
        Vec3 position;  // 0x00
        Vec3 tangent;   // 0x10: set by build()
        f32 length;     // 0x20: distance to the next node
    };

    RoundedNonuniformSpline() : m_Nodes(new std::vector<Node>()), m_Distance(0.0f) {}

    // Appends a node and adds its distance from the previous one to the total.
    void addNode(const Vec3& pos);
    void build();
    Vec3 getPosition(f32 time);
    Vec3 getAcceleration(f32 time);
    Vec3 getVelocity(f32 time);
    f32 getDistance() { return m_Distance; }

private:
    std::shared_ptr<std::vector<Node>> m_Nodes;  // 0x00
    f32 m_Distance;                              // 0x10: the sum of the node lengths
};

}  // namespace math
