#pragma once

// save::data::Config (RTTI name, from the std::bind of its members): the save file of the
// game's settings ("save:/cf.bin"). Only what other areas call is declared.

namespace save {
namespace data {

class Config {
public:
    /**
     * Reads the settings from the file `path` (null: "save:/cf.bin") on the save thread; the
     * defaults when the file does not parse.
     */
    void load(const char* path);
    /** Writes the settings to "save:/cf.bin" on the save thread. */
    void save();
    /** Deletes "save:/cf.bin" and puts the settings back to their defaults. */
    void remove();
    /** Posts load(path) to the save thread. */
    void requestLoad(const char* path);
    void requestSave();
    void requestRemove();
};

}  // namespace data
}  // namespace save
