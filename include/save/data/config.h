#pragma once

// save::data::Config (RTTI name, from the std::bind of its members): the save file of the
// game's settings ("save:/cf.bin"). Only what other areas call is declared.

namespace save {
namespace data {

class Config {
public:
    // Reads the settings from the file `path` (null: "save:/cf.bin") on the save thread
    // (0x710095894c, not decompiled yet).
    void load(const char* path);
};

}  // namespace data
}  // namespace save
