#pragma once

// The script value type math::RoundedNonuniformSpline (registered size 0x18): a spline through
// a list of nodes, sampled by distance along it. The node list is shared between copies (a
// std::shared_ptr, so script copies are cheap). The class name and math::RoundedNonuniformSpline::Node
// come from the RTTI of the shared_ptr's control block.
//
// The members that do the work are in src/math/rounded_nonuniform_spline.cpp.

#include <memory>
#include <vector>

#include "math/vector.h"
#include "types.h"

namespace math {

class RoundedNonuniformSpline {
public:
    // The vectors are the SDK type: build() stores whole results into them (w included), where
    // Vec3's assignment would clear w.
    struct Node {
        explicit Node(const Vec3& pos) : position(pos), tangent(Vec3()), length(0.0f) {}

        nn::util::Vector3f position;  // 0x00
        nn::util::Vector3f tangent;   // 0x10: the unit velocity, set by build()
        f32 length;                   // 0x20: distance to the next node
    };

    RoundedNonuniformSpline() : m_Nodes(new std::vector<Node>()), m_Distance(0.0f) {}

    // Appends a node and adds its distance from the previous one to the total.
    void addNode(const Vec3& pos);
    void build();
    Vec3 getPosition(f32 time);
    Vec3 getAcceleration(f32 time);
    Vec3 getVelocity(f32 time);
    f32 getDistance() { return m_Distance; }
    // The nodes, and their removal (the chr natives' FlattenPath rebuilds a path from them).
    std::vector<Node>& getNodes() { return *m_Nodes; }
    void clearNodes() {
        m_Nodes->clear();
        m_Distance = 0.0f;
    }
    // The length of the curve, summed over `division` chords per node span (0x7100277a90).
    f32 getLength(s32 division);

private:
    std::shared_ptr<std::vector<Node>> m_Nodes;  // 0x00
    f32 m_Distance;                              // 0x10: the sum of the node lengths
};
static_assert(sizeof(RoundedNonuniformSpline) == 0x18, "RoundedNonuniformSpline layout");
static_assert(sizeof(RoundedNonuniformSpline::Node) == 0x30, "RoundedNonuniformSpline::Node layout");
static_assert(offsetof(RoundedNonuniformSpline::Node, length) == 0x20, "RoundedNonuniformSpline::Node layout");

}  // namespace math
