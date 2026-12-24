#include "snd/name.h"

#include <string.h>

namespace snd {

/** Keeps a copy of `name`. */
Name::Name(const char* name) {
    SetName(name);
}

/** Frees the copy. */
Name::~Name() {
    m_Name.reset();
}

/** Keeps a copy of `name`, an empty text for null. */
void Name::SetName(const char* name) {
    m_Name.reset();
    if (name != nullptr) {
        m_Name.reset(static_cast<char*>(Alloc(strlen(name) + 1, ALLOC_ALIGNMENT)));
        strcpy(m_Name.get(), name);
    } else {
        m_Name.reset(static_cast<char*>(Alloc(1, ALLOC_ALIGNMENT)));
        m_Name[0] = '\0';
    }
}

}  // namespace snd
