#pragma once

// util::Property, the base of the tuning values that a debug menu once showed (class name from RTTI).

namespace util {

/** A set of values with a name and a group, for the debug menus (only the two virtual functions are known). */
template <class T>
class Property {
public:
    virtual const char* GetName() const = 0;
    virtual const char* GetGroup() const = 0;
};

}  // namespace util
