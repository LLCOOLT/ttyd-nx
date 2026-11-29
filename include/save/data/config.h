#pragma once

// save::data::Config (RTTI name, from the std::bind of its members): the save file of the
// game's settings ("save:/cf.bin"). Only what other areas call is declared.

namespace save {
namespace data {

class Config {
public:
    // Reads the settings from the file `path` (null: "save:/cf.bin") on the save thread
    // (0x710095894c); the defaults when the file does not parse.
    void load(const char* path);
    // Writes the settings to "save:/cf.bin" on the save thread; `path` is not read
    // (0x71009595c0).
    void save(const char* path);
    // Deletes "save:/cf.bin" and puts the settings back to their defaults (0x710095a158).
    void remove();
};

}  // namespace data
}  // namespace save
