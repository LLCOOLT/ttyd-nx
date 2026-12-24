// The names the scripts use for the number types, and the constructor of the debug drawing manager (the game has
// both in one file).

#include "as/register.h"
#include "dbg/draw_manager.h"

namespace as {

/** The names the scripts use for the AngelScript number types. */
void RegisterTypedefs(asIScriptEngine* engine) {
    engine->RegisterTypedef("f64", "double");
    engine->RegisterTypedef("f32", "float");
    engine->RegisterTypedef("s64", "int64");
    engine->RegisterTypedef("u64", "uint64");
    engine->RegisterTypedef("s32", "int");
    engine->RegisterTypedef("u32", "uint");
    engine->RegisterTypedef("s16", "int16");
    engine->RegisterTypedef("u16", "uint16");
    engine->RegisterTypedef("s8", "int8");
    engine->RegisterTypedef("u8", "uint8");
    engine->RegisterTypedef("as_f64", "double");
    engine->RegisterTypedef("as_f32", "float");
    engine->RegisterTypedef("as_s64", "int64");
    engine->RegisterTypedef("as_u64", "uint64");
    engine->RegisterTypedef("as_s32", "int");
    engine->RegisterTypedef("as_u32", "uint");
    engine->RegisterTypedef("as_s16", "int16");
    engine->RegisterTypedef("as_u16", "uint16");
    engine->RegisterTypedef("as_s8", "int8");
    engine->RegisterTypedef("as_u8", "uint8");
    engine->RegisterTypedef("int64_t", "int64");
    engine->RegisterTypedef("uint64_t", "uint64");
    engine->RegisterTypedef("int32_t", "int");
    engine->RegisterTypedef("uint32_t", "uint");
    engine->RegisterTypedef("int16_t", "int16");
    engine->RegisterTypedef("uint16_t", "uint16");
    engine->RegisterTypedef("int8_t", "int8");
    engine->RegisterTypedef("uint8_t", "uint8");
}

}  // namespace as

namespace dbg {

/** Makes the context, the buffer and the two styles that the debug drawing starts with. */
DrawManager::DrawManager() : DrawManagerInstance(this) {
    m_Context = new Context();
    m_Buffer = new Buffer();
    m_Style.reset(new Style);
    m_Style2D.reset(new Style);
}

}  // namespace dbg
