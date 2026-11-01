#pragma once

// The result of a character entering an area (RTTI: collision::hit::ResultAreaHit), kept in a
// util::DynamicTuple::DynamicTupleCore<ResultAreaHit>.

#include <string>

#include "types.h"

namespace collision {
namespace hit {

struct ResultAreaHit {
    bool operator==(const ResultAreaHit& other) const { return m_Type == other.m_Type && m_Name == other.m_Name; }

    s32 m_Type;
    std::string m_Name;
};

}  // namespace hit
}  // namespace collision
