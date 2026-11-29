#pragma once

// gfx::Shader (RTTI name, from std::shared_ptr<gfx::Shader>): a shading model of a shader
// archive and the program variation picked by its options. Only declared so far; the method
// names are invented (NAME_PROVENANCE.md).

#include <string>
#include <utility>
#include <vector>

#include "nn/g3d/g3d_ResShader.h"
#include "types.h"

namespace gfx {

class Shader {
public:
    // A static option and the value addOption gave it.
    typedef std::pair<std::string, s32> Option;
    // The longest static key, in words (hasProgram builds one on the stack).
    static const s32 KEY_LENGTH_MAX = 4;

    // Looks up shading model `name` of archive `archive` (0x7100367774).
    Shader(const char* archive, const char* name);

    // Adds a static option value for the variation lookup (0x7100367d3c).
    Shader* addOption(const char* name, s32 value);
    // Picks the program for the options; false when the archive has none for them (0x7100367fc8).
    bool selectProgram();
    // Whether the archive has a program for the options (0x7100368210).
    bool hasProgram() const;

    // Makes the picked program the one `buffer` draws with. Only inlined copies exist.
    void load(nn::gfx::CommandBuffer& buffer) const { m_Program->Load(&buffer); }

    const nn::g3d::ResShadingModel* m_ShadingModel;  // 0x00
    nn::g3d::ResShaderProgram* m_Program;  // 0x08: what selectProgram picked
    // The static key the program is looked up by (the constructor clears the shading model's
    // static key length of it).
    s32 m_Key[KEY_LENGTH_MAX];  // 0x10
    char m_ArchiveName[0x20];  // 0x20
    char m_ModelName[0x40];    // 0x40: the shading model's
    std::vector<Option> m_Options;  // 0x80: reserved for 16
    // The constructor sets the first and clears the second with one 16-bit store. A model's
    // material setup clears the first before it picks the program, and sets the second when the
    // shader is a fallback that does not take the material's own options. No reader is traced
    // (provisional names).
    bool m_IsFresh;                 // 0x98
    bool m_IgnoresMaterialOptions;  // 0x99
};
static_assert(sizeof(Shader) == 0xa0, "Shader size");

}  // namespace gfx
