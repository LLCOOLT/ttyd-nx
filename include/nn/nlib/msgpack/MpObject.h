#pragma once

// nn::nlib::msgpack::MpObject: one value of a parsed MessagePack or JSON document. Rebuilt from
// the code game functions inline; the functions it calls are in main (0x710000be2c onward).
// Member names are invented (the library's are private).

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "nn/nlib/Nlist.h"

namespace nn {
namespace nlib {
namespace msgpack {

struct MpObjectKv;

class MpObject {
public:
    enum ObjectType {
        kBoolean = 1,
        kUint64 = 2,
        kInt64 = 3,
        kFloat = 4,
        kDouble = 5,
        kString = 6,
        kArray = 7,
        kMap = 8,
        kBinary = 9,
        kExt = 10,
        // The top bit: the value is kept inside the object (a true boolean, a short string).
        kInline = 0x80,
        kBooleanTrue = kBoolean | kInline,
        kStringInline = kString | kInline,
    };

    typedef Nlist<MpObjectKv> MapType;
    typedef Nlist<MpObject> ArrayType;

    // Looks a key up in a map object.
    struct MapFinder {
        // 0x710000c75c
        MapType::const_iterator Find(const char* str, size_t length) const;

        MpObject* m_Object;
    };

    ObjectType GetType() const { return static_cast<ObjectType>(m_Type & 0x7f); }
    bool IsMap() const { return GetType() == kMap; }
    bool IsArray() const { return GetType() == kArray; }
    bool IsString() const { return GetType() == kString; }
    bool IsInteger() const { return (m_Type & 0xfe) == kUint64; }

    // The value of key `str` of a map; null when the object is no map or has no such key.
    inline MpObject* GetMapObject(const char* str);

    uint8_t m_Type;
    uint8_t m_InlineSize;
    char m_InlineData[2];
    uint32_t m_Size;
    union {
        uint64_t u64;
        int64_t i64;
        float f32;
        double f64;
        char* str;
        ArrayType* array;
        MapType* map;
    } m_Via;
};

struct MpObjectKv {
    MpObject first;
    MpObject second;
};

inline MpObject* MpObject::GetMapObject(const char* str) {
    // Kept (possibly original): branch hint.
    if (__builtin_expect(!IsMap(), 0)) {
        return nullptr;
    }
    size_t length = strlen(str);
    MapFinder finder = {this};
    MapType::const_iterator it = finder.Find(str, length);
    if (it == finder.m_Object->m_Via.map->end()) {
        return nullptr;
    }
    return &(*it).second;
}

// The length of a string or of binary data.
inline uint32_t GetSize(const MpObject* object) {
    if (object->m_Type == (MpObject::kBinary | MpObject::kInline) || object->m_Type == MpObject::kStringInline) {
        return object->m_InlineSize;
    }
    return object->m_Size;
}

// The characters of a string (not terminated).
inline const char* GetString(const MpObject* object) {
    if (object->m_Type == MpObject::kString) {
        return object->m_Via.str;
    }
    return object->m_InlineData;
}

// Unbox: copies the value out when the object holds that kind of value; 0 when it did.
template <class T>
inline int Unbox(const MpObject* object, T* value) {
    if (object->IsInteger()) {
        *value = static_cast<T>(object->m_Via.u64);
        return 0;
    }
    *value = 0;
    return 13;
}

inline int Unbox(const MpObject* object, bool* value) {
    *value = object->m_Type == MpObject::kBooleanTrue;
    return 0;
}

// The value of an integer object as a signed number.
inline int UnboxSigned(const MpObject* object, int64_t* value) {
    if (object->m_Type == MpObject::kInt64) {
        *value = object->m_Via.i64;
        return 0;
    }
    if (object->m_Type == MpObject::kUint64) {
        if (object->m_Via.i64 < 0) {
            return 34;
        }
        *value = object->m_Via.i64;
        return 0;
    }
    return 13;
}

inline int Unbox(const MpObject* object, float* value) {
    if (object->m_Type == MpObject::kFloat) {
        *value = object->m_Via.f32;
        return 0;
    }
    if (object->m_Type == MpObject::kDouble) {
        *value = static_cast<float>(object->m_Via.f64);
        return 0;
    }
    *value = 0.0f;
    return 13;
}

inline int Unbox(const MpObject* object, double* value) {
    if (object->m_Type == MpObject::kDouble) {
        *value = object->m_Via.f64;
        return 0;
    }
    return 13;
}

// The data of a string, array, map, binary or extension value lives outside the object.
inline void MpObjectDeleter::operator()(MpObject* object) const {
    if (static_cast<uint32_t>(object->m_Type - MpObject::kString) <= MpObject::kExt - MpObject::kString) {
        ReleaseMpObjectData(object);
    }
    FreeMpObject(object);
}

}  // namespace msgpack
}  // namespace nlib
}  // namespace nn
