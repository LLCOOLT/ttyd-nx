#pragma once

// The archives the save data is read and written with: a JSON document, parsed into nlib
// MpObjects for reading and produced with nlib's JsonStreamGenerator for writing. A class
// describes its save data once, in a `serialize(Archive&)` template that hands each field to the
// archive with its key: `archive & NameValue<T>("key", field) & ...`.
// The binary keeps no names for these classes; all names here are invented (NAME_PROVENANCE.md).

#include <algorithm>
#include <deque>
#include <memory>
#include <stack>
#include <string>
#include <type_traits>
#include <vector>

#include "nn/nlib/MemoryStream.h"
#include "nn/nlib/msgpack/JsonStreamGenerator.h"
#include "nn/nlib/msgpack/JsonStreamParser.h"
#include "nn/nlib/msgpack/MpObject.h"
#include "pouch/detail/container.h"
#include "types.h"

namespace save {
namespace data {

/** A field and the key it is saved under ("" for an element of an array). */
template <class T>
struct NameValue {
    NameValue(const std::string& name, T& value) : m_Name(name), m_Value(&value) {}

    std::string name() const { return m_Name; }

    std::string m_Name;
    T* m_Value;
};

/** Reads fields out of a parsed document. */
class JsonReader {
public:
    typedef nn::nlib::msgpack::MpObject MpObject;

    template <class T>
    JsonReader& operator&(NameValue<T>&& field) {
        load(field);
        return *this;
    }

    /** Reads the document's one object into `value`. */
    template <class T>
    void readRoot(T& value) {
        *this & NameValue<T>("", value);
    }

    template <class T>
    void load(NameValue<T>& field);
    template <class T, size_t N>
    void load(NameValue<T[N]> field);
    /** A map is read from an object: each of its keys becomes an entry. */
    template <class K, class V>
    JsonReader& operator&(NameValue<pouch::detail::unordered_map<K, V> > field) {
        load(field);
        return *this;
    }
    template <class K, class V>
    void load(NameValue<pouch::detail::unordered_map<K, V> >& field);
    /** A vector is read from an array. */
    template <class T>
    JsonReader& operator&(NameValue<pouch::detail::vector<T> > field) {
        load(field);
        return *this;
    }
    template <class T>
    void load(NameValue<pouch::detail::vector<T> >& field);

    /**
     * The object holding `field`: the current one for an unnamed field, else its member of that
     * name; null when there is none.
     */
    // FAKE: always_inline. Main has this code in every load function; without the attribute the
    // per-unit inliner leaves it a call and inlines the small rest of load into its callers.
    template <class T>
    __attribute__((always_inline)) MpObject* find(NameValue<T>& field) {
        MpObject* object = m_Stack.top();
        if (object == nullptr) {
            return nullptr;
        }
        if (field.name().empty()) {
            return object;
        }
        return m_Stack.top()->GetMapObject(field.name().c_str());
    }

    template <class T>
    static void read(MpObject* object, NameValue<T>& field) {
        Unbox(object, field.m_Value);
    }
    static void read(MpObject* object, NameValue<s8>& field) { Unbox(object, field.m_Value); }
    static void read(MpObject* object, NameValue<f32>& field) {
        if (object->GetType() == MpObject::kFloat) {
            Unbox(object, field.m_Value);
        } else if (object->GetType() == MpObject::kDouble) {
            f64 number;
            if (Unbox(object, &number) == 0) {
                *field.m_Value = static_cast<f32>(number);
            }
        } else {
            s64 number;
            if (UnboxSigned(object, &number) == 0) {
                *field.m_Value = static_cast<f32>(number);
            }
        }
    }
    static void unbox(MpObject* object, std::string* str) {
        if (object->IsString()) {
            *str = std::string(GetString(object), GetSize(object));
        }
    }
    // FAKE: always_inline; main inlines read into JsonReader::load<std::string>.
    __attribute__((always_inline)) static void read(MpObject* object, NameValue<std::string>& field) {
        u32 size = GetSize(object);
        std::string* value = field.m_Value;
        if (size == 0) {
            value->clear();
            return;
        }
        std::string str;
        unbox(object, &str);
        *value = std::move(str);
    }

    /** Parses all of `stream` (_ZN4save4data10JsonReaderC2EPN2nn4nlib11InputStreamE). */
    explicit JsonReader(nn::nlib::InputStream* stream);
    /** Closes the parser; the members free the stack, the document and the parser. */
    ~JsonReader() { m_Parser->Close(); }
    /**
     * The version the parser read the document as; 0 for a document from before the current
     * layout, which pouch::PouchData::upgrade converts. It is the parser's error
     * value.
     */
    s32 version() const { return m_Parser->m_Error; }

    std::unique_ptr<nn::nlib::msgpack::JsonStreamParser> m_Parser;  // 0x00
    nn::nlib::msgpack::MpObjectPtr m_Root;  // 0x08: the parsed document
    std::stack<MpObject*> m_Stack;  // 0x10: the objects being read, innermost last
};
static_assert(sizeof(JsonReader) == 0x40, "JsonReader layout");
static_assert(offsetof(JsonReader, m_Stack) == 0x10, "JsonReader layout");

/** A class with a serialize template is read and written as an object of its own. */
template <class T>
struct IsRecord {
    static const bool value = std::is_class<T>::value && !std::is_same<T, std::string>::value;
};

template <class T>
void JsonReader::load(NameValue<T>& field) {
    if constexpr (IsRecord<T>::value) {
        if (!field.name().empty()) {
            MpObject* object = m_Stack.top()->GetMapObject(field.name().c_str());
            m_Stack.push(object);
        }
        field.m_Value->serialize(*this);
        if (!field.name().empty()) {
            m_Stack.pop();
        }
    } else {
        MpObject* object = find(field);
        if (object != nullptr) {
            read(object, field);
        }
    }
}

template <class T, size_t N>
void JsonReader::load(NameValue<T[N]> field) {
    MpObject* object = m_Stack.top();
    if (object == nullptr) {
        return;
    }
    object = object->GetMapObject(field.name().c_str());
    if (object == nullptr) {
        return;
    }
    if (!object->IsArray()) {
        return;
    }
    size_t count = std::min<size_t>(object->m_Size, N);
    for (size_t i = 0; i < count; i++) {
        m_Stack.push(&(*object->m_Via.array)[i]);
        *this & NameValue<T>("", (*field.m_Value)[i]);
        m_Stack.pop();
    }
}

/** Each entry of a map object is read as a value named "" and stored under its key. */
template <class K, class V>
void JsonReader::load(NameValue<pouch::detail::unordered_map<K, V> >& field) {
    MpObject* object = m_Stack.top();
    if (object == nullptr) {
        return;
    }
    object = object->GetMapObject(field.name().c_str());
    if (object == nullptr || !object->IsMap()) {
        return;
    }
    field.m_Value->clear();
    nn::nlib::msgpack::MpObject::MapType* map = object->m_Via.map;
    size_t count = map->size();
    for (size_t i = 0; i < count; i++) {
        // The entry's key; its value is the object after it.
        MpObject* entry = &map->At(i)->first;
        K key(GetString(entry));
        V val;
        m_Stack.push(entry + 1);
        *this & NameValue<V>("", val);
        m_Stack.pop();
        (*field.m_Value)[key] = val;
    }
}

/** Reads an array into a vector: resize(object->m_Size) runs before reading count = object->m_Size. */
template <class T>
void JsonReader::load(NameValue<pouch::detail::vector<T> >& field) {
    MpObject* object = m_Stack.top();
    if (object == nullptr) {
        return;
    }
    object = object->GetMapObject(field.name().c_str());
    if (object == nullptr || !object->IsArray()) {
        return;
    }
    field.m_Value->resize(object->m_Size);
    size_t count = object->m_Size;
    for (size_t i = 0; i < count; i++) {
        m_Stack.push(&(*object->m_Via.array)[i]);
        *this & NameValue<T>("", (*field.m_Value)[i]);
        m_Stack.pop();
    }
}

/** Writes fields as a JSON document. */
class JsonWriter {
public:
    typedef nn::nlib::msgpack::JsonStreamGenerator Generator;

    template <class T>
    JsonWriter& operator&(NameValue<T>&& field) {
        save(field);
        return *this;
    }

    /** Writes `value` as the document's one object and flushes the generator. */
    template <class T>
    void writeRoot(T& value) {
        m_Stack.push(true);
        *this & NameValue<T>("", value);
        m_Generator->Flush();
        m_Stack.pop();
    }

    template <class T>
    void save(NameValue<T>& field);
    template <class T, size_t N>
    void save(NameValue<T[N]>& field);
    /** A map is written as an object with its keys in order. */
    template <class K, class V>
    void save(NameValue<pouch::detail::unordered_map<K, V> >& field);
    /** A vector is written as an array. */
    template <class T>
    void save(NameValue<pouch::detail::vector<T> >& field);

    static void write(Generator& generator, bool value) { generator.Boolean(value); }
    static void write(Generator& generator, char value) { generator.Uint8(value); }
    static void write(Generator& generator, s8 value) { generator.Int8(value); }
    static void write(Generator& generator, u8 value) { generator.Uint8(value); }
    static void write(Generator& generator, s16 value) { generator.Int16(value); }
    static void write(Generator& generator, u16 value) { generator.Uint16(value); }
    static void write(Generator& generator, s32 value) { generator.Int32(value); }
    static void write(Generator& generator, u32 value) { generator.Uint32(value); }
    static void write(Generator& generator, s64 value) { generator.Int64(value); }
    static void write(Generator& generator, u64 value) { generator.Uint64(value); }
    static void write(Generator& generator, f32 value) { generator.Float(value); }
    static void write(Generator& generator, const std::string& value) { generator.String(value.c_str()); }

    JsonWriter() {}
    ~JsonWriter();  // _ZN4save4data10JsonWriterD2Ev

    /**
     * Owns the generator; declared first so that it is released after m_Stack. Takes a plain
     * assignment of a new generator.
     */
    class GeneratorPtr : public std::unique_ptr<Generator> {
    public:
        GeneratorPtr() {}
        GeneratorPtr& operator=(Generator* generator) {
            reset(generator);
            return *this;
        }
    };
    GeneratorPtr m_Generator;  // 0x00
    std::stack<bool> m_Stack;  // 0x08: one entry per open array or map; true for a map
};
static_assert(sizeof(JsonWriter) == 0x38, "JsonWriter layout");
static_assert(offsetof(JsonWriter, m_Stack) == 0x8, "JsonWriter layout");

template <class T>
void JsonWriter::save(NameValue<T>& field) {
    if constexpr (IsRecord<T>::value) {
        if (m_Stack.top() && !field.name().empty()) {
            m_Generator->Key(field.name().c_str()).StartMap(0);
        } else {
            m_Generator->StartMap(0);
        }
        m_Stack.push(true);
        field.m_Value->serialize(*this);
        m_Generator->EndMap();
        m_Stack.pop();
    } else {
        if (field.name().empty()) {
            write(*m_Generator, *field.m_Value);
        } else {
            write(m_Generator->Key(field.name().c_str()), *field.m_Value);
        }
    }
}

template <class T, size_t N>
void JsonWriter::save(NameValue<T[N]>& field) {
    m_Stack.push(false);
    m_Generator->Key(field.name().c_str()).StartArray(0);
    for (size_t i = 0; i < N; i++) {
        *this & NameValue<T>("", (*field.m_Value)[i]);
    }
    m_Generator->EndArray();
    m_Stack.pop();
}

template <class K, class V>
void JsonWriter::save(NameValue<pouch::detail::unordered_map<K, V> >& field) {
    m_Stack.push(false);
    m_Generator->Key(field.name().c_str()).StartMap(0);
    std::vector<std::string> keys;
    for (auto& entry : *field.m_Value) {
        keys.emplace_back(entry.first);
    }
    std::sort(keys.begin(), keys.end());
    for (const std::string& key : keys) {
        m_Generator->Key(key.c_str());
        *this & NameValue<V>("", field.m_Value->find(K(key.c_str()))->second);
    }
    m_Generator->EndMap();
    m_Stack.pop();
}

template <class T>
void JsonWriter::save(NameValue<pouch::detail::vector<T> >& field) {
    m_Stack.push(false);
    m_Generator->Key(field.name().c_str()).StartArray(0);
    size_t count = field.m_Value->size();
    for (size_t i = 0; i < count; i++) {
        *this & NameValue<T>("", (*field.m_Value)[i]);
    }
    m_Generator->EndArray();
    m_Stack.pop();
}

}  // namespace data
}  // namespace save
