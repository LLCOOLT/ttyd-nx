#pragma once

// The field's parameter table (src/script/field.cpp).

#include "types.h"

/** An entry of the table (wld::fld::data::s_data of the field data module). */
struct FieldData {
    const char* m_Id;
    f32 m_Float;           // 0x08
    const char* m_String;  // 0x10
};
static_assert(sizeof(FieldData) == 0x18, "FieldData layout");
static_assert(offsetof(FieldData, m_String) == 0x10, "FieldData layout");

/** The entry `offset` places after the one named `id` (null when there is none). */
const FieldData* GetParameter(const char* id, s32 offset);
